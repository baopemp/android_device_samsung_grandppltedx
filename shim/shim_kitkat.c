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
extern long write(int fd, const void *buf, size_t count);
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wbuiltin-requires-header"
#endif
extern size_t fread(void *ptr, size_t size, size_t nmemb, void *stream);
extern size_t fwrite(const void *ptr, size_t size, size_t nmemb, void *stream);
#ifdef __clang__
#pragma clang diagnostic pop
#endif
extern int gettid(void);
extern int *__errno(void);
extern void *bsd_signal(int signum, void *handler);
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

void atrace_int_body(const char *name, int32_t value) {
    (void)name;
    (void)value;
}

int __xlog_buf_printf(int bufid, int prio, const char *tag, const char *fmt, ...) {
    (void)bufid; (void)prio; (void)tag; (void)fmt;
    return 0;
}

const char *getprogname(void) {
    return "android";
}

int pthread_gettid_np(long t) {
    (void)t;
    return gettid();
}

void *signal(int signum, void *handler) {
    return bsd_signal(signum, handler);
}

int *__errno_location(void) {
    return __errno();
}

long __write_chk(int fd, const void *buf, size_t count, size_t buf_size) {
    (void)buf_size;
    return write(fd, buf, count);
}

size_t __fread_chk(void *buf, size_t size, size_t count, void *stream, size_t buf_size) {
    (void)buf_size;
    return fread(buf, size, count, stream);
}

size_t __fwrite_chk(const void *buf, size_t size, size_t count, void *stream, size_t buf_size) {
    (void)buf_size;
    return fwrite(buf, size, count, stream);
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

void *_ZN7android9CallStackC1EPKci(void *self, const char *logtag, int32_t ignoreDepth) {
    (void)logtag;
    (void)ignoreDepth;
    return self;
}

void *_ZN7android9CallStackD1Ev(void *self) {
    return self;
}

typedef int (*fence_wait_fn)(void *self, uint32_t timeout);
int _ZN7android5Fence4waitEi(void *self, int timeout) {
    static fence_wait_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libui.so", 0);
        if (h) fn = (fence_wait_fn)dlsym(h, "_ZN7android5Fence4waitEj");
    }
    return fn ? fn(self, (uint32_t)timeout) : 0;
}

typedef int (*gbm_lock_fn)(void *self, const void *handle, int usage, const void *bounds, void **vaddr);
int _ZN7android19GraphicBufferMapper4lockEPK13native_handlejRKNS_4RectEPPv(void *self, const void *handle, uint32_t usage, const void *bounds, void **vaddr) {
    static gbm_lock_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libui.so", 0);
        if (h) fn = (gbm_lock_fn)dlsym(h, "_ZN7android19GraphicBufferMapper4lockEPK13native_handleiRKNS_4RectEPPv");
    }
    return fn ? fn(self, handle, (int)usage, bounds, vaddr) : -1;
}

typedef void (*as_binder_fn)(void *sret, void *iface);
void _ZN7android10IInterface8asBinderERKNS_2spIS0_EE(void *sret, void **sp_iface) {
    static as_binder_fn fn = 0;
    if (!sp_iface || !*sp_iface) {
        if (sret) *(void **)sret = 0;
        return;
    }
    if (!fn) {
        void *h = dlopen("libbinder.so", 0);
        if (h) fn = (as_binder_fn)dlsym(h, "_ZN7android10IInterface8asBinderEv");
    }
    if (fn) fn(sret, *sp_iface);
    else if (sret) *(void **)sret = 0;
}

extern long syscall(long number, ...);

struct bionic_termios {
    uint32_t c_iflag;
    uint32_t c_oflag;
    uint32_t c_cflag;
    uint32_t c_lflag;
    uint8_t c_line;
    uint8_t c_cc[19];
};

int tcgetattr(int fd, struct bionic_termios *s) {
    return (int)syscall(54, fd, 0x5401UL, s);
}

int tcsetattr(int fd, int optional_actions, const struct bionic_termios *s) {
    unsigned long cmd;
    if (optional_actions == 0) cmd = 0x5402UL;
    else if (optional_actions == 1) cmd = 0x5403UL;
    else if (optional_actions == 2) cmd = 0x5404UL;
    else return -1;
    return (int)syscall(54, fd, cmd, s);
}

int tcflush(int fd, int queue) {
    return (int)syscall(54, fd, 0x540BUL, (unsigned long)queue);
}

int cfsetospeed(struct bionic_termios *s, uint32_t speed) {
    s->c_cflag = (s->c_cflag & ~0x100FU) | (speed & 0x100FU);
    return 0;
}

int cfsetispeed(struct bionic_termios *s, uint32_t speed) {
    return cfsetospeed(s, speed);
}

void cfmakeraw(struct bionic_termios *s) {
    s->c_iflag &= ~0x5EBU;
    s->c_oflag &= ~0x1U;
    s->c_lflag &= ~0x804BU;
    s->c_cflag &= ~0x130U;
    s->c_cflag |= 0x30U;
    s->c_cc[6] = 1;
    s->c_cc[5] = 0;
}

int __libc_current_sigrtmin(void) {
    return 36;
}

typedef uint32_t (*ucase_fn)(uint32_t c, uint32_t options);
uint32_t u_foldCase_55(uint32_t c, uint32_t options) {
    static ucase_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libicuuc.so", 0);
        if (h) fn = (ucase_fn)dlsym(h, "u_foldCase_51");
    }
    if (fn) return fn(c, options);
    return (c >= 'A' && c <= 'Z') ? (c + 32) : c;
}

int EVP_EncodedLength(size_t *out_len, size_t len) {
    if (!out_len || len > (((size_t)-1) - 2) / 4 * 3) return 0;
    *out_len = ((len + 2) / 3) * 4 + 1;
    return 1;
}

int android_setsocknetwork(uint32_t netId, int fd) {
    (void)netId;
    (void)fd;
    return 0;
}

typedef long (*ssl_ctrl_fn)(void *, int, long, void *);
typedef void (*bio_flags_fn)(void *, int);

static ssl_ctrl_fn get_ssl_sym(const char *lib, const char *name) {
    void *h = dlopen(lib, 0);
    return h ? (ssl_ctrl_fn)dlsym(h, name) : 0;
}

long SSL_session_reused(void *ssl) {
    static ssl_ctrl_fn fn = 0;
    if (!fn) fn = get_ssl_sym("libssl.so", "SSL_ctrl");
    return fn ? fn(ssl, 8, 0, 0) : 0;
}

long SSL_set_tlsext_host_name(void *ssl, const char *name) {
    static ssl_ctrl_fn fn = 0;
    if (!fn) fn = get_ssl_sym("libssl.so", "SSL_ctrl");
    return fn ? fn(ssl, 55, 0, (void *)name) : 0;
}

uint32_t SSL_CTX_set_options(void *ctx, uint32_t op) {
    static ssl_ctrl_fn fn = 0;
    if (!fn) fn = get_ssl_sym("libssl.so", "SSL_CTX_ctrl");
    return fn ? (uint32_t)fn(ctx, 32, (long)op, 0) : 0;
}

long SSL_CTX_set_session_cache_mode(void *ctx, long m) {
    static ssl_ctrl_fn fn = 0;
    if (!fn) fn = get_ssl_sym("libssl.so", "SSL_CTX_ctrl");
    return fn ? fn(ctx, 44, m, 0) : 0;
}

long BIO_get_mem_ptr(void *b, void *pp) {
    static ssl_ctrl_fn fn = 0;
    if (!fn) fn = get_ssl_sym("libcrypto.so", "BIO_ctrl");
    return fn ? fn(b, 115, 0, pp) : 0;
}

void BIO_clear_retry_flags(void *b) {
    static bio_flags_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libcrypto.so", 0);
        if (h) fn = (bio_flags_fn)dlsym(h, "BIO_clear_flags");
    }
    if (fn) fn(b, 0x0F);
}

void BIO_set_retry_read(void *b) {
    static bio_flags_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libcrypto.so", 0);
        if (h) fn = (bio_flags_fn)dlsym(h, "BIO_set_flags");
    }
    if (fn) fn(b, 0x09);
}

void __FD_SET_chk(int fd, void *set, size_t set_size) {
    (void)set_size;
    if (fd >= 0 && fd < 1024 && set) {
        unsigned long *bits = (unsigned long *)set;
        bits[fd / (8 * sizeof(unsigned long))] |= (1UL << (fd % (8 * sizeof(unsigned long))));
    }
}

void __FD_CLR_chk(int fd, void *set, size_t set_size) {
    (void)set_size;
    if (fd >= 0 && fd < 1024 && set) {
        unsigned long *bits = (unsigned long *)set;
        bits[fd / (8 * sizeof(unsigned long))] &= ~(1UL << (fd % (8 * sizeof(unsigned long))));
    }
}

int __FD_ISSET_chk(int fd, const void *set, size_t set_size) {
    (void)set_size;
    if (fd >= 0 && fd < 1024 && set) {
        const unsigned long *bits = (const unsigned long *)set;
        return (bits[fd / (8 * sizeof(unsigned long))] & (1UL << (fd % (8 * sizeof(unsigned long))))) != 0;
    }
    return 0;
}

typedef int (*parcel_ws16_fn)(void *, const uint16_t *, size_t);
int _ZN7android6Parcel13writeString16EPKDsj(void *self, const uint16_t *str, size_t len) {
    static parcel_ws16_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libbinder.so", 0);
        if (h) fn = (parcel_ws16_fn)dlsym(h, "_ZN7android6Parcel13writeString16EPKtj");
    }
    return fn ? fn(self, str, len) : -1;
}

typedef void *(*str16_ctor_fn)(void *, const uint16_t *, size_t);
void *_ZN7android8String16C1EPKDsj(void *self, const uint16_t *str, size_t len) {
    static str16_ctor_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libutils.so", 0);
        if (h) fn = (str16_ctor_fn)dlsym(h, "_ZN7android8String16C1EPKtj");
    }
    return fn ? fn(self, str, len) : self;
}

void *_ZN7android8String16C2EPKDsj(void *self, const uint16_t *str, size_t len) {
    return _ZN7android8String16C1EPKDsj(self, str, len);
}

static uint32_t g_iproducer_desc_stub[4] = {0, 0, 0, 0};
const void *_ZNK7android17IProducerListener22getInterfaceDescriptorEv(const void *self) {
    (void)self;
    return (const void *)&g_iproducer_desc_stub;
}

uint32_t _ZN7android17IProducerListener10descriptorE[4] = {0, 0, 0, 0};
void *_ZN7android17IProducerListenerC2Ev(void *self) { return self; }
void *_ZN7android17IProducerListenerD2Ev(void *self) { return self; }
void _ZN7android11BufferQueue17createBufferQueueEPNS_2spINS_22IGraphicBufferProducerEEEPNS1_INS_22IGraphicBufferConsumerEEERKNS1_INS_19IGraphicBufferAllocEEE(
    void *a, void *b, void *c) {
    (void)a; (void)b; (void)c;
}

int rand_r(unsigned int *seedp) {
    if (!seedp) return 0;
    *seedp = (*seedp * 1103515245U + 12345U) & 0x7fffffffU;
    return (int)*seedp;
}

static void *get_icu_sym(const char *name) {
    static void *h = 0;
    if (!h) h = dlopen("libicuuc.so", 0);
    return h ? dlsym(h, name) : 0;
}

void *ucnv_open_55(const char *name, int *err) {
    typedef void *(*fn_t)(const char *, int *);
    static fn_t fn = 0;
    if (!fn) fn = (fn_t)get_icu_sym("ucnv_open_51");
    return fn ? fn(name, err) : 0;
}

void ucnv_close_55(void *cnv) {
    typedef void (*fn_t)(void *);
    static fn_t fn = 0;
    if (!fn) fn = (fn_t)get_icu_sym("ucnv_close_51");
    if (fn) fn(cnv);
}

void ucnv_convertEx_55(void *a, void *b, char **c, const char *d, const char **e, const char *f,
                       uint16_t *g, uint16_t **h, uint16_t **i, const uint16_t *j,
                       int8_t k, int8_t l, int *m) {
    typedef void (*fn_t)(void *, void *, char **, const char *, const char **, const char *,
                         uint16_t *, uint16_t **, uint16_t **, const uint16_t *, int8_t, int8_t, int *);
    static fn_t fn = 0;
    if (!fn) fn = (fn_t)get_icu_sym("ucnv_convertEx_51");
    if (fn) fn(a, b, c, d, e, f, g, h, i, j, k, l, m);
}

void ucnv_setFromUCallBack_55(void *a, void *b, const void *c, void **d, const void **e, int *f) {
    typedef void (*fn_t)(void *, void *, const void *, void **, const void **, int *);
    static fn_t fn = 0;
    if (!fn) fn = (fn_t)get_icu_sym("ucnv_setFromUCallBack_51");
    if (fn) fn(a, b, c, d, e, f);
}

void ucnv_setToUCallBack_55(void *a, void *b, const void *c, void **d, const void **e, int *f) {
    typedef void (*fn_t)(void *, void *, const void *, void **, const void **, int *);
    static fn_t fn = 0;
    if (!fn) fn = (fn_t)get_icu_sym("ucnv_setToUCallBack_51");
    if (fn) fn(a, b, c, d, e, f);
}

void UCNV_FROM_U_CALLBACK_STOP_55(const void *a, void *b, const uint16_t *c, int32_t d,
                                  int32_t e, int f, int *g) {
    typedef void (*fn_t)(const void *, void *, const uint16_t *, int32_t, int32_t, int, int *);
    static fn_t fn = 0;
    if (!fn) fn = (fn_t)get_icu_sym("UCNV_FROM_U_CALLBACK_STOP_51");
    if (fn) fn(a, b, c, d, e, f, g);
}

void UCNV_TO_U_CALLBACK_STOP_55(const void *a, void *b, const char *c, int32_t d,
                                int e, int *f) {
    typedef void (*fn_t)(const void *, void *, const char *, int32_t, int, int *);
    static fn_t fn = 0;
    if (!fn) fn = (fn_t)get_icu_sym("UCNV_TO_U_CALLBACK_STOP_51");
    if (fn) fn(a, b, c, d, e, f);
}

void _ZN7android9CallStack6updateEii(void *self, int ignoreDepth, int maxDepth) {
    (void)self; (void)ignoreDepth; (void)maxDepth;
}

int _ZN7android18BnProducerListener10onTransactEjRKNS_6ParcelEPS1_j(
    void *self, uint32_t code, const void *data, void *reply, uint32_t flags) {
    (void)self; (void)code; (void)data; (void)reply; (void)flags;
    return -38;
}

int _ZThn8_N7android18BnProducerListener10onTransactEjRKNS_6ParcelEPS1_j(
    void *self, uint32_t code, const void *data, void *reply, uint32_t flags) {
    return _ZN7android18BnProducerListener10onTransactEjRKNS_6ParcelEPS1_j(self, code, data, reply, flags);
}

struct shim_msghdr {
    void *msg_name;
    uint32_t msg_namelen;
    void *msg_iov;
    size_t msg_iovlen;
    void *msg_control;
    size_t msg_controllen;
    int msg_flags;
};

struct shim_cmsghdr {
    size_t cmsg_len;
    int cmsg_level;
    int cmsg_type;
};

struct shim_cmsghdr *__cmsg_nxthdr(struct shim_msghdr *mhdr, struct shim_cmsghdr *cmsg) {
    if (!mhdr || !cmsg) return (struct shim_cmsghdr *)0;
    if (cmsg->cmsg_len < sizeof(struct shim_cmsghdr)) return (struct shim_cmsghdr *)0;
    size_t step = (cmsg->cmsg_len + sizeof(size_t) - 1) & ~(sizeof(size_t) - 1);
    uint8_t *next = (uint8_t *)cmsg + step;
    uint8_t *end = (uint8_t *)mhdr->msg_control + mhdr->msg_controllen;
    if (next + sizeof(struct shim_cmsghdr) > end) return (struct shim_cmsghdr *)0;
    return (struct shim_cmsghdr *)next;
}

int getpagesize(void) {
    return 4096;
}

struct shim_timespec {
    long tv_sec;
    long tv_nsec;
};
extern int clock_gettime(int clk_id, struct shim_timespec *tp);
extern int pthread_mutex_lock_timeout_np(void *mutex, unsigned msecs);
int pthread_mutex_timedlock(void *mutex, const void *abs_timeout) {
    unsigned msecs = 100;
    if (abs_timeout) {
        const struct shim_timespec *ts = (const struct shim_timespec *)abs_timeout;
        struct shim_timespec now;
        if (clock_gettime(0, &now) == 0) {
            long long diff_ms = (long long)(ts->tv_sec - now.tv_sec) * 1000LL +
                                (long long)(ts->tv_nsec - now.tv_nsec) / 1000000LL;
            if (diff_ms <= 0) msecs = 1;
            else if (diff_ms > 60000) msecs = 60000;
            else msecs = (unsigned)diff_ms;
        }
    }
    int r = pthread_mutex_lock_timeout_np(mutex, msecs);
    return (r == 16) ? 110 : r;
}

void *_ZTVN7android18BnProducerListenerE[16] = {0};
void *_ZTTN7android18BnProducerListenerE[8] = {0};

void atrace_async_begin_body(const char *name, int32_t cookie) {
    (void)name;
    (void)cookie;
}
void atrace_async_end_body(const char *name, int32_t cookie) {
    (void)name;
    (void)cookie;
}

int isCustXmlEnable(void) {
    return 0;
}

const char *audioSystemGetParameters(const char *str) {
    (void)str;
    return "";
}

extern long recvfrom(int sockfd, void *buf, size_t len, int flags, void *src_addr, void *addrlen);
long __recvfrom_chk(int sockfd, void *buf, size_t len, size_t buflen, int flags, void *src_addr, void *addrlen) {
    (void)buflen;
    return recvfrom(sockfd, buf, len, flags, src_addr, addrlen);
}

extern int poll(void *fds, unsigned long nfds, int timeout);
int __poll_chk(void *fds, unsigned long nfds, int timeout, size_t fds_size) {
    (void)fds_size;
    return poll(fds, nfds, timeout);
}

extern unsigned int umask(unsigned int mask);
unsigned int __umask_chk(unsigned int mask) {
    return umask(mask);
}

extern void *memset(void *s, int c, size_t n);
extern void *memcpy(void *dest, const void *src, size_t n);
extern size_t strlen(const char *s);
extern int strcmp(const char *s1, const char *s2);
extern char *strstr(const char *haystack, const char *needle);
extern long strtol(const char *nptr, char **endptr, int base);
extern void *malloc(size_t size);
extern void free(void *ptr);

static int shim_cutils_property_get(const char *key, char *val, const char *def) {
    typedef int (*pg_fn)(const char *, char *, const char *);
    static pg_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libcutils.so", 0);
        if (h) fn = (pg_fn)dlsym(h, "property_get");
    }
    if (fn) return fn(key, val, def);
    if (val && def) {
        size_t n = strlen(def);
        if (n > 91) n = 91;
        memcpy(val, def, n);
        val[n] = '\0';
        return (int)n;
    }
    return 0;
}

int property_get_bool(const char *key, int default_value) {
    char buf[92];
    if (!key) return default_value ? 1 : 0;
    int len = shim_cutils_property_get(key, buf, "");
    if (len <= 0) return default_value ? 1 : 0;
    if (strcmp(buf, "0") == 0 || strcmp(buf, "false") == 0 || strcmp(buf, "FALSE") == 0 ||
        strcmp(buf, "n") == 0 || strcmp(buf, "N") == 0 ||
        strcmp(buf, "no") == 0 || strcmp(buf, "NO") == 0 ||
        strcmp(buf, "off") == 0 || strcmp(buf, "OFF") == 0) {
        return 0;
    }
    if (strcmp(buf, "1") == 0 || strcmp(buf, "true") == 0 || strcmp(buf, "TRUE") == 0 ||
        strcmp(buf, "y") == 0 || strcmp(buf, "Y") == 0 ||
        strcmp(buf, "yes") == 0 || strcmp(buf, "YES") == 0 ||
        strcmp(buf, "on") == 0 || strcmp(buf, "ON") == 0) {
        return 1;
    }
    return default_value ? 1 : 0;
}

int32_t property_get_int32(const char *key, int32_t default_value) {
    char buf[92];
    if (!key) return default_value;
    int len = shim_cutils_property_get(key, buf, "");
    if (len <= 0) return default_value;
    char *end = 0;
    long v = strtol(buf, &end, 0);
    if (!end || end == buf || *end != '\0') return default_value;
    return (int32_t)v;
}

int __android_log_bswrite(int32_t tag, const void *payload, size_t len) {
    (void)tag; (void)payload; (void)len;
    return 0;
}

const char _ZN7android16CameraParameters26PIXEL_FORMAT_YUV420SP_NV21E[] = "nv21";
const char _ZN7android16CameraParameters26KEY_CAPTURE_BURST_FILEPATHE[] = "capture-burst-filepath";

typedef int (*gbm_lock_ycbcr_fn)(void *self, const void *handle, int usage, const void *bounds, void *ycbcr);
int _ZN7android19GraphicBufferMapper9lockYCbCrEPK13native_handlejRKNS_4RectEP13android_ycbcr(
    void *self, const void *handle, uint32_t usage, const void *bounds, void *ycbcr) {
    static gbm_lock_ycbcr_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libui.so", 0);
        if (h) fn = (gbm_lock_ycbcr_fn)dlsym(h, "_ZN7android19GraphicBufferMapper9lockYCbCrEPK13native_handleiRKNS_4RectEP13android_ycbcr");
    }
    return fn ? fn(self, handle, (int)usage, bounds, ycbcr) : -1;
}

void *_ZN7android13SensorManager21getInstanceForPackageERKNS_8String16E(const void *pkg) {
    static void *g_sm = 0;
    (void)pkg;
    if (g_sm) return g_sm;
    void *h = dlopen("libgui.so", 0);
    if (!h) return 0;
    typedef void *(*sm_get_instance_fn)(void);
    sm_get_instance_fn fn = (sm_get_instance_fn)dlsym(h, "_ZN7android9SingletonINS_13SensorManagerEE11getInstanceEv");
    if (fn) {
        g_sm = fn();
        if (g_sm) return g_sm;
    }
    void **sinst = (void **)dlsym(h, "_ZN7android9SingletonINS_13SensorManagerEE9sInstanceE");
    if (sinst && *sinst) {
        g_sm = *sinst;
        return g_sm;
    }
    typedef void *(*sm_ctor_fn)(void *);
    sm_ctor_fn ctor = (sm_ctor_fn)dlsym(h, "_ZN7android13SensorManagerC1Ev");
    if (ctor) {
        void *obj = malloc(64);
        if (obj) {
            memset(obj, 0, 64);
            ctor(obj);
            if (sinst) *sinst = obj;
            g_sm = obj;
            return g_sm;
        }
    }
    return 0;
}

typedef void (*sm_create_eq_fn)(void *sret, void *self);
void _ZN7android13SensorManager16createEventQueueENS_7String8Ei(void *sret, void *self, void *name, int mode) {
    static sm_create_eq_fn fn = 0;
    (void)name; (void)mode;
    if (!sret) return;
    *(void **)sret = 0;
    if (!self) return;
    if (!fn) {
        void *h = dlopen("libgui.so", 0);
        if (h) fn = (sm_create_eq_fn)dlsym(h, "_ZN7android13SensorManager16createEventQueueEv");
    }
    if (fn) fn(sret, self);
}

typedef void (*str16_setto_fn)(void *self, const uint16_t *str, size_t len);
void _ZN7android8String165setToEPKDsj(void *self, const uint16_t *str, size_t len) {
    static str16_setto_fn fn = 0;
    if (!fn) {
        void *h = dlopen("libutils.so", 0);
        if (h) fn = (str16_setto_fn)dlsym(h, "_ZN7android8String165setToEPKtj");
    }
    if (fn) fn(self, str, len);
}

typedef void (*as_binder_const_fn)(void *sret, const void *iface);
void _ZN7android10IInterface8asBinderEPKS0_(void *sret, const void *iface) {
    static as_binder_const_fn fn = 0;
    if (!sret) return;
    if (!iface) {
        *(void **)sret = 0;
        return;
    }
    if (!fn) {
        void *h = dlopen("libbinder.so", 0);
        if (h) fn = (as_binder_const_fn)dlsym(h, "_ZNK7android10IInterface8asBinderEv");
    }
    if (fn) fn(sret, iface);
    else *(void **)sret = 0;
}

int _ZN7android7String89removeAllEPKc(void **self, const char *others) {
    typedef int (*str8_setto_fn)(void *self, const char *str, size_t len);
    static str8_setto_fn fn = 0;
    if (!self || !*self || !others || !*others) return 0;
    const char *src = (const char *)(*self);
    const char *first = strstr(src, others);
    if (!first) return 0;
    if (!fn) {
        void *h = dlopen("libutils.so", 0);
        if (h) fn = (str8_setto_fn)dlsym(h, "_ZN7android7String85setToEPKcj");
    }
    if (!fn) return 0;
    size_t slen = strlen(src);
    size_t olen = strlen(others);
    char *buf = (char *)malloc(slen + 1);
    if (!buf) return 0;
    const char *cur = src;
    char *dst = buf;
    const char *hit = first;
    while (hit) {
        size_t chunk = (size_t)(hit - cur);
        if (chunk > 0) {
            memcpy(dst, cur, chunk);
            dst += chunk;
        }
        cur = hit + olen;
        hit = strstr(cur, others);
    }
    size_t rem = strlen(cur);
    if (rem > 0) {
        memcpy(dst, cur, rem);
        dst += rem;
    }
    *dst = '\0';
    fn((void *)self, buf, (size_t)(dst - buf));
    free(buf);
    return 1;
}

void *_ZN7android10BufferItemC1Ev(void *self) {
    typedef void *(*bi_ctor_fn)(void *);
    static bi_ctor_fn fn = 0;
    if (!self) return 0;
    memset(self, 0, 0x58);
    if (!fn) {
        void *h = dlopen("libgui.so", 0);
        if (h) fn = (bi_ctor_fn)dlsym(h, "_ZN7android22IGraphicBufferConsumer10BufferItemC1Ev");
    }
    if (fn) fn(self);
    return self;
}

void *_ZN7android10BufferItemD1Ev(void *self) {
    return self;
}

int _ZN7android12ConsumerBase20setDefaultBufferSizeEjj(void *self, uint32_t w, uint32_t h) {
    typedef int (*fn_t)(void *, uint32_t, uint32_t);
    static fn_t fn = 0;
    if (!fn) {
        void *lib = dlopen("libgui.so", 0);
        if (lib) fn = (fn_t)dlsym(lib, "_ZN7android18BufferItemConsumer20setDefaultBufferSizeEjj");
    }
    return fn ? fn(self, w, h) : -38;
}

int _ZN7android12ConsumerBase22setDefaultBufferFormatEi(void *self, int format) {
    typedef int (*fn_t)(void *, uint32_t);
    static fn_t fn = 0;
    if (!fn) {
        void *lib = dlopen("libgui.so", 0);
        if (lib) fn = (fn_t)dlsym(lib, "_ZN7android18BufferItemConsumer22setDefaultBufferFormatEj");
    }
    return fn ? fn(self, (uint32_t)format) : -38;
}

void *_ZN7android18BufferItemConsumerC1ERKNS_2spINS_22IGraphicBufferConsumerEEEjib(
    void *self, void **sp_cons, uint32_t maxLockedBuffers, int consumerUsage, int controlledByApp) {
    typedef void *(*fn_t)(void *, void **, uint32_t, int, int);
    static fn_t fn = 0;
    if (!fn) {
        void *lib = dlopen("libgui.so", 0);
        if (lib) fn = (fn_t)dlsym(lib, "_ZN7android18BufferItemConsumerC1ERKNS_2spINS_11BufferQueueEEEjib");
    }
    if (!sp_cons || !*sp_cons || !fn) return self;
    void *bq = (uint8_t *)(*sp_cons) - 16;
    return fn(self, &bq, maxLockedBuffers, consumerUsage, controlledByApp);
}

int _ZN7android18BufferItemConsumer13acquireBufferEPNS_10BufferItemExb(
    void *self, void *item, int64_t presentWhen, int waitForFence) {
    typedef int (*fn_t)(void *, void *, int64_t, int);
    static fn_t fn = 0;
    (void)waitForFence;
    if (!fn) {
        void *lib = dlopen("libgui.so", 0);
        if (lib) fn = (fn_t)dlsym(lib, "_ZN7android18BufferItemConsumer13acquireBufferEPNS_22IGraphicBufferConsumer10BufferItemExb");
    }
    return fn ? fn(self, item, presentWhen, waitForFence) : -38;
}

int _ZN7android18BufferItemConsumer13releaseBufferERKNS_10BufferItemERKNS_2spINS_5FenceEEE(
    void *self, const void *item, const void *releaseFence) {
    typedef int (*fn_t)(void *, const void *, const void *);
    static fn_t fn = 0;
    if (!fn) {
        void *lib = dlopen("libgui.so", 0);
        if (lib) fn = (fn_t)dlsym(lib, "_ZN7android18BufferItemConsumer13releaseBufferERKNS_22IGraphicBufferConsumer10BufferItemERKNS_2spINS_5FenceEEE");
    }
    return fn ? fn(self, item, releaseFence) : -38;
}

void *createCam3Device(const void *name, int id) {
    (void)name;
    (void)id;
    return 0;
}
