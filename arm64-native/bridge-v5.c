/*
 * LightSword Bridge v5 — FIFO IPC + ARM64 Linux ELF runner
 *
 * Based on bridge-v4 (proven working pattern).
 * Adds: ELF loading, SVC→BRK syscall interception, Linux syscall translation.
 *
 * Syscall translation inspired by jart/blink (ISC License, https://github.com/jart/blink)
 * Architecture reference: iSH (Apache 2.0), Termux/PRoot
 * See ATTRIBUTION.md for full credits.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <setjmp.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>

#define LOG_PATH "/tmp/lightsword-jsc.log"
#define JIT_PAGE_SIZE (64 * 1024) /* 64KB — conservative, stable across all WebContent processes */
#define REQ_FIFO "/tmp/ls-req.fifo"
#define RES_FIFO "/tmp/ls-res.fifo"

#define SVC_INST  0xD4000001
#define BRK_INST  0x00000000  /* UDF #0 — permanently undefined, generates SIGILL */

typedef long (*jit_fn)(long, long, long, long);
static void *g_jit_page = NULL;

/* ELF state (only used during ELF execution) */
static char g_elf_output[65536];
static int g_elf_output_len;
static int g_elf_exit_code;
static jmp_buf g_elf_exit_jmp;
static unsigned long g_elf_brk;

/* === Logging === */
static void logmsg(const char *fmt, ...) __attribute__((format(printf,1,2)));
static void logmsg(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    FILE *f = fopen(LOG_PATH, "a");
    if (f) { fprintf(f, "[%d] ", getpid()); vfprintf(f, fmt, ap); fprintf(f, "\n"); fclose(f); }
    va_end(ap);
}

/* === Hex decoder === */
static int hex_decode(const char *h, size_t l, unsigned char *o, size_t *ol) {
    *ol=0;for(size_t i=0;i+1<l;i+=2){if(h[i]<=' '){i--;continue;}
    char b[3]={h[i],h[i+1],0};char*e;unsigned long v=strtoul(b,&e,16);
    if(e!=b+2)return -1;o[(*ol)++]=(unsigned char)v;}return 0;
}

/* === Minimal ELF structures === */
typedef struct {
    unsigned char e_ident[16];
    unsigned short e_type, e_machine;
    unsigned int e_version;
    unsigned long e_entry, e_phoff, e_shoff;
    unsigned int e_flags;
    unsigned short e_ehsize, e_phentsize, e_phnum;
    unsigned short e_shentsize, e_shnum, e_shstrndx;
} Elf64_Ehdr;
typedef struct {
    unsigned int p_type, p_flags;
    unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} Elf64_Phdr;
#define PT_LOAD 1
#define EM_AARCH64 183

/* === ARM64 Linux syscall numbers === */
#define A64_write      64
#define A64_exit       93
#define A64_exit_group 94
#define A64_brk        214
#define A64_uname      160
#define A64_getpid     172
#define A64_set_tid    96
#define A64_set_robust 99
#define A64_ioctl      29
#define A64_clock_gettime 113
#define A64_mmap       222
#define A64_prlimit64  261
#define A64_read       63
#define A64_openat     56
#define A64_close      57

/* === SIGTRAP handler — Linux syscall dispatch === */
static void sigtrap_handler(int sig, siginfo_t *info, void *ctx) {
    /* Log that we entered the handler */
    logmsg("SIGTRAP handler entered (sig=%d)", sig);

    ucontext_t *uc = (ucontext_t *)ctx;
    if (!uc || !uc->uc_mcontext) {
        logmsg("SIGTRAP: null context!");
        return;
    }
    _STRUCT_MCONTEXT64 *mc = uc->uc_mcontext;
    unsigned long pc = mc->__ss.__pc;
    logmsg("SIGTRAP: pc=0x%lx", pc);

    if (*(unsigned int *)pc != BRK_INST) {
        signal(SIGTRAP, SIG_DFL);
        raise(SIGTRAP);
        return;
    }

    long nr = mc->__ss.__x[8];
    long a0 = mc->__ss.__x[0];
    long a1 = mc->__ss.__x[1];
    long a2 = mc->__ss.__x[2];
    long result = -38; /* ENOSYS */

    switch (nr) {
        case A64_write: {
            int fd = (int)a0;
            if (fd == 1 || fd == 2) {
                long n = a2;
                if (g_elf_output_len + n > (long)sizeof(g_elf_output) - 1)
                    n = sizeof(g_elf_output) - 1 - g_elf_output_len;
                if (n > 0) {
                    memcpy(g_elf_output + g_elf_output_len, (void *)a1, n);
                    g_elf_output_len += n;
                    g_elf_output[g_elf_output_len] = 0;
                }
                result = a2;
            } else result = -9; /* EBADF */
            break;
        }
        case A64_exit: case A64_exit_group:
            g_elf_exit_code = (int)a0;
            mc->__ss.__pc += 4;
            longjmp(g_elf_exit_jmp, 1);
            break;
        case A64_brk: {
            if (a0 == 0) {
                result = g_elf_brk;
            } else if ((unsigned long)a0 > g_elf_brk) {
                /* Extend brk — allocate real memory */
                unsigned long new_brk = (a0 + 4095) & ~4095UL;
                void *p = mmap((void *)g_elf_brk, new_brk - g_elf_brk,
                               PROT_READ|PROT_WRITE,
                               MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED, -1, 0);
                if (p != MAP_FAILED) {
                    g_elf_brk = new_brk;
                    result = g_elf_brk;
                } else {
                    result = g_elf_brk; /* can't extend, return current */
                }
            } else {
                result = g_elf_brk;
            }
            break;
        }
        case A64_uname: {
            struct { char f[65]; } *u = (void *)a0;
            memset(u, 0, 65*6);
            strncpy(u[0].f, "Linux", 64);
            strncpy(u[1].f, "lightsword", 64);
            strncpy(u[2].f, "6.1.0", 64);
            strncpy(u[3].f, "#1", 64);
            strncpy(u[4].f, "aarch64", 64);
            result = 0; break;
        }
        case A64_getpid: result = 1; break;
        case A64_set_tid: result = getpid(); break;
        case A64_set_robust: result = 0; break;
        case A64_ioctl: result = -25; break; /* ENOTTY */
        case A64_clock_gettime: {
            struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
            struct { long s, n; } *tp = (void *)a1;
            tp->s = ts.tv_sec; tp->n = ts.tv_nsec;
            result = 0; break;
        }
        case A64_mmap: {
            /* mmap(addr, len, prot, flags, fd, offset) */
            long addr = a0, len = a1;
            long prot = mc->__ss.__x[2];
            long flags = mc->__ss.__x[3];
            /* Only support anonymous private mappings */
            void *p = mmap((void *)addr, len, (int)prot,
                           MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
            result = (p == MAP_FAILED) ? -12 : (long)p;
            break;
        }
        case 226: /* mprotect */
            result = 0; /* pretend success */
            break;
        case 233: /* madvise */
            result = 0;
            break;
        case 278: /* getrandom */
            /* Fill buffer with pseudo-random bytes */
            for (long i = 0; i < a1; i++) ((char *)a0)[i] = (char)(i * 17 + 42);
            result = a1;
            break;
        case 79: /* fstatat/newfstatat */
        case 80: /* fstat */
            result = -2; /* ENOENT */
            break;
        case A64_prlimit64: result = -38; break;
        default:
            logmsg("unhandled syscall %ld (a0=%lx)", nr, a0);
            result = -38;
    }

    mc->__ss.__x[0] = (unsigned long)result;
    mc->__ss.__pc += 4;
}

/* === JSON escape === */
static void json_esc(const char *s, int sl, char *d, int dl) {
    int j=0;
    for(int i=0;i<sl&&j<dl-6;i++){
        char c=s[i];
        if(c=='"'){d[j++]='\\';d[j++]='"';}
        else if(c=='\\'){d[j++]='\\';d[j++]='\\';}
        else if(c=='\n'){d[j++]='\\';d[j++]='n';}
        else if(c=='\r'){d[j++]='\\';d[j++]='r';}
        else if(c=='\t'){d[j++]='\\';d[j++]='t';}
        else if(c>=32)d[j++]=c;
    }
    d[j]=0;
}

/* === Run ARM64 Linux ELF === */
static int run_elf(const unsigned char *data, size_t size, char *resp, size_t resp_size) {
    const Elf64_Ehdr *e = (const Elf64_Ehdr *)data;
    logmsg("run_elf: size=%zu", size);
    if (size < 64 || memcmp(e->e_ident, "\x7f" "ELF", 4) || e->e_machine != EM_AARCH64) {
        logmsg("run_elf: not ARM64 ELF (ident=%02x%02x%02x%02x machine=%d)",
               e->e_ident[0], e->e_ident[1], e->e_ident[2], e->e_ident[3], e->e_machine);
        snprintf(resp, resp_size, "{\"ok\":false,\"error\":\"not ARM64 ELF\"}");
        return -1;
    }
    logmsg("run_elf: valid ELF, entry=0x%lx phnum=%d", e->e_entry, e->e_phnum);

    /* Save current JIT page content, use it for ELF */
    unsigned long base = (unsigned long)-1, top = 0;
    const Elf64_Phdr *ph = (const Elf64_Phdr *)(data + e->e_phoff);
    for (int i = 0; i < e->e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        if (ph[i].p_vaddr < base) base = ph[i].p_vaddr;
        if (ph[i].p_vaddr + ph[i].p_memsz > top) top = ph[i].p_vaddr + ph[i].p_memsz;
    }
    /* Use the single pre-allocated MAP_JIT page for everything.
     * iOS allows only ONE MAP_JIT allocation per process. */
    unsigned long total_size = top - base;
    void *load_base = g_jit_page;

    if (total_size > JIT_PAGE_SIZE) {
        snprintf(resp, resp_size,
                 "{\"ok\":false,\"error\":\"ELF too large: %lu bytes > %d limit\"}",
                 total_size, JIT_PAGE_SIZE);
        return -1;
    }
    memset(g_jit_page, 0, JIT_PAGE_SIZE);

    /* Load segments */
    for (int i = 0; i < e->e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        memcpy((char *)load_base + (ph[i].p_vaddr - base), data + ph[i].p_offset, ph[i].p_filesz);
    }

    /* Patch SVC → UDF */
    unsigned int *code = (unsigned int *)load_base;
    int svcs = 0;
    for (size_t i = 0; i < (top - base + 3) / 4; i++)
        if (code[i] == SVC_INST) { code[i] = BRK_INST; svcs++; }
    sys_icache_invalidate(load_base, total_size > JIT_PAGE_SIZE ? total_size : JIT_PAGE_SIZE);

    /* Setup */
    struct sigaction sa, old_trap, old_bus, old_ill, old_segv;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = sigtrap_handler;
    sa.sa_flags = SA_SIGINFO;
    sigfillset(&sa.sa_mask);
    /* Catch ALL signals that BRK might deliver */
    sigaction(SIGTRAP, &sa, &old_trap);
    sigaction(SIGBUS, &sa, &old_bus);
    sigaction(SIGILL, &sa, &old_ill);
    sigaction(SIGSEGV, &sa, &old_segv);
    logmsg("Installed signal handlers for SIGTRAP/SIGBUS/SIGILL/SIGSEGV");

    g_elf_output_len = 0; g_elf_output[0] = 0;
    g_elf_exit_code = -1;
    /* Allocate a separate heap region for brk */
    void *heap = mmap(NULL, 1024*1024, PROT_READ|PROT_WRITE,
                      MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if (heap == MAP_FAILED) {
        g_elf_brk = 0;
        logmsg("Failed to allocate heap for brk");
    } else {
        g_elf_brk = (unsigned long)heap;
        logmsg("Heap at %p for brk", heap);
    }

    void *entry = (char *)load_base + (e->e_entry - base);
    logmsg("ELF: entry=%p svcs=%d size=%lu", entry, svcs, top-base);

    /* Verify signal handler is installed */
    struct sigaction check;
    sigaction(SIGTRAP, NULL, &check);
    logmsg("SIGTRAP handler: %p (ours: %p)", check.sa_sigaction, sigtrap_handler);

    /* Verify first instruction at entry */
    unsigned int first_inst = *(unsigned int *)entry;
    logmsg("First instruction at entry: 0x%08x", first_inst);

    logmsg("Jumping to entry...");
    if (setjmp(g_elf_exit_jmp) == 0)
        ((void(*)(void))entry)();
    logmsg("Returned from ELF, exit_code=%d", g_elf_exit_code);

    sigaction(SIGTRAP, &old_trap, NULL);
    sigaction(SIGBUS, &old_bus, NULL);
    sigaction(SIGILL, &old_ill, NULL);
    sigaction(SIGSEGV, &old_segv, NULL);

    /* Don't munmap — g_jit_page is reused */

    char esc[65536];
    json_esc(g_elf_output, g_elf_output_len, esc, sizeof(esc));
    snprintf(resp, resp_size,
             "{\"ok\":true,\"exit_code\":%d,\"output\":\"%s\",\"output_len\":%d}",
             g_elf_exit_code, esc, g_elf_output_len);
    return g_elf_exit_code;
}

/* === FIFO bridge === */
static void *fifo_bridge(void *arg) {
    /* Only create FIFOs if they don't exist — don't unlink! */
    struct stat fifo_st;
    if (stat(REQ_FIFO, &fifo_st) != 0) mkfifo(REQ_FIFO, 0666);
    if (stat(RES_FIFO, &fifo_st) != 0) mkfifo(RES_FIFO, 0666);
    logmsg("Bridge v5 (FIFO+ELF) ready");

    FILE *rf = fopen("/tmp/ls-ready.txt", "w");
    if (rf) { fputs("v5", rf); fclose(rf); }

    while (1) {
        int fd = open(REQ_FIFO, O_RDONLY);
        if (fd < 0) { usleep(100000); continue; }
        char buf[4096]; /* small stack buffer — ELF data read separately */
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        close(fd);
        if (n <= 0) continue;
        buf[n] = 0;

        static char resp[131072]; /* static to avoid stack overflow */

        /* ELF file path */
        if (strncmp(buf, "ELF:", 4) == 0) {
            char *path = buf + 4;
            while (*path == ' ') path++;
            char *end = path + strlen(path) - 1;
            while (end > path && *end <= ' ') *end-- = 0;

            logmsg("ELF request: path=%s", path);

            int efd = open(path, O_RDONLY);
            if (efd < 0) {
                logmsg("ELF open failed: %s", strerror(errno));
                snprintf(resp, sizeof(resp), "{\"ok\":false,\"error\":\"cannot open: %s\"}", strerror(errno));
            } else {
                struct stat st;
                if (fstat(efd, &st) < 0 || st.st_size < 64 || st.st_size > 1024*1024) {
                    logmsg("ELF bad size: %lld", (long long)st.st_size);
                    snprintf(resp, sizeof(resp), "{\"ok\":false,\"error\":\"bad file size\"}");
                    close(efd);
                } else {
                    logmsg("ELF size: %lld bytes", (long long)st.st_size);
                    unsigned char *elf = malloc(st.st_size);
                    if (!elf) {
                        logmsg("ELF malloc failed");
                        snprintf(resp, sizeof(resp), "{\"ok\":false,\"error\":\"malloc failed\"}");
                        close(efd);
                    } else {
                        ssize_t rd = read(efd, elf, st.st_size);
                        close(efd);
                        logmsg("ELF read: %zd bytes", rd);
                        run_elf(elf, rd, resp, sizeof(resp));
                        free(elf);
                    }
                }
            }
            goto respond;
        }

        /* Raw hex (JIT mode) */
        {
            while (n > 0 && buf[n-1] <= ' ') buf[--n] = 0;
            long args[4] = {0};
            char *hexstart = buf;
            char *nl = strchr(buf, '\n');
            if (nl) {
                *nl = 0;
                char *p = buf;
                for (int i = 0; i < 4 && *p; i++) { args[i]=strtol(p,&p,10); if(*p==',')p++; }
                hexstart = nl + 1;
                size_t hl = strlen(hexstart);
                while (hl > 0 && hexstart[hl-1] <= ' ') hexstart[--hl] = 0;
            }
            unsigned char code[JIT_PAGE_SIZE]; size_t cl = 0;
            if (hex_decode(hexstart, strlen(hexstart), code, &cl) < 0 || cl == 0 || cl % 4 != 0 || !g_jit_page) {
                snprintf(resp, sizeof(resp), "{\"ok\":false,\"error\":\"bad hex\"}");
            } else {
                memcpy(g_jit_page, code, cl);
                sys_icache_invalidate(g_jit_page, cl);
                long r = ((jit_fn)g_jit_page)(args[0], args[1], args[2], args[3]);
                snprintf(resp, sizeof(resp), "{\"ok\":true,\"result\":%ld,\"code_bytes\":%zu}", r, cl);
            }
        }

    respond:
        {
            int rfd = open(RES_FIFO, O_WRONLY);
            if (rfd >= 0) { write(rfd, resp, strlen(resp)); close(rfd); }
        }
    }
    return NULL;
}

__attribute__((constructor))
void lightsword_init(void) {
    const char *exe = getprogname();
    if (!exe || !strstr(exe, "WebContent")) return;

    g_jit_page = mmap(NULL, JIT_PAGE_SIZE, PROT_READ|PROT_WRITE|PROT_EXEC,
                      MAP_PRIVATE|MAP_ANONYMOUS|MAP_JIT, -1, 0);
    if (g_jit_page == MAP_FAILED) { g_jit_page = NULL; return; }

    logmsg("Bridge v5 init, JIT at %p (%dKB)", g_jit_page, JIT_PAGE_SIZE/1024);

    pthread_t tid;
    pthread_create(&tid, NULL, fifo_bridge, NULL);
    pthread_detach(tid);
}
