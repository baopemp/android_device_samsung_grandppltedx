#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <android/log.h>
#include <string>
#include <vector>
#include <optional>
#include <functional>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "mtk_cam_shim", __VA_ARGS__)

extern "C" {

/* 0. Legacy MTK / A6 C shims */
int __xlog_buf_printf(int bufid, const void *xlog_record, ...) {
    (void)bufid; (void)xlog_record;
    return 0;
}

pid_t __pthread_gettid(pthread_t t) {
    return pthread_gettid_np(t);
}

void *createCam3Device(void *a, int b) {
    (void)a; (void)b;
    return nullptr;
}

/* Guard against A6 Thread::run(NULL, ...) triggering A17 libutils fatal assert */
int _ZN7android6Thread3runEPKcij(void *self, const char *name, int32_t priority, size_t stack) {
    typedef int (*fn_t)(void *, const char *, int32_t, size_t);
    static fn_t real_fn = nullptr;
    if (!real_fn) real_fn = (fn_t)dlsym(RTLD_NEXT, "_ZN7android6Thread3runEPKcij");
    return real_fn ? real_fn(self, (name && name[0]) ? name : "mtk_cam_thr", priority, stack) : 0;
}

/* Guard against A6 double pthread_mutex_destroy triggering A17 FORTIFY abort */
int pthread_mutex_destroy(pthread_mutex_t *m) {
    if (!m) return EINVAL;
    typedef int (*fn_t)(pthread_mutex_t *);
    static fn_t real_fn = nullptr;
    if (!real_fn) real_fn = (fn_t)dlsym(RTLD_NEXT, "pthread_mutex_destroy");
    uint32_t *w = (uint32_t *)m;
    if (*w == 0xdead0000u || (*w & 0xffff0000u) == 0xdead0000u) return 0;
    return real_fn ? real_fn(m) : 0;
}

/* 1. CameraParameters constants & String8 path helpers */
extern const char _ZN7android16CameraParameters26PIXEL_FORMAT_YUV420SP_NV21E[];
const char _ZN7android16CameraParameters26PIXEL_FORMAT_YUV420SP_NV21E[] = "nv21";
extern const char _ZN7android16CameraParameters26KEY_CAPTURE_BURST_FILEPATHE[];
const char _ZN7android16CameraParameters26KEY_CAPTURE_BURST_FILEPATHE[] = "capture-burst-filepath";

/* 2. CallStack (debug backtrace no-ops) */
void _ZN7android9CallStackC1Ev(void *self) { if (self) memset(self, 0, 32); }
void _ZN7android9CallStackD1Ev(void *self) { (void)self; }
void _ZN7android9CallStack6updateEii(void *self, int ignoreDepth, int maxDepth) {
    (void)self; (void)ignoreDepth; (void)maxDepth;
}
void _ZNK7android9CallStack3logEPKc19android_LogPriorityS2_(
    const void *self, const char *logtag, int priority, const char *prefix) {
    (void)self; (void)logtag; (void)priority; (void)prefix;
}

/* 3. PropertyMap (minimal key-value store; String8 has const char *mString at offset 0) */
struct PropEntry {
    std::string k;
    std::string v;
};
struct PropMapImpl {
    std::vector<PropEntry> items;
};
static inline const char *s8_cstr(const void *s8) {
    if (!s8) return "";
    const char *p = *(const char *const *)s8;
    return p ? p : "";
}
typedef void (*s8_setTo_fn)(void *, const char *);
static void s8_set(void *s8, const char *val) {
    static s8_setTo_fn fn = NULL;
    if (!fn) fn = (s8_setTo_fn)dlsym(RTLD_DEFAULT, "_ZN7android7String85setToEPKc");
    if (fn) fn(s8, val);
}
typedef void (*s8_ctor_cstr_fn)(void *, const char *);
void _ZN7android7String811setPathNameEPKc(void *self, const char *name) {
    s8_set(self, name ? name : "");
}
void _ZNK7android7String811getBasePathEv(void *sret, const void *self) {
    static s8_ctor_cstr_fn c8 = NULL;
    if (!c8) c8 = (s8_ctor_cstr_fn)dlsym(RTLD_DEFAULT, "_ZN7android7String8C1EPKc");
    std::string p(s8_cstr(self));
    size_t dot = p.rfind('.');
    size_t slash = p.rfind('/');
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
        p = p.substr(0, dot);
    }
    if (c8 && sret) c8(sret, p.c_str());
}
void _ZN7android11PropertyMapC1Ev(void *self) {
    *(PropMapImpl **)self = new PropMapImpl();
}
void _ZN7android11PropertyMapD1Ev(void *self) {
    PropMapImpl *m = *(PropMapImpl **)self;
    delete m;
    *(PropMapImpl **)self = nullptr;
}
void _ZN7android11PropertyMap5clearEv(void *self) {
    PropMapImpl *m = *(PropMapImpl **)self;
    if (m) m->items.clear();
}
void _ZN7android11PropertyMap11addPropertyERKNS_7String8ES3_(void *self, const void *k, const void *v) {
    PropMapImpl *m = *(PropMapImpl **)self;
    if (!m) return;
    std::string ks(s8_cstr(k)), vs(s8_cstr(v));
    for (auto &e : m->items) {
        if (e.k == ks) { e.v = vs; return; }
    }
    m->items.push_back({ks, vs});
}
bool _ZNK7android11PropertyMap11hasPropertyERKNS_7String8E(const void *self, const void *k) {
    PropMapImpl *m = *(PropMapImpl *const *)self;
    if (!m) return false;
    const char *ks = s8_cstr(k);
    for (auto &e : m->items) if (e.k == ks) return true;
    return false;
}
bool _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERS1_(const void *self, const void *k, void *out) {
    PropMapImpl *m = *(PropMapImpl *const *)self;
    if (!m) return false;
    const char *ks = s8_cstr(k);
    for (auto &e : m->items) {
        if (e.k == ks) { s8_set(out, e.v.c_str()); return true; }
    }
    return false;
}
bool _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERb(const void *self, const void *k, bool *out) {
    PropMapImpl *m = *(PropMapImpl *const *)self;
    if (!m) return false;
    const char *ks = s8_cstr(k);
    for (auto &e : m->items) {
        if (e.k == ks) { *out = (e.v == "1" || e.v == "true"); return true; }
    }
    return false;
}
bool _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERi(const void *self, const void *k, int32_t *out) {
    PropMapImpl *m = *(PropMapImpl *const *)self;
    if (!m) return false;
    const char *ks = s8_cstr(k);
    for (auto &e : m->items) {
        if (e.k == ks) { *out = (int32_t)strtol(e.v.c_str(), nullptr, 0); return true; }
    }
    return false;
}
bool _ZNK7android11PropertyMap14tryGetPropertyERKNS_7String8ERf(const void *self, const void *k, float *out) {
    PropMapImpl *m = *(PropMapImpl *const *)self;
    if (!m) return false;
    const char *ks = s8_cstr(k);
    for (auto &e : m->items) {
        if (e.k == ks) { *out = strtof(e.v.c_str(), nullptr); return true; }
    }
    return false;
}

/* 4. SensorManager stubs (sensorservice is on /dev/binder, not /dev/vndbinder) */
static uint8_t g_dummy_sensor_mgr[256];
void *_ZN7android13SensorManager22getInstanceForPackageERKNS_8String16E(const void *pkg) {
    (void)pkg;
    return g_dummy_sensor_mgr;
}
void *_ZN7android13SensorManager16getDefaultSensorEi(void *self, int type) {
    (void)self; (void)type;
    return nullptr;
}
ssize_t _ZNK7android13SensorManager13getSensorListEPPKPKNS_6SensorE(const void *self, const void *const **list) {
    (void)self;
    if (list) *list = nullptr;
    return 0;
}
void _ZN7android13SensorManager16createEventQueueENS_7String8Ei(void *sret, void *self, void *pkg8, int mode) {
    (void)self; (void)pkg8; (void)mode;
    if (sret) *(void **)sret = nullptr;
}
bool _ZN17SensorListenerImp9isSupportEv(void *self) { (void)self; return false; }
bool _ZN17SensorListenerImp4initEv(void *self) { (void)self; return false; }
bool _ZN17SensorListenerImp12enableSensorEN14SensorListener14SensorTypeEnumEj(void *self, int t, unsigned int ms) {
    (void)self; (void)t; (void)ms; return false;
}

/* 5. GraphicBuffer / GraphicBufferMapper ABI bridges */
typedef int (*gbm_unlock_a17_fn)(void *, const void *, int *);
int _ZN7android19GraphicBufferMapper6unlockEPK13native_handle(void *self, const void *handle) {
    static gbm_unlock_a17_fn fn = nullptr;
    if (!fn) fn = (gbm_unlock_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android19GraphicBufferMapper6unlockEPK13native_handlePNS_4base14unique_fd_implINS4_13DefaultCloserEEE");
    if (!fn) return 0;
    int fence = -1;
    int rc = fn(self, handle, &fence);
    if (fence >= 0) close(fence);
    return rc;
}

typedef int (*gb_lock_a17_fn)(void *, uint32_t, void **, int32_t *, int32_t *);
int _ZN7android13GraphicBuffer4lockEjPPv(void *self, uint32_t usage, void **vaddr) {
    static gb_lock_a17_fn fn = nullptr;
    if (!fn) fn = (gb_lock_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android13GraphicBuffer4lockEjPPvPiS3_");
    return fn ? fn(self, usage, vaddr, nullptr, nullptr) : -ENOSYS;
}

typedef void (*gb_ctor4_a17_fn)(void *, uint32_t, uint32_t, int32_t, uint32_t, std::string);
void _ZN7android13GraphicBufferC1Ejjij(void *self, uint32_t w, uint32_t h, int32_t fmt, uint32_t usage) {
    static gb_ctor4_a17_fn fn = nullptr;
    if (!fn) fn = (gb_ctor4_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android13GraphicBufferC1EjjijNSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE");
    if (fn) fn(self, w, h, fmt, usage, std::string("mtk_cam"));
}

typedef void (*gb_ctor7_a17_fn)(void *, uint32_t, uint32_t, int32_t, uint32_t, uint32_t, uint32_t, void *, bool);
void _ZN7android13GraphicBufferC1EjjijjP13native_handleb(
    void *self, uint32_t w, uint32_t h, int32_t fmt, uint32_t usage, uint32_t stride, void *handle, bool keepOwnership) {
    static gb_ctor7_a17_fn fn = nullptr;
    if (!fn) fn = (gb_ctor7_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android13GraphicBufferC1EjjijjjP13native_handleb");
    if (fn) fn(self, w, h, fmt, 1, usage, stride, handle, keepOwnership);
}

/* ANativeWindowBuffer layout: common(32B), width(32), height(36), stride(40), format(44), usage(48), reserved[2](52..59), handle(60) */
void _ZN7android13GraphicBufferC1EP19ANativeWindowBufferb(void *self, const uint32_t *anwb, bool keepOwnership) {
    if (!anwb) return;
    uint32_t w = anwb[8], h = anwb[9], stride = anwb[10];
    int32_t fmt = (int32_t)anwb[11];
    uint32_t usage = anwb[12];
    void *handle = (void *)(uintptr_t)anwb[15];
    _ZN7android13GraphicBufferC1EjjijjP13native_handleb(self, w, h, fmt, usage, stride, handle, keepOwnership);
}

/* 6. BufferQueue / BufferItemConsumer / Surface ABI bridges */
typedef void (*bq_create_a17_fn)(void *, void *, bool);
void _ZN7android11BufferQueue17createBufferQueueEPNS_2spINS_22IGraphicBufferProducerEEEPNS1_INS_22IGraphicBufferConsumerEEERKNS1_INS_19IGraphicBufferAllocEEE(
    void *outP, void *outC, const void *alloc) {
    (void)alloc;
    static bq_create_a17_fn fn = nullptr;
    if (!fn) fn = (bq_create_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android11BufferQueue17createBufferQueueEPNS_2spINS_22IGraphicBufferProducerEEEPNS1_INS_22IGraphicBufferConsumerEEEb");
    if (fn) fn(outP, outC, false);
}

typedef void (*bic_ctor_a17_fn)(void *, const void *, uint64_t, int, bool);
void _ZN7android18BufferItemConsumerC1ERKNS_2spINS_22IGraphicBufferConsumerEEEjib(
    void *self, const void *consumer, uint32_t usage, int bufCnt, bool controlledByApp) {
    static bic_ctor_a17_fn fn = nullptr;
    if (!fn) fn = (bic_ctor_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android18BufferItemConsumerC1ERKNS_2spINS_22IGraphicBufferConsumerEEEyib");
    if (fn) fn(self, consumer, (uint64_t)usage, bufCnt, controlledByApp);
}

typedef void (*cb_setname_fn)(void *, const void *);
void _ZN7android18BufferItemConsumer7setNameERKNS_7String8E(void *self, const void *name) {
    static cb_setname_fn fn = nullptr;
    if (!fn) fn = (cb_setname_fn)dlsym(RTLD_DEFAULT, "_ZN7android12ConsumerBase7setNameERKNS_7String8E");
    if (fn) fn(self, name);
}

typedef int (*bic_acq_a17_fn)(void *, void *, int64_t, bool, std::optional<std::function<void(const void *)>>);
int _ZN7android18BufferItemConsumer13acquireBufferEPNS_10BufferItemExb(void *self, void *item, int64_t presentWhen, bool waitForFence) {
    static bic_acq_a17_fn fn = nullptr;
    if (!fn) fn = (bic_acq_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android18BufferItemConsumer13acquireBufferEPNS_10BufferItemExbNSt3__18optionalINS3_8functionIFvRKNS_2spINS_13GraphicBufferEEEEEEEE");
    return fn ? fn(self, item, presentWhen, waitForFence, std::nullopt) : -ENOSYS;
}

typedef int (*bic_rel_a17_fn)(void *, const void *, const void *, std::optional<std::function<void(const void *)>>);
int _ZN7android18BufferItemConsumer13releaseBufferERKNS_10BufferItemERKNS_2spINS_5FenceEEE(void *self, const void *item, const void *fence) {
    static bic_rel_a17_fn fn = nullptr;
    if (!fn) fn = (bic_rel_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android18BufferItemConsumer13releaseBufferERKNS_10BufferItemERKNS_2spINS_5FenceEEENSt3__18optionalINS9_8functionIFvRKNS4_INS_13GraphicBufferEEEEEEEE");
    return fn ? fn(self, item, fence, std::nullopt) : -ENOSYS;
}

typedef void (*surf_ctor_a17_fn)(void *, const void *, bool, const void *);
void _ZN7android7SurfaceC1ERKNS_2spINS_22IGraphicBufferProducerEEEb(void *self, const void *producer, bool controlledByApp) {
    static surf_ctor_a17_fn fn = nullptr;
    if (!fn) fn = (surf_ctor_a17_fn)dlsym(RTLD_DEFAULT, "_ZN7android7SurfaceC1ERKNS_2spINS_22IGraphicBufferProducerEEEbRKNS1_INS_7IBinderEEE");
    void *nullBinder = nullptr;
    if (fn) fn(self, producer, controlledByApp, &nullBinder);
}

typedef void (*refbase_inc_fn)(const void *, const void *);
void _ZNK7android7RefBase22incStrongRequireStrongEPKv(const void *self, const void *id) {
    static refbase_inc_fn fn = nullptr;
    if (!fn) fn = (refbase_inc_fn)dlsym(RTLD_DEFAULT, "_ZNK7android7RefBase9incStrongEPKv");
    if (fn) fn(self, id);
}

void _ZN7android5FenceD1Ev(void *self) { (void)self; }
void _ZN7android21SurfaceComposerClient17getBuiltInDisplayEi(void *sret, int id) {
    (void)id;
    if (sret) *(void **)sret = nullptr;
}
int _ZN7android21SurfaceComposerClient14getDisplayInfoERKNS_2spINS_7IBinderEEEPNS_11DisplayInfoE(const void *d, void *info) {
    (void)d;
    if (info) memset(info, 0, 64);
    return -ENOSYS;
}

} /* extern "C" */
