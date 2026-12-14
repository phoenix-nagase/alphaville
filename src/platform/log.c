/* The player's log (log.h). */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE /* ucontext's registers */
#endif
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "PsyX/PsyX_globals.h"

#ifdef __ANDROID__
#include <android/log.h>
#endif

#include "log.h"
#include "prefs.h"
#include "alphaville_version.h"

/* Where a crash is caught: Windows' unhandled exceptions; the signals of
   macOS and Linux, unless AddressSanitizer catches them itself (its report
   is the better one). Not on the web, whose browser reports it. */
#if defined(__SANITIZE_ADDRESS__)
#define LOG_SANITIZED
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define LOG_SANITIZED
#endif
#endif

#if defined(_WIN32)
#define LOG_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <signal.h>
#elif (defined(__APPLE__) || (defined(__linux__) && !defined(__ANDROID__))) && !defined(LOG_SANITIZED)
#define LOG_SIGNALS
#include <execinfo.h>
#include <signal.h>
#ifdef __linux__
#include <ucontext.h>
#endif
#include <unistd.h>
#endif

static FILE *log_file;
static char *log_path;

void alphaville_log_open(void)
{
#ifndef __EMSCRIPTEN__
    if (!log_file)
    {
        log_path = alphaville_prefs_path("Alphaville.log");
        if (log_path)
            log_file = fopen(log_path, "w");
    }
    if (log_file)
    {
        time_t now = time(NULL);
        char when[32] = "";

        strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
        fprintf(log_file, "Alphaville %s, %s (%d-bit), started %s\n", ALPHAVILLE_VERSION,
                SDL_GetPlatform(), (int)sizeof(void *) * 8, when);
        fflush(log_file);
        PsyX_Log_SetFile(log_file);
    }
#endif
    alphaville_log_crashes();
}

void alphaville_error(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    fputs("alphaville: ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
#ifdef __ANDROID__
    /* Android's own log (logcat), where nothing reads the standard error */
    va_start(args, format);
    __android_log_vprint(ANDROID_LOG_ERROR, "alphaville", format, args);
    va_end(args);
#endif
    if (log_file)
    {
        va_start(args, format);
        fputs("alphaville: ", log_file);
        vfprintf(log_file, format, args);
        fputc('\n', log_file);
        fflush(log_file);
        va_end(args);
    }
}

void alphaville_log(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    fputs("alphaville: ", stdout);
    vfprintf(stdout, format, args);
    fputc('\n', stdout);
    va_end(args);
#ifdef __ANDROID__
    va_start(args, format);
    __android_log_vprint(ANDROID_LOG_INFO, "alphaville", format, args);
    va_end(args);
#endif
    if (log_file)
    {
        va_start(args, format);
        fputs("alphaville: ", log_file);
        vfprintf(log_file, format, args);
        fputc('\n', log_file);
        fflush(log_file);
        va_end(args);
    }
}

/* --- A crash ------------------------------------------------------------ */

#if defined(LOG_SIGNALS)

/* Its own stack, for a crash that is the stack running out. */
static char log_crash_stack[1 << 16];

/* Writes to the standard error and the log. */
static void log_crash_write(const char *text, size_t n)
{
    if (write(2, text, n) < 0)
        (void)0;
    if (log_file && write(fileno(log_file), text, n) < 0)
        (void)0;
}

static void log_crash_symbols(void *const *frames, int n)
{
    backtrace_symbols_fd(frames, n, 2);
    if (log_file)
        backtrace_symbols_fd(frames, n, fileno(log_file));
}

/* Says where the game crashed: the signal, the address it reached for,
   where it was (the stack leaves out a function that keeps no frame) and
   the stack; then crashes as it would have. A Linux build is at a fixed
   address (CMakeLists.txt), so its addresses are found in the same build
   with addr2line. */
static void log_crashed(int sig, siginfo_t *info, void *context)
{
    void *frames[64];
    char text[160];
    int n;
    void *pc = NULL;

#if defined(__APPLE__) && defined(__aarch64__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext->__ss.__pc;
#elif defined(__APPLE__) && defined(__x86_64__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext->__ss.__rip;
#elif defined(__linux__) && defined(__x86_64__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext.gregs[REG_RIP];
#elif defined(__linux__) && defined(__i386__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext.gregs[REG_EIP];
#elif defined(__linux__) && defined(__aarch64__)
    pc = (void *)((ucontext_t *)context)->uc_mcontext.pc;
#endif
    (void)context;
    /* What PsyCross wrote before, then the crash after it. */
    if (log_file)
        fflush(log_file);
    n = snprintf(text, sizeof text, "alphaville: crashed (signal %d, %s) at %p, reaching %p; the stack:\n",
                 sig, strsignal(sig), pc, info ? info->si_addr : NULL);
    if (n > 0)
        log_crash_write(text, (size_t)n < sizeof text ? (size_t)n : sizeof text - 1);
    if (pc)
        log_crash_symbols(&pc, 1);
    n = backtrace(frames, 64);
    log_crash_symbols(frames, n);
    signal(sig, SIG_DFL);
    raise(sig);
}

void alphaville_log_crashes(void)
{
    static const int signals[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
    static int installed;
    struct sigaction action;
    stack_t stack;
    void *frame;
    size_t i;

    if (installed)
        return;
    installed = 1;
    /* backtrace loads what it needs the first time, which a crash should
       not have to. */
    backtrace(&frame, 1);
    stack.ss_sp = log_crash_stack;
    stack.ss_size = sizeof log_crash_stack;
    stack.ss_flags = 0;
    sigaltstack(&stack, NULL);
    memset(&action, 0, sizeof action);
    action.sa_sigaction = log_crashed;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    for (i = 0; i < sizeof signals / sizeof signals[0]; i++)
        sigaction(signals[i], &action, NULL);
}

#elif defined(LOG_WINDOWS)

static void log_crash_printf(const char *format, ...)
{
    va_list args;

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    if (log_file)
    {
        va_start(args, format);
        vfprintf(log_file, format, args);
        va_end(args);
    }
}

/* Says where the game crashed: the exception, the address it reached for,
   and the stack, each place by its function and module (from the program's
   .pdb beside it, which the package has) and its offset in the module; then
   says where the log is and ends the program. */
static LONG WINAPI log_crashed(EXCEPTION_POINTERS *exception)
{
    const EXCEPTION_RECORD *record = exception->ExceptionRecord;
    HANDLE process = GetCurrentProcess();
    HANDLE thread = GetCurrentThread();
    CONTEXT context = *exception->ContextRecord;
    STACKFRAME64 frame;
    DWORD machine = 0;
    union {
        SYMBOL_INFO info;
        char bytes[sizeof(SYMBOL_INFO) + 256];
    } symbol;
    char text[1024];
    int i;

    if (log_file)
        fflush(log_file);
    log_crash_printf("alphaville: crashed (exception 0x%08lx) at %p", (unsigned long)record->ExceptionCode,
                     record->ExceptionAddress);
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2)
        log_crash_printf(", %s %p", record->ExceptionInformation[0] == 0   ? "reading"
                                    : record->ExceptionInformation[0] == 8 ? "running"
                                                                           : "writing",
                         (void *)record->ExceptionInformation[1]);
    log_crash_printf("; the stack:\n");

    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(process, NULL, TRUE);
    memset(&frame, 0, sizeof frame);
#if defined(_M_X64)
    machine = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = context.Rip;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrStack.Offset = context.Rsp;
#elif defined(_M_IX86)
    machine = IMAGE_FILE_MACHINE_I386;
    frame.AddrPC.Offset = context.Eip;
    frame.AddrFrame.Offset = context.Ebp;
    frame.AddrStack.Offset = context.Esp;
#elif defined(_M_ARM64)
    machine = IMAGE_FILE_MACHINE_ARM64;
    frame.AddrPC.Offset = context.Pc;
    frame.AddrFrame.Offset = context.Fp;
    frame.AddrStack.Offset = context.Sp;
#endif
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Mode = AddrModeFlat;
    for (i = 0; i < 64 && StackWalk64(machine, process, thread, &frame, &context, NULL,
                                      SymFunctionTableAccess64, SymGetModuleBase64, NULL); i++)
    {
        DWORD64 pc = frame.AddrPC.Offset;
        DWORD64 base = SymGetModuleBase64(process, pc);
        DWORD64 displacement = 0;
        char module[MAX_PATH] = "?";
        const char *name = module;

        if (!pc)
            break;
        if (base && GetModuleFileNameA((HMODULE)(uintptr_t)base, module, sizeof module))
        {
            const char *slash = strrchr(module, '\\');
            if (slash)
                name = slash + 1;
        }
        memset(&symbol, 0, sizeof symbol);
        symbol.info.SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol.info.MaxNameLen = 255;
        if (SymFromAddr(process, pc, &displacement, &symbol.info))
            log_crash_printf("  %s+0x%llx (%s+0x%llx)\n", symbol.info.Name, (unsigned long long)displacement,
                             name, (unsigned long long)(pc - base));
        else
            log_crash_printf("  %s+0x%llx\n", name, (unsigned long long)(pc - base));
    }
    if (log_file)
        fflush(log_file);

    snprintf(text, sizeof text,
             "Alphaville crashed. What it was doing is at the end of its log:\n\n%s\n\n"
             "Attaching that file to a report says where.",
             log_path ? log_path : "(the log could not be written)");
    /* On the game's own time (--fast, the tests) nobody is there to close it. */
    if (!PsyX_IsVirtualTime())
        MessageBoxA(NULL, text, "Alphaville", MB_OK | MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}

/* The C library's own checks, a parameter it refuses (setvbuf's size, a
   bad file) and abort(), end the program at once, past the filter above
   (0xc0000409, with nothing said). Raised as exceptions instead, they are
   said as a crash is, with the stack from where they were called. */
static void log_invalid_parameter(const wchar_t *expression, const wchar_t *function, const wchar_t *file,
                                  unsigned int line, uintptr_t reserved)
{
    (void)expression;
    (void)function;
    (void)file;
    (void)line;
    (void)reserved;
    RaiseException(0xC000000DUL /* STATUS_INVALID_PARAMETER */, EXCEPTION_NONCONTINUABLE, 0, NULL);
}

static void log_abort(int sig)
{
    (void)sig;
    RaiseException(0x40000015UL /* STATUS_FATAL_APP_EXIT */, EXCEPTION_NONCONTINUABLE, 0, NULL);
}

void alphaville_log_crashes(void)
{
    SetUnhandledExceptionFilter(log_crashed);
    _set_invalid_parameter_handler(log_invalid_parameter);
    signal(SIGABRT, log_abort);
}

#else

void alphaville_log_crashes(void)
{
}

#endif
