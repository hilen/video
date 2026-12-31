#include <errno.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <libavutil/random_seed.h>

extern void *hilen_storage(size_t, size_t);
extern void hilen_drop_storage(void *);
extern int hl_disk_random(char *, int);
extern double hilen_random(void);

typedef struct Allocation {
    void *base;
    size_t size;
} Allocation;

int posix_memalign(void **out, size_t align, size_t n) {
    if (align < sizeof(void *) || (align & (align - 1))) return EINVAL;
    if (n > SIZE_MAX - align - sizeof(Allocation)) return ENOMEM;
    void *base = hilen_storage(1, n + align + sizeof(Allocation));
    if (!base) return ENOMEM;
    Allocation *p = (Allocation *)(((uintptr_t)base + sizeof(Allocation) + align - 1) & ~(align - 1));
    p[-1] = (Allocation){base, n};
    *out = p;
    return 0;
}

void *malloc(size_t n) {
    void *p;
    return posix_memalign(&p, 64, n) ? NULL : p;
}
void free(void *p) {
    if (p) hilen_drop_storage(((Allocation *)p)[-1].base);
}
void *realloc(void *old, size_t n) {
    void *p = n ? malloc(n) : NULL;
    if (n && !p) return NULL;
    if (old && n) {
        size_t size = ((Allocation *)old)[-1].size;
        memcpy(p, old, size < n ? size : n);
    }
    free(old);
    return p;
}

int av_random_bytes(uint8_t *p, size_t n) {
    return n <= INT_MAX && hl_disk_random((char *)p, n) == (int)n ? 0 : -EIO;
}
uint32_t av_get_random_seed(void) {
    uint32_t seed;
    return av_random_bytes((uint8_t *)&seed, sizeof seed) ? (uint32_t)(hilen_random() * 4294967296.) : seed;
}
void abort(void) { __builtin_trap(); }
int abs(int x) { return x < 0 ? -x : x; }
long long llabs(long long x) { return x < 0 ? -x : x; }
double fabs(double x) { return __builtin_fabs(x); }
float fabsf(float x) { return __builtin_fabsf(x); }
double copysign(double x, double y) { return __builtin_copysign(x,y); }
float sqrtf(float x) { return sqrt(x); }
float sinf(float x) { return sin(x); }
float cosf(float x) { return cos(x); }
float atanf(float x) { return atan(x); }
float atan2f(float y, float x) { return atan2(y,x); }
float powf(float x, float y) { return pow(x,y); }
float exp2f(float x) { return exp2(x); }
float log2f(float x) { return log2(x); }
float cbrtf(float x) { return cbrt(x); }
float ldexpf(float x, int n) { return scalbn(x,n); }
double rint(double x) {
    if (fabs(x) >= 0x1p52) return x;
    double shift = copysign(0x1p52, x);
    volatile double sum = x + shift;
    return copysign(sum - shift, x);
}
long lrint(double x) { return (long)rint(x); }
long lrintf(float x) { return (long)rint(x); }
long long llrint(double x) { return (long long)rint(x); }
long long llrintf(float x) { return (long long)rint(x); }

// Each decoder uses one worker. Only table initialization is shared.
int pthread_once(pthread_once_t *state, void (*init)(void)) {
    int expected = 0;
    if (__atomic_compare_exchange_n(state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        init();
        __atomic_store_n(state, 2, __ATOMIC_RELEASE);
    } else {
        while (__atomic_load_n(state, __ATOMIC_ACQUIRE) != 2) {}
    }
    return 0;
}
int pthread_attr_init(pthread_attr_t *a) { memset(a, 0, sizeof *a); return 0; }
int pthread_attr_destroy(pthread_attr_t *a) { return 0; }
int pthread_attr_setstacksize(pthread_attr_t *a, size_t n) { return 0; }
int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a) { memset(m, 0, sizeof *m); return 0; }
int pthread_mutex_destroy(pthread_mutex_t *m) { return 0; }
int pthread_mutex_lock(pthread_mutex_t *m) {
    while (__atomic_test_and_set((char *)m, __ATOMIC_ACQUIRE)) {}
    return 0;
}
int pthread_mutex_unlock(pthread_mutex_t *m) { __atomic_clear((char *)m, __ATOMIC_RELEASE); return 0; }
int pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *p) { return EAGAIN; }
int pthread_join(pthread_t t, void **p) { return ESRCH; }
int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a) { return ENOTSUP; }
int pthread_cond_destroy(pthread_cond_t *c) { return EINVAL; }
int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) { return EINVAL; }
int pthread_cond_signal(pthread_cond_t *c) { return EINVAL; }
int pthread_cond_broadcast(pthread_cond_t *c) { return EINVAL; }

#include "time_impl.h"
struct tm *gmtime_r(const time_t *s, struct tm *out) {
    memset(out, 0, sizeof *out);
    return __secs_to_tm(*s, out) ? NULL : out;
}
struct tm *localtime_r(const time_t *s, struct tm *out) { return gmtime_r(s, out); }
time_t mktime(struct tm *value) { return __tm_to_secs(value); }
size_t strftime(char *p, size_t n, const char *fmt, const struct tm *tm) {
    if (strcmp(fmt, "%Y-%m-%dT%H:%M:%S")) return 0;
    int len = snprintf(p, n, "%04d-%02d-%02dT%02d:%02d:%02d", tm->tm_year+1900, tm->tm_mon+1,
                       tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
    return len >= 0 && (size_t)len < n ? len : 0;
}

int wctomb(char *p, wchar_t c) {
    if (!p) return 0;
    if ((unsigned)c > 127) return -1;
    *p = (char)c;
    return 1;
}

int printf(const char *fmt, ...) { return -1; }
int fprintf(FILE *stream, const char *fmt, ...) { return -1; }
int fputs(const char *s, FILE *stream) { return EOF; }
FILE *const stderr = NULL;
char *getenv(const char *name) { return NULL; }
int mkdir(const char *path, unsigned mode) { return -1; }
_Atomic int video_errno;
