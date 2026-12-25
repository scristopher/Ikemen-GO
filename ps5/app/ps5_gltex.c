#if (defined(PORT_PS5) && defined(PORT_OPENGL)) || defined(GLTEST_PS5)
#include <GL/gl.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct Resource {
    char reference[64];
    uint32_t width0;
    uint32_t height0;
    uint16_t depth0;
    uint16_t array_size;
    uint16_t format;
    uint8_t target;
    uint8_t last_level;
    uint8_t nr_samples;
    uint8_t nr_storage_samples;
    uint8_t nr_sparse_levels;
    uint8_t compression_and_usage;
    uint32_t bind;
    uint32_t flags;
    void *next;
    void *screen;
} Resource;
_Static_assert(offsetof(Resource, bind) == 0x54 && sizeof(Resource) == 112, "pipe_resource layout");

enum { TARGET_1D = 1, TARGET_2D = 2, BIND_RENDER_TARGET = 2, BIND_SAMPLER_VIEW = 8 };

#define SCREEN_RESOURCE_CREATE 0x6d8

typedef Resource *(*CreateFn)(void *screen, const Resource *templ);

unsigned g_ps5GlCompact;
unsigned g_ps5DirectFailed;
int64_t g_ps5DirectBytes, g_ps5DirectPeak;

static CreateFn s_create;
static uint32_t s_width, s_height;

static Resource *create_resource(void *screen, const Resource *templ)
{
    if (s_width != 0 && templ != NULL && templ->width0 == s_width && templ->height0 == s_height &&
        (templ->target == TARGET_1D || templ->target == TARGET_2D) && templ->last_level == 0 &&
        templ->nr_samples <= 1 && templ->bind == (BIND_RENDER_TARGET | BIND_SAMPLER_VIEW)) {
        Resource plain = *templ;
        plain.bind = BIND_SAMPLER_VIEW;
        g_ps5GlCompact++;
        return s_create(screen, &plain);
    }
    return s_create(screen, templ);
}

void *__real_ps5_screen_create(void);
void *__wrap_ps5_screen_create(void);
void *__wrap_ps5_screen_create(void)
{
    char *screen = __real_ps5_screen_create();
    CreateFn hook = create_resource;
    if (screen != NULL) {
        memcpy(&s_create, screen + SCREEN_RESOURCE_CREATE, sizeof(s_create));
        memcpy(screen + SCREEN_RESOURCE_CREATE, &hook, sizeof(hook));
    }
    return screen;
}

void __real_glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border,
                         GLenum format, GLenum type, const void *pixels);
void __wrap_glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border,
                         GLenum format, GLenum type, const void *pixels);
void __wrap_glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei w, GLsizei h, GLint border,
                         GLenum format, GLenum type, const void *pixels)
{
    if (pixels != NULL && level == 0 && w > 0 && h > 0) {
        s_width = (uint32_t)w;
        s_height = (uint32_t)h;
    }
    __real_glTexImage2D(target, level, internal, w, h, border, format, type, pixels);
    s_width = s_height = 0;
}

void __real_glTexImage1D(GLenum target, GLint level, GLint internal, GLsizei w, GLint border, GLenum format,
                         GLenum type, const void *pixels);
void __wrap_glTexImage1D(GLenum target, GLint level, GLint internal, GLsizei w, GLint border, GLenum format,
                         GLenum type, const void *pixels);
void __wrap_glTexImage1D(GLenum target, GLint level, GLint internal, GLsizei w, GLint border, GLenum format,
                         GLenum type, const void *pixels)
{
    if (pixels != NULL && level == 0 && w > 0) {
        s_width = (uint32_t)w;
        s_height = 1;
    }
    __real_glTexImage1D(target, level, internal, w, border, format, type, pixels);
    s_width = s_height = 0;
}

typedef void (*AnyFn)(void);
AnyFn __real_eglGetProcAddress(const char *name);
AnyFn __wrap_eglGetProcAddress(const char *name);
AnyFn __wrap_eglGetProcAddress(const char *name)
{
    if (strcmp(name, "glTexImage2D") == 0) return (AnyFn)__wrap_glTexImage2D;
    if (strcmp(name, "glTexImage1D") == 0) return (AnyFn)__wrap_glTexImage1D;
    return __real_eglGetProcAddress(name);
}

int __real_sceKernelAllocateDirectMemory(int64_t start, int64_t end, size_t length, size_t alignment, int type,
                                         int64_t *physical);
int __wrap_sceKernelAllocateDirectMemory(int64_t start, int64_t end, size_t length, size_t alignment, int type,
                                         int64_t *physical);
int __wrap_sceKernelAllocateDirectMemory(int64_t start, int64_t end, size_t length, size_t alignment, int type,
                                         int64_t *physical)
{
    int rc = __real_sceKernelAllocateDirectMemory(start, end, length, alignment, type, physical);
    if (rc == 0) {
        int64_t now = __atomic_add_fetch(&g_ps5DirectBytes, (int64_t)length, __ATOMIC_RELAXED);
        if (now > g_ps5DirectPeak) {
            g_ps5DirectPeak = now;
        }
    } else {
        __atomic_add_fetch(&g_ps5DirectFailed, 1, __ATOMIC_RELAXED);
    }
    return rc;
}

int __real_sceKernelReleaseDirectMemory(int64_t physical, size_t length);
int __wrap_sceKernelReleaseDirectMemory(int64_t physical, size_t length);
int __wrap_sceKernelReleaseDirectMemory(int64_t physical, size_t length)
{
    int rc = __real_sceKernelReleaseDirectMemory(physical, length);
    if (rc == 0) {
        __atomic_sub_fetch(&g_ps5DirectBytes, (int64_t)length, __ATOMIC_RELAXED);
    }
    return rc;
}
#endif
