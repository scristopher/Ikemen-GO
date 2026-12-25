#include <pthread.h>
#include <stdint.h>
uint64_t sceKernelGetProcessTime(void);
int __real_sceKernelUsleep(uint32_t us); int __real_sceVideoOutIsFlipPending(int32_t handle);
uint64_t g_ps5ScreenWait, g_ps5ChipWait; pthread_t g_ps5DrawThread;
static int g_screen;

int __wrap_sceVideoOutIsFlipPending(int32_t handle)
{
    int r = __real_sceVideoOutIsFlipPending(handle);
    if (pthread_equal(pthread_self(), g_ps5DrawThread)) g_screen = r > 0;
    return r;
}
int __wrap_sceKernelUsleep(uint32_t us)
{
    uint64_t t; int r;
    if (!pthread_equal(pthread_self(), g_ps5DrawThread)) return __real_sceKernelUsleep(us);
    t = sceKernelGetProcessTime(); r = __real_sceKernelUsleep(us); t = sceKernelGetProcessTime() - t;
    if (g_screen) g_ps5ScreenWait += t; else g_ps5ChipWait += t;
    g_screen = 0;
    return r;
}
