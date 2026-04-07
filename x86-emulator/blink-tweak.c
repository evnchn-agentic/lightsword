/*
 * LightSword Blink Tweak — runs x86-64 Linux binaries inside Safari
 * Uses jart/blink (ISC License) for x86 emulation + syscall translation.
 * See ATTRIBUTION.md for credits.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <setjmp.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>

/* Blink's main entry is called from here */
int blink_main(int argc, char *argv[]);

#define LOG_PATH "/tmp/lightsword-blink.log"
#define REQ_FIFO "/tmp/ls-req.fifo"
#define RES_FIFO "/tmp/ls-res.fifo"

static void logmsg(const char *fmt, ...) __attribute__((format(printf,1,2)));
static void logmsg(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    FILE *f = fopen(LOG_PATH, "a");
    if (f) { fprintf(f, "[%d] ", getpid()); vfprintf(f, fmt, ap); fprintf(f, "\n"); fclose(f); }
    va_end(ap);
}

/* Capture stdout by redirecting fd 1 to a pipe */
static int g_pipe_read = -1, g_pipe_write = -1;

static char *capture_start(void) {
    int fds[2];
    if (pipe(fds) < 0) return NULL;
    g_pipe_read = fds[0];
    g_pipe_write = fds[1];
    /* Save original stdout, redirect to pipe */
    dup2(g_pipe_write, STDOUT_FILENO);
    return NULL;
}

static char *capture_end(int *len) {
    static char buf[65536];
    close(g_pipe_write);
    g_pipe_write = -1;
    *len = 0;
    /* Read from pipe */
    ssize_t n;
    while ((n = read(g_pipe_read, buf + *len, sizeof(buf) - *len - 1)) > 0)
        *len += n;
    buf[*len] = 0;
    close(g_pipe_read);
    g_pipe_read = -1;
    return buf;
}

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

static void *service_thread(void *arg) {
    /* Create FIFOs */
    unlink(REQ_FIFO); unlink(RES_FIFO);
    mkfifo(REQ_FIFO, 0666);
    mkfifo(RES_FIFO, 0666);

    logmsg("Blink service ready");

    FILE *rf = fopen("/tmp/ls-ready.txt", "w");
    if (rf) { fputs("blink-v1", rf); fclose(rf); }

    while (1) {
        int fd = open(REQ_FIFO, O_RDONLY);
        if (fd < 0) { usleep(100000); continue; }
        char buf[4096];
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        close(fd);
        if (n <= 0) continue;
        buf[n] = 0;
        while (n > 0 && buf[n-1] <= ' ') buf[--n] = 0;

        char resp[131072];

        if (strncmp(buf, "X86:", 4) == 0) {
            char *path = buf + 4;
            while (*path == ' ') path++;

            logmsg("x86: %s", path);

            /* Split path into binary + arguments for blink */
            /* Build argv: {"blink", "-m", binary, arg1, arg2, ..., NULL} */
            char *argv[64] = {"blink", "-m", NULL};
            int argc = 2;
            char *p = path;
            while (*p && argc < 62) {
                while (*p == ' ') p++;
                if (!*p) break;
                argv[argc++] = p;
                while (*p && *p != ' ') p++;
                if (*p) *p++ = '\0';
            }
            argv[argc] = NULL;

            /* Use setjmp/longjmp to catch blink's exit() call */
            extern jmp_buf g_blink_exit_jmp;
            extern int g_blink_exit_code;
            extern int g_blink_running;

            /* Redirect stdout to a file to capture output */
            char outpath[] = "/tmp/blink-output.txt";
            int outfd = open(outpath, O_WRONLY|O_CREAT|O_TRUNC, 0666);
            int saved_stdout = dup(STDOUT_FILENO);
            int saved_stderr = dup(STDERR_FILENO);
            if (outfd >= 0) {
                dup2(outfd, STDOUT_FILENO);
                dup2(outfd, STDERR_FILENO);
                close(outfd);
            }

            g_blink_running = 1;
            g_blink_exit_code = -1;

            /* Enable blink strace for debugging */
            extern int FLAG_strace;
            FLAG_strace = 0;

            /* Test: verify redirect works by writing to fd 1 and 2 */

            logmsg("calling blink main (strace=1, outfd=%d, stdout=%d, stderr=%d)...",
                   outfd, STDOUT_FILENO, STDERR_FILENO);

            if (setjmp(g_blink_exit_jmp) == 0) {
                int rc = blink_main(argc, argv);
                logmsg("blink main returned %d (no exit called)", rc);
                g_blink_exit_code = rc;
            } else {
                logmsg("blink exit caught via longjmp, code=%d", g_blink_exit_code);
            }

            /* Also check if blink wrote anything to the output file */
            {
                struct stat ost;
                if (stat("/tmp/blink-output.txt", &ost) == 0)
                    logmsg("output file: %lld bytes", (long long)ost.st_size);
                /* Also try to read g_errfd content — blink errors go there */
                /* Log the first 200 chars of the output file */
                int ocheck = open("/tmp/blink-output.txt", O_RDONLY);
                if (ocheck >= 0) {
                    char preview[201];
                    int pn = read(ocheck, preview, 200);
                    if (pn > 0) { preview[pn] = 0; logmsg("output preview: %s", preview); }
                    close(ocheck);
                }
            }

            g_blink_running = 0;
            logmsg("blink done");

            /* Restore stdout */
            dup2(saved_stdout, STDOUT_FILENO);
            dup2(saved_stderr, STDERR_FILENO);
            close(saved_stdout);
            close(saved_stderr);

            /* Read captured output */
            int ofd = open(outpath, O_RDONLY);
            static char output[65536];
            int olen = 0;
            if (ofd >= 0) {
                olen = read(ofd, output, sizeof(output)-1);
                if (olen < 0) olen = 0;
                output[olen] = 0;
                close(ofd);
            }

            static char escaped[65536];
            json_esc(output, olen, escaped, sizeof(escaped));
            snprintf(resp, sizeof(resp),
                     "{\"ok\":true,\"exit_code\":%d,\"output\":\"%s\",\"output_len\":%d}",
                     g_blink_exit_code, escaped, olen);
        } else {
            snprintf(resp, sizeof(resp), "{\"ok\":false,\"error\":\"use X86:/path/to/binary\"}");
        }

        int rfd = open(RES_FIFO, O_WRONLY);
        if (rfd >= 0) { write(rfd, resp, strlen(resp)); close(rfd); }
    }
    return NULL;
}

__attribute__((constructor))
void lightsword_blink_init(void) {
    const char *exe = getprogname();
    if (!exe || !strstr(exe, "WebContent")) return;

    logmsg("Blink tweak init");

    pthread_t tid;
    pthread_create(&tid, NULL, service_thread, NULL);
    pthread_detach(tid);
}
