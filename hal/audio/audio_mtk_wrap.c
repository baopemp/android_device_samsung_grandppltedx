#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <android/log.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "audio_mtk_wrap", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "audio_mtk_wrap", __VA_ARGS__)

typedef struct hw_module_t hw_module_t;
typedef struct hw_device_t {
    uint32_t tag;
    uint32_t version;
    hw_module_t *module;
    uint32_t reserved[12];
    int (*close)(struct hw_device_t *device);
} hw_device_t;

typedef struct hw_module_methods_t {
    int (*open)(const hw_module_t *module, const char *id, hw_device_t **device);
} hw_module_methods_t;

struct hw_module_t {
    uint32_t tag;
    uint16_t module_api_version;
    uint16_t hal_api_version;
    const char *id;
    const char *name;
    const char *author;
    hw_module_methods_t *methods;
    void *dso;
    uint32_t reserved[32 - 7];
};

typedef struct wrap_stream {
    uint32_t words[64]; /* 0x00..0xfc zero-padded A17 audio_stream_{out,in} */
    uint32_t *mtk;      /* real MTK audio_stream_{out,in}* */
} wrap_stream_t;

typedef struct mtk_wrap_dev {
    uint32_t words[64];
    uint32_t *mtk;
} mtk_wrap_dev_t;

typedef int (*fn0_t)(void *);
typedef uint32_t (*fnu0_t)(void *);
typedef size_t (*fnsz0_t)(void *);
typedef int (*fn1_t)(void *, uintptr_t);
typedef int (*fn1f_t)(void *, float);
typedef int (*fn2f_t)(void *, float, float);
typedef int (*fn2_t)(void *, uintptr_t, uintptr_t);
typedef ssize_t (*fnrw_t)(void *, uintptr_t, size_t);
typedef char *(*fn1s_t)(void *, const char *);
typedef size_t (*fn1sz_t)(void *, const void *);
typedef int (*fn5_t)(void *, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef int (*fn6_t)(void *, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
typedef int (*fn7_t)(void *, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);

#define S_FN(s, off, type) ((type)(((wrap_stream_t *)(s))->mtk[(off) / 4]))
#define S_SELF(s) ((void *)(((wrap_stream_t *)(s))->mtk))

/* Common audio_stream methods (0x00..0x34) */
static uint32_t ws_get_sr(void *s) {
    uint32_t sr = S_FN(s, 0x00, fnu0_t)(S_SELF(s));
    return sr ? sr : 48000u;
}
static int ws_set_sr(void *s, uintptr_t r) { return S_FN(s, 0x04, fn1_t)(S_SELF(s), r); }
static size_t ws_get_bs(void *s) {
    size_t sz = S_FN(s, 0x08, fnsz0_t)(S_SELF(s));
    return sz ? sz : 4096u;
}
static uint32_t ws_get_ch(void *s) { return S_FN(s, 0x0c, fnu0_t)(S_SELF(s)); }
static uint32_t ws_get_fmt(void *s) { return S_FN(s, 0x10, fnu0_t)(S_SELF(s)); }
static int ws_set_fmt(void *s, uintptr_t f) { return S_FN(s, 0x14, fn1_t)(S_SELF(s), f); }
static int ws_standby(void *s) { return S_FN(s, 0x18, fn0_t)(S_SELF(s)); }
static int ws_dump(void *s, uintptr_t fd) { return S_FN(s, 0x1c, fn1_t)(S_SELF(s), fd); }
static uint32_t ws_get_dev(void *s) { return S_FN(s, 0x20, fnu0_t)(S_SELF(s)); }
static int ws_set_dev(void *s, uintptr_t d) { return S_FN(s, 0x24, fn1_t)(S_SELF(s), d); }
static void *g_mtk_dl = NULL;
static hw_module_t *g_mtk_hmi = NULL;

typedef void *(*fm_get_inst_t)(void);
typedef int (*fm_get_enable_t)(void *);
typedef int (*fm_set_direct_t)(void *, int, int);

static void disable_fm_direct_loopback(void) {
    if (!g_mtk_dl) return;
    fm_get_inst_t get_inst = (fm_get_inst_t)dlsym(g_mtk_dl, "_ZN7android21AudioALSAFMController11getInstanceEv");
    fm_get_enable_t get_en = (fm_get_enable_t)dlsym(g_mtk_dl, "_ZN7android21AudioALSAFMController11getFmEnableEv");
    fm_set_direct_t set_direct = (fm_set_direct_t)dlsym(g_mtk_dl, "_ZN7android21AudioALSAFMController21setFmDirectConnectionEbb");
    if (get_inst && set_direct) {
        void *ctrl = get_inst();
        if (ctrl && (!get_en || get_en(ctrl))) {
            int drc = set_direct(ctrl, 0, 1);
            LOGI("FM direct hardware loopback disabled: rc=%d", drc);
        }
    }
}

static int ws_set_params(void *s, uintptr_t kv) {
    int rc = S_FN(s, 0x28, fn1_t)(S_SELF(s), kv);
    if (kv && strstr((const char *)kv, "input_source=1998")) {
        disable_fm_direct_loopback();
    }
    return rc;
}
static char *ws_get_params(void *s, const char *k) { return S_FN(s, 0x2c, fn1s_t)(S_SELF(s), k); }
static int ws_add_fx(void *s, uintptr_t fx) { return S_FN(s, 0x30, fn1_t)(S_SELF(s), fx); }
static int ws_rem_fx(void *s, uintptr_t fx) { return S_FN(s, 0x34, fn1_t)(S_SELF(s), fx); }

/* audio_stream_out methods (0x38..0x60) */
static uint32_t wo_get_lat(void *s) { return S_FN(s, 0x38, fnu0_t)(S_SELF(s)); }
static int wo_set_vol(void *s, float l, float r) { return S_FN(s, 0x3c, fn2f_t)(S_SELF(s), l, r); }
static ssize_t wo_write(void *s, uintptr_t b, size_t n) { return S_FN(s, 0x40, fnrw_t)(S_SELF(s), b, n); }
static int wo_get_rpos(void *s, uintptr_t f) { return S_FN(s, 0x44, fn1_t)(S_SELF(s), f); }
static int wo_get_nwts(void *s, uintptr_t t) { return S_FN(s, 0x48, fn1_t)(S_SELF(s), t); }
static int wo_set_cb(void *s, uintptr_t cb, uintptr_t c) { return S_FN(s, 0x4c, fn2_t)(S_SELF(s), cb, c); }
static int wo_pause(void *s) { return S_FN(s, 0x50, fn0_t)(S_SELF(s)); }
static int wo_resume(void *s) { return S_FN(s, 0x54, fn0_t)(S_SELF(s)); }
static int wo_drain(void *s, uintptr_t t) { return S_FN(s, 0x58, fn1_t)(S_SELF(s), t); }
static int wo_flush(void *s) { return S_FN(s, 0x5c, fn0_t)(S_SELF(s)); }
static int wo_get_ppos(void *s, uintptr_t f, uintptr_t t) { return S_FN(s, 0x60, fn2_t)(S_SELF(s), f, t); }

/* audio_stream_in methods (0x38..0x40; A6.0 HAL 2.0 has no get_capture_position at 0x44) */
static int wi_set_gain(void *s, float g) { return S_FN(s, 0x38, fn1f_t)(S_SELF(s), g); }
static ssize_t wi_read(void *s, uintptr_t b, size_t n) { return S_FN(s, 0x3c, fnrw_t)(S_SELF(s), b, n); }
static uint32_t wi_frames_lost(void *s) { return S_FN(s, 0x40, fnu0_t)(S_SELF(s)); }

static void fill_common_stream(wrap_stream_t *ws, uint32_t *m) {
    ws->mtk = m;
    if (m[0x00 / 4]) ws->words[0x00 / 4] = (uint32_t)(uintptr_t)ws_get_sr;
    if (m[0x04 / 4]) ws->words[0x04 / 4] = (uint32_t)(uintptr_t)ws_set_sr;
    if (m[0x08 / 4]) ws->words[0x08 / 4] = (uint32_t)(uintptr_t)ws_get_bs;
    if (m[0x0c / 4]) ws->words[0x0c / 4] = (uint32_t)(uintptr_t)ws_get_ch;
    if (m[0x10 / 4]) ws->words[0x10 / 4] = (uint32_t)(uintptr_t)ws_get_fmt;
    if (m[0x14 / 4]) ws->words[0x14 / 4] = (uint32_t)(uintptr_t)ws_set_fmt;
    if (m[0x18 / 4]) ws->words[0x18 / 4] = (uint32_t)(uintptr_t)ws_standby;
    if (m[0x1c / 4]) ws->words[0x1c / 4] = (uint32_t)(uintptr_t)ws_dump;
    if (m[0x20 / 4]) ws->words[0x20 / 4] = (uint32_t)(uintptr_t)ws_get_dev;
    if (m[0x24 / 4]) ws->words[0x24 / 4] = (uint32_t)(uintptr_t)ws_set_dev;
    if (m[0x28 / 4]) ws->words[0x28 / 4] = (uint32_t)(uintptr_t)ws_set_params;
    if (m[0x2c / 4]) ws->words[0x2c / 4] = (uint32_t)(uintptr_t)ws_get_params;
    if (m[0x30 / 4]) ws->words[0x30 / 4] = (uint32_t)(uintptr_t)ws_add_fx;
    if (m[0x34 / 4]) ws->words[0x34 / 4] = (uint32_t)(uintptr_t)ws_rem_fx;
}

#define MTK_FN(dev, off, type) ((type)(((mtk_wrap_dev_t *)(dev))->mtk[(off) / 4]))
#define MTK_SELF(dev) ((void *)(((mtk_wrap_dev_t *)(dev))->mtk))

static int w_close(hw_device_t *dev) {
    mtk_wrap_dev_t *w = (mtk_wrap_dev_t *)dev;
    int rc = 0;
    if (w->mtk && w->mtk[0x3c / 4]) rc = ((fn0_t)w->mtk[0x3c / 4])(w->mtk);
    free(w);
    return rc;
}

static int w_init_check(void *d) { return MTK_FN(d, 0x44, fn0_t)(MTK_SELF(d)); }
static int w_set_voice_vol(void *d, float v) { return MTK_FN(d, 0x48, fn1f_t)(MTK_SELF(d), v); }
static int w_set_master_vol(void *d, float v) { return MTK_FN(d, 0x4c, fn1f_t)(MTK_SELF(d), v); }
static int w_get_master_vol(void *d, float *v) { return MTK_FN(d, 0x50, fn1_t)(MTK_SELF(d), (uintptr_t)v); }
static int w_set_mode(void *d, uintptr_t m) { return MTK_FN(d, 0x54, fn1_t)(MTK_SELF(d), m); }
static int w_set_mic_mute(void *d, uintptr_t s) { return MTK_FN(d, 0x58, fn1_t)(MTK_SELF(d), s); }
static int w_get_mic_mute(void *d, uintptr_t s) { return MTK_FN(d, 0x5c, fn1_t)(MTK_SELF(d), s); }
static int w_set_params(void *d, uintptr_t kv) { return MTK_FN(d, 0x60, fn1_t)(MTK_SELF(d), kv); }
static char *w_get_params(void *d, const char *k) { return MTK_FN(d, 0x64, fn1s_t)(MTK_SELF(d), k); }
static size_t w_get_in_buf_sz(void *d, const void *cfg) { return MTK_FN(d, 0x68, fn1sz_t)(MTK_SELF(d), cfg); }

static int w_open_out(void *d, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t e, uintptr_t f, uintptr_t g) {
    void *real_out = NULL;
    int rc = MTK_FN(d, 0x6c, fn6_t)(MTK_SELF(d), a, b, c, e, (uintptr_t)&real_out, g);
    if (rc != 0 || !real_out) return rc ? rc : -EINVAL;
    wrap_stream_t *ws = (wrap_stream_t *)calloc(1, sizeof(wrap_stream_t));
    if (!ws) return -ENOMEM;
    uint32_t *m = (uint32_t *)real_out;
    fill_common_stream(ws, m);
    if (m[0x38 / 4]) ws->words[0x38 / 4] = (uint32_t)(uintptr_t)wo_get_lat;
    if (m[0x3c / 4]) ws->words[0x3c / 4] = (uint32_t)(uintptr_t)wo_set_vol;
    if (m[0x40 / 4]) ws->words[0x40 / 4] = (uint32_t)(uintptr_t)wo_write;
    if (m[0x44 / 4]) ws->words[0x44 / 4] = (uint32_t)(uintptr_t)wo_get_rpos;
    if (m[0x48 / 4]) ws->words[0x48 / 4] = (uint32_t)(uintptr_t)wo_get_nwts;
    if (m[0x4c / 4]) ws->words[0x4c / 4] = (uint32_t)(uintptr_t)wo_set_cb;
    if (m[0x50 / 4]) ws->words[0x50 / 4] = (uint32_t)(uintptr_t)wo_pause;
    if (m[0x54 / 4]) ws->words[0x54 / 4] = (uint32_t)(uintptr_t)wo_resume;
    if (m[0x58 / 4]) ws->words[0x58 / 4] = (uint32_t)(uintptr_t)wo_drain;
    if (m[0x5c / 4]) ws->words[0x5c / 4] = (uint32_t)(uintptr_t)wo_flush;
    if (m[0x60 / 4]) ws->words[0x60 / 4] = (uint32_t)(uintptr_t)wo_get_ppos;
    *(void **)f = ws;
    LOGI("open_output_stream OK real=%p wrap=%p", real_out, ws);
    return 0;
}

static int w_close_out(void *d, uintptr_t s) {
    wrap_stream_t *ws = (wrap_stream_t *)s;
    if (!ws) return 0;
    int rc = MTK_FN(d, 0x70, fn1_t)(MTK_SELF(d), (uintptr_t)ws->mtk);
    free(ws);
    return rc;
}

static int w_open_in(void *d, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t e, uintptr_t f, uintptr_t g, uintptr_t h) {
    void *real_in = NULL;
    int rc = MTK_FN(d, 0x74, fn7_t)(MTK_SELF(d), a, b, c, (uintptr_t)&real_in, f, g, h);
    if (rc != 0 || !real_in) return rc ? rc : -EINVAL;
    wrap_stream_t *ws = (wrap_stream_t *)calloc(1, sizeof(wrap_stream_t));
    if (!ws) return -ENOMEM;
    uint32_t *m = (uint32_t *)real_in;
    fill_common_stream(ws, m);
    if (m[0x38 / 4]) ws->words[0x38 / 4] = (uint32_t)(uintptr_t)wi_set_gain;
    if (m[0x3c / 4]) ws->words[0x3c / 4] = (uint32_t)(uintptr_t)wi_read;
    if (m[0x40 / 4]) ws->words[0x40 / 4] = (uint32_t)(uintptr_t)wi_frames_lost;
    *(void **)e = ws;
    LOGI("open_input_stream OK real=%p wrap=%p sr=%u ch=0x%x fmt=0x%x bs=%zu",
         real_in, ws, ws_get_sr(ws), ws_get_ch(ws), ws_get_fmt(ws), ws_get_bs(ws));
    return 0;
}

static int w_close_in(void *d, uintptr_t s) {
    wrap_stream_t *ws = (wrap_stream_t *)s;
    if (!ws) return 0;
    int rc = MTK_FN(d, 0x78, fn1_t)(MTK_SELF(d), (uintptr_t)ws->mtk);
    free(ws);
    return rc;
}

static int w_dump(void *d, uintptr_t fd) { return MTK_FN(d, 0x7c, fn1_t)(MTK_SELF(d), fd); }
static int w_create_patch(void *d, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t e, uintptr_t f) {
    int rc = MTK_FN(d, 0x88, fn5_t)(MTK_SELF(d), a, b, c, e, f);
    if (rc == 0) {
        disable_fm_direct_loopback();
    }
    return rc;
}
static int w_release_patch(void *d, uintptr_t h) { return MTK_FN(d, 0x8c, fn1_t)(MTK_SELF(d), h); }
static int w_get_port(void *d, uintptr_t p) { return MTK_FN(d, 0x90, fn1_t)(MTK_SELF(d), p); }
static int w_set_port_cfg(void *d, uintptr_t c) { return MTK_FN(d, 0x94, fn1_t)(MTK_SELF(d), c); }

static int wrap_open(const hw_module_t *module, const char *id, hw_device_t **device) {
    if (!g_mtk_dl) {
        g_mtk_dl = dlopen("/vendor/lib/hw/audio.primary.mt6737t.so", RTLD_NOW);
        if (!g_mtk_dl) {
            LOGE("dlopen mtk audio failed: %s", dlerror());
            return -EINVAL;
        }
        g_mtk_hmi = (hw_module_t *)dlsym(g_mtk_dl, "HMI");
        if (!g_mtk_hmi || !g_mtk_hmi->methods || !g_mtk_hmi->methods->open) {
            LOGE("missing HMI in audio.primary.mt6737t.so");
            return -EINVAL;
        }
    }
    hw_device_t *real_dev = NULL;
    int rc = g_mtk_hmi->methods->open(g_mtk_hmi, id, &real_dev);
    if (rc != 0 || !real_dev) {
        LOGE("mtk audio open failed: rc=%d", rc);
        return rc ? rc : -EINVAL;
    }
    mtk_wrap_dev_t *w = (mtk_wrap_dev_t *)calloc(1, sizeof(mtk_wrap_dev_t));
    if (!w) return -ENOMEM;
    w->mtk = (uint32_t *)real_dev;
    memcpy(w->words, real_dev, 0x40);
    w->words[0x08 / 4] = (uint32_t)(uintptr_t)module;
    w->words[0x3c / 4] = (uint32_t)(uintptr_t)w_close;
    w->words[0x40 / 4] = 0;
    w->words[0x44 / 4] = (uint32_t)(uintptr_t)w_init_check;
    w->words[0x48 / 4] = (uint32_t)(uintptr_t)w_set_voice_vol;
    w->words[0x4c / 4] = (uint32_t)(uintptr_t)w_set_master_vol;
    w->words[0x50 / 4] = (uint32_t)(uintptr_t)w_get_master_vol;
    w->words[0x54 / 4] = (uint32_t)(uintptr_t)w_set_mode;
    w->words[0x58 / 4] = (uint32_t)(uintptr_t)w_set_mic_mute;
    w->words[0x5c / 4] = (uint32_t)(uintptr_t)w_get_mic_mute;
    w->words[0x60 / 4] = (uint32_t)(uintptr_t)w_set_params;
    w->words[0x64 / 4] = (uint32_t)(uintptr_t)w_get_params;
    w->words[0x68 / 4] = (uint32_t)(uintptr_t)w_get_in_buf_sz;
    w->words[0x6c / 4] = (uint32_t)(uintptr_t)w_open_out;
    w->words[0x70 / 4] = (uint32_t)(uintptr_t)w_close_out;
    w->words[0x74 / 4] = (uint32_t)(uintptr_t)w_open_in;
    w->words[0x78 / 4] = (uint32_t)(uintptr_t)w_close_in;
    w->words[0x7c / 4] = (uint32_t)(uintptr_t)w_dump;
    w->words[0x84 / 4] = 0;
    w->words[0x88 / 4] = 0;
    w->words[0x8c / 4] = w->mtk[0x88 / 4] ? (uint32_t)(uintptr_t)w_create_patch : 0;
    w->words[0x90 / 4] = w->mtk[0x8c / 4] ? (uint32_t)(uintptr_t)w_release_patch : 0;
    w->words[0x94 / 4] = w->mtk[0x90 / 4] ? (uint32_t)(uintptr_t)w_get_port : 0;
    w->words[0x98 / 4] = w->mtk[0x94 / 4] ? (uint32_t)(uintptr_t)w_set_port_cfg : 0;
    LOGI("MTK audio wrapped cleanly: version=0x%x real=%p", w->words[1], real_dev);
    *device = (hw_device_t *)w;
    return 0;
}

static hw_module_methods_t wrap_methods = { .open = wrap_open };

hw_module_t HMI = {
    .tag = 0x48574d54,
    .module_api_version = 0x0100,
    .hal_api_version = 0x0000,
    .id = "audio",
    .name = "MT6737T Native Audio HAL Wrapper",
    .author = "grandppltedx",
    .methods = &wrap_methods,
};