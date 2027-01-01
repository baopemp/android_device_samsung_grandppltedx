#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <android/log.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "camera_mtk_wrap", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "camera_mtk_wrap", __VA_ARGS__)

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

typedef struct camera_info {
    int facing;
    int orientation;
    uint32_t device_version;
    const void *static_camera_characteristics;
    int resource_cost;
    char **conflicting_devices;
    size_t conflicting_devices_length;
} camera_info_t;

typedef struct camera_module_callbacks {
    void (*camera_device_status_change)(const struct camera_module_callbacks *, int camera_id, int new_status);
    void (*torch_mode_status_change)(const struct camera_module_callbacks *, const char *camera_id, int new_status);
} camera_module_callbacks_t;

typedef struct camera_module {
    hw_module_t common;
    int (*get_number_of_cameras)(void);
    int (*get_camera_info)(int camera_id, camera_info_t *info);
    int (*set_callbacks)(const camera_module_callbacks_t *callbacks);
    void (*get_vendor_tag_ops)(void *ops);
    int (*open_legacy)(const hw_module_t *module, const char *id, uint32_t halVersion, hw_device_t **device);
    int (*set_torch_mode)(const char *camera_id, bool enabled);
    int (*init)(void);
    void *reserved[5];
} camera_module_t;

static void *g_dl = NULL;
static camera_module_t *g_mtk = NULL;
static const camera_module_callbacks_t *g_cbs = NULL;

static int ensure_mtk(void) {
    if (g_mtk) return 0;
    g_dl = dlopen("/vendor/lib/mtk_cam/camera.mt6737t.so", RTLD_NOW);
    if (!g_dl) {
        LOGE("dlopen camera.mt6737t.so failed: %s", dlerror());
        return -ENODEV;
    }
    g_mtk = (camera_module_t *)dlsym(g_dl, "HMI");
    if (!g_mtk) {
        LOGE("dlsym HMI failed");
        return -ENODEV;
    }
    LOGI("loaded camera.mt6737t.so: name=%s api=0x%x",
         g_mtk->common.name ? g_mtk->common.name : "?", g_mtk->common.module_api_version);
    return 0;
}

static int write_camera_flash(const char *camera_id, bool enabled) {
    const char *path = NULL;
    if (!camera_id) return -ENOSYS;
    if (strcmp(camera_id, "0") == 0) {
        path = "/sys/class/camera/flash/rear_flash";
    } else if (strcmp(camera_id, "1") == 0) {
        path = "/sys/class/camera/flash/front_flash";
    } else {
        return -ENOSYS;
    }
    int fd = open(path, O_WRONLY);
    if (fd < 0) return -errno;
    const char *v = enabled ? "1\n" : "0\n";
    ssize_t w = write(fd, v, 2);
    close(fd);
    return (w >= 1) ? 0 : -EIO;
}

typedef void (*camera_notify_callback)(int32_t msg_type, int32_t ext1, int32_t ext2, void *user);
typedef void (*camera_data_callback)(int32_t msg_type, const void *data, unsigned int index, void *metadata, void *user);
typedef void (*camera_data_timestamp_callback)(int64_t timestamp, int32_t msg_type, const void *data, unsigned int index, void *user);
typedef void *(*camera_request_memory)(int fd, size_t buf_size, unsigned int num_bufs, void *user);

typedef struct camera_device camera_device_t;
typedef struct camera_device_ops {
    int (*set_preview_window)(camera_device_t *, void *);
    void (*set_callbacks)(camera_device_t *, camera_notify_callback, camera_data_callback, camera_data_timestamp_callback, camera_request_memory, void *);
    void (*enable_msg_type)(camera_device_t *, int32_t);
    void (*disable_msg_type)(camera_device_t *, int32_t);
    int (*msg_type_enabled)(camera_device_t *, int32_t);
    int (*start_preview)(camera_device_t *);
    void (*stop_preview)(camera_device_t *);
    int (*preview_enabled)(camera_device_t *);
    int (*store_meta_data_in_buffers)(camera_device_t *, int);
    int (*start_recording)(camera_device_t *);
    void (*stop_recording)(camera_device_t *);
    int (*recording_enabled)(camera_device_t *);
    void (*release_recording_frame)(camera_device_t *, const void *);
    int (*auto_focus)(camera_device_t *);
    int (*cancel_auto_focus)(camera_device_t *);
    int (*take_picture)(camera_device_t *);
    int (*cancel_picture)(camera_device_t *);
    int (*set_parameters)(camera_device_t *, const char *);
    char *(*get_parameters)(camera_device_t *);
    void (*put_parameters)(camera_device_t *, char *);
    int (*send_command)(camera_device_t *, int32_t, int32_t, int32_t);
    void (*release)(camera_device_t *);
    int (*dump)(camera_device_t *, int);
} camera_device_ops_t;

struct camera_device {
    hw_device_t common;
    camera_device_ops_t *ops;
    void *priv;
};

typedef struct camera_memory {
    void *data;
    size_t size;
    void *handle;
    void (*release)(struct camera_memory *mem);
} camera_memory_t;

static camera_device_ops_t g_wrapped_ops;
static void (*g_orig_set_callbacks)(camera_device_t *, camera_notify_callback, camera_data_callback, camera_data_timestamp_callback, camera_request_memory, void *) = NULL;
static camera_notify_callback g_real_notify = NULL;
static camera_data_callback g_real_data = NULL;
static camera_data_timestamp_callback g_real_data_ts = NULL;
static camera_request_memory g_real_get_memory = NULL;
static void *g_saved_user = NULL;
static int g_vid_w = 0, g_vid_h = 0;
static int g_vid_is_sp = 0;
static int g_vid_logged = 0;

static void parse_video_params(const char *p) {
    if (!p) return;
    const char *s = strstr(p, "video-size=");
    if (s) {
        int w = 0, h = 0;
        if (sscanf(s + 11, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
            g_vid_w = w;
            g_vid_h = h;
        }
    }
    const char *f = strstr(p, "video-frame-format=");
    if (f) {
        f += 19;
        g_vid_is_sp = (strncmp(f, "yuv420sp", 8) == 0);
    }
}

static void swap_chroma_inplace(uint8_t *frame, int w, int h, int is_sp) {
    size_t y_size = (size_t)w * (size_t)h;
    if (is_sp) {
        uint8_t *uv = frame + y_size;
        size_t uv_pairs = y_size / 4;
        for (size_t i = 0; i < uv_pairs; i++) {
            uint8_t tmp = uv[i * 2];
            uv[i * 2] = uv[i * 2 + 1];
            uv[i * 2 + 1] = tmp;
        }
    } else {
        size_t uv_size = y_size / 4;
        uint32_t *p1 = (uint32_t *)(frame + y_size);
        uint32_t *p2 = (uint32_t *)(frame + y_size + uv_size);
        size_t words = uv_size / 4;
        for (size_t i = 0; i < words; i++) {
            uint32_t tmp = p1[i];
            p1[i] = p2[i];
            p2[i] = tmp;
        }
        for (size_t i = words * 4; i < uv_size; i++) {
            uint8_t *b1 = frame + y_size + i;
            uint8_t *b2 = frame + y_size + uv_size + i;
            uint8_t tmp = *b1;
            *b1 = *b2;
            *b2 = tmp;
        }
    }
}

typedef struct {
    int32_t msg_type;
    int32_t ext1;
    int32_t ext2;
    void *user;
} notify_item_t;

#define NOTIFY_Q_SIZE 64
static notify_item_t g_nq[NOTIFY_Q_SIZE];
static int g_nq_head = 0, g_nq_tail = 0;
static pthread_mutex_t g_nq_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_nq_cond = PTHREAD_COND_INITIALIZER;
static int g_nq_started = 0;

static void *notify_worker_fn(void *arg) {
    (void)arg;
    for (;;) {
        pthread_mutex_lock(&g_nq_lock);
        while (g_nq_head == g_nq_tail) {
            pthread_cond_wait(&g_nq_cond, &g_nq_lock);
        }
        notify_item_t it = g_nq[g_nq_tail];
        g_nq_tail = (g_nq_tail + 1) % NOTIFY_Q_SIZE;
        camera_notify_callback cb = g_real_notify;
        void *fallback_user = g_saved_user;
        pthread_mutex_unlock(&g_nq_lock);
        if (cb) cb(it.msg_type, it.ext1, it.ext2, it.user ? it.user : fallback_user);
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

static void w_notify_cb(int32_t msg_type, int32_t ext1, int32_t ext2, void *user) {
    ensure_notify_worker();
    pthread_mutex_lock(&g_nq_lock);
    int next = (g_nq_head + 1) % NOTIFY_Q_SIZE;
    if (next != g_nq_tail) {
        g_nq[g_nq_head].msg_type = msg_type;
        g_nq[g_nq_head].ext1 = ext1;
        g_nq[g_nq_head].ext2 = ext2;
        g_nq[g_nq_head].user = user;
        g_nq_head = next;
        pthread_cond_signal(&g_nq_cond);
        pthread_mutex_unlock(&g_nq_lock);
        return;
    }
    pthread_mutex_unlock(&g_nq_lock);
    if (g_real_notify) g_real_notify(msg_type, ext1, ext2, user ? user : g_saved_user);
}
static void w_data_cb(int32_t msg_type, const void *data, unsigned int index, void *metadata, void *user) {
    if (g_real_data) g_real_data(msg_type, data, index, metadata, user ? user : g_saved_user);
}
static void w_data_ts_cb(int64_t ts, int32_t msg_type, const void *data, unsigned int index, void *user) {
    if (msg_type == 0x20 && data && g_vid_w > 0 && g_vid_h > 0) {
        const camera_memory_t *mem = (const camera_memory_t *)data;
        size_t fsz = (size_t)g_vid_w * (size_t)g_vid_h * 3 / 2;
        if (mem->data && mem->size >= fsz) {
            size_t off = (mem->size >= (size_t)(index + 1) * fsz) ? (size_t)index * fsz : 0;
            if (!g_vid_logged) {
                g_vid_logged = 1;
                LOGI("video frame swap: msg=0x%x %dx%d is_sp=%d mem_sz=%zu fsz=%zu idx=%u off=%zu",
                     msg_type, g_vid_w, g_vid_h, g_vid_is_sp, mem->size, fsz, index, off);
            }
            swap_chroma_inplace((uint8_t *)mem->data + off, g_vid_w, g_vid_h, g_vid_is_sp);
        }
    } else if (!g_vid_logged) {
        g_vid_logged = 1;
        LOGI("w_data_ts_cb skipped: msg=0x%x data=%p %dx%d", msg_type, data, g_vid_w, g_vid_h);
    }
    if (g_real_data_ts) g_real_data_ts(ts, msg_type, data, index, user ? user : g_saved_user);
}
static void *w_get_memory(int fd, size_t buf_size, unsigned int num_bufs, void *user) {
    return g_real_get_memory ? g_real_get_memory(fd, buf_size, num_bufs, user ? user : g_saved_user) : NULL;
}

static void w_dev_set_callbacks(camera_device_t *dev, camera_notify_callback notify_cb,
                                camera_data_callback data_cb, camera_data_timestamp_callback data_cb_ts,
                                camera_request_memory get_memory, void *user) {
    g_real_notify = notify_cb;
    g_real_data = data_cb;
    g_real_data_ts = data_cb_ts;
    g_real_get_memory = get_memory;
    g_saved_user = user;
    if (g_orig_set_callbacks) {
        g_orig_set_callbacks(dev,
                             notify_cb ? w_notify_cb : NULL,
                             data_cb ? w_data_cb : NULL,
                             data_cb_ts ? w_data_ts_cb : NULL,
                             get_memory ? w_get_memory : NULL,
                             user);
    }
}

typedef void *buffer_handle_t;

typedef struct {
    int magic;
    int version;
    void *reserved[4];
    void (*incRef)(void *base);
    void (*decRef)(void *base);
    int width;
    int height;
    int stride;
    int format;
    int usage;
    void *reserved_proc[2];
    buffer_handle_t handle;
    void *reserved_tail[8];
} fake_anwb_t;

typedef struct preview_stream_ops {
    int (*dequeue_buffer)(struct preview_stream_ops *w, buffer_handle_t **buffer, int *stride);
    int (*enqueue_buffer)(struct preview_stream_ops *w, buffer_handle_t *buffer);
    int (*cancel_buffer)(struct preview_stream_ops *w, buffer_handle_t *buffer);
    int (*set_buffer_count)(struct preview_stream_ops *w, int count);
    int (*set_buffers_geometry)(struct preview_stream_ops *pw, int w, int h, int format);
    int (*set_crop)(struct preview_stream_ops *w, int left, int top, int right, int bottom);
    int (*set_usage)(struct preview_stream_ops *w, int usage);
    int (*set_swap_interval)(struct preview_stream_ops *w, int interval);
    int (*get_min_undequeued_buffer_count)(const struct preview_stream_ops *w, int *count);
    int (*lock_buffer)(struct preview_stream_ops *w, buffer_handle_t *buffer);
    int (*set_timestamp)(struct preview_stream_ops *w, int64_t timestamp);
} preview_stream_ops_t;

#define ANWB_POOL_SIZE 64
static pthread_mutex_t g_win_lock = PTHREAD_MUTEX_INITIALIZER;
static fake_anwb_t g_anwb_pool[ANWB_POOL_SIZE];
static buffer_handle_t *g_anwb_real[ANWB_POOL_SIZE];
static uint8_t g_anwb_active[ANWB_POOL_SIZE];
static uint32_t g_anwb_slot_gen[ANWB_POOL_SIZE];
static uint32_t g_anwb_gen = 1;
static preview_stream_ops_t *g_real_win = NULL;
static int g_win_w = 0, g_win_h = 0, g_win_fmt = 0, g_win_usage = 0;

static void dummy_ref(void *base) { (void)base; }

static void reset_pool_locked(void) {
    g_anwb_gen++;
    if (g_anwb_gen == 0) g_anwb_gen = 1;
    memset(g_anwb_real, 0, sizeof(g_anwb_real));
    memset(g_anwb_active, 0, sizeof(g_anwb_active));
    memset(g_anwb_slot_gen, 0, sizeof(g_anwb_slot_gen));
}

static int take_pool_buf(buffer_handle_t *buf, int deactivate, buffer_handle_t **out_real, preview_stream_ops_t **out_win) {
    if (!buf) return 0;
    pthread_mutex_lock(&g_win_lock);
    *out_win = g_real_win;
    const char *p = (const char *)buf;
    const char *base = (const char *)&g_anwb_pool[0].handle;
    const char *end = (const char *)&g_anwb_pool[ANWB_POOL_SIZE - 1].handle;
    if (p >= base && p <= end) {
        size_t off = (size_t)(p - base);
        if ((off % sizeof(fake_anwb_t)) != 0) {
            pthread_mutex_unlock(&g_win_lock);
            LOGE("misaligned pool buffer %p", buf);
            return 0;
        }
        int slot = (int)(off / sizeof(fake_anwb_t));
        if (!g_anwb_active[slot] || g_anwb_slot_gen[slot] != g_anwb_gen || !g_anwb_real[slot]) {
            uint32_t sgen = g_anwb_slot_gen[slot];
            uint32_t curgen = g_anwb_gen;
            int act = g_anwb_active[slot];
            pthread_mutex_unlock(&g_win_lock);
            LOGI("skip stale buffer slot=%d active=%d gen=%u/%u", slot, act, sgen, curgen);
            return 0;
        }
        *out_real = g_anwb_real[slot];
        if (deactivate) g_anwb_active[slot] = 0;
        pthread_mutex_unlock(&g_win_lock);
        return 1;
    }
    *out_real = buf;
    pthread_mutex_unlock(&g_win_lock);
    return 1;
}

static int pw_dequeue(preview_stream_ops_t *w, buffer_handle_t **buffer, int *stride) {
    (void)w;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    pthread_mutex_unlock(&g_win_lock);
    if (!win || !win->dequeue_buffer) return -EINVAL;
    buffer_handle_t *real_buf = NULL;
    int rc = win->dequeue_buffer(win, &real_buf, stride);
    if (rc != 0 || !real_buf) return rc;
    pthread_mutex_lock(&g_win_lock);
    int slot = -1;
    for (int i = 0; i < ANWB_POOL_SIZE; i++) {
        if (!g_anwb_active[i] && g_anwb_real[i] == real_buf && g_anwb_slot_gen[i] == g_anwb_gen) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        for (int i = 0; i < ANWB_POOL_SIZE; i++) {
            if (!g_anwb_active[i] && g_anwb_real[i] == NULL) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) {
        for (int i = 0; i < ANWB_POOL_SIZE; i++) {
            if (!g_anwb_active[i]) {
                slot = i;
                break;
            }
        }
    }
    if (slot < 0) {
        pthread_mutex_unlock(&g_win_lock);
        LOGE("ANWB pool full (64 active), cancelling buffer");
        if (win->cancel_buffer) win->cancel_buffer(win, real_buf);
        return -ENOMEM;
    }
    g_anwb_real[slot] = real_buf;
    g_anwb_active[slot] = 1;
    g_anwb_slot_gen[slot] = g_anwb_gen;
    fake_anwb_t *a = &g_anwb_pool[slot];
    memset(a, 0, sizeof(*a));
    a->magic = 0x5f626672;
    a->version = sizeof(fake_anwb_t);
    a->incRef = dummy_ref;
    a->decRef = dummy_ref;
    a->width = g_win_w;
    a->height = g_win_h;
    a->stride = stride ? *stride : g_win_w;
    a->format = g_win_fmt;
    a->usage = g_win_usage;
    a->handle = *real_buf;
    *buffer = &a->handle;
    pthread_mutex_unlock(&g_win_lock);
    return 0;
}

static int pw_enqueue(preview_stream_ops_t *w, buffer_handle_t *buffer) {
    (void)w;
    buffer_handle_t *real_buf = NULL;
    preview_stream_ops_t *win = NULL;
    if (!take_pool_buf(buffer, 1, &real_buf, &win)) return 0;
    return (win && win->enqueue_buffer) ? win->enqueue_buffer(win, real_buf) : 0;
}
static int pw_cancel(preview_stream_ops_t *w, buffer_handle_t *buffer) {
    (void)w;
    buffer_handle_t *real_buf = NULL;
    preview_stream_ops_t *win = NULL;
    if (!take_pool_buf(buffer, 1, &real_buf, &win)) return 0;
    return (win && win->cancel_buffer) ? win->cancel_buffer(win, real_buf) : 0;
}
static int pw_set_count(preview_stream_ops_t *w, int count) {
    (void)w;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    reset_pool_locked();
    pthread_mutex_unlock(&g_win_lock);
    return (win && win->set_buffer_count) ? win->set_buffer_count(win, count) : -EINVAL;
}
static int pw_set_geom(preview_stream_ops_t *pw, int w, int h, int fmt) {
    (void)pw;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    g_win_w = w; g_win_h = h; g_win_fmt = fmt;
    reset_pool_locked();
    pthread_mutex_unlock(&g_win_lock);
    return (win && win->set_buffers_geometry) ? win->set_buffers_geometry(win, w, h, fmt) : -EINVAL;
}
static int pw_set_crop(preview_stream_ops_t *w, int l, int t, int r, int b) {
    (void)w;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    pthread_mutex_unlock(&g_win_lock);
    return (win && win->set_crop) ? win->set_crop(win, l, t, r, b) : -EINVAL;
}
static int pw_set_usage(preview_stream_ops_t *w, int usage) {
    (void)w;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    g_win_usage = usage;
    pthread_mutex_unlock(&g_win_lock);
    return (win && win->set_usage) ? win->set_usage(win, usage) : -EINVAL;
}
static int pw_set_swap(preview_stream_ops_t *w, int interval) {
    (void)w;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    pthread_mutex_unlock(&g_win_lock);
    return (win && win->set_swap_interval) ? win->set_swap_interval(win, interval) : -EINVAL;
}
static int pw_get_min(const preview_stream_ops_t *w, int *count) {
    (void)w;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    pthread_mutex_unlock(&g_win_lock);
    return (win && win->get_min_undequeued_buffer_count) ? win->get_min_undequeued_buffer_count(win, count) : -EINVAL;
}
static int pw_lock(preview_stream_ops_t *w, buffer_handle_t *buffer) {
    (void)w;
    buffer_handle_t *real_buf = NULL;
    preview_stream_ops_t *win = NULL;
    if (!take_pool_buf(buffer, 0, &real_buf, &win)) return 0;
    return (win && win->lock_buffer) ? win->lock_buffer(win, real_buf) : 0;
}
static int pw_set_ts(preview_stream_ops_t *w, int64_t ts) {
    (void)w;
    pthread_mutex_lock(&g_win_lock);
    preview_stream_ops_t *win = g_real_win;
    pthread_mutex_unlock(&g_win_lock);
    return (win && win->set_timestamp) ? win->set_timestamp(win, ts) : -EINVAL;
}

static preview_stream_ops_t g_wrap_win = {
    .dequeue_buffer = pw_dequeue,
    .enqueue_buffer = pw_enqueue,
    .cancel_buffer = pw_cancel,
    .set_buffer_count = pw_set_count,
    .set_buffers_geometry = pw_set_geom,
    .set_crop = pw_set_crop,
    .set_usage = pw_set_usage,
    .set_swap_interval = pw_set_swap,
    .get_min_undequeued_buffer_count = pw_get_min,
    .lock_buffer = pw_lock,
    .set_timestamp = pw_set_ts,
};

static int (*g_orig_set_preview_window)(camera_device_t *, void *) = NULL;
static int (*g_orig_store_meta)(camera_device_t *, int) = NULL;
static int (*g_orig_start_rec)(camera_device_t *) = NULL;
static void (*g_orig_stop_rec)(camera_device_t *) = NULL;
static int (*g_orig_take_pic)(camera_device_t *) = NULL;
static int (*g_orig_set_params)(camera_device_t *, const char *) = NULL;
static char *(*g_orig_get_params)(camera_device_t *) = NULL;

static int w_dev_set_params(camera_device_t *dev, const char *params) {
    parse_video_params(params);
    return g_orig_set_params ? g_orig_set_params(dev, params) : -ENOSYS;
}

static char *w_dev_get_params(camera_device_t *dev) {
    char *p = g_orig_get_params ? g_orig_get_params(dev) : NULL;
    if (p) parse_video_params(p);
    return p;
}

static int w_dev_set_preview_window(camera_device_t *dev, void *window) {
    pthread_mutex_lock(&g_win_lock);
    g_real_win = (preview_stream_ops_t *)window;
    reset_pool_locked();
    pthread_mutex_unlock(&g_win_lock);
    return g_orig_set_preview_window ? g_orig_set_preview_window(dev, window ? &g_wrap_win : NULL) : -ENOSYS;
}

static int w_dev_store_meta(camera_device_t *dev, int enable) {
    if (enable) {
        if (g_orig_store_meta) g_orig_store_meta(dev, 0);
        LOGI("store_meta_data_in_buffers(1) -> returning -ENOSYS for Codec2 raw YUV mode");
        return -ENOSYS;
    }
    int rc = g_orig_store_meta ? g_orig_store_meta(dev, 0) : 0;
    LOGI("store_meta_data_in_buffers(0)=%d", rc);
    return rc;
}

static int w_dev_start_rec(camera_device_t *dev) {
    g_vid_logged = 0;
    int rc = g_orig_start_rec ? g_orig_start_rec(dev) : -ENOSYS;
    LOGI("start_recording(%dx%d is_sp=%d)=%d", g_vid_w, g_vid_h, g_vid_is_sp, rc);
    return rc;
}

static void w_dev_stop_rec(camera_device_t *dev) {
    LOGI("stop_recording()");
    if (g_orig_stop_rec) g_orig_stop_rec(dev);
}

static int w_dev_take_pic(camera_device_t *dev) {
    int rc = g_orig_take_pic ? g_orig_take_pic(dev) : -ENOSYS;
    LOGI("take_picture()=%d", rc);
    return rc;
}

static void hook_camera_device(hw_device_t *dev) {
    if (!dev) return;
    camera_device_t *cdev = (camera_device_t *)dev;
    if (cdev->ops && cdev->ops->set_callbacks && cdev->ops != &g_wrapped_ops) {
        g_wrapped_ops = *cdev->ops;
        g_orig_set_callbacks = cdev->ops->set_callbacks;
        g_orig_set_preview_window = cdev->ops->set_preview_window;
        g_orig_store_meta = cdev->ops->store_meta_data_in_buffers;
        g_orig_start_rec = cdev->ops->start_recording;
        g_orig_stop_rec = cdev->ops->stop_recording;
        g_orig_take_pic = cdev->ops->take_picture;
        g_orig_set_params = cdev->ops->set_parameters;
        g_orig_get_params = cdev->ops->get_parameters;
        g_wrapped_ops.set_callbacks = w_dev_set_callbacks;
        g_wrapped_ops.set_preview_window = w_dev_set_preview_window;
        g_wrapped_ops.store_meta_data_in_buffers = w_dev_store_meta;
        g_wrapped_ops.start_recording = w_dev_start_rec;
        g_wrapped_ops.stop_recording = w_dev_stop_rec;
        g_wrapped_ops.take_picture = w_dev_take_pic;
        g_wrapped_ops.set_parameters = w_dev_set_params;
        g_wrapped_ops.get_parameters = w_dev_get_params;
        cdev->ops = &g_wrapped_ops;
    }
}

static int w_open(const hw_module_t *module, const char *id, hw_device_t **device) {
    (void)module;
    if (ensure_mtk() != 0 || !g_mtk->common.methods || !g_mtk->common.methods->open) return -ENODEV;
    LOGI("open(id=%s)", id ? id : "null");
    int rc = g_mtk->common.methods->open(&g_mtk->common, id, device);
    if (rc == 0 && device && *device) hook_camera_device(*device);
    return rc;
}

static int w_open_legacy(const hw_module_t *module, const char *id, uint32_t halVersion, hw_device_t **device) {
    (void)module;
    if (ensure_mtk() != 0) return -ENODEV;
    LOGI("open_legacy(id=%s, ver=0x%x)", id ? id : "null", halVersion);
    int rc = g_mtk->open_legacy ? g_mtk->open_legacy(&g_mtk->common, id, halVersion, device)
                                : w_open(module, id, device);
    if (rc == 0 && device && *device) hook_camera_device(*device);
    return rc;
}

static int w_get_num(void) {
    if (ensure_mtk() != 0 || !g_mtk->get_number_of_cameras) return 0;
    int n = g_mtk->get_number_of_cameras();
    LOGI("get_number_of_cameras()=%d", n);
    return n;
}

static int w_get_info(int camera_id, camera_info_t *info) {
    if (ensure_mtk() != 0 || !g_mtk->get_camera_info) return -ENODEV;
    int rc = g_mtk->get_camera_info(camera_id, info);
    LOGI("get_camera_info(%d)=%d facing=%d orient=%d ver=0x%x",
         camera_id, rc, info ? info->facing : -1, info ? info->orientation : -1, info ? info->device_version : 0);
    return rc;
}

static int w_set_cbs(const camera_module_callbacks_t *callbacks) {
    g_cbs = callbacks;
    if (ensure_mtk() == 0 && g_mtk->set_callbacks) {
        g_mtk->set_callbacks(callbacks);
    }
    return 0;
}

static void w_get_vendor_tag_ops(void *ops) {
    if (ensure_mtk() == 0 && g_mtk->get_vendor_tag_ops) {
        g_mtk->get_vendor_tag_ops(ops);
    }
}

static int w_set_torch_mode(const char *camera_id, bool enabled) {
    int rc = write_camera_flash(camera_id, enabled);
    if (rc == 0 && g_cbs && g_cbs->torch_mode_status_change) {
        g_cbs->torch_mode_status_change(g_cbs, camera_id, enabled ? 2 : 1);
    }
    LOGI("set_torch_mode(%s, %d)=%d", camera_id ? camera_id : "null", enabled ? 1 : 0, rc);
    return rc;
}

static int w_init(void) {
    if (ensure_mtk() != 0) return -ENODEV;
    return g_mtk->init ? g_mtk->init() : 0;
}

static hw_module_methods_t w_methods = { .open = w_open };

camera_module_t HMI = {
    .common = {
        .tag = 0x48574D54,
        .module_api_version = 0x0204,
        .hal_api_version = 0,
        .id = "camera",
        .name = "MT6737T Native Camera HAL Wrapper",
        .author = "grandppltedx",
        .methods = &w_methods,
    },
    .get_number_of_cameras = w_get_num,
    .get_camera_info = w_get_info,
    .set_callbacks = w_set_cbs,
    .get_vendor_tag_ops = w_get_vendor_tag_ops,
    .open_legacy = w_open_legacy,
    .set_torch_mode = w_set_torch_mode,
    .init = w_init,
};
