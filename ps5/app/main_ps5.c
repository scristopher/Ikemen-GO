#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define GAME_DIR "/data/ikemen-go"

void *g_ps5_gadget;
void *g_ps5_errno;
extern int *__error(void);
int rtprio_thread(int, int, void *);
int sceKernelUsleep(uint32_t);
int sceSystemServiceHideSplashScreen(void);
void _init_env(void *);
void plat_message(const char *text);
extern void IkemenMain(char *dir, char *args);
extern void (*__init_array_start[])(int, char **, char **) __attribute__((weak, visibility("hidden")));
extern void (*__init_array_end[])(int, char **, char **) __attribute__((weak, visibility("hidden")));

int g_ps5Log = -1;
void ps5_log(const char *format, ...)
{
    char line[600]; va_list v; int n;
    va_start(v, format); n = vsnprintf(line, sizeof line, format, v); va_end(v);
    if (n > (int)sizeof line - 1) n = (int)sizeof line - 1;
    if (g_ps5Log >= 0 && n > 0) (void)!write(g_ps5Log, line, (size_t)n);
}

static void park(void) { for (;;) (void)sceKernelUsleep(1000000); }

static void on_crash(int sig, siginfo_t *info, void *context)
{
    extern char __executable_text[] __attribute__((visibility("hidden")));
    const uint64_t *c = context, *sp = (const uint64_t *)c[8 + 23]; char line[900]; int i, n;
    n = snprintf(line, sizeof line, "CRASH signal %d code %d address %p, at %lx (text starts at %p)\nrax %lx rbx %lx rcx %lx rdx %lx rdi %lx rsi %lx rsp %lx; stack:",
                 sig, info->si_code, info->si_addr, (long)c[8 + 20], (void *)__executable_text,
                 (long)c[8 + 7], (long)c[8 + 8], (long)c[8 + 4], (long)c[8 + 3], (long)c[8 + 1], (long)c[8 + 2], (long)sp);
    for (i = 0; i < 24 && n < 850; i++) n += snprintf(line + n, sizeof line - (size_t)n, " %lx", (long)sp[i]);
    line[n++] = '\n';
    (void)!write(g_ps5Log, line, (size_t)n); (void)fsync(g_ps5Log);
    signal(sig, SIG_DFL);
}
static void *engine(void *args) { IkemenMain(GAME_DIR, args); park(); return NULL; }

int main(void)
{
    static const int sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGSYS, SIGABRT, SIGTRAP };
    static char alt[65536], args[2000];
    static uintptr_t block[] = { (uintptr_t)"ikemen-go", 0, (uintptr_t)"GOMAXPROCS=4", (uintptr_t)"GOTRACEBACK=all", (uintptr_t)"HOME=" GAME_DIR, 0, 6, 16384, 0, 0 };
    struct { uint16_t type, prio; } turns = { 2, 700 };
    void (**f)(int, char **, char **); struct sigaction act; stack_t st; pthread_attr_t a; pthread_t t; unsigned i; int fd;

    (void)sceSystemServiceHideSplashScreen();
    (void)mkdir(GAME_DIR, 0777);
    fd = open(GAME_DIR "/ps5-log.txt", O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0666);
    g_ps5Log = fd;
    close(1); close(2);
    for (i = 0; i < 4 && (fd = open(GAME_DIR "/ps5-log.txt", O_WRONLY | O_APPEND)) >= 0 && fd < 2; i++) {}
    ps5_log("ps5: start; messages: file %d, last words: file %d, stdout: file %d\n", g_ps5Log, fd, fileno(stdout));
    setvbuf(stdout, NULL, _IOLBF, 0); setvbuf(stderr, NULL, _IOLBF, 0);
    fd = open(GAME_DIR "/external/script/main.lua", O_RDONLY);
    if (fd >= 0) close(fd);
    else {
        ps5_log("ps5: main.lua: error %d\n", errno);
        plat_message("Ikemen GO: the game folder is missing. Copy it to " GAME_DIR);
        park();
    }
    fd = open(GAME_DIR "/ps5-args.txt", O_RDONLY);
    if (fd >= 0) { ssize_t n = read(fd, args, sizeof args - 1); args[n > 0 ? n : 0] = 0; close(fd); }

    memset(&st, 0, sizeof st); st.ss_sp = alt; st.ss_size = sizeof alt; sigaltstack(&st, NULL);
    memset(&act, 0, sizeof act); act.sa_sigaction = on_crash; act.sa_flags = SA_SIGINFO | SA_ONSTACK;
    for (i = 0; i < sizeof sigs / sizeof *sigs; i++) sigaction(sigs[i], &act, NULL);

    g_ps5_gadget = (char *)(void *)getpid + 10;
    g_ps5_errno = (void *)__error;
    (void)rtprio_thread(1, 0, &turns);
    for (f = __init_array_start; f < __init_array_end; f++) if (*f) (*f)(1, (char **)block, (char **)&block[2]);
    pthread_attr_init(&a); pthread_attr_setstacksize(&a, 16 << 20);
    ps5_log("ps5: engine\n");
    if (pthread_create(&t, &a, engine, args) != 0) plat_message("Ikemen GO: no memory for the engine");
    park();
    return 0;
}
__attribute__((visibility("default"))) void _start(void *p, void (*teardown)(void))
{
    _init_env(p);
    if (teardown) (void)atexit(teardown);
    main();
    park();
}
