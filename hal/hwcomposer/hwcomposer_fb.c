#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#include <android/log.h>
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#endif

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "hwcomposer_fb", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "hwcomposer_fb", __VA_ARGS__)

#define HWC_FRAMEBUFFER 0
#define HWC_OVERLAY 1
#define HWC_FRAMEBUFFER_TARGET 3
#define HWC_BLENDING_NONE 0x0100
#define HWC_BLENDING_PREMULT 0x0105
#define HWC_BLENDING_COVERAGE 0x0405

typedef struct hw_module_t {
    uint32_t tag;
    uint16_t module_api_version;
    uint16_t hal_api_version;
    const char *id;
    const char *name;
    const char *author;
    struct hw_module_methods_t *methods;
    void *dso;
    uint32_t reserved[32 - 7];
} hw_module_t;

typedef struct hw_device_t {
    uint32_t tag;
    uint32_t version;
    struct hw_module_t *module;
    uint32_t reserved[12];
    int (*close)(struct hw_device_t *device);
} hw_device_t;

typedef struct hw_module_methods_t {
    int (*open)(const struct hw_module_t *module, const char *id, struct hw_device_t **device);
} hw_module_methods_t;

typedef struct native_handle {
    int version;
    int numFds;
    int numInts;
    int data[0];
} native_handle_t;
typedef const native_handle_t *buffer_handle_t;

typedef struct gralloc_module_t {
    hw_module_t common;
    int (*registerBuffer)(const struct gralloc_module_t *m, buffer_handle_t handle);
    int (*unregisterBuffer)(const struct gralloc_module_t *m, buffer_handle_t handle);
    int (*lock)(const struct gralloc_module_t *m, buffer_handle_t handle, int usage, int l, int t, int w, int h, void **vaddr);
    int (*unlock)(const struct gralloc_module_t *m, buffer_handle_t handle);
    int (*perform)(const struct gralloc_module_t *m, int operation, ...);
    int (*lock_ycbcr)(const struct gralloc_module_t *m, buffer_handle_t handle, int usage, int l, int t, int w, int h, void *ycbcr);
} gralloc_module_t;

typedef int (*hw_get_module_fn)(const char *id, const hw_module_t **module);

typedef struct hwc_rect { int left, top, right, bottom; } hwc_rect_t;
typedef struct hwc_frect { float left, top, right, bottom; } hwc_frect_t;
typedef struct hwc_region { size_t numRects; const hwc_rect_t *rects; } hwc_region_t;

typedef struct hwc_layer_1 {
    int32_t compositionType;
    uint32_t hints;
    uint32_t flags;
    union {
        uint32_t backgroundColor;
        struct {
            union { buffer_handle_t handle; const void *sidebandStream; };
            uint32_t transform;
            int32_t blending;
            union { hwc_rect_t sourceCropi; hwc_frect_t sourceCropf; };
            hwc_rect_t displayFrame;
            hwc_region_t visibleRegionScreen;
            int acquireFenceFd;
            int releaseFenceFd;
            uint8_t planeAlpha;
            uint8_t _pad[3];
            hwc_region_t surfaceDamage;
            uint32_t reserved[3];
        };
    };
} hwc_layer_1_t;
_Static_assert(sizeof(hwc_layer_1_t) == 96, "hwc_layer_1_t must be 96 bytes");

typedef struct hwc_display_contents_1 {
    int retireFenceFd;
    union {
        struct { void *dpy; void *sur; };
        struct { buffer_handle_t outbuf; int outbufAcquireFenceFd; };
    };
    uint32_t flags;
    size_t numHwLayers;
    hwc_layer_1_t hwLayers[0];
} hwc_display_contents_1_t;

typedef struct hwc_procs {
    void (*invalidate)(const struct hwc_procs *procs);
    void (*vsync)(const struct hwc_procs *procs, int disp, int64_t timestamp);
    void (*hotplug)(const struct hwc_procs *procs, int disp, int connected);
} hwc_procs_t;

typedef struct hwc_composer_device_1 {
    hw_device_t common;
    int (*prepare)(struct hwc_composer_device_1 *dev, size_t numDisplays, hwc_display_contents_1_t **displays);
    int (*set)(struct hwc_composer_device_1 *dev, size_t numDisplays, hwc_display_contents_1_t **displays);
    int (*eventControl)(struct hwc_composer_device_1 *dev, int disp, int event, int enabled);
    int (*blank)(struct hwc_composer_device_1 *dev, int disp, int blank);
    int (*query)(struct hwc_composer_device_1 *dev, int what, int *value);
    void (*registerProcs)(struct hwc_composer_device_1 *dev, const hwc_procs_t *procs);
    void (*dump)(struct hwc_composer_device_1 *dev, char *buff, int buff_len);
    int (*getDisplayConfigs)(struct hwc_composer_device_1 *dev, int disp, uint32_t *configs, size_t *numConfigs);
    int (*getDisplayAttributes)(struct hwc_composer_device_1 *dev, int disp, uint32_t config, const uint32_t *attributes, int32_t *values);
    int (*getActiveConfig)(struct hwc_composer_device_1 *dev, int disp);
    int (*setActiveConfig)(struct hwc_composer_device_1 *dev, int disp, int index);
    int (*setPowerMode)(struct hwc_composer_device_1 *dev, int disp, int mode);
} hwc_composer_device_1_t;

#define NUM_COMP_BANDS 3
#define MAX_JOB_LAYERS 16

typedef struct comp_layer_job {
    const uint8_t *lv;
    uint32_t ls;
    int fmt;
    int sx, sy, sw, sh;
    int dl, dt, dw, dh;
    int32_t blending;
    uint8_t plane_alpha;
    uint8_t is_solid;
    uint8_t is_bottom;
    uint8_t use_wp_cache;
    uint32_t bg_color;
} comp_layer_job_t;

typedef struct fb_hwc_ctx fb_hwc_ctx_t;

typedef struct band_worker {
    fb_hwc_ctx_t *ctx;
    int band_id;
    pthread_t thread;
} band_worker_t;

struct fb_hwc_ctx {
    hwc_composer_device_1_t dev;
    int fb_fd;
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    uint8_t *fb_map;
    size_t fb_size;
    uint8_t *shadow_buf;
    size_t shadow_size;
    uint8_t *wp_cache;
    size_t wp_cache_size;
    buffer_handle_t wp_handle;
    int wp_fd;
    uint32_t wp_hash;
    int wp_sx, wp_sy, wp_sw, wp_sh, wp_dw, wp_dh;
    int cur_buf;
    buffer_handle_t fb_slot_h[8];
    int fb_slot_idx[8];
    int fb_slot_cnt;
    int fb_slot_next;
    int num_bufs;
    int swap_rb;
    int ion_fd;
    int (*ion_flush_all)(int);
    void (*gralloc_sync)(const void *);
    const gralloc_module_t *gralloc;
    const hwc_procs_t *procs;
    pthread_t vsync_thread;
    pthread_t pan_thread;
    pthread_mutex_t pan_lock;
    pthread_cond_t pan_cond;
    int pan_pending;
    int pan_next_buf;
    int pan_display_buf;
    int pan_inflight_buf;
    band_worker_t workers[NUM_COMP_BANDS - 1];
    pthread_mutex_t job_lock;
    pthread_cond_t job_start_cond;
    pthread_cond_t job_done_cond;
    uint32_t job_gen;
    int job_done_cnt;
    int job_num_layers;
    int job_need_clear;
    int job_copy_to_fb;
    int job_is_fb_copy;
    const uint8_t *job_fb_src;
    uint32_t job_fb_src_stride;
    int job_fb_swap_rb;
    uint8_t *job_comp;
    uint8_t *job_dst;
    uint32_t job_stride;
    int job_w, job_h;
    comp_layer_job_t job_layers[MAX_JOB_LAYERS];
    volatile int vsync_enabled;
    volatile int stop_thread;
    volatile int64_t last_pan_ns;
    int64_t period_ns;
};

static inline int64_t mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static void *pan_loop(void *arg) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)arg;
    pthread_mutex_lock(&ctx->pan_lock);
    while (!ctx->stop_thread) {
        while (!ctx->pan_pending && !ctx->stop_thread) {
            pthread_cond_wait(&ctx->pan_cond, &ctx->pan_lock);
        }
        if (ctx->stop_thread) break;
        int buf = ctx->pan_next_buf;
        ctx->pan_pending = 0;
        ctx->pan_inflight_buf = buf;
        pthread_mutex_unlock(&ctx->pan_lock);

        struct fb_var_screeninfo vi = ctx->vinfo;
        vi.yoffset = (uint32_t)(buf * (int)ctx->vinfo.yres);
        vi.activate = FB_ACTIVATE_VBL;
        if (ioctl(ctx->fb_fd, FBIOPAN_DISPLAY, &vi) == 0) {
            ctx->last_pan_ns = mono_ns();
        }

        pthread_mutex_lock(&ctx->pan_lock);
        ctx->pan_display_buf = buf;
        ctx->pan_inflight_buf = -1;
        pthread_cond_broadcast(&ctx->pan_cond);
    }
    pthread_mutex_unlock(&ctx->pan_lock);
    return NULL;
}

static void *vsync_loop(void *arg) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)arg;
    int64_t period = ctx->period_ns > 0 ? ctx->period_ns : 16747613LL;
    int64_t next_tick = mono_ns() + period;
    while (!ctx->stop_thread) {
        int64_t anchor = ctx->last_pan_ns;
        int64_t now = mono_ns();
        if (anchor > 0 && now - anchor < period * 4) {
            int64_t k = (now - anchor) / period + 1;
            next_tick = anchor + k * period;
        } else if (next_tick <= now) {
            next_tick = now + period;
        }
        struct timespec target;
        target.tv_sec = (time_t)(next_tick / 1000000000LL);
        target.tv_nsec = (long)(next_tick % 1000000000LL);
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, NULL);
        if (ctx->vsync_enabled && ctx->procs && ctx->procs->vsync) {
            ctx->procs->vsync(ctx->procs, 0, mono_ns());
        }
    }
    return NULL;
}

static int wait_close_fence(int fd) {
    if (fd < 0) return -1;
    struct pollfd p;
    p.fd = fd;
    p.events = POLLIN;
    p.revents = 0;
    int prc;
    do {
        prc = poll(&p, 1, 1000);
    } while (prc < 0 && errno == EINTR);
    close(fd);
    return prc;
}

/* MTK private_handle_t layout: numFds=1 (share_fd), data[7]=byte_stride, data[5]=width, data[6]=height */
static uint32_t get_handle_stride(buffer_handle_t h, int fallback_w) {
    if (h && (h->numFds + h->numInts) > 7) {
        int st = h->data[7];
        if (st >= fallback_w * 4 && st <= 8192 && (st % 4) == 0) {
            return (uint32_t)st;
        }
    }
    return ((uint32_t)(fallback_w + 31) & ~31u) * 4u;
}

static int can_overlay_layer(const hwc_layer_1_t *l, int screen_w, int screen_h) {
    if (l->flags & 1u) return 0; /* HWC_SKIP_LAYER (including solid/ColorFade) -> full zero-copy GLES */
    if (l->transform != 0) return 0;
    if (l->blending != HWC_BLENDING_NONE &&
        l->blending != HWC_BLENDING_PREMULT &&
        l->blending != HWC_BLENDING_COVERAGE) return 0;
    int dl = l->displayFrame.left;
    int dt = l->displayFrame.top;
    int dr = l->displayFrame.right;
    int db = l->displayFrame.bottom;
    int dw = dr - dl;
    int dh = db - dt;
    if (dw <= 0 || dh <= 0) return 0;
    if (!l->handle) return 1; /* SOLID_COLOR / dim layer */
    if (dr <= 0 || db <= 0 || dl >= screen_w || dt >= screen_h) return 1; /* clipped completely off-screen */
    int sw = (int)(l->sourceCropf.right - l->sourceCropf.left + 0.5f);
    int sh = (int)(l->sourceCropf.bottom - l->sourceCropf.top + 0.5f);
    int sx = (int)(l->sourceCropf.left + 0.5f);
    int sy = (int)(l->sourceCropf.top + 0.5f);
    if (sx < 0 || sy < 0 || sw <= 0 || sh <= 0) return 0;
    /* Only handle unrotated RGBA/RGBX/BGRA layers (format in private_handle_t data[3]: 1=RGBA_8888, 2=RGBX_8888, 5=BGRA_8888) */
    const native_handle_t *nh = l->handle;
    if ((nh->numFds + nh->numInts) > 3) {
        int fmt = nh->data[3];
        if (fmt != 1 && fmt != 2 && fmt != 5) return 0;
    }
    return 1;
}

static inline uint32_t fast_div255(uint32_t x) {
    uint32_t t = x + 128u;
    return (t + (t >> 8)) >> 8;
}

static void neon_blend_row(uint32_t *dpx, const uint32_t *spx, int dw,
                           int32_t blending, int src_fmt, uint8_t plane_alpha) {
    int x = 0;
    int src_opaque_alpha = (blending == HWC_BLENDING_NONE || src_fmt == 2);
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    uint8x8_t v255 = vdup_n_u8(255);
    uint16x8_t v128 = vdupq_n_u16(128);
    if (plane_alpha == 255 && blending == HWC_BLENDING_PREMULT && !src_opaque_alpha) {
        for (; x + 7 < dw; x += 8) {
            uint8x8x4_t src = vld4_u8((const uint8_t *)(spx + x));
            uint64_t a64 = vget_lane_u64(vreinterpret_u64_u8(src.val[3]), 0);
            if (a64 == 0ULL) continue;
            if (a64 == ~0ULL) {
                memcpy(dpx + x, spx + x, 32u);
                continue;
            }
            uint8x8_t inv = vmvn_u8(src.val[3]);
            uint8x8x4_t dst = vld4_u8((const uint8_t *)(dpx + x));
            uint16x8_t tr = vaddq_u16(vmull_u8(dst.val[0], inv), v128);
            uint16x8_t tg = vaddq_u16(vmull_u8(dst.val[1], inv), v128);
            uint16x8_t tb = vaddq_u16(vmull_u8(dst.val[2], inv), v128);
            tr = vaddq_u16(tr, vshrq_n_u16(tr, 8));
            tg = vaddq_u16(tg, vshrq_n_u16(tg, 8));
            tb = vaddq_u16(tb, vshrq_n_u16(tb, 8));
            uint8x8x4_t out;
            out.val[0] = vqadd_u8(src.val[0], vshrn_n_u16(tr, 8));
            out.val[1] = vqadd_u8(src.val[1], vshrn_n_u16(tg, 8));
            out.val[2] = vqadd_u8(src.val[2], vshrn_n_u16(tb, 8));
            out.val[3] = v255;
            vst4_u8((uint8_t *)(dpx + x), out);
        }
    } else if (plane_alpha < 255 && src_opaque_alpha) {
        uint8x8_t vpa = vdup_n_u8(plane_alpha);
        uint8x8_t vinv = vdup_n_u8((uint8_t)(255u - plane_alpha));
        for (; x + 7 < dw; x += 8) {
            uint8x8x4_t src = vld4_u8((const uint8_t *)(spx + x));
            uint8x8x4_t dst = vld4_u8((const uint8_t *)(dpx + x));
            uint16x8_t tr = vaddq_u16(vmlal_u8(vmull_u8(src.val[0], vpa), dst.val[0], vinv), v128);
            uint16x8_t tg = vaddq_u16(vmlal_u8(vmull_u8(src.val[1], vpa), dst.val[1], vinv), v128);
            uint16x8_t tb = vaddq_u16(vmlal_u8(vmull_u8(src.val[2], vpa), dst.val[2], vinv), v128);
            tr = vaddq_u16(tr, vshrq_n_u16(tr, 8));
            tg = vaddq_u16(tg, vshrq_n_u16(tg, 8));
            tb = vaddq_u16(tb, vshrq_n_u16(tb, 8));
            uint8x8x4_t out;
            out.val[0] = vshrn_n_u16(tr, 8);
            out.val[1] = vshrn_n_u16(tg, 8);
            out.val[2] = vshrn_n_u16(tb, 8);
            out.val[3] = v255;
            vst4_u8((uint8_t *)(dpx + x), out);
        }
    } else if (plane_alpha < 255 && blending == HWC_BLENDING_PREMULT) {
        uint8x8_t vpa = vdup_n_u8(plane_alpha);
        for (; x + 7 < dw; x += 8) {
            uint8x8x4_t src = vld4_u8((const uint8_t *)(spx + x));
            uint64_t a64 = vget_lane_u64(vreinterpret_u64_u8(src.val[3]), 0);
            if (a64 == 0ULL) continue;
            uint16x8_t ta = vaddq_u16(vmull_u8(src.val[3], vpa), v128);
            ta = vaddq_u16(ta, vshrq_n_u16(ta, 8));
            uint8x8_t sa = vshrn_n_u16(ta, 8);
            uint8x8_t inv = vmvn_u8(sa);
            uint8x8x4_t dst = vld4_u8((const uint8_t *)(dpx + x));
            uint16x8_t tr = vqaddq_u16(vqaddq_u16(vmull_u8(src.val[0], vpa), vmull_u8(dst.val[0], inv)), v128);
            uint16x8_t tg = vqaddq_u16(vqaddq_u16(vmull_u8(src.val[1], vpa), vmull_u8(dst.val[1], inv)), v128);
            uint16x8_t tb = vqaddq_u16(vqaddq_u16(vmull_u8(src.val[2], vpa), vmull_u8(dst.val[2], inv)), v128);
            tr = vqaddq_u16(tr, vshrq_n_u16(tr, 8));
            tg = vqaddq_u16(tg, vshrq_n_u16(tg, 8));
            tb = vqaddq_u16(tb, vshrq_n_u16(tb, 8));
            uint8x8x4_t out;
            out.val[0] = vshrn_n_u16(tr, 8);
            out.val[1] = vshrn_n_u16(tg, 8);
            out.val[2] = vshrn_n_u16(tb, 8);
            out.val[3] = v255;
            vst4_u8((uint8_t *)(dpx + x), out);
        }
    }
#endif
    for (; x < dw; x++) {
        uint32_t px = spx[x];
        uint32_t sa = src_opaque_alpha ? 255u : (px >> 24);
        if (plane_alpha < 255) sa = fast_div255(sa * plane_alpha);
        if (sa == 0u) continue;
        if (sa == 255u) { dpx[x] = px | 0xFF000000u; continue; }
        uint32_t sr = px & 0xFFu;
        uint32_t sg = (px >> 8) & 0xFFu;
        uint32_t sb = (px >> 16) & 0xFFu;
        if (plane_alpha < 255 && blending == HWC_BLENDING_PREMULT) {
            sr = fast_div255(sr * plane_alpha);
            sg = fast_div255(sg * plane_alpha);
            sb = fast_div255(sb * plane_alpha);
        }
        uint32_t dval = dpx[x];
        uint32_t inv = 255u - sa;
        uint32_t r, g, b;
        if (blending == HWC_BLENDING_COVERAGE || (plane_alpha < 255 && src_opaque_alpha)) {
            r = fast_div255(sr * sa + (dval & 0xFFu) * inv);
            g = fast_div255(sg * sa + ((dval >> 8) & 0xFFu) * inv);
            b = fast_div255(sb * sa + ((dval >> 16) & 0xFFu) * inv);
        } else {
            r = sr + fast_div255((dval & 0xFFu) * inv);
            g = sg + fast_div255(((dval >> 8) & 0xFFu) * inv);
            b = sb + fast_div255(((dval >> 16) & 0xFFu) * inv);
            if (r > 255u) r = 255u;
            if (g > 255u) g = 255u;
            if (b > 255u) b = 255u;
        }
        dpx[x] = 0xFF000000u | (b << 16) | (g << 8) | r;
    }
}

static void blit_layer_band(uint8_t *dst_base, uint32_t dst_stride, int screen_w, int screen_h,
                            int clip_top, int clip_bot,
                            const uint8_t *src_base, uint32_t src_stride, int src_fmt,
                            int sx, int sy, int sw, int sh, int dl, int dt, int dw, int dh,
                            int32_t blending, uint8_t plane_alpha, int is_bottom_over_black) {
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    if (clip_top < 0) clip_top = 0;
    if (clip_bot > screen_h) clip_bot = screen_h;
    if (dl + dw <= 0 || dt + dh <= clip_top || dl >= screen_w || dt >= clip_bot) return;
    if (dl < 0) {
        int cut = -dl;
        int scut = (sw == dw) ? cut : (int)(((int64_t)cut * sw) / dw);
        sx += scut; sw -= scut; dl = 0; dw -= cut;
    }
    if (dt < clip_top) {
        int cut = clip_top - dt;
        int scut = (sh == dh) ? cut : (int)(((int64_t)cut * sh) / dh);
        sy += scut; sh -= scut; dt = clip_top; dh -= cut;
    }
    if (dl + dw > screen_w) {
        int cut = (dl + dw) - screen_w;
        int scut = (sw == dw) ? cut : (int)(((int64_t)cut * sw) / dw);
        sw -= scut; dw -= cut;
    }
    if (dt + dh > clip_bot) {
        int cut = (dt + dh) - clip_bot;
        int scut = (sh == dh) ? cut : (int)(((int64_t)cut * sh) / dh);
        sh -= scut; dh -= cut;
    }
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    int swap_rb = (src_fmt == 5);
    int opaque = (plane_alpha == 255) &&
                 (blending == HWC_BLENDING_NONE ||
                  src_fmt == 2 ||
                  (is_bottom_over_black && blending == HWC_BLENDING_PREMULT));
    if (sw == dw && sh == dh && opaque && !swap_rb) {
        if (dl == 0 && dw == screen_w && src_stride == dst_stride && sx == 0) {
            memcpy(dst_base + (size_t)dt * dst_stride,
                   src_base + (size_t)sy * src_stride,
                   (size_t)dh * dst_stride);
        } else {
            uint32_t copy_bytes = (uint32_t)dw * 4u;
            for (int y = 0; y < dh; y++) {
                memcpy(dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u,
                       src_base + (size_t)(sy + y) * src_stride + (size_t)sx * 4u,
                       copy_bytes);
            }
        }
        return;
    }

    if (sw == dw && sh == dh && opaque && swap_rb) {
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
        uint8x8_t v255 = vdup_n_u8(255);
        for (int y = 0; y < dh; y++) {
            const uint8_t *sr = src_base + (size_t)(sy + y) * src_stride + (size_t)sx * 4u;
            uint8_t *dr = dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u;
            int x = 0;
            for (; x + 7 < dw; x += 8) {
                uint8x8x4_t px = vld4_u8(sr + (size_t)x * 4u);
                uint8x8_t tmp = px.val[0];
                px.val[0] = px.val[2];
                px.val[2] = tmp;
                px.val[3] = v255;
                vst4_u8(dr + (size_t)x * 4u, px);
            }
            const uint32_t *spx = (const uint32_t *)sr;
            uint32_t *dpx = (uint32_t *)dr;
            for (; x < dw; x++) {
                uint32_t p = spx[x];
                dpx[x] = 0xFF000000u | ((p & 0xFFu) << 16) | (p & 0xFF00u) | ((p >> 16) & 0xFFu);
            }
        }
#else
        for (int y = 0; y < dh; y++) {
            const uint32_t *spx = (const uint32_t *)(src_base + (size_t)(sy + y) * src_stride + (size_t)sx * 4u);
            uint32_t *dpx = (uint32_t *)(dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u);
            for (int x = 0; x < dw; x++) {
                uint32_t p = spx[x];
                dpx[x] = 0xFF000000u | ((p & 0xFFu) << 16) | (p & 0xFF00u) | ((p >> 16) & 0xFFu);
            }
        }
#endif
        return;
    }

    if (sw != dw || sh != dh) {
        uint32_t x_step = (uint32_t)(((uint64_t)sw << 16) / (uint32_t)dw);
        uint32_t y_step = (uint32_t)(((uint64_t)sh << 16) / (uint32_t)dh);
        uint32_t y_acc = 0;
        uint32_t row_buf[1024];
        uint32_t scaled_row[600];
        int use_row_buf = (sx + sw <= 1024);
        int use_scaled_neon = (!swap_rb && dw <= 600);
        int prev_src_y = -1;
        uint8_t *prev_dp = NULL;
        for (int y = 0; y < dh; y++, y_acc += y_step) {
            int src_y = sy + (int)(y_acc >> 16);
            if (src_y >= sy + sh) src_y = sy + sh - 1;
            uint8_t *dp = dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u;
            if (opaque && !swap_rb && src_y == prev_src_y && prev_dp) {
                memcpy(dp, prev_dp, (size_t)dw * 4u);
                continue;
            }
            if (use_scaled_neon) {
                if (src_y != prev_src_y) {
                    const uint32_t *spx;
                    if (use_row_buf) {
                        memcpy(row_buf, src_base + (size_t)src_y * src_stride + (size_t)sx * 4u, (size_t)sw * 4u);
                        spx = row_buf;
                    } else {
                        spx = (const uint32_t *)(src_base + (size_t)src_y * src_stride + (size_t)sx * 4u);
                    }
                    uint32_t x_acc = 0;
                    if (opaque) {
                        uint32_t *dpx = (uint32_t *)dp;
                        for (int x = 0; x < dw; x++, x_acc += x_step) {
                            int rx = (int)(x_acc >> 16);
                            if (rx >= sw) rx = sw - 1;
                            dpx[x] = spx[rx] | 0xFF000000u;
                        }
                        prev_src_y = src_y;
                        prev_dp = dp;
                        continue;
                    }
                    for (int x = 0; x < dw; x++, x_acc += x_step) {
                        int rx = (int)(x_acc >> 16);
                        if (rx >= sw) rx = sw - 1;
                        scaled_row[x] = spx[rx];
                    }
                }
                neon_blend_row((uint32_t *)dp, scaled_row, dw, blending, src_fmt, plane_alpha);
                prev_src_y = src_y;
                prev_dp = dp;
                continue;
            }
            const uint32_t *spx = (const uint32_t *)(src_base + (size_t)src_y * src_stride + (size_t)sx * 4u);
            uint32_t x_acc = 0;
            uint32_t *dpx = (uint32_t *)dp;
            for (int x = 0; x < dw; x++, x_acc += x_step) {
                int rx = (int)(x_acc >> 16);
                if (rx >= sw) rx = sw - 1;
                uint32_t px = spx[rx];
                uint32_t sa = (blending == HWC_BLENDING_NONE || src_fmt == 2) ? 255u : (px >> 24);
                if (plane_alpha < 255) sa = fast_div255(sa * plane_alpha);
                if (sa == 0u) continue;
                uint32_t sr = swap_rb ? ((px >> 16) & 0xFFu) : (px & 0xFFu);
                uint32_t sg = (px >> 8) & 0xFFu;
                uint32_t sb = swap_rb ? (px & 0xFFu) : ((px >> 16) & 0xFFu);
                if (sa == 255u) { dpx[x] = 0xFF000000u | (sb << 16) | (sg << 8) | sr; continue; }
                uint32_t dval = dpx[x];
                uint32_t inv = 255u - sa;
                uint32_t r = fast_div255(sr * sa + (dval & 0xFFu) * inv);
                uint32_t g = fast_div255(sg * sa + ((dval >> 8) & 0xFFu) * inv);
                uint32_t b = fast_div255(sb * sa + ((dval >> 16) & 0xFFu) * inv);
                dpx[x] = 0xFF000000u | (b << 16) | (g << 8) | r;
            }
            prev_src_y = src_y;
            prev_dp = dp;
        }
        return;
    }

    uint32_t row_buf[1024];
    int use_row_buf = (dw <= 1024);
    for (int y = 0; y < dh; y++) {
        const uint8_t *sraw = src_base + (size_t)(sy + y) * src_stride + (size_t)sx * 4u;
        const uint32_t *spx;
        if (use_row_buf) {
            memcpy(row_buf, sraw, (size_t)dw * 4u);
            spx = row_buf;
        } else {
            spx = (const uint32_t *)sraw;
        }
        uint32_t *dpx = (uint32_t *)(dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u);
        if (!swap_rb) {
            neon_blend_row(dpx, spx, dw, blending, src_fmt, plane_alpha);
            continue;
        }
        for (int x = 0; x < dw; x++) {
            uint32_t px = spx[x];
            uint32_t sa = (blending == HWC_BLENDING_NONE || src_fmt == 2) ? 255u : (px >> 24);
            if (plane_alpha < 255) sa = fast_div255(sa * plane_alpha);
            if (sa == 0u) continue;
            uint32_t sr = (px >> 16) & 0xFFu;
            uint32_t sg = (px >> 8) & 0xFFu;
            uint32_t sb = px & 0xFFu;
            if (sa == 255u) { dpx[x] = 0xFF000000u | (sb << 16) | (sg << 8) | sr; continue; }
            uint32_t dval = dpx[x];
            uint32_t inv = 255u - sa;
            uint32_t r = fast_div255(sr * sa + (dval & 0xFFu) * inv);
            uint32_t g = fast_div255(sg * sa + ((dval >> 8) & 0xFFu) * inv);
            uint32_t b = fast_div255(sb * sa + ((dval >> 16) & 0xFFu) * inv);
            dpx[x] = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    }
}

static void dim_rect(uint8_t *dst_base, uint32_t dst_stride, int screen_w, int screen_h,
                     int dl, int dt, int dw, int dh, uint8_t alpha) {
    if (alpha == 0) return;
    if (dl < 0) { dw += dl; dl = 0; }
    if (dt < 0) { dh += dt; dt = 0; }
    if (dl + dw > screen_w) dw = screen_w - dl;
    if (dt + dh > screen_h) dh = screen_h - dt;
    if (dw <= 0 || dh <= 0) return;
    if (alpha == 255) {
        for (int y = 0; y < dh; y++) {
            memset(dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u, 0, (size_t)dw * 4u);
        }
        return;
    }
    uint32_t inv = 255u - (uint32_t)alpha;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    uint8x8_t vinv = vdup_n_u8((uint8_t)inv);
    uint8x8_t v255 = vdup_n_u8(255);
    uint16x8_t v128 = vdupq_n_u16(128);
#endif
    for (int y = 0; y < dh; y++) {
        uint32_t *dpx = (uint32_t *)(dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u);
        int x = 0;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
        for (; x + 7 < dw; x += 8) {
            uint8x8x4_t dst = vld4_u8((const uint8_t *)(dpx + x));
            uint16x8_t tr = vaddq_u16(vmull_u8(dst.val[0], vinv), v128);
            uint16x8_t tg = vaddq_u16(vmull_u8(dst.val[1], vinv), v128);
            uint16x8_t tb = vaddq_u16(vmull_u8(dst.val[2], vinv), v128);
            tr = vaddq_u16(tr, vshrq_n_u16(tr, 8));
            tg = vaddq_u16(tg, vshrq_n_u16(tg, 8));
            tb = vaddq_u16(tb, vshrq_n_u16(tb, 8));
            dst.val[0] = vshrn_n_u16(tr, 8);
            dst.val[1] = vshrn_n_u16(tg, 8);
            dst.val[2] = vshrn_n_u16(tb, 8);
            dst.val[3] = v255;
            vst4_u8((uint8_t *)(dpx + x), dst);
        }
#endif
        for (; x < dw; x++) {
            uint32_t v = dpx[x];
            uint32_t r = fast_div255((v & 0xFFu) * inv);
            uint32_t g = fast_div255(((v >> 8) & 0xFFu) * inv);
            uint32_t b = fast_div255(((v >> 16) & 0xFFu) * inv);
            dpx[x] = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    }
}

static void fill_solid_rect(uint8_t *dst_base, uint32_t dst_stride, int screen_w, int screen_h,
                            int dl, int dt, int dw, int dh, uint32_t rgba, uint8_t plane_alpha) {
    uint32_t sa = (rgba >> 24) & 0xFFu;
    if (plane_alpha < 255) sa = fast_div255(sa * plane_alpha);
    if (sa == 0) return;
    if (dl < 0) { dw += dl; dl = 0; }
    if (dt < 0) { dh += dt; dt = 0; }
    if (dl + dw > screen_w) dw = screen_w - dl;
    if (dt + dh > screen_h) dh = screen_h - dt;
    if (dw <= 0 || dh <= 0) return;
    uint32_t sr = rgba & 0xFFu;
    uint32_t sg = (rgba >> 8) & 0xFFu;
    uint32_t sb = (rgba >> 16) & 0xFFu;
    if (sr == 0 && sg == 0 && sb == 0) {
        dim_rect(dst_base, dst_stride, screen_w, screen_h, dl, dt, dw, dh, (uint8_t)sa);
        return;
    }
    if (sa == 255) {
        uint32_t px = 0xFF000000u | (sb << 16) | (sg << 8) | sr;
        for (int y = 0; y < dh; y++) {
            uint32_t *dpx = (uint32_t *)(dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u);
            for (int x = 0; x < dw; x++) dpx[x] = px;
        }
        return;
    }
    uint32_t inv = 255u - sa;
    for (int y = 0; y < dh; y++) {
        uint32_t *dpx = (uint32_t *)(dst_base + (size_t)(dt + y) * dst_stride + (size_t)dl * 4u);
        for (int x = 0; x < dw; x++) {
            uint32_t v = dpx[x];
            uint32_t r = fast_div255(sr * sa + (v & 0xFFu) * inv);
            uint32_t g = fast_div255(sg * sa + ((v >> 8) & 0xFFu) * inv);
            uint32_t b = fast_div255(sb * sa + ((v >> 16) & 0xFFu) * inv);
            dpx[x] = 0xFF000000u | (b << 16) | (g << 8) | r;
        }
    }
}

static uint32_t sample_buf_hash(const uint8_t *base, uint32_t stride, int sx, int sy, int sw, int sh) {
    uint32_t h = 2166136261u;
    if (sw <= 0 || sh <= 0) return h;
    for (int i = 0; i < 4; i++) {
        int y = sy + (sh * (i * 2 + 1)) / 8;
        const uint32_t *row = (const uint32_t *)(base + (size_t)y * stride);
        for (int j = 0; j < 4; j++) {
            int x = sx + (sw * (j * 2 + 1)) / 8;
            h ^= row[x];
            h *= 16777619u;
        }
    }
    return h;
}

static int hwc_prepare(hwc_composer_device_1_t *dev, size_t numDisplays, hwc_display_contents_1_t **displays) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)dev;
    if (!displays || numDisplays == 0 || !displays[0]) return 0;
    hwc_display_contents_1_t *d = displays[0];
    int w = (int)ctx->vinfo.xres;
    int h = (int)ctx->vinfo.yres;

    int app_layers = 0;
    int all_ok = 1;
    int has_anim = 0;
    for (size_t i = 0; i < d->numHwLayers; i++) {
        if (d->hwLayers[i].compositionType == HWC_FRAMEBUFFER_TARGET) continue;
        app_layers++;
        hwc_layer_1_t *rl = &d->hwLayers[i];
        if (!can_overlay_layer(rl, w, h)) {
            all_ok = 0;
            break;
        }
        if (rl->handle && app_layers > 1) {
            int dw = rl->displayFrame.right - rl->displayFrame.left;
            int dh = rl->displayFrame.bottom - rl->displayFrame.top;
            int sw = (int)(rl->sourceCropf.right - rl->sourceCropf.left + 0.5f);
            int sh = (int)(rl->sourceCropf.bottom - rl->sourceCropf.top + 0.5f);
            if (rl->planeAlpha < 255 || sw != dw || sh != dh) {
                has_anim = 1;
            }
        }
    }

    int use_ovl = 0;
    (void)app_layers;
    (void)all_ok;
    (void)has_anim;
    for (size_t i = 0; i < d->numHwLayers; i++) {
        if (d->hwLayers[i].compositionType == HWC_FRAMEBUFFER_TARGET) continue;
        if (use_ovl) {
            d->hwLayers[i].compositionType = HWC_OVERLAY;
        } else {
            d->hwLayers[i].compositionType = HWC_FRAMEBUFFER;
        }
    }
    return 0;
}

static void execute_band(fb_hwc_ctx_t *ctx, int band_id) {
    int h = ctx->job_h;
    int w = ctx->job_w;
    uint32_t stride = ctx->job_stride;
    int y0 = (h * band_id) / NUM_COMP_BANDS;
    int y1 = (h * (band_id + 1)) / NUM_COMP_BANDS;
    if (y1 <= y0) return;

    if (ctx->job_is_fb_copy) {
        blit_layer_band(ctx->job_dst, stride, w, h, y0, y1,
                        ctx->job_fb_src, ctx->job_fb_src_stride,
                        ctx->job_fb_swap_rb ? 5 : 1,
                        0, 0, w, h, 0, 0, w, h, HWC_BLENDING_NONE, 255, 1);
        return;
    }

    /* Per-band direct-to-fb fast path: if only 1 opaque unscaled layer touches [y0, y1), skip shadow_buf! */
    int touch_cnt = 0;
    int touch_idx = -1;
    for (int i = 0; i < ctx->job_num_layers; i++) {
        const comp_layer_job_t *j = &ctx->job_layers[i];
        if (j->use_wp_cache || (j->dt < y1 && j->dt + j->dh > y0)) {
            touch_cnt++;
            touch_idx = i;
        }
    }
    if (touch_cnt == 1 && !ctx->job_need_clear) {
        const comp_layer_job_t *j = &ctx->job_layers[touch_idx];
        if (!j->is_solid && !j->use_wp_cache && j->plane_alpha == 255 && j->fmt != 5 &&
            j->sw == j->dw && j->sh == j->dh && j->dl <= 0 && j->dl + j->dw >= w &&
            j->dt <= y0 && j->dt + j->dh >= y1 &&
            (j->blending == HWC_BLENDING_NONE || j->fmt == 2 || j->blending == HWC_BLENDING_PREMULT)) {
            blit_layer_band(ctx->job_dst, stride, w, h, y0, y1, j->lv, j->ls, j->fmt,
                            j->sx, j->sy, j->sw, j->sh, j->dl, j->dt, j->dw, j->dh,
                            j->blending, j->plane_alpha, 1);
            return;
        }
    }

    uint8_t *comp = ctx->job_comp;
    if (ctx->job_need_clear) {
        memset(comp + (size_t)y0 * stride, 0, (size_t)(y1 - y0) * stride);
    }
    for (int i = 0; i < ctx->job_num_layers; i++) {
        const comp_layer_job_t *j = &ctx->job_layers[i];
        if (j->use_wp_cache) {
            memcpy(comp + (size_t)y0 * stride, ctx->wp_cache + (size_t)y0 * stride, (size_t)(y1 - y0) * stride);
            continue;
        }
        if (j->is_solid) {
            int dt = j->dt, db = j->dt + j->dh;
            if (dt < y0) dt = y0;
            if (db > y1) db = y1;
            if (db > dt) {
                uint32_t bg = j->bg_color;
                if ((bg & 0x00FFFFFFu) == 0) {
                    if (!j->is_bottom) dim_rect(comp, stride, w, h, j->dl, dt, j->dw, db - dt, j->plane_alpha);
                } else {
                    fill_solid_rect(comp, stride, w, h, j->dl, dt, j->dw, db - dt,
                                    j->is_bottom ? (bg | 0xFF000000u) : bg, j->plane_alpha);
                }
            }
            continue;
        }
        if (j->dt >= y1 || j->dt + j->dh <= y0) continue;
        blit_layer_band(comp, stride, w, h, y0, y1, j->lv, j->ls, j->fmt,
                        j->sx, j->sy, j->sw, j->sh, j->dl, j->dt, j->dw, j->dh,
                        j->blending, j->plane_alpha, j->is_bottom);
    }
    if (ctx->job_copy_to_fb && comp != ctx->job_dst) {
        memcpy(ctx->job_dst + (size_t)y0 * stride, comp + (size_t)y0 * stride, (size_t)(y1 - y0) * stride);
    }
}

static void *band_worker_loop(void *arg) {
    band_worker_t *bw = (band_worker_t *)arg;
    fb_hwc_ctx_t *ctx = bw->ctx;
    struct sched_param sp;
    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 1;
    if (sched_setscheduler(0, SCHED_FIFO, &sp) != 0) {
        setpriority(PRIO_PROCESS, 0, -20);
    }
    uint32_t my_gen = 0;
    pthread_mutex_lock(&ctx->job_lock);
    while (!ctx->stop_thread) {
        while (ctx->job_gen == my_gen && !ctx->stop_thread) {
            pthread_cond_wait(&ctx->job_start_cond, &ctx->job_lock);
        }
        if (ctx->stop_thread) break;
        my_gen = ctx->job_gen;
        pthread_mutex_unlock(&ctx->job_lock);

        execute_band(ctx, bw->band_id);

        pthread_mutex_lock(&ctx->job_lock);
        ctx->job_done_cnt++;
        if (ctx->job_done_cnt >= (NUM_COMP_BANDS - 1)) {
            pthread_cond_signal(&ctx->job_done_cond);
        }
    }
    pthread_mutex_unlock(&ctx->job_lock);
    return NULL;
}

static int find_fb_alias_slot(fb_hwc_ctx_t *ctx, buffer_handle_t h, int w, int h_px) {
    for (int i = 0; i < ctx->fb_slot_cnt; i++) {
        if (ctx->fb_slot_h[i] == h) return ctx->fb_slot_idx[i];
    }
    int found = -1;
    void *vaddr = NULL;
    if (ctx->gralloc->lock(ctx->gralloc, h, 0x3, 0, 0, w, h_px, &vaddr) == 0 && vaddr) {
        size_t fsz = (size_t)h_px * ctx->finfo.line_length;
        volatile uint32_t *vp = (volatile uint32_t *)vaddr;
        uint32_t orig = vp[0];
        uint32_t magic = orig ^ 0x5A3C96A5u;
        vp[0] = magic;
        __sync_synchronize();
#if defined(__arm__)
        __asm__ __volatile__("dsb sy" ::: "memory");
#endif
        for (int b = 0; b < ctx->num_bufs; b++) {
            volatile uint32_t *fp = (volatile uint32_t *)(ctx->fb_map + (size_t)b * fsz);
            if (fp[0] == magic) {
                found = b;
                break;
            }
        }
        vp[0] = orig;
        __sync_synchronize();
#if defined(__arm__)
        __asm__ __volatile__("dsb sy" ::: "memory");
#endif
        ctx->gralloc->unlock(ctx->gralloc, h);
    }
    int slot = ctx->fb_slot_next;
    ctx->fb_slot_h[slot] = h;
    ctx->fb_slot_idx[slot] = found;
    ctx->fb_slot_next = (slot + 1) & 7;
    if (ctx->fb_slot_cnt < 8) ctx->fb_slot_cnt++;
    LOGI("fb_target alias probe: handle=%p -> fb0_slot=%d (slots=%d)", h, found, ctx->fb_slot_cnt);
    return found;
}

static void drain_pan_thread(fb_hwc_ctx_t *ctx) {
    if (ctx->num_bufs <= 1) return;
    pthread_mutex_lock(&ctx->pan_lock);
    while (!ctx->stop_thread && (ctx->pan_pending || ctx->pan_inflight_buf >= 0)) {
        pthread_cond_wait(&ctx->pan_cond, &ctx->pan_lock);
    }
    pthread_mutex_unlock(&ctx->pan_lock);
}

static int hwc_set(hwc_composer_device_1_t *dev, size_t numDisplays, hwc_display_contents_1_t **displays) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)dev;
    if (!displays || numDisplays == 0 || !displays[0]) return 0;
    hwc_display_contents_1_t *d = displays[0];

    hwc_layer_1_t *fb_target = NULL;
    int ovl_count = 0;
    for (size_t i = 0; i < d->numHwLayers; i++) {
        d->hwLayers[i].releaseFenceFd = -1;
        if (d->hwLayers[i].compositionType == HWC_FRAMEBUFFER_TARGET) {
            fb_target = &d->hwLayers[i];
        } else if (d->hwLayers[i].compositionType == HWC_OVERLAY) {
            ovl_count++;
        }
    }
    for (size_t i = 0; i < d->numHwLayers; i++) {
        if (d->hwLayers[i].acquireFenceFd >= 0) {
            wait_close_fence(d->hwLayers[i].acquireFenceFd);
            d->hwLayers[i].acquireFenceFd = -1;
        }
    }
    d->retireFenceFd = -1;

    if (!ctx->fb_map || !ctx->gralloc) return 0;

    int w = (int)ctx->vinfo.xres;
    int h = (int)ctx->vinfo.yres;
    int next_buf = (ctx->num_bufs > 1) ? ((ctx->cur_buf + 1) % ctx->num_bufs) : 0;
    if (ctx->num_bufs > 1) {
        pthread_mutex_lock(&ctx->pan_lock);
        while (!ctx->stop_thread &&
               (next_buf == ctx->pan_display_buf || next_buf == ctx->pan_inflight_buf)) {
            pthread_cond_wait(&ctx->pan_cond, &ctx->pan_lock);
        }
        pthread_mutex_unlock(&ctx->pan_lock);
    }
    uint32_t dst_stride = ctx->finfo.line_length;
    uint8_t *dst_base = ctx->fb_map + (size_t)next_buf * (size_t)h * dst_stride;
    int did_draw = 0;

    if (ovl_count > 0) {
        int64_t t0 = mono_ns();
        if (ctx->ion_fd >= 0 && ctx->ion_flush_all) {
            ctx->ion_flush_all(ctx->ion_fd);
        }
        int64_t t_flush = (mono_ns() - t0) / 1000LL;
        int64_t t_sync = 0, t_blit = 0;

        /* Occlusion culling: find highest opaque fullscreen layer (buffer OR solid color) */
        size_t start_i = 0;
        for (size_t i = d->numHwLayers; i > 0; i--) {
            hwc_layer_1_t *l = &d->hwLayers[i - 1];
            if (l->compositionType == HWC_FRAMEBUFFER_TARGET) continue;
            if (l->displayFrame.left > 0 || l->displayFrame.top > 0 ||
                l->displayFrame.right < w || l->displayFrame.bottom < h) continue;
            if (!l->handle) {
                uint32_t bg = l->backgroundColor;
                if (l->planeAlpha == 255 && ((bg & 0x00FFFFFFu) == 0 || (bg >> 24) == 255)) {
                    start_i = i - 1;
                    break;
                }
                continue;
            }
            if (l->compositionType != HWC_OVERLAY || l->planeAlpha != 255) continue;
            int fmt = ((l->handle->numFds + l->handle->numInts) > 3) ? l->handle->data[3] : 1;
            if (l->blending != HWC_BLENDING_NONE && fmt != 2) continue;
            start_i = i - 1;
            break;
        }

        /* Fast path: single visible fullscreen opaque unscaled layer -> blit directly to fb_map */
        int direct_fb = 0;
        int vis_layers = 0;
        for (size_t i = start_i; i < d->numHwLayers; i++) {
            hwc_layer_1_t *l = &d->hwLayers[i];
            if (l->compositionType == HWC_FRAMEBUFFER_TARGET) continue;
            if (l->compositionType != HWC_OVERLAY && l->handle != NULL) continue;
            if (l->planeAlpha == 0) continue;
            vis_layers++;
        }
        if (vis_layers == 1) {
            for (size_t i = start_i; i < d->numHwLayers; i++) {
                hwc_layer_1_t *l = &d->hwLayers[i];
                if (l->compositionType != HWC_OVERLAY || !l->handle || l->planeAlpha == 0) continue;
                int dl = l->displayFrame.left, dt = l->displayFrame.top;
                int dw = l->displayFrame.right - dl, dh = l->displayFrame.bottom - dt;
                int sw = (int)(l->sourceCropf.right - l->sourceCropf.left + 0.5f);
                int sh = (int)(l->sourceCropf.bottom - l->sourceCropf.top + 0.5f);
                int fmt = ((l->handle->numFds + l->handle->numInts) > 3) ? l->handle->data[3] : 1;
                if (dl == 0 && dt == 0 && dw == w && dh == h && sw == w && sh == h &&
                    l->planeAlpha == 255 && fmt != 5 &&
                    (l->blending == HWC_BLENDING_NONE || fmt == 2 || l->blending == HWC_BLENDING_PREMULT)) {
                    direct_fb = 1;
                }
                break;
            }
        }

        uint8_t *comp = (!direct_fb && ctx->shadow_buf && ctx->shadow_size >= (size_t)h * dst_stride) ? ctx->shadow_buf : dst_base;
        buffer_handle_t locked_handles[MAX_JOB_LAYERS];
        int locked_cnt = 0;
        int job_cnt = 0;
        int need_clear = 0;
        int cleared = 0;
        int save_wp = 0;
        buffer_handle_t save_wp_h = NULL;
        int save_wp_fd = -1;
        uint32_t save_wp_hash = 0;
        int save_wp_sx = 0, save_wp_sy = 0, save_wp_sw = 0, save_wp_sh = 0, save_wp_dw = 0, save_wp_dh = 0;

        for (size_t i = start_i; i < d->numHwLayers && job_cnt < MAX_JOB_LAYERS; i++) {
            hwc_layer_1_t *l = &d->hwLayers[i];
            if (l->compositionType == HWC_FRAMEBUFFER_TARGET) continue;
            if (l->compositionType != HWC_OVERLAY && l->handle != NULL) continue;
            if (l->planeAlpha == 0) continue;
            int dl = l->displayFrame.left;
            int dt = l->displayFrame.top;
            int dw = l->displayFrame.right - dl;
            int dh = l->displayFrame.bottom - dt;
            if (!l->handle) {
                comp_layer_job_t *j = &ctx->job_layers[job_cnt++];
                memset(j, 0, sizeof(*j));
                j->is_solid = 1;
                j->is_bottom = (uint8_t)(!cleared);
                j->dl = dl; j->dt = dt; j->dw = dw; j->dh = dh;
                j->plane_alpha = l->planeAlpha;
                j->bg_color = l->backgroundColor;
                if (!cleared) { need_clear = 1; cleared = 1; }
                continue;
            }
            int sx = (int)(l->sourceCropf.left + 0.5f);
            int sy = (int)(l->sourceCropf.top + 0.5f);
            int sw = (int)(l->sourceCropf.right - l->sourceCropf.left + 0.5f);
            int sh = (int)(l->sourceCropf.bottom - l->sourceCropf.top + 0.5f);
            int fmt = ((l->handle->numFds + l->handle->numInts) > 3) ? l->handle->data[3] : 1;
            int is_bottom = (!cleared);
            int covers_full = (dl == 0 && dt == 0 && dw == w && dh == h);
            if (!cleared) {
                int fast_opaque = (l->planeAlpha == 255 && fmt != 5 &&
                                   (l->blending == HWC_BLENDING_NONE || fmt == 2 || l->blending == HWC_BLENDING_PREMULT));
                if (!(covers_full && fast_opaque)) need_clear = 1;
                cleared = 1;
            }
            void *lv = NULL;
            if (ctx->gralloc->lock(ctx->gralloc, l->handle, 0x3, 0, 0, sx + sw, sy + sh, &lv) == 0 && lv) {
                if (ctx->gralloc_sync) {
                    int64_t ts = mono_ns();
                    ctx->gralloc_sync(l->handle);
                    t_sync += (mono_ns() - ts) / 1000LL;
                }
                uint32_t ls = get_handle_stride(l->handle, sx + sw);
                int lfd = (l->handle->numFds > 0) ? l->handle->data[0] : -1;
                int want_wp = (is_bottom && covers_full && (sw != dw || sh != dh) &&
                               ctx->wp_cache && ctx->wp_cache_size >= (size_t)h * dst_stride);
                uint32_t cur_hash = want_wp ? sample_buf_hash((const uint8_t *)lv, ls, sx, sy, sw, sh) : 0;
                comp_layer_job_t *j = &ctx->job_layers[job_cnt++];
                memset(j, 0, sizeof(*j));
                if (want_wp &&
                    ctx->wp_handle == l->handle && ctx->wp_fd == lfd && ctx->wp_hash == cur_hash &&
                    ctx->wp_sx == sx && ctx->wp_sy == sy && ctx->wp_sw == sw && ctx->wp_sh == sh &&
                    ctx->wp_dw == dw && ctx->wp_dh == dh) {
                    j->use_wp_cache = 1;
                    ctx->gralloc->unlock(ctx->gralloc, l->handle);
                } else if (want_wp) {
                    blit_layer_band(ctx->wp_cache, dst_stride, w, h, 0, h, (const uint8_t *)lv, ls, fmt,
                                    sx, sy, sw, sh, dl, dt, dw, dh, l->blending, l->planeAlpha, 1);
                    ctx->wp_handle = l->handle; ctx->wp_fd = lfd; ctx->wp_hash = cur_hash;
                    ctx->wp_sx = sx; ctx->wp_sy = sy; ctx->wp_sw = sw; ctx->wp_sh = sh;
                    ctx->wp_dw = dw; ctx->wp_dh = dh;
                    j->use_wp_cache = 1;
                    ctx->gralloc->unlock(ctx->gralloc, l->handle);
                } else {
                    j->lv = (const uint8_t *)lv;
                    j->ls = ls; j->fmt = fmt;
                    j->sx = sx; j->sy = sy; j->sw = sw; j->sh = sh;
                    j->dl = dl; j->dt = dt; j->dw = dw; j->dh = dh;
                    j->blending = l->blending;
                    j->plane_alpha = l->planeAlpha;
                    j->is_bottom = (uint8_t)is_bottom;
                    locked_handles[locked_cnt++] = l->handle;
                }
            }
        }

        if (job_cnt > 0) {
            int64_t tb = mono_ns();
            ctx->job_is_fb_copy = 0;
            ctx->job_num_layers = job_cnt;
            ctx->job_need_clear = need_clear;
            ctx->job_copy_to_fb = (comp != dst_base);
            ctx->job_comp = comp;
            ctx->job_dst = dst_base;
            ctx->job_stride = dst_stride;
            ctx->job_w = w;
            ctx->job_h = h;

            pthread_mutex_lock(&ctx->job_lock);
            ctx->job_done_cnt = 0;
            ctx->job_gen++;
            pthread_cond_broadcast(&ctx->job_start_cond);
            pthread_mutex_unlock(&ctx->job_lock);

            execute_band(ctx, 0);

            pthread_mutex_lock(&ctx->job_lock);
            while (ctx->job_done_cnt < (NUM_COMP_BANDS - 1) && !ctx->stop_thread) {
                pthread_cond_wait(&ctx->job_done_cond, &ctx->job_lock);
            }
            pthread_mutex_unlock(&ctx->job_lock);
            t_blit = (mono_ns() - tb) / 1000LL;

            for (int k = 0; k < locked_cnt; k++) {
                ctx->gralloc->unlock(ctx->gralloc, locked_handles[k]);
            }
            if (save_wp && job_cnt == 1) {
                memcpy(ctx->wp_cache, comp, (size_t)h * dst_stride);
                ctx->wp_handle = save_wp_h; ctx->wp_fd = save_wp_fd; ctx->wp_hash = save_wp_hash;
                ctx->wp_sx = save_wp_sx; ctx->wp_sy = save_wp_sy; ctx->wp_sw = save_wp_sw; ctx->wp_sh = save_wp_sh;
                ctx->wp_dw = save_wp_dw; ctx->wp_dh = save_wp_dh;
            }
            did_draw = 1;
        }
        static int slow_cnt = 0;
        int64_t dt_us = (mono_ns() - t0) / 1000LL;
        if (dt_us > 12000 && ((++slow_cnt % 15) == 1)) {
            LOGI("hwc_ovl_slow: ovl=%d vis=%d dt=%lldus (flush=%lld sync=%lld par=%lld)",
                 ovl_count, job_cnt, (long long)dt_us, (long long)t_flush, (long long)t_sync, (long long)t_blit);
        }
    } else if (fb_target && fb_target->handle) {
        int alias_slot = find_fb_alias_slot(ctx, fb_target->handle, w, h);
        if (alias_slot >= 0 && !ctx->swap_rb) {
            /* Zero-copy direct pan: fb_target aliases fb0[alias_slot] directly.
             * With 3+ distinct fb_target slots (NUM_FRAMEBUFFER_SURFACE_BUFFERS=3),
             * queue FBIOPAN_DISPLAY asynchronously on pan_thread so Mali can render
             * the next slot in parallel without VSYNC blocking or tearing. */
            int pan_rc = 0;
            if (ctx->num_bufs >= 3 && ctx->fb_slot_cnt >= 3) {
                pthread_mutex_lock(&ctx->pan_lock);
                ctx->pan_next_buf = alias_slot;
                ctx->pan_pending = 1;
                pthread_cond_signal(&ctx->pan_cond);
                pthread_mutex_unlock(&ctx->pan_lock);
            } else {
                drain_pan_thread(ctx);
                ctx->vinfo.yoffset = (uint32_t)(alias_slot * h);
                ctx->vinfo.activate = FB_ACTIVATE_VBL;
                pan_rc = ioctl(ctx->fb_fd, FBIOPAN_DISPLAY, &ctx->vinfo);
                if (pan_rc == 0) {
                    ctx->last_pan_ns = mono_ns();
                }
                pthread_mutex_lock(&ctx->pan_lock);
                ctx->pan_display_buf = alias_slot;
                pthread_mutex_unlock(&ctx->pan_lock);
            }
            ctx->cur_buf = alias_slot;
            static int zc_cnt = 0;
            zc_cnt++;
            if (zc_cnt <= 5 || (zc_cnt % 600) == 0) {
                LOGI("hwc_zc #%d: slot=%d yoff=%u async=%d pan=%d",
                     zc_cnt, alias_slot, (uint32_t)(alias_slot * h),
                     (ctx->num_bufs >= 3 && ctx->fb_slot_cnt >= 3) ? 1 : 0, pan_rc);
            }
            return 0;
        }
        void *vaddr = NULL;
        if (ctx->gralloc->lock(ctx->gralloc, fb_target->handle, 0x3, 0, 0, w, h, &vaddr) == 0 && vaddr) {
            if (ctx->gralloc_sync) {
                ctx->gralloc_sync(fb_target->handle);
            } else if (ctx->ion_fd >= 0 && ctx->ion_flush_all) {
                ctx->ion_flush_all(ctx->ion_fd);
            }
            uint32_t src_stride = get_handle_stride(fb_target->handle, w);
            ctx->job_is_fb_copy = 1;
            ctx->job_fb_src = (const uint8_t *)vaddr;
            ctx->job_fb_src_stride = src_stride;
            ctx->job_fb_swap_rb = ctx->swap_rb;
            ctx->job_dst = dst_base;
            ctx->job_stride = dst_stride;
            ctx->job_w = w;
            ctx->job_h = h;

            pthread_mutex_lock(&ctx->job_lock);
            ctx->job_done_cnt = 0;
            ctx->job_gen++;
            pthread_cond_broadcast(&ctx->job_start_cond);
            pthread_mutex_unlock(&ctx->job_lock);

            execute_band(ctx, 0);

            pthread_mutex_lock(&ctx->job_lock);
            while (ctx->job_done_cnt < (NUM_COMP_BANDS - 1) && !ctx->stop_thread) {
                pthread_cond_wait(&ctx->job_done_cond, &ctx->job_lock);
            }
            pthread_mutex_unlock(&ctx->job_lock);

            ctx->gralloc->unlock(ctx->gralloc, fb_target->handle);
            did_draw = 1;
        }
    }

    if (did_draw) {
        __sync_synchronize();
#if defined(__arm__)
        __asm__ __volatile__("dsb sy" ::: "memory");
#endif
        int pan_rc = 0;
        if (ctx->num_bufs > 1) {
            pthread_mutex_lock(&ctx->pan_lock);
            ctx->pan_next_buf = next_buf;
            ctx->pan_pending = 1;
            pthread_cond_signal(&ctx->pan_cond);
            pthread_mutex_unlock(&ctx->pan_lock);
        } else {
            ctx->vinfo.yoffset = (uint32_t)(next_buf * h);
            ctx->vinfo.activate = FB_ACTIVATE_VBL;
            pan_rc = ioctl(ctx->fb_fd, FBIOPAN_DISPLAY, &ctx->vinfo);
            if (pan_rc == 0) {
                ctx->last_pan_ns = mono_ns();
            }
        }
        static int frame_cnt = 0;
        frame_cnt++;
        if (frame_cnt <= 5 || (frame_cnt % 300) == 0) {
            LOGI("hwc_set #%d: ovl=%d next=%d yoff=%u pan=%d",
                 frame_cnt, ovl_count, next_buf, (uint32_t)(next_buf * h), pan_rc);
        }
        ctx->cur_buf = next_buf;
    }
    return 0;
}

static int hwc_eventControl(hwc_composer_device_1_t *dev, int disp, int event, int enabled) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)dev;
    if (disp == 0 && event == 0) {
        ctx->vsync_enabled = enabled ? 1 : 0;
        return 0;
    }
    return -EINVAL;
}

static void set_gpu_opp(const char *val) {
    int fd = open("/proc/gpufreq/gpufreq_opp_freq", O_WRONLY);
    if (fd >= 0) {
        ssize_t r = write(fd, val, strlen(val));
        (void)r;
        close(fd);
    }
}

static int hwc_blank(hwc_composer_device_1_t *dev, int disp, int blank) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)dev;
    LOGI("hwc_blank disp=%d mode=%d -> %s", disp, blank, (blank == 0) ? "POWERDOWN" : "UNBLANK");
    if (disp == 0 && ctx->fb_fd >= 0) {
        drain_pan_thread(ctx); ioctl(ctx->fb_fd, FBIOBLANK, (blank == 0) ? FB_BLANK_POWERDOWN : FB_BLANK_UNBLANK);
        set_gpu_opp((blank == 0) ? "0\n" : "598000\n");
    }
    return 0;
}

static int hwc_setPowerMode(hwc_composer_device_1_t *dev, int disp, int mode) {
    return hwc_blank(dev, disp, mode);
}

static int hwc_query(hwc_composer_device_1_t *dev, int what, int *value) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)dev;
    if (what == 0) { *value = (int)ctx->period_ns; return 0; }
    if (what == 1) { *value = 0; return 0; }
    return -EINVAL;
}

static void hwc_registerProcs(hwc_composer_device_1_t *dev, const hwc_procs_t *procs) {
    ((fb_hwc_ctx_t *)dev)->procs = procs;
}

static void hwc_dump(hwc_composer_device_1_t *dev, char *buff, int buff_len) {
    (void)dev;
    if (buff && buff_len > 0) buff[0] = '\0';
}

static int hwc_getDisplayConfigs(hwc_composer_device_1_t *dev, int disp, uint32_t *configs, size_t *numConfigs) {
    (void)dev;
    if (disp != 0 || !numConfigs || *numConfigs == 0) return -EINVAL;
    configs[0] = 0;
    *numConfigs = 1;
    return 0;
}

static int hwc_getDisplayAttributes(hwc_composer_device_1_t *dev, int disp, uint32_t config, const uint32_t *attributes, int32_t *values) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)dev;
    (void)config;
    if (disp != 0) return -EINVAL;
    for (int i = 0; attributes[i] != 0; i++) {
        switch (attributes[i]) {
            case 1: values[i] = (int32_t)ctx->period_ns; break;
            case 2: values[i] = (int32_t)ctx->vinfo.xres; break;
            case 3: values[i] = (int32_t)ctx->vinfo.yres; break;
            case 4: values[i] = 220000; break;
            case 5: values[i] = 220000; break;
            default: values[i] = 0; break;
        }
    }
    return 0;
}

static int hwc_getActiveConfig(hwc_composer_device_1_t *dev, int disp) {
    (void)dev; (void)disp;
    return 0;
}

static int hwc_setActiveConfig(hwc_composer_device_1_t *dev, int disp, int index) {
    (void)dev; (void)disp; (void)index;
    return 0;
}

static int hwc_close(hw_device_t *device) {
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)device;
    ctx->stop_thread = 1;
    pthread_mutex_lock(&ctx->pan_lock);
    pthread_cond_broadcast(&ctx->pan_cond);
    pthread_mutex_unlock(&ctx->pan_lock);
    pthread_mutex_lock(&ctx->job_lock);
    pthread_cond_broadcast(&ctx->job_start_cond);
    pthread_cond_broadcast(&ctx->job_done_cond);
    pthread_mutex_unlock(&ctx->job_lock);
    for (int i = 0; i < NUM_COMP_BANDS - 1; i++) {
        pthread_join(ctx->workers[i].thread, NULL);
    }
    pthread_join(ctx->pan_thread, NULL);
    pthread_join(ctx->vsync_thread, NULL);
    pthread_cond_destroy(&ctx->job_done_cond);
    pthread_cond_destroy(&ctx->job_start_cond);
    pthread_mutex_destroy(&ctx->job_lock);
    pthread_cond_destroy(&ctx->pan_cond);
    pthread_mutex_destroy(&ctx->pan_lock);
    if (ctx->wp_cache) free(ctx->wp_cache);
    if (ctx->shadow_buf) free(ctx->shadow_buf);
    if (ctx->fb_map && ctx->fb_map != MAP_FAILED) munmap(ctx->fb_map, ctx->fb_size);
    if (ctx->fb_fd >= 0) close(ctx->fb_fd);
    if (ctx->ion_fd >= 0) close(ctx->ion_fd);
    free(ctx);
    return 0;
}

static int hwc_open(const hw_module_t *module, const char *name, hw_device_t **device) {
    if (strcmp(name, "composer") != 0) return -EINVAL;
    fb_hwc_ctx_t *ctx = (fb_hwc_ctx_t *)calloc(1, sizeof(fb_hwc_ctx_t));
    if (!ctx) return -ENOMEM;

    ctx->dev.common.tag = 0x48574454;
    ctx->dev.common.version = 0x01040001;
    ctx->dev.common.module = (hw_module_t *)module;
    ctx->dev.common.close = hwc_close;
    ctx->dev.prepare = hwc_prepare;
    ctx->dev.set = hwc_set;
    ctx->dev.eventControl = hwc_eventControl;
    ctx->dev.blank = hwc_blank;
    ctx->dev.query = hwc_query;
    ctx->dev.registerProcs = hwc_registerProcs;
    ctx->dev.dump = hwc_dump;
    ctx->dev.getDisplayConfigs = hwc_getDisplayConfigs;
    ctx->dev.getDisplayAttributes = hwc_getDisplayAttributes;
    ctx->dev.getActiveConfig = hwc_getActiveConfig;
    ctx->dev.setActiveConfig = hwc_setActiveConfig;
    ctx->dev.setPowerMode = hwc_setPowerMode;

    ctx->period_ns = 16747613LL;
    ctx->fb_fd = open("/dev/graphics/fb0", O_RDWR);
    if (ctx->fb_fd >= 0) {
        ioctl(ctx->fb_fd, FBIOGET_VSCREENINFO, &ctx->vinfo);
        ioctl(ctx->fb_fd, FBIOGET_FSCREENINFO, &ctx->finfo);
        ctx->fb_size = ctx->finfo.smem_len;
        ctx->fb_map = (uint8_t *)mmap(NULL, ctx->fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, ctx->fb_fd, 0);
        if (ctx->fb_map == MAP_FAILED) ctx->fb_map = NULL;
        if (ctx->fb_map) memset(ctx->fb_map, 0, ctx->fb_size);
        ioctl(ctx->fb_fd, FBIOBLANK, FB_BLANK_UNBLANK);
        ctx->num_bufs = (ctx->vinfo.yres > 0) ? (int)(ctx->vinfo.yres_virtual / ctx->vinfo.yres) : 1;
        if (ctx->num_bufs > 3) ctx->num_bufs = 3;
        if (ctx->num_bufs < 1) ctx->num_bufs = 1;
        ctx->swap_rb = (ctx->vinfo.red.offset == 16) ? 1 : 0;
        ctx->shadow_size = (size_t)ctx->vinfo.yres * ctx->finfo.line_length;
        ctx->shadow_buf = (uint8_t *)calloc(1, ctx->shadow_size);
        ctx->wp_cache_size = ctx->shadow_size;
        ctx->wp_cache = (uint8_t *)calloc(1, ctx->wp_cache_size);
        LOGI("fb0 opened: %ux%u (virt %ux%u) stride=%u bufs=%d red_off=%u shadow=%p",
             ctx->vinfo.xres, ctx->vinfo.yres, ctx->vinfo.xres_virtual, ctx->vinfo.yres_virtual,
             ctx->finfo.line_length, ctx->num_bufs, ctx->vinfo.red.offset, ctx->shadow_buf);
    } else {
        ctx->vinfo.xres = 540;
        ctx->vinfo.yres = 960;
        LOGE("failed to open /dev/graphics/fb0: %d", errno);
    }

    ctx->ion_fd = -1;
    void *ion_lib = dlopen("/system/lib/libion_mtx.so", RTLD_NOW);
    if (!ion_lib) ion_lib = dlopen("/vendor/lib/libion_mtx.so", RTLD_NOW);
    if (ion_lib) {
        int (*ion_open_fn)(const char *) = (int (*)(const char *))dlsym(ion_lib, "mt_ion_open");
        ctx->ion_flush_all = (int (*)(int))dlsym(ion_lib, "ion_cache_sync_flush_all");
        if (ion_open_fn && ctx->ion_flush_all) {
            ctx->ion_fd = ion_open_fn("hwc_fb");
            LOGI("ion cache flush enabled: fd=%d", ctx->ion_fd);
        }
    }

    void *hw_lib = dlopen("libhardware.so", RTLD_NOW);
    if (hw_lib) {
        hw_get_module_fn fn = (hw_get_module_fn)dlsym(hw_lib, "hw_get_module");
        const hw_module_t *gm = NULL;
        if (fn && fn("gralloc", &gm) == 0 && gm) {
            ctx->gralloc = (const gralloc_module_t *)gm;
            if (gm->dso) {
                ctx->gralloc_sync = (void (*)(const void *))dlsym(gm->dso, "_Z20gralloc_backend_syncP16private_handle_t");
            }
            LOGI("gralloc module loaded: %s sync=%p", gm->name ? gm->name : "unknown", ctx->gralloc_sync);
        }
    }

    pthread_mutex_init(&ctx->pan_lock, NULL);
    pthread_cond_init(&ctx->pan_cond, NULL);
    ctx->pan_display_buf = 0;
    ctx->pan_inflight_buf = -1;
    pthread_mutex_init(&ctx->job_lock, NULL);
    pthread_cond_init(&ctx->job_start_cond, NULL);
    pthread_cond_init(&ctx->job_done_cond, NULL);
    for (int i = 0; i < NUM_COMP_BANDS - 1; i++) {
        ctx->workers[i].ctx = ctx;
        ctx->workers[i].band_id = i + 1;
        pthread_create(&ctx->workers[i].thread, NULL, band_worker_loop, &ctx->workers[i]);
    }
    pthread_create(&ctx->pan_thread, NULL, pan_loop, ctx);
    pthread_create(&ctx->vsync_thread, NULL, vsync_loop, ctx);
    *device = &ctx->dev.common;
    return 0;
}

static hw_module_methods_t hwc_methods = {
    .open = hwc_open,
};

hw_module_t HMI = {
    .tag = 0x48574D54,
    .module_api_version = 0x0104,
    .hal_api_version = 0,
    .id = "hwcomposer",
    .name = "MT6735 Direct-OVL HWC 1.4",
    .author = "baopemp",
    .methods = &hwc_methods,
};
