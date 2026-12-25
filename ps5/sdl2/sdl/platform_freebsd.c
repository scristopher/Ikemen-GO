#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SDL_ps5joystick.h"
#include "platform.h"

int sceKernelSendNotificationRequest(uint32_t device, void *request, size_t size, int blocking);
int sceKernelUsleep(uint32_t microseconds);
uint64_t sceKernelGetProcessTime(void);
int sceKernelAvailableFlexibleMemorySize(size_t *size);
int sceAudioOutInit(void);
int sceAudioOutOpen(int32_t user, int32_t type, int32_t index, uint32_t length, uint32_t frequency, uint32_t param);
int sceAudioOutOutput(int32_t handle, const void *samples);
int sceAudioOutClose(int32_t handle);

void ps5_log(const char *format, ...);

static char g_error[120];
const char *plat_error(void) { return g_error; }

void plat_message(const char *text)
{
    static struct { uint8_t reserved[45]; char message[3075]; } r;
    memset(&r, 0, sizeof r);
    snprintf(r.message, sizeof r.message, "%s", text);
    (void)sceKernelSendNotificationRequest(0, &r, sizeof r, 0);
}
void plat_quit(void)
{
    ps5_log("ps5: ended\n");
    plat_message("Ikemen GO has ended. Close the app from the home screen.");
    for (;;) (void)sceKernelUsleep(1000000);
}

static int g_pad[PLAT_PADS] = { -1, -1, -1, -1 }, g_user[PLAT_PADS] = { -1, -1, -1, -1 };

static void pads_open(void)
{
    int users[4] = { -1, -1, -1, -1 }, i, p;
    if (sceUserServiceGetLoginUserIdList(users) != 0) return;
    for (i = 0; i < 4; i++) {
        if (users[i] < 0) continue;
        for (p = 0; p < PLAT_PADS && g_user[p] != users[i]; p++) {}
        if (p < PLAT_PADS) continue;
        for (p = 0; p < PLAT_PADS && g_pad[p] >= 0; p++) {}
        if (p < PLAT_PADS) {
            int h = scePadOpen(users[i], PS5_PAD_PORT_TYPE_STANDARD, 0, NULL);
            if (h == (int)PS5_PAD_ERROR_ALREADY_OPENED) h = scePadGetHandle(users[i], PS5_PAD_PORT_TYPE_STANDARD, 0);
            if (h >= 0) { g_pad[p] = h; g_user[p] = users[i]; ps5_log("ps5: controller %d\n", p + 1); }
        }
    }
}
int plat_init(void)
{
    static int done;
    if (!done) {
        done = 1;
        (void)sceUserServiceInitialize(NULL);
        if (scePadInit() != 0) ps5_log("ps5: no controllers\n");
        pads_open();
    }
    return 1;
}
static int16_t axis(int v) { v -= 128; return (int16_t)(v > -10 && v < 10 ? 0 : v < 0 ? v * 256 : v * 258); }

int plat_pad(int index, uint32_t *buttons, int16_t axes[6])
{
    static const uint32_t order[15] = {
        PS5_PAD_BUTTON_CROSS, PS5_PAD_BUTTON_CIRCLE, PS5_PAD_BUTTON_SQUARE, PS5_PAD_BUTTON_TRIANGLE,
        PS5_PAD_BUTTON_TOUCH_PAD, 0, PS5_PAD_BUTTON_OPTIONS, PS5_PAD_BUTTON_L3, PS5_PAD_BUTTON_R3,
        PS5_PAD_BUTTON_L1, PS5_PAD_BUTTON_R1, PS5_PAD_BUTTON_UP, PS5_PAD_BUTTON_DOWN, PS5_PAD_BUTTON_LEFT, PS5_PAD_BUTTON_RIGHT };
    static unsigned polls; PS5_PadData s; int i;
    if (index == 0 && polls++ % 300 == 299) pads_open();
    if (index < 0 || index >= PLAT_PADS || g_pad[index] < 0) return 0;
    memset(&s, 0, sizeof s);
    if (scePadReadState(g_pad[index], &s) != 0 || !s.connected) return 0;
    *buttons = 0;
    for (i = 0; i < 15; i++) if (order[i] != 0 && (s.buttons & order[i])) *buttons |= 1u << i;
    axes[0] = axis(s.leftStick.x); axes[1] = axis(s.leftStick.y);
    axes[2] = axis(s.rightStick.x); axes[3] = axis(s.rightStick.y);
    axes[4] = (int16_t)(s.analogButtons.l2 * 128); axes[5] = (int16_t)(s.analogButtons.r2 * 128);
    return 1;
}
void plat_rumble(int index, int low, int high)
{
    PS5_PadVibration v = { (uint8_t)low, (uint8_t)high };
    if (index >= 0 && index < PLAT_PADS && g_pad[index] >= 0) (void)scePadSetVibration(g_pad[index], &v);
}

static EGLDisplay g_dpy = EGL_NO_DISPLAY; static EGLSurface g_surf; static EGLContext g_ctx;

void plat_size(int *width, int *height) { *width = 1920; *height = 1080; }

static int failed(const char *what)
{
    snprintf(g_error, sizeof g_error, "OpenGL did not start (%s, %x)", what, (unsigned)eglGetError());
    ps5_log("ps5: %s\n", g_error);
    return 0;
}
int plat_gl_open(int width, int height)
{
    static const EGLint cfg[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE };
    static const EGLint ctx[] = { EGL_CONTEXT_MAJOR_VERSION_KHR, 3, EGL_CONTEXT_MINOR_VERSION_KHR, 3, EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR, EGL_NONE };
    EGLConfig c; EGLint n = 0;
    (void)width; (void)height;
    ps5_log("ps5: OpenGL\n");
    g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_dpy == EGL_NO_DISPLAY || !eglInitialize(g_dpy, NULL, NULL)) return failed("display");
    if (!eglBindAPI(EGL_OPENGL_API) || !eglChooseConfig(g_dpy, cfg, &c, 1, &n) || n < 1) return failed("format");
    if ((g_surf = eglCreateWindowSurface(g_dpy, c, 0, NULL)) == EGL_NO_SURFACE) return failed("window");
    g_ctx = eglCreateContext(g_dpy, c, EGL_NO_CONTEXT, ctx);
    if (g_ctx == EGL_NO_CONTEXT || !eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx)) return failed("context");
    (void)eglSwapInterval(g_dpy, 1);
    return 1;
}
extern int64_t g_ps5DirectBytes; extern unsigned g_ps5DirectFailed, g_ps5GlCompact;
extern size_t g_goDirect, g_goFlexible;

extern uint64_t g_ps5ScreenWait, g_ps5ChipWait; extern pthread_t g_ps5DrawThread;
static uint64_t g_waited;
void plat_waited(long long us) { if (us > 0) g_waited += (uint64_t)us; }
void plat_gl_swap(void)
{
    enum { PERIOD = 900 };
    static uint64_t shown, sum, sumWork, longest, longestWork; static unsigned frames, total, late;
    static unsigned heavy; static uint64_t chip; uint64_t now, work;
    g_ps5DrawThread = pthread_self();
    (void)eglSwapBuffers(g_dpy, g_surf);
    now = sceKernelGetProcessTime();
    if (shown) {
        uint64_t all = now - shown, idle = g_waited + g_ps5ScreenWait;
        work = all > idle ? all - idle : 0; chip += g_ps5ChipWait;
        sum += all; sumWork += work; late += all > 18000; heavy += work > 12000;
        if (all > longest) longest = all;
        if (work > longestWork) longestWork = work;
    }
    shown = now; g_waited = g_ps5ScreenWait = g_ps5ChipWait = 0;
    if (++frames == PERIOD) {
        size_t flexible = 0; (void)sceKernelAvailableFlexibleMemorySize(&flexible);
        total += frames;
        ps5_log("ps5: frame %u: %u late, %llu us each (longest %llu), work %llu (longest %llu, %u over 12000, chip %llu); MB: direct %lld, Go %zu + %zu, flexible left %zu; refused %u, compact textures %u\n",
                total, late, (unsigned long long)(sum / PERIOD), (unsigned long long)longest, (unsigned long long)(sumWork / PERIOD), (unsigned long long)longestWork, heavy, (unsigned long long)(chip / PERIOD),
                (long long)(g_ps5DirectBytes >> 20), g_goDirect >> 20, g_goFlexible >> 20, flexible >> 20, g_ps5DirectFailed, g_ps5GlCompact);
        frames = late = heavy = 0; sum = chip = sumWork = longest = longestWork = 0;
    }
}
void plat_gl_interval(int interval) { (void)interval; }
void plat_gl_close(void)
{
    if (g_dpy == EGL_NO_DISPLAY) return;
    (void)eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    (void)eglDestroyContext(g_dpy, g_ctx); (void)eglDestroySurface(g_dpy, g_surf); (void)eglTerminate(g_dpy);
    g_dpy = EGL_NO_DISPLAY;
}

enum { SLICE = 256, RING = 1 << 17 };
static int16_t g_ring[RING][2];
static uint64_t g_in, g_out;
static int g_rate = 48000, g_port = -1; static volatile int g_paused, g_run;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER; static pthread_t g_thread;

static void *sound(void *unused)
{
    int16_t slice[SLICE][2]; uint32_t part = 0; int i, c;
    (void)unused;
    while (g_run) {
        pthread_mutex_lock(&g_lock);
        for (i = 0; i < SLICE; i++) {
            if (g_paused || g_in - g_out < 2) { slice[i][0] = slice[i][1] = 0; continue; }
            for (c = 0; c < 2; c++) {
                int a = g_ring[g_out % RING][c], b = g_ring[(g_out + 1) % RING][c];
                slice[i][c] = (int16_t)(a + (int)((int64_t)(b - a) * part / 48000));
            }
            for (part += (uint32_t)g_rate; part >= 48000; part -= 48000) g_out++;
        }
        if (g_out > g_in) g_out = g_in;
        pthread_mutex_unlock(&g_lock);
        (void)sceAudioOutOutput(g_port, slice);
    }
    (void)sceAudioOutOutput(g_port, NULL);
    return NULL;
}
int plat_audio_open(int frequency)
{
    int rc = sceAudioOutInit();
    if (rc < 0 && rc != (int)0x8026000Fu) ps5_log("ps5: sound start %x\n", (unsigned)rc);
    if (frequency >= 8000 && frequency <= 192000) g_rate = frequency;
    g_port = sceAudioOutOpen(0xff, 0, 0, SLICE, 48000, 1);
    if (g_port < 0) { snprintf(g_error, sizeof g_error, "no sound (%x)", (unsigned)g_port); return 0; }
    g_run = 1;
    if (pthread_create(&g_thread, NULL, sound, NULL) != 0) { g_run = 0; (void)sceAudioOutClose(g_port); snprintf(g_error, sizeof g_error, "no sound thread"); return 0; }
    return 1;
}
int plat_audio_queued(void) { int n; pthread_mutex_lock(&g_lock); n = (int)(g_in - g_out) * 4; pthread_mutex_unlock(&g_lock); return n; }
void plat_audio_queue(const void *samples, int bytes)
{
    const int16_t (*s)[2] = samples; int i;
    pthread_mutex_lock(&g_lock);
    for (i = 0; i < bytes / 4 && g_in - g_out < RING; i++, g_in++) memcpy(g_ring[g_in % RING], s[i], 4);
    pthread_mutex_unlock(&g_lock);
}
void plat_audio_pause(int pause) { g_paused = pause; }
void plat_audio_close(void) { if (g_run) { g_run = 0; pthread_join(g_thread, NULL); (void)sceAudioOutClose(g_port); } }
