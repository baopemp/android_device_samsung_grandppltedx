#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define FM_IOCTL_POWERDOWN 0xC004F501U
#define STREAM_SET_PARAMS_OFFSET 0x28U
#define AUDIO_DEVICE_OUT_SPEAKER 2
#define AUDIO_OUTPUT_FLAG_PRIMARY 0x02U
#define MAX_OUT_STREAMS 16

typedef int (*out_set_params_fn)(void *stream, const char *kv_pairs);

typedef struct out_stream_entry {
    void *stream;
    uint32_t flags;
    int last_routing;
    out_set_params_fn orig_set_params;
} out_stream_entry_t;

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

/* Marshmallow 3.0 audio_hw_device layout (32-bit ARM) */
typedef struct audio_hw_device_v3 {
    hw_device_t common;
    uint32_t (*get_supported_devices)(const void *dev);
    int (*init_check)(const void *dev);
    int (*set_voice_volume)(void *dev, float volume);
    int (*set_master_volume)(void *dev, float volume);
    int (*get_master_volume)(void *dev, float *volume);
    int (*set_mode)(void *dev, int mode);
    int (*set_mic_mute)(void *dev, int state);
    int (*get_mic_mute)(const void *dev, int *state);
    int (*set_parameters)(void *dev, const char *kv_pairs);
    char *(*get_parameters)(const void *dev, const char *keys);
    size_t (*get_input_buffer_size)(const void *dev, const void *config);
    int (*open_output_stream)(void *dev, int handle, uint32_t devices, uint32_t flags,
                              void *config, void **stream_out, const char *address);
    void (*close_output_stream)(void *dev, void *stream_out);
    int (*open_input_stream)(void *dev, int handle, uint32_t devices, void *config,
                             void **stream_in, uint32_t flags, const char *address, int source);
    void (*close_input_stream)(void *dev, void *stream_in);
    int (*dump)(const void *dev, int fd);
    int (*set_master_mute)(void *dev, int mute);
    int (*get_master_mute)(void *dev, int *mute);
} audio_hw_device_v3_t;

/* KitKat 2.0 audio_hw_device layout (32-bit ARM) */
typedef struct audio_hw_device_v2 {
    hw_device_t common;
    uint32_t (*get_supported_devices)(const void *dev);
    int (*init_check)(const void *dev);
    int (*set_voice_volume)(void *dev, float volume);
    int (*set_master_volume)(void *dev, float volume);
    int (*get_master_volume)(void *dev, float *volume);
    int (*set_mode)(void *dev, int mode);
    int (*set_mic_mute)(void *dev, int state);
    int (*get_mic_mute)(const void *dev, int *state);
    int (*set_parameters)(void *dev, const char *kv_pairs);
    char *(*get_parameters)(const void *dev, const char *keys);
    size_t (*get_input_buffer_size)(const void *dev, const void *config);
    int (*open_output_stream)(void *dev, int handle, uint32_t devices, uint32_t flags,
                              void *config, void **stream_out);
    void (*close_output_stream)(void *dev, void *stream_out);
    int (*open_input_stream)(void *dev, int handle, uint32_t devices, void *config,
                             void **stream_in);
    void (*close_input_stream)(void *dev, void *stream_in);
    int (*dump)(const void *dev, int fd);
    int (*set_master_mute)(void *dev, int mute);
    int (*get_master_mute)(void *dev, int *mute);
    audio_hw_device_v3_t *real;
    void *real_dso;
} audio_hw_device_v2_t;

static pthread_mutex_t g_fm_lock = PTHREAD_MUTEX_INITIALIZER;
static audio_hw_device_v2_t *g_fm_dev = NULL;
static pid_t g_fm_owner_pid = 0;
static int g_fm_wd_running = 0;
static int g_fm_force_speaker = 0;
static out_stream_entry_t g_out_streams[MAX_OUT_STREAMS];

static void apply_fm_speaker_routing(int force_speaker) {
    struct {
        void *stream;
        out_set_params_fn fn;
        int dev;
    } targets[MAX_OUT_STREAMS];
    int count = 0;
    int has_primary = 0;

    pthread_mutex_lock(&g_fm_lock);
    for (int i = 0; i < MAX_OUT_STREAMS; i++) {
        if (g_out_streams[i].stream && (g_out_streams[i].flags & AUDIO_OUTPUT_FLAG_PRIMARY)) {
            has_primary = 1;
            break;
        }
    }
    for (int i = 0; i < MAX_OUT_STREAMS; i++) {
        out_stream_entry_t *e = &g_out_streams[i];
        if (!e->stream || !e->orig_set_params) continue;
        if (has_primary && !(e->flags & AUDIO_OUTPUT_FLAG_PRIMARY)) continue;
        int target_dev = force_speaker ? AUDIO_DEVICE_OUT_SPEAKER : e->last_routing;
        if (target_dev <= 0) continue;
        targets[count].stream = e->stream;
        targets[count].fn = e->orig_set_params;
        targets[count].dev = target_dev;
        count++;
    }
    pthread_mutex_unlock(&g_fm_lock);

    for (int i = 0; i < count; i++) {
        char buf[32];
        snprintf(buf, sizeof(buf), "routing=%d", targets[i].dev);
        targets[i].fn(targets[i].stream, buf);
    }
}

static void fm_force_shutdown(audio_hw_device_v3_t *real) {
    if (real && real->set_parameters) {
        real->set_parameters(real, "fm_radio_mute=1");
        real->set_parameters(real, "fm_radio_volume=off");
        real->set_parameters(real, "fm_mode=off");
    }
    int fd = open("/dev/fm", O_RDWR | O_NONBLOCK);
    if (fd >= 0) {
        int type = 0;
        ioctl(fd, FM_IOCTL_POWERDOWN, &type);
        close(fd);
    }
}

static void *fm_watchdog_thread(void *arg) {
    (void)arg;
    for (;;) {
        usleep(250000);
        pthread_mutex_lock(&g_fm_lock);
        pid_t pid = g_fm_owner_pid;
        audio_hw_device_v2_t *dev = g_fm_dev;
        if (pid <= 0 || !dev || !dev->real) {
            g_fm_wd_running = 0;
            pthread_mutex_unlock(&g_fm_lock);
            return NULL;
        }
        int alive = (kill(pid, 0) == 0 || errno != ESRCH);
        if (alive) {
            pthread_mutex_unlock(&g_fm_lock);
            continue;
        }
        audio_hw_device_v3_t *real = dev->real;
        int was_forced = g_fm_force_speaker;
        g_fm_owner_pid = 0;
        g_fm_force_speaker = 0;
        g_fm_wd_running = 0;
        pthread_mutex_unlock(&g_fm_lock);
        if (was_forced) apply_fm_speaker_routing(0);
        fm_force_shutdown(real);
        return NULL;
    }
}

static void append_kv_segment(char *out_buf, size_t out_sz, size_t *out_len,
                              const char *seg, size_t seg_len) {
    if (!seg || seg_len == 0) return;
    size_t need = seg_len + (*out_len > 0 ? 1 : 0);
    if (*out_len + need >= out_sz) return;
    if (*out_len > 0) out_buf[(*out_len)++] = ';';
    memcpy(out_buf + *out_len, seg, seg_len);
    *out_len += seg_len;
    out_buf[*out_len] = '\0';
}

static int parse_seg_int(const char *val, size_t val_len, long *out_val) {
    if (!val || val_len == 0 || val_len >= 24) return 0;
    char num[24];
    memcpy(num, val, val_len);
    num[val_len] = '\0';
    char *end = NULL;
    long v = strtol(num, &end, 10);
    if (end == num || *end != '\0') return 0;
    *out_val = v;
    return 1;
}

static int filter_dev_params(const char *kv_pairs, char *out_buf, size_t out_sz,
                             int *has_owner, pid_t *owner,
                             int *has_speaker, int *force_speaker) {
    *has_owner = 0;
    *owner = 0;
    *has_speaker = 0;
    *force_speaker = 0;
    if (!kv_pairs || !out_buf || out_sz == 0) return 0;

    out_buf[0] = '\0';
    size_t out_len = 0;
    const char *p = kv_pairs;
    while (*p) {
        const char *semi = strchr(p, ';');
        size_t seg_len = semi ? (size_t)(semi - p) : strlen(p);
        long v = 0;
        if (seg_len > 13 && strncmp(p, "fm_owner_pid=", 13) == 0 &&
            parse_seg_int(p + 13, seg_len - 13, &v)) {
            *owner = (pid_t)v;
            *has_owner = 1;
        } else if (seg_len > 17 && strncmp(p, "fm_force_speaker=", 17) == 0 &&
                   parse_seg_int(p + 17, seg_len - 17, &v)) {
            *force_speaker = (v != 0);
            *has_speaker = 1;
        } else {
            append_kv_segment(out_buf, out_sz, &out_len, p, seg_len);
        }
        if (!semi) break;
        p = semi + 1;
    }
    return out_len > 0;
}

static int filter_routing_param(const char *kv_pairs, int force_speaker,
                                char *out_buf, size_t out_sz,
                                int *has_routing, int *orig_routing) {
    *has_routing = 0;
    *orig_routing = 0;
    if (!kv_pairs || !out_buf || out_sz == 0) return 0;

    out_buf[0] = '\0';
    size_t out_len = 0;
    int rewrote = 0;
    const char *p = kv_pairs;
    while (*p) {
        const char *semi = strchr(p, ';');
        size_t seg_len = semi ? (size_t)(semi - p) : strlen(p);
        long dev = 0;
        if (seg_len > 8 && strncmp(p, "routing=", 8) == 0 &&
            parse_seg_int(p + 8, seg_len - 8, &dev)) {
            *has_routing = 1;
            *orig_routing = (int)dev;
            if (force_speaker && dev > 0 && dev != AUDIO_DEVICE_OUT_SPEAKER) {
                const char *spk = "routing=2";
                append_kv_segment(out_buf, out_sz, &out_len, spk, strlen(spk));
                rewrote = 1;
            } else {
                append_kv_segment(out_buf, out_sz, &out_len, p, seg_len);
            }
        } else {
            append_kv_segment(out_buf, out_sz, &out_len, p, seg_len);
        }
        if (!semi) break;
        p = semi + 1;
    }
    return rewrote;
}

static int w_out_set_parameters(void *stream, const char *kv_pairs) {
    out_set_params_fn orig = NULL;
    int force_speaker = 0;
    int has_routing = 0;
    int orig_routing = 0;
    char rewritten[512];
    int rewrote = 0;

    pthread_mutex_lock(&g_fm_lock);
    for (int i = 0; i < MAX_OUT_STREAMS; i++) {
        if (g_out_streams[i].stream == stream) {
            orig = g_out_streams[i].orig_set_params;
            force_speaker = g_fm_force_speaker;
            break;
        }
    }
    if (kv_pairs) {
        rewrote = filter_routing_param(kv_pairs, force_speaker, rewritten, sizeof(rewritten),
                                       &has_routing, &orig_routing);
        if (has_routing && orig_routing > 0) {
            for (int i = 0; i < MAX_OUT_STREAMS; i++) {
                if (g_out_streams[i].stream == stream) {
                    g_out_streams[i].last_routing = orig_routing;
                    break;
                }
            }
        }
    }
    pthread_mutex_unlock(&g_fm_lock);

    if (!orig) return 0;
    return orig(stream, rewrote ? rewritten : kv_pairs);
}

static uint32_t w_get_supported_devices(const void *dev) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    return w->real->get_supported_devices ? w->real->get_supported_devices(w->real) : 0;
}
static int w_init_check(const void *dev) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    return w->real->init_check ? w->real->init_check(w->real) : 0;
}
static int w_set_voice_volume(void *dev, float volume) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->set_voice_volume ? w->real->set_voice_volume(w->real, volume) : 0;
}
static int w_set_master_volume(void *dev, float volume) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->set_master_volume ? w->real->set_master_volume(w->real, volume) : -38;
}
static int w_get_master_volume(void *dev, float *volume) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->get_master_volume ? w->real->get_master_volume(w->real, volume) : -38;
}
static int w_set_mode(void *dev, int mode) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->set_mode ? w->real->set_mode(w->real, mode) : 0;
}
static int w_set_mic_mute(void *dev, int state) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->set_mic_mute ? w->real->set_mic_mute(w->real, state) : 0;
}
static int w_get_mic_mute(const void *dev, int *state) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    return w->real->get_mic_mute ? w->real->get_mic_mute(w->real, state) : 0;
}
static int w_set_parameters(void *dev, const char *kv_pairs) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    if (kv_pairs) {
        int has_owner = 0;
        pid_t owner = 0;
        int has_speaker = 0;
        int force_speaker = 0;
        char cleaned[512];
        int has_rest = filter_dev_params(kv_pairs, cleaned, sizeof(cleaned),
                                         &has_owner, &owner, &has_speaker, &force_speaker);
        int mode_off = (strstr(kv_pairs, "fm_mode=off") != NULL);
        int restore_routing = 0;
        int apply_speaker = 0;

        if (has_owner || has_speaker || mode_off) {
            pthread_mutex_lock(&g_fm_lock);
            if (has_owner) {
                g_fm_dev = w;
                g_fm_owner_pid = owner;
                if (owner > 0 && !g_fm_wd_running) {
                    pthread_t tid;
                    if (pthread_create(&tid, NULL, fm_watchdog_thread, NULL) == 0) {
                        pthread_detach(tid);
                        g_fm_wd_running = 1;
                    }
                }
            }
            if (has_speaker) {
                g_fm_force_speaker = force_speaker;
                apply_speaker = 1;
            }
            if (mode_off) {
                g_fm_owner_pid = 0;
                if (g_fm_force_speaker) {
                    g_fm_force_speaker = 0;
                    restore_routing = 1;
                    apply_speaker = 0;
                }
            }
            pthread_mutex_unlock(&g_fm_lock);

            if (apply_speaker) apply_fm_speaker_routing(force_speaker);
            else if (restore_routing) apply_fm_speaker_routing(0);

            if (has_owner || has_speaker) {
                if (!has_rest) return 0;
                return w->real->set_parameters ? w->real->set_parameters(w->real, cleaned) : 0;
            }
        }
    }
    return w->real->set_parameters ? w->real->set_parameters(w->real, kv_pairs) : 0;
}
static char *w_get_parameters(const void *dev, const char *keys) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    return w->real->get_parameters ? w->real->get_parameters(w->real, keys) : strdup("");
}
#define KK_AUDIO_CONFIG_SIZE 48

static size_t w_get_input_buffer_size(const void *dev, const void *config) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    if (!w->real->get_input_buffer_size) return 0;
    if (!config) return w->real->get_input_buffer_size(w->real, NULL);
    unsigned char mm_cfg[128];
    memset(mm_cfg, 0, sizeof(mm_cfg));
    memcpy(mm_cfg, config, KK_AUDIO_CONFIG_SIZE);
    return w->real->get_input_buffer_size(w->real, mm_cfg);
}
static int w_open_output_stream(void *dev, int handle, uint32_t devices, uint32_t flags,
                                void *config, void **stream_out) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    unsigned char mm_cfg[128];
    void *cfg_ptr = NULL;
    if (config) {
        memset(mm_cfg, 0, sizeof(mm_cfg));
        memcpy(mm_cfg, config, KK_AUDIO_CONFIG_SIZE);
        cfg_ptr = mm_cfg;
    }
    int r = w->real->open_output_stream(w->real, handle, devices, flags, cfg_ptr, stream_out, "");
    if (config) memcpy(config, mm_cfg, KK_AUDIO_CONFIG_SIZE);
    if (r == 0 && stream_out && *stream_out) {
        out_set_params_fn *slot = (out_set_params_fn *)((char *)(*stream_out) + STREAM_SET_PARAMS_OFFSET);
        out_set_params_fn orig = *slot;
        if (orig && orig != w_out_set_parameters) {
            pthread_mutex_lock(&g_fm_lock);
            int empty_idx = -1;
            int found = 0;
            for (int i = 0; i < MAX_OUT_STREAMS; i++) {
                if (g_out_streams[i].stream == *stream_out) {
                    g_out_streams[i].flags = flags;
                    g_out_streams[i].last_routing = (int)(devices & 0xFFFF);
                    g_out_streams[i].orig_set_params = orig;
                    found = 1;
                    break;
                }
                if (empty_idx < 0 && g_out_streams[i].stream == NULL) empty_idx = i;
            }
            if (!found && empty_idx >= 0) {
                g_out_streams[empty_idx].stream = *stream_out;
                g_out_streams[empty_idx].flags = flags;
                g_out_streams[empty_idx].last_routing = (int)(devices & 0xFFFF);
                g_out_streams[empty_idx].orig_set_params = orig;
            }
            pthread_mutex_unlock(&g_fm_lock);
            *slot = w_out_set_parameters;
        }
    }
    return r;
}
static void w_close_output_stream(void *dev, void *stream_out) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    if (stream_out) {
        out_set_params_fn restore = NULL;
        pthread_mutex_lock(&g_fm_lock);
        for (int i = 0; i < MAX_OUT_STREAMS; i++) {
            if (g_out_streams[i].stream == stream_out) {
                restore = g_out_streams[i].orig_set_params;
                memset(&g_out_streams[i], 0, sizeof(g_out_streams[i]));
                break;
            }
        }
        pthread_mutex_unlock(&g_fm_lock);
        if (restore) {
            out_set_params_fn *slot = (out_set_params_fn *)((char *)stream_out + STREAM_SET_PARAMS_OFFSET);
            if (*slot == w_out_set_parameters) *slot = restore;
        }
    }
    if (w->real->close_output_stream) w->real->close_output_stream(w->real, stream_out);
}
static int w_open_input_stream(void *dev, int handle, uint32_t devices, void *config,
                               void **stream_in) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    unsigned char mm_cfg[128];
    void *cfg_ptr = NULL;
    if (config) {
        memset(mm_cfg, 0, sizeof(mm_cfg));
        memcpy(mm_cfg, config, KK_AUDIO_CONFIG_SIZE);
        cfg_ptr = mm_cfg;
    }
    int r = w->real->open_input_stream(w->real, handle, devices, cfg_ptr, stream_in, 0, "", 1);
    if (config) memcpy(config, mm_cfg, KK_AUDIO_CONFIG_SIZE);
    return r;
}
static void w_close_input_stream(void *dev, void *stream_in) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    if (w->real->close_input_stream) w->real->close_input_stream(w->real, stream_in);
}
static int w_dump(const void *dev, int fd) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    return w->real->dump ? w->real->dump(w->real, fd) : 0;
}
static int w_set_master_mute(void *dev, int mute) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->set_master_mute ? w->real->set_master_mute(w->real, mute) : -38;
}
static int w_get_master_mute(void *dev, int *mute) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->get_master_mute ? w->real->get_master_mute(w->real, mute) : -38;
}
static int w_close(hw_device_t *device) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)device;
    pthread_mutex_lock(&g_fm_lock);
    if (g_fm_dev == w) {
        g_fm_dev = NULL;
        g_fm_owner_pid = 0;
        g_fm_force_speaker = 0;
    }
    memset(g_out_streams, 0, sizeof(g_out_streams));
    pthread_mutex_unlock(&g_fm_lock);
    int r = 0;
    if (w->real && w->real->common.close) r = w->real->common.close(&w->real->common);
    free(w);
    return r;
}

static int wrapper_open(const void *module, const char *id, void **device) {
    void *dso = dlopen("/system/lib/hw/audio.primary.mt6737t.so", RTLD_NOW);
    if (!dso) return -19;
    hw_module_t *real_mod = (hw_module_t *)dlsym(dso, "HMI");
    if (!real_mod || !real_mod->methods || !real_mod->methods->open) return -19;

    audio_hw_device_v3_t *real_dev = NULL;
    int r = real_mod->methods->open(real_mod, id, (void **)&real_dev);
    if (r != 0 || !real_dev) return r ? r : -19;

    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)calloc(1, sizeof(audio_hw_device_v2_t));
    if (!w) return -12;

    w->common.tag = 0x48574454U;
    w->common.version = 0x0200U;
    w->common.module = (hw_module_t *)module;
    w->common.close = w_close;
    w->get_supported_devices = w_get_supported_devices;
    w->init_check = w_init_check;
    w->set_voice_volume = w_set_voice_volume;
    w->set_master_volume = w_set_master_volume;
    w->get_master_volume = w_get_master_volume;
    w->set_mode = w_set_mode;
    w->set_mic_mute = w_set_mic_mute;
    w->get_mic_mute = w_get_mic_mute;
    w->set_parameters = w_set_parameters;
    w->get_parameters = w_get_parameters;
    w->get_input_buffer_size = w_get_input_buffer_size;
    w->open_output_stream = w_open_output_stream;
    w->close_output_stream = w_close_output_stream;
    w->open_input_stream = w_open_input_stream;
    w->close_input_stream = w_close_input_stream;
    w->dump = w_dump;
    w->set_master_mute = w_set_master_mute;
    w->get_master_mute = w_get_master_mute;
    w->real = real_dev;
    w->real_dso = dso;

    *device = &w->common;
    return 0;
}

static hw_module_methods_t wrapper_methods = {
    .open = wrapper_open,
};

hw_module_t HMI = {
    .tag = 0x48574d54U,
    .module_api_version = 0x0100,
    .hal_api_version = 0x0100,
    .id = "audio",
    .name = "MT6737T Proprietary Audio HAL KitKat Wrapper",
    .author = "lineage11-grandppltedx",
    .methods = &wrapper_methods,
};
