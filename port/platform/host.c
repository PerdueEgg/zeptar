/* Logging, the run's options and its end (port/include/port/host.h). */
#include <stdarg.h>
#include <stdatomic.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <execinfo.h>
#include <signal.h>
#endif

#include <audio.h>
#include <port/host.h>
#include <port/platform.h>
#include <port/stubs.h>
#include <port/gameplay.h>
#include <port/plugins.h>
#include <port/scripts.h>

#ifdef PORT_STATE_COMPARE
void port_state_close(void);
#endif

PortOptions port_options;
unsigned int port_vblank_count;

/* The port's own lines kept in memory for a problem report (port/include/port/problem_report.h, port_log_kept),
 * for when the output goes to no file: the run's first bytes, and its last in a ring */
#define LOG_HEAD_BYTES (16 * 1024)
#define LOG_TAIL_BYTES (256 * 1024)
static char log_head[LOG_HEAD_BYTES];
static size_t log_head_used;
static char log_tail[LOG_TAIL_BYTES];
static unsigned long long log_tail_total; /* bytes ever put in the ring */
static atomic_flag log_lock = ATOMIC_FLAG_INIT;

static void log_keep(const char *text, size_t n) {
    while (atomic_flag_test_and_set_explicit(&log_lock, memory_order_acquire)) {
    }
    if (log_head_used < LOG_HEAD_BYTES) {
        size_t take = n < LOG_HEAD_BYTES - log_head_used ? n : LOG_HEAD_BYTES - log_head_used;
        memcpy(log_head + log_head_used, text, take);
        log_head_used += take;
        text += take;
        n -= take;
    }
    for (size_t i = 0; i < n; i++) {
        log_tail[log_tail_total++ % LOG_TAIL_BYTES] = text[i];
    }
    atomic_flag_clear_explicit(&log_lock, memory_order_release);
}

int port_log_kept(char *out, int size) {
    int left_out = 0;
    size_t at = 0, room = size > 0 ? (size_t)size - 1 : 0;

    while (atomic_flag_test_and_set_explicit(&log_lock, memory_order_acquire)) {
    }
    for (size_t i = 0; i < log_head_used && at < room; i++) {
        out[at++] = log_head[i];
    }
    unsigned long long kept = log_tail_total < LOG_TAIL_BYTES ? log_tail_total : LOG_TAIL_BYTES;
    unsigned long long first = log_tail_total - kept;
    if (first > 0) {
        /* (from the first whole line in the ring) */
        while (kept > 0 && log_tail[first % LOG_TAIL_BYTES] != '\n') {
            first++;
            kept--;
        }
        first++;
        kept = kept > 0 ? kept - 1 : 0;
        left_out = 1;
        if (at < room) {
            int w = snprintf(out + at, room - at + 1, "\n... (%llu bytes left out) ...\n\n", first);
            at += w <= 0 ? 0 : (size_t)w < room - at ? (size_t)w : room - at;
        }
    }
    for (unsigned long long i = 0; i < kept && at < room; i++) {
        out[at++] = log_tail[(first + i) % LOG_TAIL_BYTES];
    }
    atomic_flag_clear_explicit(&log_lock, memory_order_release);
    if (size > 0) {
        out[at] = 0;
    }
    return left_out;
}

void port_vlog(const char *format, va_list args) {
    char line[2048];
    va_list again;
    int n;

    va_copy(again, args);
    n = vsnprintf(line, sizeof line, format, again);
    va_end(again);
    if (n > 0) {
        log_keep(line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
    }
    vfprintf(stderr, format, args);
    fflush(stderr);
}

void port_log(const char *format, ...) {
    va_list args;

    va_start(args, format);
    port_vlog(format, args);
    va_end(args);
}

/* The call stack, as offsets into the program: llvm-symbolizer --obj=<program>
 * --adjust-vma=<its image base> (0x140000000 on Windows), or addr2line, names them. */
void port_backtrace(void) {
    void *frames[32];
    int count;
#ifdef _WIN32
    char *base = (char *)GetModuleHandleA(NULL);

    count = RtlCaptureStackBackTrace(1, 32, frames, NULL);
#else
    char *base = NULL;

    count = backtrace(frames, 32);
#endif
    port_log("[port] backtrace (program offsets):");
    for (int i = 0; i < count; i++) {
        port_log(" 0x%llx", (unsigned long long)((char *)frames[i] - base));
    }
    port_log("\n");
}

/* A crash: what and where, the call stack and the stub counts, then the process ends. */
#ifdef _WIN32
static LONG WINAPI on_crash(EXCEPTION_POINTERS *info) {
    char *base = (char *)GetModuleHandleA(NULL);

    port_log("[port] crash: exception 0x%08lx at program offset 0x%llx (data address 0x%llx)\n",
        info->ExceptionRecord->ExceptionCode,
        (unsigned long long)((char *)info->ExceptionRecord->ExceptionAddress - base),
        info->ExceptionRecord->NumberParameters > 1
            ? (unsigned long long)info->ExceptionRecord->ExceptionInformation[1] : 0ull);
    port_exit(3, "crashed");
}
#else
static void on_crash(int sig) {
    port_log("[port] crash: signal %d\n", sig);
    port_exit(3, "crashed");
}
#endif

void port_install_crash_handler(void) {
#ifdef _WIN32
    SetUnhandledExceptionFilter(on_crash);
#else
    signal(SIGSEGV, on_crash);
    signal(SIGBUS, on_crash);
    signal(SIGFPE, on_crash);
    signal(SIGILL, on_crash);
#endif
}

_Noreturn void port_exit(int code, const char *why) {
    port_log("[port] exit %d after %u vblanks: %s\n", code, port_vblank_count, why);
    if (code != 0) {
        port_backtrace();
    }
    port_stubs_report();
    port_snd_footsteps_report();
    port_scripts_stop();
    port_plugins_stop();
    audio_shutdown(); /* before SDL quits: the audio device is SDL's */
    platform_shutdown();
#ifdef PORT_STATE_COMPARE
    port_state_close();
#endif
    fflush(stdout);
    fflush(stderr);
    exit(code);
}
