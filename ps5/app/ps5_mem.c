#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
int sceKernelReserveVirtualRange(void **address, size_t length, int flags, size_t alignment);
int sceKernelMapDirectMemory(void **, size_t, int, int, int64_t, size_t);
int sceKernelAllocateDirectMemory(int64_t, int64_t, size_t, size_t, int, int64_t *);
int sceKernelReleaseDirectMemory(int64_t, size_t);
size_t sceKernelGetDirectMemorySize(void);

enum { PAGE = 16384, BIG = 1 << 20, CPU_CACHED = 11, FIXED = 0x10, BLOCKS = 4096 };
static struct { char *at; size_t size; int64_t physical; } g_blocks[BLOCKS];
static int g_count;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
size_t g_goDirect, g_goFlexible, g_goReserved; int g_goLastError;

static void *map_direct(void *addr, size_t size, int fixed)
{
    int64_t physical = 0; void *at = addr; int rc;
    pthread_mutex_lock(&g_lock);
    if (g_count == BLOCKS) { pthread_mutex_unlock(&g_lock); return NULL; }
    rc = sceKernelAllocateDirectMemory(0, (int64_t)sceKernelGetDirectMemorySize(), size, PAGE, CPU_CACHED, &physical);
    if (rc == 0) {
        rc = sceKernelMapDirectMemory(&at, size, PROT_READ | PROT_WRITE, fixed ? FIXED : 0, physical, PAGE);
        if (rc != 0 || (fixed && at != addr)) { (void)sceKernelReleaseDirectMemory(physical, size); if (rc == 0) rc = -1; }
    }
    if (rc == 0) {
        g_blocks[g_count].at = at; g_blocks[g_count].size = size; g_blocks[g_count++].physical = physical;
        g_goDirect += size;
    } else g_goLastError = rc;
    pthread_mutex_unlock(&g_lock);
    if (rc != 0) return NULL;
    memset(at, 0, size);
    return at;
}

static int unmap(char *addr, size_t size)
{
    int i, rc;
    pthread_mutex_lock(&g_lock);
    rc = munmap(addr, size);
    for (i = 0; i < g_count && rc == 0; i++) {
        if (g_blocks[i].at >= addr && g_blocks[i].at + g_blocks[i].size <= addr + size) {
            (void)sceKernelReleaseDirectMemory(g_blocks[i].physical, g_blocks[i].size);
            g_goDirect -= g_blocks[i].size;
            g_blocks[i--] = g_blocks[--g_count];
        }
    }
    pthread_mutex_unlock(&g_lock);
    return rc;
}

uintptr_t ps5_go_mmap(void *addr, uintptr_t size, int prot, int flags, int fd, uint32_t offset)
{
    void *p = addr; const int fixed = (flags & MAP_FIXED) != 0;
    size = (size + PAGE - 1) & ~(uintptr_t)(PAGE - 1);
    if (fd >= 0 || !(flags & MAP_ANON)) {
        p = mmap(addr, size, prot, flags, fd, offset);
        return p == MAP_FAILED ? (uintptr_t)errno : (uintptr_t)p;
    }
    if (prot == PROT_NONE) {
        int rc;
        if (fixed) (void)unmap(addr, size);
        rc = sceKernelReserveVirtualRange(&p, size, fixed ? FIXED : 0, 0);
        if (rc != 0) { g_goLastError = rc; return ENOMEM; }
        g_goReserved += size;
        return (uintptr_t)p;
    }
    if (size >= BIG && (p = map_direct(addr, size, fixed)) != NULL) return (uintptr_t)p;
    p = mmap(addr, size, prot, flags, -1, 0);
    if (p == MAP_FAILED && (p = map_direct(addr, size, fixed)) == NULL) return ENOMEM;
    g_goFlexible += size;
    return (uintptr_t)p;
}
int ps5_go_munmap(void *addr, uintptr_t size)
{
    return unmap(addr, (size + PAGE - 1) & ~(uintptr_t)(PAGE - 1));
}
