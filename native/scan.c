#include "libavutil/avsscanf.c"
#include <limits.h>

int sscanf(const char *s, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = ff_vsscanf(s, fmt, ap);
    va_end(ap);
    return ret;
}

static unsigned long long number(const char *s, char **end, int base, unsigned long long limit) {
    FFFILE f = {.buf = (void *)s, .cookie = (void *)s, .read = ffstring_read};
    shlim(&f, 0);
    unsigned long long v = ffintscan(&f, base, 1, limit);
    if (end) *end = (char *)s + shcnt(&f);
    return v;
}
long strtol(const char *s, char **e, int b) { return number(s,e,b,0UL-LONG_MIN); }
long long strtoll(const char *s, char **e, int b) { return number(s,e,b,0ULL-LLONG_MIN); }
unsigned long strtoul(const char *s, char **e, int b) { return number(s,e,b,ULONG_MAX); }
unsigned long long strtoull(const char *s, char **e, int b) { return number(s,e,b,ULLONG_MAX); }
int atoi(const char *s) { return strtol(s,NULL,10); }
double strtod(const char *s, char **end) {
    FFFILE f = {.buf = (void *)s, .cookie = (void *)s, .read = ffstring_read};
    shlim(&f, 0);
    double v = fffloatscan(&f, 1, 1);
    if (end) *end = (char *)s + shcnt(&f);
    return v;
}
