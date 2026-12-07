#include <dlfcn.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern int __android_log_print(int prio, const char *tag, const char *fmt, ...);

#define LOG_TAG "CameraMT6735Wrap"
#define ALOGE(...) __android_log_print(6, LOG_TAG, __VA_ARGS__)
#define ALOGI(...) __android_log_print(4, LOG_TAG, __VA_ARGS__)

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

typedef struct kk_camera_info {
    int facing;
    int orientation;
    uint32_t device_version;
    const void *static_camera_characteristics;
} kk_camera_info_t;

typedef struct mm_camera_info {
    int facing;
    int orientation;
    uint32_t device_version;
    const void *static_camera_characteristics;
    int resource_cost;
    char **conflicting_devices;
    size_t conflicting_devices_length;
    uint32_t pad[8];
} mm_camera_info_t;

typedef struct kk_camera_module_callbacks {
    void (*camera_device_status_change)(const void *callbacks, int camera_id, int new_status);
} kk_camera_module_callbacks_t;

typedef struct mm_camera_module_callbacks {
    void (*camera_device_status_change)(const void *callbacks, int camera_id, int new_status);
    void (*torch_mode_status_change)(const void *callbacks, const char *camera_id, int new_status);
} mm_camera_module_callbacks_t;

typedef struct mm_camera_module {
    hw_module_t common;
    int (*get_number_of_cameras)(void);
    int (*get_camera_info)(int camera_id, mm_camera_info_t *info);
    int (*set_callbacks)(const mm_camera_module_callbacks_t *callbacks);
    void (*get_vendor_tag_ops)(void *ops);
    int (*open_legacy)(const void *module, const char *id, uint32_t halVersion, void **device);
    int (*set_torch_mode)(const char *camera_id, int enabled);
    void *reserved[6];
} mm_camera_module_t;

typedef struct kk_camera_module {
    hw_module_t common;
    int (*get_number_of_cameras)(void);
    int (*get_camera_info)(int camera_id, kk_camera_info_t *info);
    int (*set_callbacks)(const kk_camera_module_callbacks_t *callbacks);
    void (*get_vendor_tag_ops)(void *ops);
    void *reserved[8];
} kk_camera_module_t;

typedef struct camera_device camera_device_t;
typedef struct camera_device_ops {
    int (*set_preview_window)(camera_device_t *dev, void *window);
    void (*set_callbacks)(camera_device_t *dev, void *notify_cb, void *data_cb,
                          void *data_cb_timestamp, void *get_memory, void *user);
    void (*enable_msg_type)(camera_device_t *dev, int32_t msg_type);
    void (*disable_msg_type)(camera_device_t *dev, int32_t msg_type);
    int (*msg_type_enabled)(camera_device_t *dev, int32_t msg_type);
    int (*start_preview)(camera_device_t *dev);
    void (*stop_preview)(camera_device_t *dev);
    int (*preview_enabled)(camera_device_t *dev);
    int (*store_meta_data_in_buffers)(camera_device_t *dev, int enable);
    int (*start_recording)(camera_device_t *dev);
    void (*stop_recording)(camera_device_t *dev);
    int (*recording_enabled)(camera_device_t *dev);
    void (*release_recording_frame)(camera_device_t *dev, const void *opaque);
    int (*auto_focus)(camera_device_t *dev);
    int (*cancel_auto_focus)(camera_device_t *dev);
    int (*take_picture)(camera_device_t *dev);
    int (*cancel_picture)(camera_device_t *dev);
    int (*set_parameters)(camera_device_t *dev, const char *parms);
    char *(*get_parameters)(camera_device_t *dev);
    void (*put_parameters)(camera_device_t *dev, char *parms);
    int (*send_command)(camera_device_t *dev, int32_t cmd, int32_t arg1, int32_t arg2);
    void (*release)(camera_device_t *dev);
    int (*dump)(camera_device_t *dev, int fd);
} camera_device_ops_t;

struct camera_device {
    hw_device_t common;
    camera_device_ops_t *ops;
    void *priv;
};

typedef void (*notify_cb_t)(int32_t msg_type, int32_t ext1, int32_t ext2, void *user);
typedef void (*data_cb_t)(int32_t msg_type, const void *data, unsigned int index, void *metadata, void *user);
typedef void (*data_cb_ts_t)(int64_t timestamp, int32_t msg_type, const void *data, unsigned int index, void *user);
typedef void *(*get_memory_cb_t)(int fd, size_t buf_size, unsigned int num_bufs, void *user);

typedef struct camera_memory_v1 {
    void *data;
    size_t size;
    void *handle;
    void (*release)(struct camera_memory_v1 *mem);
} camera_memory_v1_t;

typedef struct cam_wrapper_dev {
    camera_device_t device;
    camera_device_ops_t ops;
    camera_device_t *real;
    notify_cb_t orig_notify;
    data_cb_t orig_data;
    data_cb_ts_t orig_data_ts;
    get_memory_cb_t orig_get_memory;
    void *orig_user;
    int rec_w;
    int rec_h;
    int rec_fmt;
    volatile int active;
    volatile int stop_guard;
} cam_wrapper_dev_t;

typedef struct notify_item {
    cam_wrapper_dev_t *dev;
    notify_cb_t fn;
    int32_t msg_type;
    int32_t ext1;
    int32_t ext2;
    void *user;
} notify_item_t;

#define NOTIFY_Q_SIZE 64
static pthread_mutex_t g_nq_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_nq_cond = PTHREAD_COND_INITIALIZER;
static notify_item_t g_nq[NOTIFY_Q_SIZE];
static int g_nq_head = 0;
static int g_nq_tail = 0;
static int g_nq_started = 0;
static cam_wrapper_dev_t *g_active_dev = NULL;

static void *notify_worker_fn(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&g_nq_lock);
        while (g_nq_head == g_nq_tail) {
            pthread_cond_wait(&g_nq_cond, &g_nq_lock);
        }
        notify_item_t it = g_nq[g_nq_head];
        g_nq_head = (g_nq_head + 1) % NOTIFY_Q_SIZE;
        int ok = (it.dev == g_active_dev && it.dev && it.dev->active && it.fn != NULL);
        pthread_mutex_unlock(&g_nq_lock);
        if (ok) {
            it.fn(it.msg_type, it.ext1, it.ext2, it.user);
        }
    }
    return NULL;
}

static void ensure_notify_worker(void) {
    pthread_mutex_lock(&g_nq_lock);
    if (!g_nq_started) {
        pthread_t th;
        if (pthread_create(&th, NULL, notify_worker_fn, NULL) == 0) {
            pthread_detach(th);
            g_nq_started = 1;
        }
    }
    pthread_mutex_unlock(&g_nq_lock);
}

static void wrap_notify_cb(int32_t msg_type, int32_t ext1, int32_t ext2, void *user) {
    pthread_mutex_lock(&g_nq_lock);
    cam_wrapper_dev_t *w = g_active_dev;
    if (w && w->active && w->orig_notify) {
        int next = (g_nq_tail + 1) % NOTIFY_Q_SIZE;
        if (next != g_nq_head) {
            g_nq[g_nq_tail].dev = w;
            g_nq[g_nq_tail].fn = w->orig_notify;
            g_nq[g_nq_tail].msg_type = msg_type;
            g_nq[g_nq_tail].ext1 = ext1;
            g_nq[g_nq_tail].ext2 = ext2;
            g_nq[g_nq_tail].user = user;
            g_nq_tail = next;
            pthread_cond_signal(&g_nq_cond);
        }
    }
    pthread_mutex_unlock(&g_nq_lock);
}

static void wrap_data_cb(int32_t msg_type, const void *data, unsigned int index, void *metadata, void *user) {
    cam_wrapper_dev_t *w = g_active_dev;
    if (msg_type == (int32_t)0x80000000) return;
    if (w && w->active && !w->stop_guard && w->orig_data) {
        w->orig_data(msg_type, data, index, metadata, user);
    }
}

#define MEM_MAP_SIZE 64
typedef struct mem_map_entry {
    const void *mem;
    size_t buf_size;
    unsigned int num_bufs;
} mem_map_entry_t;

static pthread_mutex_t g_mem_lock = PTHREAD_MUTEX_INITIALIZER;
static mem_map_entry_t g_mem_map[MEM_MAP_SIZE];
static int g_mem_map_pos = 0;

static void *wrap_get_memory(int fd, size_t buf_size, unsigned int num_bufs, void *user) {
    cam_wrapper_dev_t *w = g_active_dev;
    if (!w || !w->orig_get_memory) return NULL;
    void *mem = w->orig_get_memory(fd, buf_size, num_bufs, user);
    if (mem) {
        pthread_mutex_lock(&g_mem_lock);
        int idx = g_mem_map_pos;
        g_mem_map_pos = (g_mem_map_pos + 1) % MEM_MAP_SIZE;
        g_mem_map[idx].mem = mem;
        g_mem_map[idx].buf_size = buf_size;
        g_mem_map[idx].num_bufs = num_bufs;
        pthread_mutex_unlock(&g_mem_lock);
    }
    return mem;
}

static void parse_rec_params(cam_wrapper_dev_t *w, const char *p) {
    if (!w || !p) return;
    const char *fmt = strstr(p, "video-frame-format=");
    if (fmt) {
        fmt += 19;
        if (strncmp(fmt, "yuv420sp", 8) == 0) {
            w->rec_fmt = 2;
        } else if (strncmp(fmt, "yuv420p", 7) == 0) {
            w->rec_fmt = 1;
        }
    }
    const char *sz = strstr(p, "video-size=");
    if (sz) {
        sz += 11;
        int vw = 0, vh = 0;
        while (*sz >= '0' && *sz <= '9') {
            vw = vw * 10 + (*sz - '0');
            sz++;
        }
        if (*sz == 'x' || *sz == 'X') {
            sz++;
            while (*sz >= '0' && *sz <= '9') {
                vh = vh * 10 + (*sz - '0');
                sz++;
            }
        }
        if (vw >= 128 && vw <= 3840 && vh >= 96 && vh <= 2160) {
            w->rec_w = vw;
            w->rec_h = vh;
        }
    }
}

static void swap_rec_uv_inplace(cam_wrapper_dev_t *w, const camera_memory_v1_t *cm, unsigned int index) {
    if (!w || !cm || !cm->data) return;
    int vw = w->rec_w;
    int vh = w->rec_h;
    int fmt = w->rec_fmt ? w->rec_fmt : 1;
    if (vw <= 0 || vh <= 0) return;

    size_t buf_size = 0;
    unsigned int num_bufs = 0;
    pthread_mutex_lock(&g_mem_lock);
    for (int i = 0; i < MEM_MAP_SIZE; i++) {
        if (g_mem_map[i].mem == (const void *)cm) {
            buf_size = g_mem_map[i].buf_size;
            num_bufs = g_mem_map[i].num_bufs;
            break;
        }
    }
    pthread_mutex_unlock(&g_mem_lock);

    if (buf_size == 0 || num_bufs == 0) {
        if (index != 0) return;
        buf_size = cm->size;
        num_bufs = 1;
    }
    if (index >= num_bufs) return;

    size_t y_sz = (size_t)vw * (size_t)vh;
    size_t tight_c_sz = ((size_t)vw / 2U) * ((size_t)vh / 2U);
    if (buf_size < y_sz + 2U * tight_c_sz) return;

    uint8_t *frame = (uint8_t *)cm->data + (size_t)index * buf_size;
    if (fmt == 1) {
        size_t c_stride = (((size_t)vw / 2U) + 15U) & ~15U;
        size_t aligned_c_sz = c_stride * ((size_t)vh / 2U);
        size_t c_sz = (y_sz + 2U * aligned_c_sz == buf_size) ? aligned_c_sz : tight_c_sz;
        uint32_t *p1 = (uint32_t *)(frame + y_sz);
        uint32_t *p2 = (uint32_t *)(frame + y_sz + c_sz);
        size_t words = c_sz >> 2;
        for (size_t i = 0; i < words; i++) {
            uint32_t t = p1[i];
            p1[i] = p2[i];
            p2[i] = t;
        }
        uint8_t *b1 = (uint8_t *)(p1 + words);
        uint8_t *b2 = (uint8_t *)(p2 + words);
        for (size_t i = 0; i < (c_sz & 3U); i++) {
            uint8_t t = b1[i];
            b1[i] = b2[i];
            b2[i] = t;
        }
    } else if (fmt == 2) {
        size_t uv_sz = 2U * tight_c_sz;
        uint32_t *p = (uint32_t *)(frame + y_sz);
        size_t words = uv_sz >> 2;
        for (size_t i = 0; i < words; i++) {
            uint32_t v = p[i];
            p[i] = ((v & 0x00FF00FFU) << 8) | ((v & 0xFF00FF00U) >> 8);
        }
    }
}

static void wrap_data_cb_ts(int64_t timestamp, int32_t msg_type, const void *data, unsigned int index, void *user) {
    cam_wrapper_dev_t *w = g_active_dev;
    if (w && w->active && !w->stop_guard && w->orig_data_ts) {
        if ((msg_type == 0x20 || msg_type == 0x10) && data) {
            swap_rec_uv_inplace(w, (const camera_memory_v1_t *)data, index);
        }
        w->orig_data_ts(timestamp, msg_type, data, index, user);
    }
}

static pthread_mutex_t g_mod_lock = PTHREAD_MUTEX_INITIALIZER;
static void *g_real_dso = NULL;
static mm_camera_module_t *g_real_mod = NULL;
static const kk_camera_module_callbacks_t *g_kk_callbacks = NULL;

static void wrap_device_status_change(const void *callbacks, int camera_id, int new_status) {
    (void)callbacks;
    if (g_kk_callbacks && g_kk_callbacks->camera_device_status_change) {
        g_kk_callbacks->camera_device_status_change(g_kk_callbacks, camera_id, new_status);
    }
}

static void wrap_torch_mode_status_change(const void *callbacks, const char *camera_id, int new_status) {
    (void)callbacks;
    (void)camera_id;
    (void)new_status;
}

static const mm_camera_module_callbacks_t g_mm_callbacks = {
    .camera_device_status_change = wrap_device_status_change,
    .torch_mode_status_change = wrap_torch_mode_status_change,
};

static mm_camera_module_t *ensure_real_module(void) {
    pthread_mutex_lock(&g_mod_lock);
    if (!g_real_mod) {
        dlopen("/system/lib/libshim_kitkat.so", RTLD_NOW | RTLD_GLOBAL);
        void *dso = dlopen("/system/lib/hw/camera.mt6737t.so", RTLD_NOW);
        if (!dso) {
            ALOGE("dlopen camera.mt6737t.so failed: %s", dlerror());
        } else {
            mm_camera_module_t *mod = (mm_camera_module_t *)dlsym(dso, "HMI");
            if (!mod) {
                ALOGE("dlsym HMI failed: %s", dlerror());
                dlclose(dso);
            } else {
                g_real_dso = dso;
                g_real_mod = mod;
                ALOGI("Loaded camera.mt6737t.so api=0x%x hal=0x%x",
                      mod->common.module_api_version, mod->common.hal_api_version);
            }
        }
    }
    mm_camera_module_t *ret = g_real_mod;
    pthread_mutex_unlock(&g_mod_lock);
    return ret;
}

static int w_set_preview_window(camera_device_t *dev, void *window) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->set_preview_window)
        ? w->real->ops->set_preview_window(w->real, window) : -22;
}

static void w_set_callbacks(camera_device_t *dev, void *notify_cb, void *data_cb,
                            void *data_cb_timestamp, void *get_memory, void *user) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    ensure_notify_worker();
    if (w && w->real && w->real->ops && w->real->ops->set_callbacks) {
        pthread_mutex_lock(&g_nq_lock);
        w->orig_notify = (notify_cb_t)notify_cb;
        w->orig_data = (data_cb_t)data_cb;
        w->orig_data_ts = (data_cb_ts_t)data_cb_timestamp;
        w->orig_get_memory = (get_memory_cb_t)get_memory;
        w->orig_user = user;
        w->stop_guard = 0;
        w->active = 1;
        g_active_dev = w;
        pthread_mutex_unlock(&g_nq_lock);
        w->real->ops->set_callbacks(w->real,
            notify_cb ? (void *)wrap_notify_cb : NULL,
            data_cb ? (void *)wrap_data_cb : NULL,
            data_cb_timestamp ? (void *)wrap_data_cb_ts : NULL,
            get_memory ? (void *)wrap_get_memory : NULL, user);
    }
}

static void w_enable_msg_type(camera_device_t *dev, int32_t msg_type) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w && w->real && w->real->ops && w->real->ops->enable_msg_type) {
        w->real->ops->enable_msg_type(w->real, msg_type);
    }
}

static void w_disable_msg_type(camera_device_t *dev, int32_t msg_type) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w && w->real && w->real->ops && w->real->ops->disable_msg_type) {
        w->real->ops->disable_msg_type(w->real, msg_type);
    }
}

static int w_msg_type_enabled(camera_device_t *dev, int32_t msg_type) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->msg_type_enabled)
        ? w->real->ops->msg_type_enabled(w->real, msg_type) : 0;
}

static int w_start_preview(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w) {
        w->stop_guard = 0;
        __sync_synchronize();
    }
    return (w && w->real && w->real->ops && w->real->ops->start_preview)
        ? w->real->ops->start_preview(w->real) : -22;
}

static void w_stop_preview(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w) {
        w->stop_guard = 1;
        __sync_synchronize();
    }
    if (w && w->real && w->real->ops && w->real->ops->stop_preview) {
        w->real->ops->stop_preview(w->real);
    }
    if (w) {
        w->stop_guard = 0;
        __sync_synchronize();
    }
}

static int w_preview_enabled(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->preview_enabled)
        ? w->real->ops->preview_enabled(w->real) : 0;
}

static int w_store_meta_data_in_buffers(camera_device_t *dev, int enable) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (enable) {
        if (w && w->real && w->real->ops && w->real->ops->store_meta_data_in_buffers) {
            w->real->ops->store_meta_data_in_buffers(w->real, 0);
        }
        return -38;
    }
    return (w && w->real && w->real->ops && w->real->ops->store_meta_data_in_buffers)
        ? w->real->ops->store_meta_data_in_buffers(w->real, 0) : -22;
}

static int w_start_recording(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w) {
        w->stop_guard = 0;
        __sync_synchronize();
    }
    return (w && w->real && w->real->ops && w->real->ops->start_recording)
        ? w->real->ops->start_recording(w->real) : -22;
}

static void w_stop_recording(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w) {
        w->stop_guard = 1;
        __sync_synchronize();
    }
    if (w && w->real && w->real->ops && w->real->ops->stop_recording) {
        w->real->ops->stop_recording(w->real);
    }
    if (w) {
        w->stop_guard = 0;
        __sync_synchronize();
    }
}

static int w_recording_enabled(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->recording_enabled)
        ? w->real->ops->recording_enabled(w->real) : 0;
}

static void w_release_recording_frame(camera_device_t *dev, const void *opaque) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w && w->real && w->real->ops && w->real->ops->release_recording_frame) {
        w->real->ops->release_recording_frame(w->real, opaque);
    }
}

static int w_auto_focus(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->auto_focus)
        ? w->real->ops->auto_focus(w->real) : -22;
}

static int w_cancel_auto_focus(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->cancel_auto_focus)
        ? w->real->ops->cancel_auto_focus(w->real) : -22;
}

static int w_take_picture(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w) {
        w->stop_guard = 0;
        __sync_synchronize();
    }
    return (w && w->real && w->real->ops && w->real->ops->take_picture)
        ? w->real->ops->take_picture(w->real) : -22;
}

static int w_cancel_picture(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w) {
        w->stop_guard = 1;
        __sync_synchronize();
    }
    int r = (w && w->real && w->real->ops && w->real->ops->cancel_picture)
        ? w->real->ops->cancel_picture(w->real) : -22;
    if (w) {
        w->stop_guard = 0;
        __sync_synchronize();
    }
    return r;
}

static int w_set_parameters(camera_device_t *dev, const char *parms) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    parse_rec_params(w, parms);
    return (w && w->real && w->real->ops && w->real->ops->set_parameters)
        ? w->real->ops->set_parameters(w->real, parms) : -22;
}

static char *w_get_parameters(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    char *p = (w && w->real && w->real->ops && w->real->ops->get_parameters)
        ? w->real->ops->get_parameters(w->real) : NULL;
    parse_rec_params(w, p);
    return p;
}

static void w_put_parameters(camera_device_t *dev, char *parms) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    if (w && w->real && w->real->ops && w->real->ops->put_parameters) {
        w->real->ops->put_parameters(w->real, parms);
    }
}

static int w_send_command(camera_device_t *dev, int32_t cmd, int32_t arg1, int32_t arg2) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->send_command)
        ? w->real->ops->send_command(w->real, cmd, arg1, arg2) : -22;
}

static void w_release(camera_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    pthread_mutex_lock(&g_nq_lock);
    if (w) {
        w->stop_guard = 1;
        w->active = 0;
        __sync_synchronize();
    }
    pthread_mutex_unlock(&g_nq_lock);
    if (w && w->real && w->real->ops && w->real->ops->release) {
        w->real->ops->release(w->real);
    }
}

static int w_dump(camera_device_t *dev, int fd) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    return (w && w->real && w->real->ops && w->real->ops->dump)
        ? w->real->ops->dump(w->real, fd) : 0;
}

static int w_close(hw_device_t *dev) {
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)dev;
    int r = 0;
    pthread_mutex_lock(&g_nq_lock);
    if (w) w->active = 0;
    if (g_active_dev == w) g_active_dev = NULL;
    pthread_mutex_unlock(&g_nq_lock);
    if (w->real && w->real->common.close) {
        r = w->real->common.close(&w->real->common);
    }
    free(w);
    return r;
}

static int wrap_get_number_of_cameras(void) {
    mm_camera_module_t *mod = ensure_real_module();
    if (!mod || !mod->get_number_of_cameras) return 0;
    int n = mod->get_number_of_cameras();
    ALOGI("get_number_of_cameras -> %d", n);
    return n;
}

static int wrap_get_camera_info(int camera_id, kk_camera_info_t *info) {
    mm_camera_module_t *mod = ensure_real_module();
    if (!mod || !mod->get_camera_info || !info) return -22;
    mm_camera_info_t mm = {0};
    int r = mod->get_camera_info(camera_id, &mm);
    if (r == 0) {
        info->facing = mm.facing;
        info->orientation = mm.orientation;
        info->device_version = (mm.device_version >= 0x200U) ? 0x100U : mm.device_version;
        info->static_camera_characteristics = NULL;
        ALOGI("get_camera_info(%d) -> facing=%d orient=%d real_ver=0x%x wrap_ver=0x%x",
              camera_id, info->facing, info->orientation, mm.device_version, info->device_version);
    }
    return r;
}

static int wrap_set_callbacks(const kk_camera_module_callbacks_t *callbacks) {
    mm_camera_module_t *mod = ensure_real_module();
    g_kk_callbacks = callbacks;
    if (!mod || !mod->set_callbacks) return 0;
    return mod->set_callbacks(&g_mm_callbacks);
}

static int wrapper_open(const void *module, const char *id, void **device) {
    mm_camera_module_t *mod = ensure_real_module();
    if (!mod || !mod->common.methods || !mod->common.methods->open || !device) return -19;
    camera_device_t *real_dev = NULL;
    int r = mod->common.methods->open(mod, id, (void **)&real_dev);
    if (r != 0 || !real_dev) {
        ALOGE("real open(%s) failed: %d", id ? id : "(null)", r);
        return r ? r : -19;
    }
    cam_wrapper_dev_t *w = (cam_wrapper_dev_t *)calloc(1, sizeof(cam_wrapper_dev_t));
    if (!w) {
        if (real_dev->common.close) real_dev->common.close(&real_dev->common);
        return -12;
    }
    w->device.common.tag = 0x48574454U;
    w->device.common.version = 0x0100U;
    w->device.common.module = (hw_module_t *)module;
    w->device.common.close = w_close;
    w->device.ops = &w->ops;
    w->device.priv = real_dev;
    w->ops.set_preview_window = w_set_preview_window;
    w->ops.set_callbacks = w_set_callbacks;
    w->ops.enable_msg_type = w_enable_msg_type;
    w->ops.disable_msg_type = w_disable_msg_type;
    w->ops.msg_type_enabled = w_msg_type_enabled;
    w->ops.start_preview = w_start_preview;
    w->ops.stop_preview = w_stop_preview;
    w->ops.preview_enabled = w_preview_enabled;
    w->ops.store_meta_data_in_buffers = w_store_meta_data_in_buffers;
    w->ops.start_recording = w_start_recording;
    w->ops.stop_recording = w_stop_recording;
    w->ops.recording_enabled = w_recording_enabled;
    w->ops.release_recording_frame = w_release_recording_frame;
    w->ops.auto_focus = w_auto_focus;
    w->ops.cancel_auto_focus = w_cancel_auto_focus;
    w->ops.take_picture = w_take_picture;
    w->ops.cancel_picture = w_cancel_picture;
    w->ops.set_parameters = w_set_parameters;
    w->ops.get_parameters = w_get_parameters;
    w->ops.put_parameters = w_put_parameters;
    w->ops.send_command = w_send_command;
    w->ops.release = w_release;
    w->ops.dump = w_dump;
    w->real = real_dev;
    *device = &w->device.common;
    ALOGI("Opened camera(%s) real_dev=%p", id ? id : "(null)", real_dev);
    return 0;
}

static hw_module_methods_t wrapper_methods = {
    .open = wrapper_open,
};

kk_camera_module_t HMI = {
    .common = {
        .tag = 0x48574d54U,
        .module_api_version = 0x0201U,
        .hal_api_version = 0x0000U,
        .id = "camera",
        .name = "MT6737T Camera HAL Wrapper",
        .author = "lineage11-grandppltedx",
        .methods = &wrapper_methods,
    },
    .get_number_of_cameras = wrap_get_number_of_cameras,
    .get_camera_info = wrap_get_camera_info,
    .set_callbacks = wrap_set_callbacks,
    .get_vendor_tag_ops = NULL,
};
