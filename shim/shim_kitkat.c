#include <stddef.h>
#include <stdint.h>

extern char __sF[];

void *stdin = (void *)(__sF + 0);
void *stdout = (void *)(__sF + 84);
void *stderr = (void *)(__sF + 168);

__attribute__((constructor))
static void shim_init_stdio(void) {
    stdin = (void *)(__sF + 0);
    stdout = (void *)(__sF + 84);
    stderr = (void *)(__sF + 168);
}

extern void *dlopen(const char *filename, int flag);
extern void *dlsym(void *handle, const char *symbol);

extern void *memchr(const void *s, int c, size_t n);
extern long pread(int fd, void *buf, size_t count, long offset);
extern long read(int fd, void *buf, size_t count);
extern long readlink(const char *path, char *buf, size_t bufsiz);
extern char *strncpy(char *dst, const char *src, size_t n);
extern int strerror_r(int errnum, char *buf, size_t buflen);
extern double strtod(const char *nptr, char **endptr);
extern long long strtoll(const char *nptr, char **endptr, int base);
extern unsigned long long strtoull(const char *nptr, char **endptr, int base);
extern int strcoll(const char *s1, const char *s2);
extern size_t strftime(char *s, size_t max, const char *fmt, const void *tm);
extern size_t strxfrm(char *dst, const char *src, size_t n);
extern int wcscoll(const uint32_t *s1, const uint32_t *s2);
extern size_t wcsxfrm(uint32_t *dst, const uint32_t *src, size_t n);
extern int isdigit(int c);
extern int islower(int c);
extern int isupper(int c);
extern int isxdigit(int c);
extern int tolower(int c);
extern int toupper(int c);
extern int iswalpha(uint32_t wc);
extern int iswcntrl(uint32_t wc);
extern int iswdigit(uint32_t wc);
extern int iswlower(uint32_t wc);
extern int iswprint(uint32_t wc);
extern int iswpunct(uint32_t wc);
extern int iswspace(uint32_t wc);
extern int iswupper(uint32_t wc);
extern int iswxdigit(uint32_t wc);
extern uint32_t towlower(uint32_t wc);
extern uint32_t towupper(uint32_t wc);
extern long lrand48(void);
extern void srand48(long seedval);

void atrace_begin_body(const char *name) {
    (void)name;
}

void android_set_abort_message(const char *msg) {
    (void)msg;
}

int __register_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void), void *dso_handle) {
    (void)prepare;
    (void)parent;
    (void)child;
    (void)dso_handle;
    return 0;
}

int __cxa_thread_atexit_impl(void (*func)(void *), void *arg, void *dso_handle) {
    (void)func;
    (void)arg;
    (void)dso_handle;
    return 0;
}

size_t __ctype_get_mb_cur_max(void) {
    return 1;
}

char *__gnu_strerror_r(int errnum, char *buf, size_t buflen) {
    strerror_r(errnum, buf, buflen);
    return buf;
}

void *__memchr_chk(const void *s, int c, size_t n, size_t actual_size) {
    (void)actual_size;
    return memchr(s, c, n);
}

long __pread_chk(int fd, void *buf, size_t count, long offset, size_t buf_size) {
    (void)buf_size;
    return pread(fd, buf, count, offset);
}

long __read_chk(int fd, void *buf, size_t count, size_t buf_size) {
    (void)buf_size;
    return read(fd, buf, count);
}

long __readlink_chk(const char *path, char *buf, size_t len, size_t buf_size) {
    (void)buf_size;
    return readlink(path, buf, len);
}

char *__strncpy_chk2(char *dst, const char *src, size_t n, size_t dst_len, size_t src_len) {
    (void)dst_len;
    (void)src_len;
    return strncpy(dst, src, n);
}

double atof(const char *s) {
    return strtod(s, (char **)0);
}

int rand(void) {
    return (int)lrand48();
}

void srand(unsigned int seed) {
    srand48((long)seed);
}

int sigemptyset(unsigned long *set) {
    if (!set) return -1;
    *set = 0;
    return 0;
}

int sigfillset(unsigned long *set) {
    if (!set) return -1;
    *set = ~0UL;
    return 0;
}

int sigaddset(unsigned long *set, int signum) {
    if (!set || signum < 1 || signum > 32) return -1;
    *set |= (1UL << (signum - 1));
    return 0;
}

static int dummy_locale_obj = 1;

void *newlocale(int category_mask, const char *locale, void *base) {
    (void)category_mask;
    (void)locale;
    (void)base;
    return (void *)&dummy_locale_obj;
}

void *uselocale(void *newloc) {
    (void)newloc;
    return (void *)&dummy_locale_obj;
}

void freelocale(void *locobj) {
    (void)locobj;
}

struct shim_lconv {
    char *decimal_point;
    char *thousands_sep;
    char *grouping;
    char *int_curr_symbol;
    char *currency_symbol;
    char *mon_decimal_point;
    char *mon_thousands_sep;
    char *mon_grouping;
    char *positive_sign;
    char *negative_sign;
    char int_frac_digits;
    char frac_digits;
    char p_cs_precedes;
    char p_sep_by_space;
    char n_cs_precedes;
    char n_sep_by_space;
    char p_sign_posn;
    char n_sign_posn;
    char int_p_cs_precedes;
    char int_p_sep_by_space;
    char int_n_cs_precedes;
    char int_n_sep_by_space;
    char int_p_sign_posn;
    char int_n_sign_posn;
};

static char lc_dot[] = ".";
static char lc_empty[] = "";

static struct shim_lconv c_lconv = {
    lc_dot, lc_empty, lc_empty, lc_empty, lc_empty,
    lc_empty, lc_empty, lc_empty, lc_empty, lc_empty,
    127, 127, 127, 127, 127, 127, 127, 127,
    127, 127, 127, 127, 127, 127
};

void *localeconv(void) {
    return (void *)&c_lconv;
}

int isdigit_l(int c, void *loc) { (void)loc; return isdigit(c); }
int islower_l(int c, void *loc) { (void)loc; return islower(c); }
int isupper_l(int c, void *loc) { (void)loc; return isupper(c); }
int isxdigit_l(int c, void *loc) { (void)loc; return isxdigit(c); }
int tolower_l(int c, void *loc) { (void)loc; return tolower(c); }
int toupper_l(int c, void *loc) { (void)loc; return toupper(c); }

int iswalpha_l(uint32_t wc, void *loc) { (void)loc; return iswalpha(wc); }
int iswblank_l(uint32_t wc, void *loc) { (void)loc; return (wc == (uint32_t)' ' || wc == (uint32_t)'\t'); }
int iswcntrl_l(uint32_t wc, void *loc) { (void)loc; return iswcntrl(wc); }
int iswdigit_l(uint32_t wc, void *loc) { (void)loc; return iswdigit(wc); }
int iswlower_l(uint32_t wc, void *loc) { (void)loc; return iswlower(wc); }
int iswprint_l(uint32_t wc, void *loc) { (void)loc; return iswprint(wc); }
int iswpunct_l(uint32_t wc, void *loc) { (void)loc; return iswpunct(wc); }
int iswspace_l(uint32_t wc, void *loc) { (void)loc; return iswspace(wc); }
int iswupper_l(uint32_t wc, void *loc) { (void)loc; return iswupper(wc); }
int iswxdigit_l(uint32_t wc, void *loc) { (void)loc; return iswxdigit(wc); }
uint32_t towlower_l(uint32_t wc, void *loc) { (void)loc; return towlower(wc); }
uint32_t towupper_l(uint32_t wc, void *loc) { (void)loc; return towupper(wc); }

int strcoll_l(const char *s1, const char *s2, void *loc) { (void)loc; return strcoll(s1, s2); }
size_t strftime_l(char *s, size_t max, const char *fmt, const void *tm, void *loc) { (void)loc; return strftime(s, max, fmt, tm); }
size_t strxfrm_l(char *dst, const char *src, size_t n, void *loc) { (void)loc; return strxfrm(dst, src, n); }
int wcscoll_l(const uint32_t *s1, const uint32_t *s2, void *loc) { (void)loc; return wcscoll(s1, s2); }
size_t wcsxfrm_l(uint32_t *dst, const uint32_t *src, size_t n, void *loc) { (void)loc; return wcsxfrm(dst, src, n); }

float strtof(const char *nptr, char **endptr) {
    return (float)strtod(nptr, endptr);
}

long double strtold(const char *nptr, char **endptr) {
    return (long double)strtod(nptr, endptr);
}

long double strtold_l(const char *nptr, char **endptr, void *loc) {
    (void)loc;
    return (long double)strtod(nptr, endptr);
}

long long strtoll_l(const char *nptr, char **endptr, int base, void *loc) {
    (void)loc;
    return strtoll(nptr, endptr, base);
}

unsigned long long strtoull_l(const char *nptr, char **endptr, int base, void *loc) {
    (void)loc;
    return strtoull(nptr, endptr, base);
}

static size_t wcs_to_ascii(const uint32_t *ws, char *buf, size_t bufsz) {
    size_t i = 0;
    while (i + 1 < bufsz && ws[i] != 0 && ws[i] < 128) {
        buf[i] = (char)ws[i];
        i++;
    }
    buf[i] = '\0';
    return i;
}

float wcstof(const uint32_t *nptr, uint32_t **endptr) {
    char buf[128];
    char *ep = 0;
    wcs_to_ascii(nptr, buf, sizeof(buf));
    float r = (float)strtod(buf, &ep);
    if (endptr) *endptr = (uint32_t *)(nptr + (ep - buf));
    return r;
}

long double wcstold(const uint32_t *nptr, uint32_t **endptr) {
    char buf[128];
    char *ep = 0;
    wcs_to_ascii(nptr, buf, sizeof(buf));
    long double r = (long double)strtod(buf, &ep);
    if (endptr) *endptr = (uint32_t *)(nptr + (ep - buf));
    return r;
}

long long wcstoll(const uint32_t *nptr, uint32_t **endptr, int base) {
    char buf[128];
    char *ep = 0;
    wcs_to_ascii(nptr, buf, sizeof(buf));
    long long r = strtoll(buf, &ep, base);
    if (endptr) *endptr = (uint32_t *)(nptr + (ep - buf));
    return r;
}

unsigned long long wcstoull(const uint32_t *nptr, uint32_t **endptr, int base) {
    char buf[128];
    char *ep = 0;
    wcs_to_ascii(nptr, buf, sizeof(buf));
    unsigned long long r = strtoull(buf, &ep, base);
    if (endptr) *endptr = (uint32_t *)(nptr + (ep - buf));
    return r;
}

int mbtowc(uint32_t *pwc, const char *s, size_t n) {
    if (!s) return 0;
    if (n == 0) return -1;
    if (pwc) *pwc = (unsigned char)s[0];
    return s[0] ? 1 : 0;
}

size_t mbsnrtowcs(uint32_t *dst, const char **src, size_t nms, size_t len, void *ps) {
    (void)ps;
    const char *s = *src;
    size_t count = 0;
    while (nms > 0 && (!dst || count < len)) {
        unsigned char c = (unsigned char)*s;
        if (dst) dst[count] = (uint32_t)c;
        if (c == 0) {
            *src = (const char *)0;
            return count;
        }
        s++;
        nms--;
        count++;
    }
    *src = s;
    return count;
}

size_t wcsnrtombs(char *dst, const uint32_t **src, size_t nwc, size_t len, void *ps) {
    (void)ps;
    const uint32_t *s = *src;
    size_t count = 0;
    while (nwc > 0 && (!dst || count < len)) {
        uint32_t wc = *s;
        if (dst) dst[count] = (char)(wc & 0xFF);
        if (wc == 0) {
            *src = (const uint32_t *)0;
            return count;
        }
        s++;
        nwc--;
        count++;
    }
    *src = s;
    return count;
}

typedef void (*region_set_fn)(void *self, uint32_t w, uint32_t h);
void _ZN7android6Region3setEii(void *self, int32_t w, int32_t h) {
    static region_set_fn fn = 0;
    if (!fn) {
        void *h_ui = dlopen("libui.so", 0);
        if (h_ui) fn = (region_set_fn)dlsym(h_ui, "_ZN7android6Region3setEjj");
    }
    if (fn) fn(self, (uint32_t)w, (uint32_t)h);
}

typedef void (*callstack_ctor_fn)(void *self, const char *logtag, int32_t ignoreDepth, int32_t maxDepth);
void _ZN7android9CallStackC1EPKci(void *self, const char *logtag, int32_t ignoreDepth) {
    static callstack_ctor_fn fn = 0;
    if (!fn) {
        void *h_utils = dlopen("libutils.so", 0);
        if (h_utils) fn = (callstack_ctor_fn)dlsym(h_utils, "_ZN7android9CallStackC1EPKcii");
    }
    if (fn) fn(self, logtag, ignoreDepth, 32);
}
