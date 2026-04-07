/*
 * Stubs for blink features not available/needed on iOS WebContent
 * JIT, terminal UI, PTY, and zlib stubs
 */
#include <stddef.h>
#include <stdlib.h>
#include <setjmp.h>

/* JIT stubs (JIT disabled in config but some references remain) */
int CanJitForImmediateEffect(void) { return 0; }
void CommitJit_(void *a, void *b, void *c) {}
void ReinsertJitBlock_(void *a, void *b) {}
void SetCarry(void *a, void *b) {}

/* Terminal UI stubs (blinkenlights features) */
void DrawDisplayOnly(void *m) {}
int HandleAppReadInterrupt(void *m) { return -1; }
int HasPendingKeyboard(void *m) { return 0; }
void ReactiveDraw(void) {}
int ReadAnsi(void *m) { return -1; }
void Redraw(void *m) {}
/* TerminateSignal is in blink.c — don't duplicate */

/* PTY stubs */
void *pty = NULL;
int ptyisenabled = 0;
void *ttyin = NULL;
void *vidya = NULL;

/* Global machine pointer (referenced by BIOS code) */
void *m = NULL;

/* Intercept exit() — longjmp back to the caller instead of dying */
#include <setjmp.h>
jmp_buf g_blink_exit_jmp;
int g_blink_exit_code = -1;
int g_blink_running = 0;

/* Override exit and _exit when blink is running */
void _exit(int status) {
    if (g_blink_running) {
        g_blink_exit_code = status;
        longjmp(g_blink_exit_jmp, 1);
    }
    /* If not running blink, use the real _exit */
    __asm__ volatile("mov x8, #1\nmov x0, %0\nsvc #0" :: "r"((long)status));
    __builtin_unreachable();
}

void exit(int status) {
    _exit(status);
}
