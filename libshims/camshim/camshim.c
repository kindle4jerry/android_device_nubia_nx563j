/*
 * camshim.c - malloc padding shim for the Nubia NX563J camera HAL.
 *
 * The closed Nubia mm-camera HAL allocates its AFD/ASD tuning buffer through
 * bionic malloc() and the Altek statistics library reads 0xd8 bytes past the
 * end of that allocation (struct layout mismatch between the HAL-side code and
 * the algorithm blob).  Android 15 scudo mapped 32-bit secondary allocations
 * with PROT_NONE guard pages, so the over-read faulted deterministically;
 * Android 16/17 disables guard pages on 32-bit, so the same over-read normally
 * strays into adjacent mappings and only crashes when it happens to hit
 * unmapped memory.
 *
 * This shim adds CAM_PAD_BYTES (0x100) of slack to every allocation of at
 * least CAM_PAD_THRESHOLD (64 KiB) bytes.  The over-read then stays inside the
 * allocation and the HAL keeps working with its normal AFD/ASD features.
 *
 * Loading: the patched camera.msm8998.so blob has a DT_NEEDED entry for
 * libcamshim.so (patchelf --add-needed, LineageOS extract-utils blob_fixup
 * style).  The library is built with -Wl,-z,global, which puts it into the
 * linker's global group; bionic searches that group before the caller's local
 * group, so these malloc/free definitions win over libc's for the camera HAL
 * and the libraries it loads later.  No LD_PRELOAD / bionic / SELinux changes
 * are involved.
 */
#include <dlfcn.h>
#include <errno.h>
#include <malloc.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <android/log.h>

#ifndef CAM_PAD_BYTES
#define CAM_PAD_BYTES 0x100u
#endif
#ifndef CAM_PAD_THRESHOLD
#define CAM_PAD_THRESHOLD (64u * 1024u)
#endif

#define EMERG_SIZE (1u << 20)

static void *(*r_malloc)(size_t);
static void (*r_free)(void *);
static void *(*r_calloc)(size_t, size_t);
static void *(*r_realloc)(void *, size_t);
static int (*r_posix_memalign)(void **, size_t, size_t);
static size_t (*r_usable)(const void *);

static volatile int g_resolved = 0;
static pthread_mutex_t g_res_mtx = PTHREAD_MUTEX_INITIALIZER;
static __thread int t_in_hook = 0;

/* emergency bump allocator, used only while dlsym() itself calls malloc() */
static pthread_mutex_t g_em_mtx = PTHREAD_MUTEX_INITIALIZER;
static char *em_cur = 0;
static size_t em_left = 0;
static void *em_regions[8];
static int em_nregions = 0;

static void resolve_real(void)
{
    if (__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) return;
    if (t_in_hook) return;
    pthread_mutex_lock(&g_res_mtx);
    if (!g_resolved) {
        t_in_hook = 1;
        r_malloc = (void *(*)(size_t))dlsym(RTLD_NEXT, "malloc");
        r_free = (void (*)(void *))dlsym(RTLD_NEXT, "free");
        r_calloc = (void *(*)(size_t, size_t))dlsym(RTLD_NEXT, "calloc");
        r_realloc = (void *(*)(void *, size_t))dlsym(RTLD_NEXT, "realloc");
        r_posix_memalign = (int (*)(void **, size_t, size_t))dlsym(
            RTLD_NEXT, "posix_memalign");
        r_usable = (size_t (*)(const void *))dlsym(RTLD_NEXT,
                                                   "malloc_usable_size");
        __atomic_store_n(&g_resolved, 1, __ATOMIC_RELEASE);
        t_in_hook = 0;
    }
    pthread_mutex_unlock(&g_res_mtx);
}

static void *emergency_alloc(size_t n)
{
    void *p = 0;
    n = (n + 15u) & ~(size_t)15u;
    pthread_mutex_lock(&g_em_mtx);
    if (!em_cur || em_left < n) {
        void *m = mmap(0, EMERG_SIZE, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (m != MAP_FAILED) {
            em_cur = (char *)m;
            em_left = EMERG_SIZE;
            if (em_nregions < 8) em_regions[em_nregions++] = m;
        }
    }
    if (em_cur && em_left >= n) {
        p = em_cur;
        em_cur += n;
        em_left -= n;
    }
    pthread_mutex_unlock(&g_em_mtx);
    return p;
}

static int in_emergency(const void *p)
{
    uintptr_t u = (uintptr_t)p;
    int i, found = 0;
    pthread_mutex_lock(&g_em_mtx);
    for (i = 0; i < em_nregions; i++) {
        uintptr_t b = (uintptr_t)em_regions[i];
        if (u >= b && u < b + EMERG_SIZE) { found = 1; break; }
    }
    pthread_mutex_unlock(&g_em_mtx);
    return found;
}

/* Pad large allocations, which is where the HAL's AFD/ASD tuning buffer lives.
 * The over-read is 0xd8 bytes past the end; CAM_PAD_BYTES covers it. */
static int should_pad(size_t n)
{
    return n >= CAM_PAD_THRESHOLD && n <= (size_t)0 - CAM_PAD_BYTES;
}

/* ---- public malloc family ------------------------------------------------- */

void *malloc(size_t n)
{
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) {
        resolve_real();
        if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE))
            return emergency_alloc(n);
    }
    if (should_pad(n)) return r_malloc(n + CAM_PAD_BYTES);
    return r_malloc(n);
}

void free(void *p)
{
    if (!p) return;
    if (in_emergency(p)) return;
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) resolve_real();
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) return;
    r_free(p);
}

void *calloc(size_t nm, size_t sz)
{
    size_t n;
    if (__builtin_mul_overflow(nm, sz, &n)) {
        errno = ENOMEM;
        return 0;
    }
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) {
        resolve_real();
        if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) {
            void *p = emergency_alloc(n);
            if (p) memset(p, 0, n);
            return p;
        }
    }
    if (should_pad(n)) return r_calloc(1, n + CAM_PAD_BYTES);
    return r_calloc(nm, sz);
}

void *realloc(void *p, size_t n)
{
    if (!p) return malloc(n);
    if (in_emergency(p)) {
        void *q = malloc(n);
        if (q) memcpy(q, p, n < EMERG_SIZE ? n : EMERG_SIZE);
        return q;
    }
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) {
        resolve_real();
        if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) {
            void *q = emergency_alloc(n);
            if (q) memcpy(q, p, n);
            return q;
        }
    }
    if (should_pad(n)) return r_realloc(p, n + CAM_PAD_BYTES);
    return r_realloc(p, n);
}

size_t malloc_usable_size(const void *p)
{
    if (!p) return 0;
    if (in_emergency(p)) return EMERG_SIZE;
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) resolve_real();
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) return 0;
    return r_usable(p);
}

int posix_memalign(void **out, size_t align, size_t n)
{
    if (!out) return EINVAL;
    if (align < sizeof(void *) || (align & (align - 1))) return EINVAL;
    if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) {
        resolve_real();
        if (!__atomic_load_n(&g_resolved, __ATOMIC_ACQUIRE)) {
            *out = emergency_alloc(n);
            return *out ? 0 : ENOMEM;
        }
    }
    if (should_pad(n)) return r_posix_memalign(out, align, n + CAM_PAD_BYTES);
    return r_posix_memalign(out, align, n);
}

void *memalign(size_t align, size_t n)
{
    void *p = 0;
    if (posix_memalign(&p, align, n) != 0) return 0;
    return p;
}

void *aligned_alloc(size_t align, size_t n)
{
    return memalign(align, n);
}

__attribute__((constructor)) static void camshim_init(void)
{
    resolve_real();
    __android_log_print(ANDROID_LOG_INFO, "camshim",
                        "loaded (pad=0x%x, threshold=%u)",
                        (unsigned)CAM_PAD_BYTES, (unsigned)CAM_PAD_THRESHOLD);
}
