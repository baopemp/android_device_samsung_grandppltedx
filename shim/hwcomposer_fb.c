#include <stddef.h>
#include <stdint.h>

extern int open(const char *path, int flags, ...);
extern int close(int fd);
extern int pipe(int pipefd[2]);
extern long read(int fd, void *buf, size_t count);
extern long write(int fd, const void *buf, size_t count);
extern int poll(void *fds, unsigned long nfds, int timeout);
extern int fcntl(int fd, int cmd, ...);
extern int ioctl(int fd, unsigned long req, ...);
extern void *mmap(void *addr, size_t len, int prot, int flags, int fd, long off);
extern int munmap(void *addr, size_t len);
extern void *calloc(size_t nmemb, size_t size);
extern void free(void *ptr);
extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *s, int c, size_t n);
extern int strcmp(const char *a, const char *b);
extern int clock_gettime(int clk_id, void *tp);
extern int pthread_create(void *thread, const void *attr, void *(*start_routine)(void *), void *arg);
extern void *dlopen(const char *filename, int flag);
extern void *dlsym(void *handle, const char *symbol);

typedef int (*pfn_sync_wait)(int fd, int timeout);
typedef int (*pfn_hw_get_module)(const char *id, const void **module);
static pfn_sync_wait g_sync_wait = (pfn_sync_wait)0;
static pfn_hw_get_module g_hw_get_module = (pfn_hw_get_module)0;

#define O_RDWR 2
#define O_NONBLOCK 04000
#define F_GETFL 3
#define F_SETFL 4
#define POLLIN 1
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_FAILED ((void *)-1)
#define CLOCK_MONOTONIC 1

struct pollfd_k {
    int fd;
    short events;
    short revents;
};

static void neon_memcpy_fast(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    size_t chunks = n >> 6;
    if (chunks) {
        __asm__ volatile (
            "1:\n"
            "pld [%1, #256]\n"
            "vld1.64 {d0-d3}, [%1]!\n"
            "vld1.64 {d4-d7}, [%1]!\n"
            "subs %2, %2, #1\n"
            "vst1.64 {d0-d3}, [%0]!\n"
            "vst1.64 {d4-d7}, [%0]!\n"
            "bne 1b\n"
            : "+r"(d), "+r"(s), "+r"(chunks)
            :
            : "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7", "cc", "memory"
        );
    }
    size_t rem = n & 63U;
    if (rem) {
        memcpy(d, s, rem);
    }
}

#define FBIOGET_VSCREENINFO 0x4600
#define FBIOPUT_VSCREENINFO 0x4601
#define FBIOGET_FSCREENINFO 0x4602
#define FBIOPAN_DISPLAY     0x4606
#define FBIOBLANK           0x4611
#define FBIO_WAITFORVSYNC   0x40044620U
#define DISP_IOCTL_WAIT_VSYNC 0x40184fd5U
#define FB_BLANK_UNBLANK    0
#define FB_BLANK_POWERDOWN  4

struct disp_vsync_cfg {
    uint32_t session_id;
    uint32_t vsync_cnt;
    uint64_t vsync_ts;
    uint64_t pad;
};

struct fb_bitfield {
    uint32_t offset;
    uint32_t length;
    uint32_t msb_right;
};

struct fb_var_screeninfo {
    uint32_t xres;
    uint32_t yres;
    uint32_t xres_virtual;
    uint32_t yres_virtual;
    uint32_t xoffset;
    uint32_t yoffset;
    uint32_t bits_per_pixel;
    uint32_t grayscale;
    struct fb_bitfield red;
    struct fb_bitfield green;
    struct fb_bitfield blue;
    struct fb_bitfield transp;
    uint32_t nonstd;
    uint32_t activate;
    uint32_t height;
    uint32_t width;
    uint32_t accel_flags;
    uint32_t pixclock;
    uint32_t left_margin;
    uint32_t right_margin;
    uint32_t upper_margin;
    uint32_t lower_margin;
    uint32_t hsync_len;
    uint32_t vsync_len;
    uint32_t sync;
    uint32_t vmode;
    uint32_t rotate;
    uint32_t colorspace;
    uint32_t reserved[4];
};

struct fb_fix_screeninfo {
    char id[16];
    unsigned long smem_start;
    uint32_t smem_len;
    uint32_t type;
    uint32_t type_aux;
    uint32_t visual;
    uint16_t xpanstep;
    uint16_t ypanstep;
    uint16_t ywrapstep;
    uint32_t line_length;
    unsigned long mmio_start;
    uint32_t mmio_len;
    uint32_t accel;
    uint16_t capabilities;
    uint16_t reserved[2];
};

struct timespec_k {
    long tv_sec;
    long tv_nsec;
};

typedef struct hw_module_methods_t {
    int (*open)(const void *module, const char *id, void **device);
} hw_module_methods_t;

typedef struct hw_module_t {
    uint32_t tag;
    uint16_t module_api_version;
    uint16_t hal_api_version;
    const char *id;
    const char *name;
    const char *author;
    hw_module_methods_t *methods;
    void *dso;
    uint32_t reserved[32 - 7];
} hw_module_t;

typedef struct hw_device_t {
    uint32_t tag;
    uint32_t version;
    hw_module_t *module;
    uint32_t reserved[12];
    int (*close)(struct hw_device_t *device);
} hw_device_t;

typedef struct gralloc_module_t {
    hw_module_t common;
    int (*registerBuffer)(const struct gralloc_module_t *module, const void *handle);
    int (*unregisterBuffer)(const struct gralloc_module_t *module, const void *handle);
    int (*lock)(const struct gralloc_module_t *module, const void *handle, int usage,
                int l, int t, int w, int h, void **vaddr);
    int (*unlock)(const struct gralloc_module_t *module, const void *handle);
    int (*perform)(const struct gralloc_module_t *module, int operation, ...);
    int (*lock_ycbcr)(const struct gralloc_module_t *module, const void *handle, int usage,
                      int l, int t, int w, int h, void *ycbcr);
    void *reserved_proc[6];
} gralloc_module_t;

typedef struct hwc_rect {
    int32_t left, top, right, bottom;
} hwc_rect_t;

typedef struct hwc_region {
    size_t numRects;
    const hwc_rect_t *rects;
} hwc_region_t;

typedef struct hwc_layer_1 {
    int32_t compositionType;
    uint32_t hints;
    uint32_t flags;
    const void *handle;
    uint32_t transform;
    int32_t blending;
    hwc_rect_t sourceCrop;
    hwc_rect_t displayFrame;
    hwc_region_t visibleRegionScreen;
    int acquireFenceFd;
    int releaseFenceFd;
    uint8_t planeAlpha;
    uint8_t _pad[3];
    int32_t reserved[5];
} hwc_layer_1_t;

typedef struct hwc_display_contents_1 {
    int retireFenceFd;
    void *dpy;
    void *sur;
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
    int (*getDisplayAttributes)(struct hwc_composer_device_1 *dev, int disp, uint32_t config,
                                const uint32_t *attributes, int32_t *values);
    void *reserved_proc[4];
} hwc_composer_device_1_t;

struct fb_hwc_ctx {
    hwc_composer_device_1_t device;
    int fb_fd;
    int disp_fd;
    uint8_t *fb_base;
    size_t fb_size;
    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    const gralloc_module_t *gralloc;
    const hwc_procs_t *procs;
    volatile int vsync_enabled;
    volatile int stop_thread;
    volatile int is_blanked;
    uint32_t swap_idx;
};

static int wait_hw_vsync(struct fb_hwc_ctx *ctx, int64_t *ts_out) {
    uint32_t crt = 0;
    if (ctx->fb_fd >= 0 && ioctl(ctx->fb_fd, FBIO_WAITFORVSYNC, &crt) == 0) {
        if (ts_out) {
            struct timespec_k now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            *ts_out = (int64_t)now.tv_sec * 1000000000LL + (int64_t)now.tv_nsec;
        }
        return 0;
    }
    if (ctx->disp_fd >= 0) {
        struct disp_vsync_cfg cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.session_id = 0x10000U;
        if (ioctl(ctx->disp_fd, DISP_IOCTL_WAIT_VSYNC, &cfg) == 0) {
            if (ts_out) {
                if (cfg.vsync_ts > 0) {
                    *ts_out = (int64_t)cfg.vsync_ts;
                } else {
                    struct timespec_k now;
                    clock_gettime(CLOCK_MONOTONIC, &now);
                    *ts_out = (int64_t)now.tv_sec * 1000000000LL + (int64_t)now.tv_nsec;
                }
            }
            return 0;
        }
    }
    return -1;
}

static void *vsync_loop(void *arg) {
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)arg;
    struct pollfd_k dummy;
    dummy.fd = -1;
    dummy.events = 0;
    while (!ctx->stop_thread) {
        int64_t ts = 0;
        if (ctx->is_blanked || !ctx->vsync_enabled) {
            poll(&dummy, 0, 16);
            continue;
        }
        if (wait_hw_vsync(ctx, &ts) != 0) {
            poll(&dummy, 0, 16);
            struct timespec_k now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            ts = (int64_t)now.tv_sec * 1000000000LL + (int64_t)now.tv_nsec;
        }
        if (ctx->vsync_enabled && !ctx->is_blanked && ctx->procs && ctx->procs->vsync) {
            ctx->procs->vsync(ctx->procs, 0, ts);
        }
    }
    return (void *)0;
}

static int hwc_prepare(hwc_composer_device_1_t *dev, size_t numDisplays, hwc_display_contents_1_t **displays) {
    (void)dev;
    if (!displays || numDisplays == 0 || !displays[0]) return 0;
    hwc_display_contents_1_t *d = displays[0];
    for (size_t i = 0; i < d->numHwLayers; i++) {
        if (d->hwLayers[i].compositionType != 3) {
            d->hwLayers[i].compositionType = 0;
        }
        d->hwLayers[i].hints = 0;
    }
    return 0;
}

static int hwc_set(hwc_composer_device_1_t *dev, size_t numDisplays, hwc_display_contents_1_t **displays) {
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)dev;
    if (!displays || numDisplays == 0 || !displays[0]) return 0;
    hwc_display_contents_1_t *d = displays[0];

    for (size_t i = 0; i < d->numHwLayers; i++) {
        hwc_layer_1_t *layer = &d->hwLayers[i];
        if (layer->compositionType == 3 && layer->handle && ctx->gralloc && ctx->fb_base) {
            if (layer->acquireFenceFd >= 0) {
                if (g_sync_wait) g_sync_wait(layer->acquireFenceFd, 1000);
                close(layer->acquireFenceFd);
                layer->acquireFenceFd = -1;
            }
            void *vaddr = (void *)0;
            uint32_t w = ctx->vinfo.xres;
            uint32_t h = ctx->vinfo.yres;
            if (ctx->gralloc->lock(ctx->gralloc, layer->handle, 3, 0, 0, (int)w, (int)h, &vaddr) == 0 && vaddr) {
                uint32_t yoff = 0;
                if (ctx->vinfo.yres_virtual >= h * 2) {
                    ctx->swap_idx ^= 1;
                    yoff = ctx->swap_idx ? h : 0;
                }
                uint8_t *dst = ctx->fb_base + (size_t)yoff * ctx->finfo.line_length;
                const uint8_t *src = (const uint8_t *)vaddr;
                uint32_t src_stride = ((w + 31) & ~31U) * 4;
                if (src_stride == ctx->finfo.line_length) {
                    neon_memcpy_fast(dst, src, (size_t)h * ctx->finfo.line_length);
                } else {
                    if (src_stride > ctx->finfo.line_length) src_stride = ctx->finfo.line_length;
                    uint32_t row_bytes = w * 4;
                    for (uint32_t y = 0; y < h; y++) {
                        neon_memcpy_fast(dst + (size_t)y * ctx->finfo.line_length, src + (size_t)y * src_stride, row_bytes);
                    }
                }
                ctx->gralloc->unlock(ctx->gralloc, layer->handle);
                ctx->vinfo.yoffset = yoff;
                ioctl(ctx->fb_fd, FBIOPAN_DISPLAY, &ctx->vinfo);
                wait_hw_vsync(ctx, (int64_t *)0);
            }
        } else if (layer->acquireFenceFd >= 0) {
            close(layer->acquireFenceFd);
            layer->acquireFenceFd = -1;
        }
        layer->releaseFenceFd = -1;
    }
    d->retireFenceFd = -1;
    return 0;
}

static int hwc_event_control(hwc_composer_device_1_t *dev, int disp, int event, int enabled) {
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)dev;
    if (disp == 0 && event == 0) {
        ctx->vsync_enabled = enabled ? 1 : 0;
        return 0;
    }
    return -22;
}

static int hwc_blank(hwc_composer_device_1_t *dev, int disp, int blank) {
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)dev;
    if (disp != 0) return -22;
    ctx->is_blanked = blank ? 1 : 0;
    ioctl(ctx->fb_fd, FBIOBLANK, blank ? FB_BLANK_POWERDOWN : FB_BLANK_UNBLANK);
    if (blank) {
        int bfd = open("/sys/class/leds/lcd-backlight/brightness", 1);
        if (bfd >= 0) {
            write(bfd, "0\n", 2);
            close(bfd);
        }
    }
    return 0;
}

static int hwc_query(hwc_composer_device_1_t *dev, int what, int *value) {
    (void)dev;
    if (!value) return -22;
    if (what == 1) { *value = 1; return 0; }
    if (what == 2) { *value = 16666667; return 0; }
    return -22;
}

static void hwc_register_procs(hwc_composer_device_1_t *dev, const hwc_procs_t *procs) {
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)dev;
    ctx->procs = procs;
}

static void hwc_dump(hwc_composer_device_1_t *dev, char *buff, int buff_len) {
    (void)dev;
    if (buff && buff_len > 0) buff[0] = '\0';
}

static int hwc_get_display_configs(hwc_composer_device_1_t *dev, int disp, uint32_t *configs, size_t *numConfigs) {
    (void)dev;
    if (disp != 0 || !numConfigs || *numConfigs == 0) return -22;
    configs[0] = 0;
    *numConfigs = 1;
    return 0;
}

static int hwc_get_display_attributes(hwc_composer_device_1_t *dev, int disp, uint32_t config,
                                      const uint32_t *attributes, int32_t *values) {
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)dev;
    if (disp != 0 || config != 0) return -22;
    for (int i = 0; attributes[i] != 0; i++) {
        switch (attributes[i]) {
            case 1: values[i] = 16666667; break;
            case 2: values[i] = (int32_t)ctx->vinfo.xres; break;
            case 3: values[i] = (int32_t)ctx->vinfo.yres; break;
            case 4: values[i] = 220000; break;
            case 5: values[i] = 220000; break;
            default: return -22;
        }
    }
    return 0;
}

static int hwc_close(hw_device_t *dev) {
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)dev;
    if (!ctx) return 0;
    ctx->stop_thread = 1;
    if (ctx->fb_base && ctx->fb_base != MAP_FAILED) munmap(ctx->fb_base, ctx->fb_size);
    if (ctx->disp_fd >= 0) close(ctx->disp_fd);
    if (ctx->fb_fd >= 0) close(ctx->fb_fd);
    free(ctx);
    return 0;
}

static int hwc_open(const void *module, const char *name, void **device) {
    if (!name || strcmp(name, "composer") != 0) return -22;
    struct fb_hwc_ctx *ctx = (struct fb_hwc_ctx *)calloc(1, sizeof(struct fb_hwc_ctx));
    if (!ctx) return -12;

    ctx->fb_fd = open("/dev/graphics/fb0", O_RDWR);
    ctx->disp_fd = open("/dev/mtk_disp_mgr", O_RDWR);
    if (ctx->fb_fd < 0) {
        free(ctx);
        return -19;
    }
    if (ioctl(ctx->fb_fd, FBIOGET_VSCREENINFO, &ctx->vinfo) < 0 ||
        ioctl(ctx->fb_fd, FBIOGET_FSCREENINFO, &ctx->finfo) < 0) {
        close(ctx->fb_fd);
        free(ctx);
        return -22;
    }
    if (ctx->vinfo.xres == 0) ctx->vinfo.xres = 540;
    if (ctx->vinfo.yres == 0) ctx->vinfo.yres = 960;
    ctx->fb_size = ctx->finfo.smem_len ? ctx->finfo.smem_len : (size_t)ctx->finfo.line_length * ctx->vinfo.yres_virtual;
    ctx->fb_base = (uint8_t *)mmap((void *)0, ctx->fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, ctx->fb_fd, 0);
    if (ctx->fb_base == MAP_FAILED) {
        ctx->fb_base = (uint8_t *)0;
    }

    if (!g_hw_get_module) {
        void *h = dlopen("libhardware.so", 1);
        if (h) g_hw_get_module = (pfn_hw_get_module)dlsym(h, "hw_get_module");
    }
    if (!g_sync_wait) {
        void *s = dlopen("libsync.so", 1);
        if (s) g_sync_wait = (pfn_sync_wait)dlsym(s, "sync_wait");
    }
    const void *gmod = (const void *)0;
    if (g_hw_get_module && g_hw_get_module("gralloc", &gmod) == 0) {
        ctx->gralloc = (const gralloc_module_t *)gmod;
    }

    ctx->device.common.tag = 0x48574454U;
    ctx->device.common.version = 0x01010001U;
    ctx->device.common.module = (hw_module_t *)module;
    ctx->device.common.close = hwc_close;
    ctx->device.prepare = hwc_prepare;
    ctx->device.set = hwc_set;
    ctx->device.eventControl = hwc_event_control;
    ctx->device.blank = hwc_blank;
    ctx->device.query = hwc_query;
    ctx->device.registerProcs = hwc_register_procs;
    ctx->device.dump = hwc_dump;
    ctx->device.getDisplayConfigs = hwc_get_display_configs;
    ctx->device.getDisplayAttributes = hwc_get_display_attributes;

    unsigned long tid = 0;
    pthread_create(&tid, (const void *)0, vsync_loop, ctx);

    *device = &ctx->device.common;
    return 0;
}

static hw_module_methods_t hwc_module_methods = {
    .open = hwc_open,
};

hw_module_t HMI = {
    .tag = 0x48574d54U,
    .module_api_version = 1,
    .hal_api_version = 0,
    .id = "hwcomposer",
    .name = "MT6735 FBDev HWC 1.1",
    .author = "cm11-grandppltedx",
    .methods = &hwc_module_methods,
};
