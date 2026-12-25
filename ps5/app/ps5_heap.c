#if defined(PORT_PS5) || defined(PORT_HEAP_TEST) || defined(PORT_HEAP_LINUX)
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(pthread_mutex_lock)
#error "build ps5_heap.c with -DPORT_PTHREAD_IMPL"
#endif

#if defined(PORT_HEAP_TEST)
#define malloc heap_malloc
#define calloc heap_calloc
#define realloc heap_realloc
#define free heap_free
#define HEAP_API
void *heap_malloc(size_t size);
void *heap_calloc(size_t count, size_t size);
void *heap_realloc(void *p, size_t size);
void heap_free(void *p);
#define posix_memalign heap_posix_memalign
#define aligned_alloc heap_aligned_alloc
#define malloc_usable_size heap_malloc_usable_size
#else
#define HEAP_API __attribute__((visibility("hidden"), used))
#endif

typedef struct Block {
    struct Block *prev;
    size_t size;
    struct Block *next_free;
    struct Block *prev_free;
} Block;

#define BLOCK_FREE   ((size_t)1)
#define HEADER       offsetof(Block, next_free)
#define MIN_PAYLOAD  ((size_t)16)
#define SL_BITS      4
#define SL_COUNT     (1 << SL_BITS)
#define FL_COUNT     40
#define MAX_REQUEST  ((size_t)1 << 36)
#define REGION_STEP  ((size_t)64 << 20)
#define REGION_ALIGN ((size_t)2 << 20)

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static Block *g_free[FL_COUNT][SL_COUNT];
static uint64_t g_flMap;
static uint32_t g_slMap[FL_COUNT];
static size_t g_mapped, g_used, g_peak, g_failed;

void *heap_map_region(size_t bytes);

static size_t block_size(const Block *b) { return b->size & ~BLOCK_FREE; }
static void *block_payload(Block *b) { return (char *)b + HEADER; }
static Block *block_of(void *p) { return (Block *)((char *)p - HEADER); }
static Block *block_next(Block *b) { return (Block *)((char *)b + HEADER + block_size(b)); }

static void class_of(size_t size, unsigned *fl, unsigned *sl)
{
    if (size < ((size_t)16 << SL_BITS)) {
        *fl = 0;
        *sl = (unsigned)(size >> 4);
    } else {
        unsigned top = 63u - (unsigned)__builtin_clzll(size);
        *fl = top - (SL_BITS + 4) + 1;
        *sl = (unsigned)(size >> (top - SL_BITS)) & (SL_COUNT - 1);
    }
}

static void list_add(Block *b)
{
    unsigned fl, sl;
    class_of(block_size(b), &fl, &sl);
    b->size |= BLOCK_FREE;
    b->prev_free = NULL;
    b->next_free = g_free[fl][sl];
    if (b->next_free != NULL) {
        b->next_free->prev_free = b;
    }
    g_free[fl][sl] = b;
    g_flMap |= (uint64_t)1 << fl;
    g_slMap[fl] |= 1u << sl;
}

static void list_remove(Block *b)
{
    unsigned fl, sl;
    class_of(block_size(b), &fl, &sl);
    if (b->next_free != NULL) {
        b->next_free->prev_free = b->prev_free;
    }
    if (b->prev_free != NULL) {
        b->prev_free->next_free = b->next_free;
    } else {
        g_free[fl][sl] = b->next_free;
        if (b->next_free == NULL) {
            g_slMap[fl] &= ~(1u << sl);
            if (g_slMap[fl] == 0) {
                g_flMap &= ~((uint64_t)1 << fl);
            }
        }
    }
    b->size &= ~BLOCK_FREE;
}

static Block *find_block(size_t size)
{
    unsigned fl, sl;
    uint32_t sl_map;
    uint64_t fl_map;
    if (size >= ((size_t)16 << SL_BITS)) {
        unsigned top = 63u - (unsigned)__builtin_clzll(size);
        size += ((size_t)1 << (top - SL_BITS)) - 1;
    }
    class_of(size, &fl, &sl);
    if (fl >= FL_COUNT) {
        return NULL;
    }
    sl_map = g_slMap[fl] & (~0u << sl);
    if (sl_map == 0) {
        fl_map = g_flMap & (~(uint64_t)0 << (fl + 1));
        if (fl_map == 0) {
            return NULL;
        }
        fl = (unsigned)__builtin_ctzll(fl_map);
        sl_map = g_slMap[fl];
    }
    return g_free[fl][__builtin_ctz(sl_map)];
}

static void split_block(Block *b, size_t size)
{
    size_t have = block_size(b);
    Block *rest, *next;
    if (have < size + HEADER + MIN_PAYLOAD) {
        return;
    }
    b->size = size;
    rest = block_next(b);
    rest->prev = b;
    rest->size = have - size - HEADER;
    next = block_next(rest);
    if (next->size & BLOCK_FREE) {
        list_remove(next);
        rest->size += HEADER + next->size;
        next = block_next(rest);
    }
    next->prev = rest;
    list_add(rest);
}

static int add_region(size_t need)
{
    size_t bytes = need + 2 * HEADER + ((size_t)1 << 20);
    size_t want;
    void *mem;
    Block *b, *end;

    bytes += need >> SL_BITS;
    bytes = (bytes + REGION_ALIGN - 1) & ~(REGION_ALIGN - 1);
    want = bytes < REGION_STEP ? REGION_STEP : bytes;
    mem = heap_map_region(want);
    if (mem == NULL && want != bytes) {
        want = bytes;
        mem = heap_map_region(want);
    }
    if (mem == NULL) {
        return 0;
    }
    g_mapped += want;
    b = mem;
    b->prev = NULL;
    b->size = want - 2 * HEADER;
    end = block_next(b);
    end->prev = b;
    end->size = 0;
    list_add(b);
    return 1;
}

static size_t round_size(size_t size)
{
    return size <= MIN_PAYLOAD ? MIN_PAYLOAD : (size + 15) & ~(size_t)15;
}

static void *alloc_locked(size_t size)
{
    Block *b;
    if (size > MAX_REQUEST) {
        return NULL;
    }
    size = round_size(size);
    b = find_block(size);
    if (b == NULL && add_region(size)) {
        b = find_block(size);
    }
    if (b == NULL) {
        return NULL;
    }
    list_remove(b);
    split_block(b, size);
    g_used += block_size(b);
    if (g_used > g_peak) {
        g_peak = g_used;
    }
    return block_payload(b);
}

static void free_locked(void *p)
{
    Block *b = block_of(p);
    Block *next = block_next(b);
    g_used -= block_size(b);
    if (next->size & BLOCK_FREE) {
        list_remove(next);
        b->size += HEADER + next->size;
    }
    if (b->prev != NULL && (b->prev->size & BLOCK_FREE)) {
        Block *prev = b->prev;
        list_remove(prev);
        prev->size += HEADER + b->size;
        b = prev;
    }
    block_next(b)->prev = b;
    list_add(b);
}

static void *alloc_aligned_locked(size_t align, size_t size)
{
    char *p, *at;
    Block *b, *front;
    size_t total;

    if (align <= 16) {
        return alloc_locked(size);
    }
    if (align > MAX_REQUEST || size > MAX_REQUEST) {
        return NULL;
    }
    size = round_size(size);
    p = alloc_locked(size + align + HEADER + MIN_PAYLOAD);
    if (p == NULL) {
        return NULL;
    }
    b = block_of(p);
    at = (char *)(((uintptr_t)p + align - 1) & ~(uintptr_t)(align - 1));
    if (at != p) {
        if ((size_t)(at - p) < HEADER + MIN_PAYLOAD) {
            at += align;
        }
        front = b;
        total = block_size(front);
        b = block_of(at);
        b->prev = front;
        b->size = total - (size_t)(at - p);
        front->size = (size_t)(at - p) - HEADER;
        block_next(b)->prev = b;
        g_used -= HEADER;
        free_locked(p);
    }
    total = block_size(b);
    split_block(b, size);
    g_used -= total - block_size(b);
    return at;
}

static void *heap_allocate(size_t size)
{
    void *p;
    pthread_mutex_lock(&g_lock);
    p = alloc_locked(size);
    if (p == NULL) {
        g_failed = size;
    }
    pthread_mutex_unlock(&g_lock);
    if (p == NULL) {
        errno = ENOMEM;
    }
    return p;
}

static void heap_release(void *p)
{
    if (p == NULL) {
        return;
    }
    pthread_mutex_lock(&g_lock);
    free_locked(p);
    pthread_mutex_unlock(&g_lock);
}

static void *heap_allocate_aligned(size_t align, size_t size)
{
    void *p;
    pthread_mutex_lock(&g_lock);
    p = alloc_aligned_locked(align, size);
    if (p == NULL) {
        g_failed = size;
    }
    pthread_mutex_unlock(&g_lock);
    return p;
}

HEAP_API void *malloc(size_t size) { return heap_allocate(size); }
HEAP_API void free(void *p) { heap_release(p); }

HEAP_API void *calloc(size_t count, size_t size)
{
    size_t bytes;
    void *p;
    if (__builtin_mul_overflow(count, size, &bytes)) {
        errno = ENOMEM;
        return NULL;
    }
    p = heap_allocate(bytes);
    if (p != NULL) {
        memset(p, 0, bytes);
    }
    return p;
}

HEAP_API void *realloc(void *p, size_t size)
{
    Block *b, *next;
    size_t have, want;
    void *q;

    if (p == NULL) {
        return heap_allocate(size);
    }
    if (size == 0) {
        heap_release(p);
        return NULL;
    }
    if (size > MAX_REQUEST) {
        errno = ENOMEM;
        return NULL;
    }
    want = round_size(size);
    pthread_mutex_lock(&g_lock);
    b = block_of(p);
    have = block_size(b);
    next = block_next(b);
    if (want > have && (next->size & BLOCK_FREE) && have + HEADER + block_size(next) >= want) {
        list_remove(next);
        b->size += HEADER + next->size;
        block_next(b)->prev = b;
    }
    if (block_size(b) >= want) {
        split_block(b, want);
        g_used += block_size(b) - have;
        if (g_used > g_peak) {
            g_peak = g_used;
        }
        pthread_mutex_unlock(&g_lock);
        return p;
    }
    pthread_mutex_unlock(&g_lock);

    q = heap_allocate(size);
    if (q != NULL) {
        memcpy(q, p, have);
        heap_release(p);
    }
    return q;
}

HEAP_API int posix_memalign(void **out, size_t align, size_t size)
{
    void *p;
    if (align < sizeof(void *) || (align & (align - 1)) != 0) {
        return EINVAL;
    }
    p = heap_allocate_aligned(align, size);
    if (p == NULL) {
        return ENOMEM;
    }
    *out = p;
    return 0;
}

HEAP_API void *aligned_alloc(size_t align, size_t size)
{
    void *p = NULL;
    int err = align == 0 || (align & (align - 1)) != 0 ? EINVAL : 0;
    if (err == 0 && (p = heap_allocate_aligned(align, size)) == NULL) {
        err = ENOMEM;
    }
    if (err != 0) {
        errno = err;
    }
    return p;
}

HEAP_API size_t malloc_usable_size(const void *p)
{
    return p != NULL ? block_size(block_of((void *)p)) : 0;
}

#if !defined(PORT_HEAP_TEST)
HEAP_API char *strndup(const char *s, size_t max)
{
    size_t n = 0;
    char *d;
    while (n < max && s[n] != 0) {
        n++;
    }
    d = heap_allocate(n + 1);
    if (d != NULL) {
        memcpy(d, s, n);
        d[n] = 0;
    }
    return d;
}

HEAP_API char *strdup(const char *s) { return strndup(s, (size_t)-1); }

HEAP_API int vasprintf(char **out, const char *format, va_list args)
{
    va_list again;
    int n;
    *out = NULL;
    va_copy(again, args);
    n = vsnprintf(NULL, 0, format, again);
    va_end(again);
    if (n >= 0) {
        *out = heap_allocate((size_t)n + 1);
        if (*out == NULL) {
            return -1;
        }
        (void)vsnprintf(*out, (size_t)n + 1, format, args);
    }
    return n;
}

HEAP_API int asprintf(char **out, const char *format, ...)
{
    va_list args;
    int n;
    va_start(args, format);
    n = vasprintf(out, format, args);
    va_end(args);
    return n;
}
#endif

void ps5_heap_stats(size_t *mapped, size_t *used, size_t *peak, size_t *failed)
{
    pthread_mutex_lock(&g_lock);
    *mapped = g_mapped;
    *used = g_used;
    *peak = g_peak;
    *failed = g_failed;
    pthread_mutex_unlock(&g_lock);
}

#if defined(PORT_HEAP_LINUX)
#include <sys/mman.h>
void *heap_map_region(size_t bytes)
{
    void *mem = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return mem == MAP_FAILED ? NULL : mem;
}
#elif defined(PORT_PS5)
#include <sys/mman.h>

int sceKernelMapNamedFlexibleMemory(void **address, size_t length, int protection, int flags,
                                    const char *name);

int sceKernelAllocateDirectMemory(int64_t search_start, int64_t search_end, size_t length,
                                  size_t alignment, int memory_type, int64_t *physical_address);
int sceKernelMapDirectMemory(void **address, size_t length, int protection, int flags,
                             int64_t physical_address, size_t alignment);
size_t sceKernelGetDirectMemorySize(void);

int g_ps5HeapFlexible, g_ps5HeapDirect, g_ps5HeapMmap, g_ps5HeapError;

void *heap_map_direct(size_t bytes, int type, int *error)
{
    int64_t physical = 0;
    void *mem = NULL;
    int rc = sceKernelAllocateDirectMemory(0, (int64_t)sceKernelGetDirectMemorySize(), bytes, REGION_ALIGN, type,
                                           &physical);
    if (rc == 0) {
        rc = sceKernelMapDirectMemory(&mem, bytes, PROT_READ | PROT_WRITE, 0, physical, REGION_ALIGN);
    }
    *error = rc;
    return rc == 0 ? mem : NULL;
}

const int g_ps5DirectTypes[3] = { 11, 12, 0 };

#define FLEXIBLE_LIMIT ((size_t)0)

void *heap_map_region(size_t bytes)
{
    static size_t flexible;
    void *mem = NULL;
    int i;
    int rc = -1;
    if (bytes <= FLEXIBLE_LIMIT - flexible) {
        rc = sceKernelMapNamedFlexibleMemory(&mem, bytes, PROT_READ | PROT_WRITE, 0, "heap");
    }
    if (rc == 0 && mem != NULL) {
        flexible += bytes;
        g_ps5HeapFlexible++;
        return mem;
    }
    g_ps5HeapError = rc;
    for (i = 0; i < 3; i++) {
        mem = heap_map_direct(bytes, g_ps5DirectTypes[i], &rc);
        if (mem != NULL) {
            g_ps5HeapDirect++;
            return mem;
        }
    }
    mem = mmap(NULL, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (mem != MAP_FAILED) {
        g_ps5HeapMmap++;
        return mem;
    }
    return NULL;
}
#endif
#endif
