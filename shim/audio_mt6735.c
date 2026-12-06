#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <tinyalsa/asoundlib.h>

#define AUDIO_HARDWARE_MODULE_ID "audio"
#define AUDIO_HARDWARE_INTERFACE "audio_hw_if"
#define AUDIO_DEVICE_API_VERSION_2_0 0x0200

#define AUDIO_FORMAT_PCM_16_BIT 0x1U
#define AUDIO_CHANNEL_OUT_STEREO 0x3U
#define AUDIO_CHANNEL_IN_MONO 0x10U
#define AUDIO_CHANNEL_IN_STEREO 0x0CU

#define AUDIO_DEVICE_OUT_EARPIECE       0x1U
#define AUDIO_DEVICE_OUT_SPEAKER        0x2U
#define AUDIO_DEVICE_OUT_WIRED_HEADSET  0x4U
#define AUDIO_DEVICE_OUT_WIRED_HEADPHONE 0x8U
#define AUDIO_DEVICE_IN_BUILTIN_MIC     0x80000004U
#define AUDIO_DEVICE_IN_WIRED_HEADSET   0x80000010U

typedef uint32_t audio_format_t;
typedef uint32_t audio_channel_mask_t;
typedef uint32_t audio_devices_t;
typedef int audio_mode_t;
typedef int audio_io_handle_t;
typedef int audio_output_flags_t;
typedef int audio_source_t;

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

struct audio_config {
    uint32_t sample_rate;
    audio_channel_mask_t channel_mask;
    audio_format_t format;
    uint32_t offload_info[12];
};

struct audio_stream {
    uint32_t (*get_sample_rate)(const struct audio_stream *stream);
    int (*set_sample_rate)(struct audio_stream *stream, uint32_t rate);
    size_t (*get_buffer_size)(const struct audio_stream *stream);
    audio_channel_mask_t (*get_channels)(const struct audio_stream *stream);
    audio_format_t (*get_format)(const struct audio_stream *stream);
    int (*set_format)(struct audio_stream *stream, audio_format_t format);
    int (*standby)(struct audio_stream *stream);
    int (*dump)(const struct audio_stream *stream, int fd);
    audio_devices_t (*get_device)(const struct audio_stream *stream);
    int (*set_device)(struct audio_stream *stream, audio_devices_t device);
    int (*set_parameters)(struct audio_stream *stream, const char *kv_pairs);
    char *(*get_parameters)(const struct audio_stream *stream, const char *keys);
    int (*add_audio_effect)(const struct audio_stream *stream, void *effect);
    int (*remove_audio_effect)(const struct audio_stream *stream, void *effect);
};

struct audio_stream_out {
    struct audio_stream common;
    uint32_t (*get_latency)(const struct audio_stream_out *stream);
    int (*set_volume)(struct audio_stream_out *stream, float left, float right);
    ssize_t (*write)(struct audio_stream_out *stream, const void *buffer, size_t bytes);
    int (*get_render_position)(const struct audio_stream_out *stream, uint32_t *dsp_frames);
    int (*get_next_write_timestamp)(const struct audio_stream_out *stream, int64_t *timestamp);
    int (*set_callback)(struct audio_stream_out *stream, void *callback, void *cookie);
    int (*pause)(struct audio_stream_out *stream);
    int (*resume)(struct audio_stream_out *stream);
    int (*drain)(struct audio_stream_out *stream, int type);
    int (*flush)(struct audio_stream_out *stream);
    int (*get_presentation_position)(const struct audio_stream_out *stream, uint64_t *frames, struct timespec *timestamp);
};

struct audio_stream_in {
    struct audio_stream common;
    int (*set_gain)(struct audio_stream_in *stream, float gain);
    ssize_t (*read)(struct audio_stream_in *stream, void *buffer, size_t bytes);
    uint32_t (*get_input_frames_lost)(struct audio_stream_in *stream);
};

struct audio_hw_device {
    hw_device_t common;
    uint32_t (*get_supported_devices)(const struct audio_hw_device *dev);
    int (*init_check)(const struct audio_hw_device *dev);
    int (*set_voice_volume)(struct audio_hw_device *dev, float volume);
    int (*set_master_volume)(struct audio_hw_device *dev, float volume);
    int (*get_master_volume)(struct audio_hw_device *dev, float *volume);
    int (*set_mode)(struct audio_hw_device *dev, audio_mode_t mode);
    int (*set_mic_mute)(struct audio_hw_device *dev, int state);
    int (*get_mic_mute)(const struct audio_hw_device *dev, int *state);
    int (*set_parameters)(struct audio_hw_device *dev, const char *kv_pairs);
    char *(*get_parameters)(const struct audio_hw_device *dev, const char *keys);
    size_t (*get_input_buffer_size)(const struct audio_hw_device *dev, const struct audio_config *config);
    int (*open_output_stream)(struct audio_hw_device *dev, audio_io_handle_t handle, audio_devices_t devices,
                              audio_output_flags_t flags, struct audio_config *config, struct audio_stream_out **stream_out);
    void (*close_output_stream)(struct audio_hw_device *dev, struct audio_stream_out *stream_out);
    int (*open_input_stream)(struct audio_hw_device *dev, audio_io_handle_t handle, audio_devices_t devices,
                             struct audio_config *config, struct audio_stream_in **stream_in);
    void (*close_input_stream)(struct audio_hw_device *dev, struct audio_stream_in *stream_in);
    int (*dump)(const struct audio_hw_device *dev, int fd);
    int (*set_master_mute)(struct audio_hw_device *dev, int mute);
    int (*get_master_mute)(struct audio_hw_device *dev, int *mute);
};

struct mtk_audio_device {
    struct audio_hw_device device;
    pthread_mutex_t lock;
    struct mixer *mixer;
    audio_devices_t out_device;
    audio_devices_t in_device;
    int mic_mute;
    audio_mode_t mode;
};

struct mtk_stream_out {
    struct audio_stream_out stream;
    pthread_mutex_t lock;
    struct mtk_audio_device *dev;
    struct pcm *pcm;
    int standby;
    uint32_t sample_rate;
    uint32_t written_frames;
};

struct mtk_stream_in {
    struct audio_stream_in stream;
    pthread_mutex_t lock;
    struct mtk_audio_device *dev;
    struct pcm *pcm;
    int standby;
    uint32_t sample_rate;
    audio_channel_mask_t channel_mask;
};

static void set_mixer_val(struct mixer *m, const char *name, int val) {
    if (!m) return;
    struct mixer_ctl *ctl = mixer_get_ctl_by_name(m, name);
    if (!ctl) return;
    enum mixer_ctl_type t = mixer_ctl_get_type(ctl);
    if (t == MIXER_CTL_TYPE_ENUM) {
        mixer_ctl_set_value(ctl, 0, val);
    } else {
        unsigned int n = mixer_ctl_get_num_values(ctl);
        for (unsigned int i = 0; i < n; i++) {
            mixer_ctl_set_value(ctl, i, val);
        }
    }
}

static void apply_output_route(struct mtk_audio_device *adev, int enable) {
    struct mixer *m = adev->mixer;
    if (!m) return;
    if (!enable) {
        set_mixer_val(m, "Ext_Speaker_Amp_Switch", 0);
        set_mixer_val(m, "Headset_Speaker_Amp_Switch", 0);
        set_mixer_val(m, "Speaker_Amp_Switch", 0);
        set_mixer_val(m, "Audio_Amp_L_Switch", 0);
        set_mixer_val(m, "Audio_Amp_R_Switch", 0);
        set_mixer_val(m, "Voice_Amp_Switch", 0);
        return;
    }
    audio_devices_t d = adev->out_device;
    int use_hp = (d & (AUDIO_DEVICE_OUT_WIRED_HEADSET | AUDIO_DEVICE_OUT_WIRED_HEADPHONE)) != 0;
    int use_ep = (!use_hp && (d & AUDIO_DEVICE_OUT_EARPIECE) != 0 && (d & AUDIO_DEVICE_OUT_SPEAKER) == 0);
    int use_spk = (!use_hp && !use_ep) || ((d & AUDIO_DEVICE_OUT_SPEAKER) != 0);

    set_mixer_val(m, "Ext_Speaker_Amp_Switch", 0);
    set_mixer_val(m, "Headset_Speaker_Amp_Switch", 0);
    if (!use_spk) set_mixer_val(m, "Speaker_Amp_Switch", 0);
    if (!use_ep) set_mixer_val(m, "Voice_Amp_Switch", 0);
    if (!use_hp) {
        set_mixer_val(m, "Audio_Amp_L_Switch", 0);
        set_mixer_val(m, "Audio_Amp_R_Switch", 0);
    }

    if (use_hp) {
        set_mixer_val(m, "Headset_PGAL_GAIN", 8);
        set_mixer_val(m, "Headset_PGAR_GAIN", 8);
        set_mixer_val(m, "Audio_Amp_L_Switch", 1);
        set_mixer_val(m, "Audio_Amp_R_Switch", 1);
    }
    if (use_ep) {
        set_mixer_val(m, "Handset_PGA_GAIN", 4);
        set_mixer_val(m, "Voice_Amp_Switch", 1);
    }
    if (use_spk) {
        set_mixer_val(m, "Audio_Speaker_class_Switch", 1);
        set_mixer_val(m, "Audio_Speaker_PGA_gain", 10);
        set_mixer_val(m, "Speaker_Amp_Switch", 1);
    }
}

static void apply_input_route(struct mtk_audio_device *adev, int enable) {
    struct mixer *m = adev->mixer;
    if (!m) return;
    if (!enable) {
        set_mixer_val(m, "Audio_ADC_1_Switch", 0);
        set_mixer_val(m, "Audio_ADC_2_Switch", 0);
        set_mixer_val(m, "Audio_Preamp1_Switch", 0);
        set_mixer_val(m, "Audio_Preamp2_Switch", 0);
        return;
    }
    int is_hs = (adev->in_device == AUDIO_DEVICE_IN_WIRED_HEADSET);
    set_mixer_val(m, "Audio_MicSource1_Setting", is_hs ? 1 : 0);
    set_mixer_val(m, "Audio_Preamp1_Switch", is_hs ? 2 : 1);
    set_mixer_val(m, "Audio_Preamp2_Switch", is_hs ? 2 : 1);
    set_mixer_val(m, "Audio_PGA1_Setting", 3);
    set_mixer_val(m, "Audio_PGA2_Setting", 3);
    set_mixer_val(m, "Audio_ADC_1_Switch", 1);
    set_mixer_val(m, "Audio_ADC_2_Switch", 1);
}

static int parse_routing(const char *kv, uint32_t *val) {
    const char *p = strstr(kv, "routing=");
    if (!p) return 0;
    *val = (uint32_t)strtoul(p + 8, NULL, 10);
    return 1;
}

static uint32_t out_get_sample_rate(const struct audio_stream *s) {
    return ((const struct mtk_stream_out *)s)->sample_rate;
}
static int out_set_sample_rate(struct audio_stream *s, uint32_t r) { (void)s; (void)r; return 0; }
static size_t out_get_buffer_size(const struct audio_stream *s) { (void)s; return 1024 * 4; }
static audio_channel_mask_t out_get_channels(const struct audio_stream *s) { (void)s; return AUDIO_CHANNEL_OUT_STEREO; }
static audio_format_t out_get_format(const struct audio_stream *s) { (void)s; return AUDIO_FORMAT_PCM_16_BIT; }
static int out_set_format(struct audio_stream *s, audio_format_t f) { (void)s; (void)f; return 0; }
static int out_dump(const struct audio_stream *s, int fd) { (void)s; (void)fd; return 0; }
static audio_devices_t out_get_device(const struct audio_stream *s) { return ((const struct mtk_stream_out *)s)->dev->out_device; }
static int out_set_device(struct audio_stream *s, audio_devices_t d) { (void)s; (void)d; return 0; }
static int out_add_effect(const struct audio_stream *s, void *e) { (void)s; (void)e; return 0; }
static int out_rem_effect(const struct audio_stream *s, void *e) { (void)s; (void)e; return 0; }
static char *out_get_parameters(const struct audio_stream *s, const char *k) { (void)s; (void)k; return strdup(""); }
static uint32_t out_get_latency(const struct audio_stream_out *s) { (void)s; return (1024 * 4 * 1000) / 48000; }
static int out_set_volume(struct audio_stream_out *s, float l, float r) { (void)s; (void)l; (void)r; return -38; }

static int out_standby(struct audio_stream *s) {
    struct mtk_stream_out *out = (struct mtk_stream_out *)s;
    pthread_mutex_lock(&out->lock);
    if (!out->standby) {
        if (out->pcm) {
            pcm_close(out->pcm);
            out->pcm = NULL;
        }
        pthread_mutex_lock(&out->dev->lock);
        apply_output_route(out->dev, 0);
        pthread_mutex_unlock(&out->dev->lock);
        out->standby = 1;
    }
    pthread_mutex_unlock(&out->lock);
    return 0;
}

static int out_set_parameters(struct audio_stream *s, const char *kv) {
    struct mtk_stream_out *out = (struct mtk_stream_out *)s;
    uint32_t val = 0;
    if (kv && parse_routing(kv, &val) && val != 0) {
        pthread_mutex_lock(&out->lock);
        pthread_mutex_lock(&out->dev->lock);
        out->dev->out_device = val;
        if (!out->standby) {
            apply_output_route(out->dev, 1);
        }
        pthread_mutex_unlock(&out->dev->lock);
        pthread_mutex_unlock(&out->lock);
    }
    return 0;
}

static ssize_t out_write(struct audio_stream_out *s, const void *buffer, size_t bytes) {
    struct mtk_stream_out *out = (struct mtk_stream_out *)s;
    pthread_mutex_lock(&out->lock);
    if (out->standby) {
        struct pcm_config cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.channels = 2;
        cfg.rate = out->sample_rate;
        cfg.period_size = 1024;
        cfg.period_count = 4;
        cfg.format = PCM_FORMAT_S16_LE;
        cfg.start_threshold = 2048;
        cfg.stop_threshold = 4096;
        cfg.avail_min = 1024;
        out->pcm = pcm_open(0, 0, PCM_OUT, &cfg);
        if (out->pcm && !pcm_is_ready(out->pcm)) {
            pcm_close(out->pcm);
            out->pcm = NULL;
        }
        if (out->pcm) {
            pthread_mutex_lock(&out->dev->lock);
            apply_output_route(out->dev, 1);
            pthread_mutex_unlock(&out->dev->lock);
            out->standby = 0;
        }
    }
    if (out->pcm) {
        if (pcm_write(out->pcm, buffer, (unsigned int)bytes) != 0) {
            pcm_close(out->pcm);
            out->pcm = NULL;
            out->standby = 1;
            usleep((unsigned int)((bytes * 1000000ULL) / (out->sample_rate * 4ULL)));
        } else {
            out->written_frames += (uint32_t)(bytes / 4);
        }
    } else {
        usleep((unsigned int)((bytes * 1000000ULL) / (out->sample_rate * 4ULL)));
    }
    pthread_mutex_unlock(&out->lock);
    return (ssize_t)bytes;
}

static int out_get_render_position(const struct audio_stream_out *s, uint32_t *dsp_frames) {
    if (dsp_frames) *dsp_frames = ((const struct mtk_stream_out *)s)->written_frames;
    return 0;
}

static uint32_t in_get_sample_rate(const struct audio_stream *s) { return ((const struct mtk_stream_in *)s)->sample_rate; }
static int in_set_sample_rate(struct audio_stream *s, uint32_t r) { (void)s; (void)r; return 0; }
static size_t in_get_buffer_size(const struct audio_stream *s) {
    const struct mtk_stream_in *in = (const struct mtk_stream_in *)s;
    size_t ch = (in->channel_mask == AUDIO_CHANNEL_IN_STEREO) ? 2 : 1;
    return 1024 * ch * 2;
}
static audio_channel_mask_t in_get_channels(const struct audio_stream *s) { return ((const struct mtk_stream_in *)s)->channel_mask; }
static audio_format_t in_get_format(const struct audio_stream *s) { (void)s; return AUDIO_FORMAT_PCM_16_BIT; }
static int in_set_format(struct audio_stream *s, audio_format_t f) { (void)s; (void)f; return 0; }
static int in_dump(const struct audio_stream *s, int fd) { (void)s; (void)fd; return 0; }
static audio_devices_t in_get_device(const struct audio_stream *s) { return ((const struct mtk_stream_in *)s)->dev->in_device; }
static int in_set_device(struct audio_stream *s, audio_devices_t d) { (void)s; (void)d; return 0; }
static int in_add_effect(const struct audio_stream *s, void *e) { (void)s; (void)e; return 0; }
static int in_rem_effect(const struct audio_stream *s, void *e) { (void)s; (void)e; return 0; }
static char *in_get_parameters(const struct audio_stream *s, const char *k) { (void)s; (void)k; return strdup(""); }
static int in_set_gain(struct audio_stream_in *s, float g) { (void)s; (void)g; return 0; }
static uint32_t in_get_frames_lost(struct audio_stream_in *s) { (void)s; return 0; }

static int in_standby(struct audio_stream *s) {
    struct mtk_stream_in *in = (struct mtk_stream_in *)s;
    pthread_mutex_lock(&in->lock);
    if (!in->standby) {
        if (in->pcm) {
            pcm_close(in->pcm);
            in->pcm = NULL;
        }
        pthread_mutex_lock(&in->dev->lock);
        apply_input_route(in->dev, 0);
        pthread_mutex_unlock(&in->dev->lock);
        in->standby = 1;
    }
    pthread_mutex_unlock(&in->lock);
    return 0;
}

static int in_set_parameters(struct audio_stream *s, const char *kv) {
    struct mtk_stream_in *in = (struct mtk_stream_in *)s;
    uint32_t val = 0;
    if (kv && parse_routing(kv, &val) && val != 0) {
        pthread_mutex_lock(&in->lock);
        pthread_mutex_lock(&in->dev->lock);
        in->dev->in_device = val;
        if (!in->standby) {
            apply_input_route(in->dev, 1);
        }
        pthread_mutex_unlock(&in->dev->lock);
        pthread_mutex_unlock(&in->lock);
    }
    return 0;
}

static ssize_t in_read(struct audio_stream_in *s, void *buffer, size_t bytes) {
    struct mtk_stream_in *in = (struct mtk_stream_in *)s;
    pthread_mutex_lock(&in->lock);
    uint32_t ch = (in->channel_mask == AUDIO_CHANNEL_IN_STEREO) ? 2 : 1;
    if (in->standby) {
        struct pcm_config cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.channels = 2;
        cfg.rate = in->sample_rate;
        cfg.period_size = 1024;
        cfg.period_count = 4;
        cfg.format = PCM_FORMAT_S16_LE;
        in->pcm = pcm_open(0, 1, PCM_IN, &cfg);
        if (in->pcm && !pcm_is_ready(in->pcm)) {
            pcm_close(in->pcm);
            in->pcm = NULL;
        }
        if (in->pcm) {
            pthread_mutex_lock(&in->dev->lock);
            apply_input_route(in->dev, 1);
            pthread_mutex_unlock(&in->dev->lock);
            in->standby = 0;
        }
    }
    if (in->pcm) {
        if (ch == 2) {
            if (pcm_read(in->pcm, buffer, (unsigned int)bytes) != 0) {
                memset(buffer, 0, bytes);
            }
        } else {
            size_t frames = bytes / 2;
            int16_t *tmp = (int16_t *)malloc(frames * 4);
            if (tmp && pcm_read(in->pcm, tmp, (unsigned int)(frames * 4)) == 0) {
                int16_t *dst = (int16_t *)buffer;
                for (size_t i = 0; i < frames; i++) dst[i] = tmp[i * 2];
            } else {
                memset(buffer, 0, bytes);
            }
            if (tmp) free(tmp);
        }
        if (in->dev->mic_mute) memset(buffer, 0, bytes);
    } else {
        memset(buffer, 0, bytes);
        usleep((unsigned int)((bytes * 1000000ULL) / (in->sample_rate * ch * 2ULL)));
    }
    pthread_mutex_unlock(&in->lock);
    return (ssize_t)bytes;
}

static uint32_t adev_get_supported_devices(const struct audio_hw_device *d) {
    (void)d;
    return AUDIO_DEVICE_OUT_SPEAKER | AUDIO_DEVICE_OUT_EARPIECE |
           AUDIO_DEVICE_OUT_WIRED_HEADSET | AUDIO_DEVICE_OUT_WIRED_HEADPHONE |
           AUDIO_DEVICE_IN_BUILTIN_MIC | AUDIO_DEVICE_IN_WIRED_HEADSET;
}
static int adev_init_check(const struct audio_hw_device *d) { (void)d; return 0; }
static int adev_set_voice_volume(struct audio_hw_device *d, float v) { (void)d; (void)v; return 0; }
static int adev_set_master_volume(struct audio_hw_device *d, float v) { (void)d; (void)v; return -38; }
static int adev_set_mode(struct audio_hw_device *d, audio_mode_t m) {
    struct mtk_audio_device *adev = (struct mtk_audio_device *)d;
    adev->mode = m;
    return 0;
}
static int adev_set_mic_mute(struct audio_hw_device *d, int s) {
    ((struct mtk_audio_device *)d)->mic_mute = s;
    return 0;
}
static int adev_get_mic_mute(const struct audio_hw_device *d, int *s) {
    if (s) *s = ((const struct mtk_audio_device *)d)->mic_mute;
    return 0;
}
static int adev_set_parameters(struct audio_hw_device *d, const char *kv) { (void)d; (void)kv; return 0; }
static char *adev_get_parameters(const struct audio_hw_device *d, const char *k) { (void)d; (void)k; return strdup(""); }
static size_t adev_get_input_buffer_size(const struct audio_hw_device *d, const struct audio_config *cfg) {
    (void)d;
    size_t ch = (cfg && cfg->channel_mask == AUDIO_CHANNEL_IN_STEREO) ? 2 : 1;
    return 1024 * ch * 2;
}
static int adev_dump(const struct audio_hw_device *d, int fd) { (void)d; (void)fd; return 0; }

static int adev_open_output_stream(struct audio_hw_device *dev, audio_io_handle_t handle, audio_devices_t devices,
                                   audio_output_flags_t flags, struct audio_config *config, struct audio_stream_out **stream_out) {
    (void)handle; (void)flags;
    struct mtk_audio_device *adev = (struct mtk_audio_device *)dev;
    struct mtk_stream_out *out = (struct mtk_stream_out *)calloc(1, sizeof(struct mtk_stream_out));
    if (!out) return -12;

    pthread_mutex_init(&out->lock, NULL);
    out->dev = adev;
    out->standby = 1;
    out->sample_rate = 48000;
    if (devices) adev->out_device = devices;

    out->stream.common.get_sample_rate = out_get_sample_rate;
    out->stream.common.set_sample_rate = out_set_sample_rate;
    out->stream.common.get_buffer_size = out_get_buffer_size;
    out->stream.common.get_channels = out_get_channels;
    out->stream.common.get_format = out_get_format;
    out->stream.common.set_format = out_set_format;
    out->stream.common.standby = out_standby;
    out->stream.common.dump = out_dump;
    out->stream.common.get_device = out_get_device;
    out->stream.common.set_device = out_set_device;
    out->stream.common.set_parameters = out_set_parameters;
    out->stream.common.get_parameters = out_get_parameters;
    out->stream.common.add_audio_effect = out_add_effect;
    out->stream.common.remove_audio_effect = out_rem_effect;
    out->stream.get_latency = out_get_latency;
    out->stream.set_volume = out_set_volume;
    out->stream.write = out_write;
    out->stream.get_render_position = out_get_render_position;

    if (config) {
        config->format = AUDIO_FORMAT_PCM_16_BIT;
        config->channel_mask = AUDIO_CHANNEL_OUT_STEREO;
        config->sample_rate = out->sample_rate;
    }
    *stream_out = &out->stream;
    return 0;
}

static void adev_close_output_stream(struct audio_hw_device *dev, struct audio_stream_out *stream) {
    (void)dev;
    if (!stream) return;
    out_standby(&stream->common);
    free(stream);
}

static int adev_open_input_stream(struct audio_hw_device *dev, audio_io_handle_t handle, audio_devices_t devices,
                                  struct audio_config *config, struct audio_stream_in **stream_in) {
    (void)handle;
    struct mtk_audio_device *adev = (struct mtk_audio_device *)dev;
    struct mtk_stream_in *in = (struct mtk_stream_in *)calloc(1, sizeof(struct mtk_stream_in));
    if (!in) return -12;

    pthread_mutex_init(&in->lock, NULL);
    in->dev = adev;
    in->standby = 1;
    in->sample_rate = (config && config->sample_rate) ? config->sample_rate : 48000;
    in->channel_mask = (config && config->channel_mask) ? config->channel_mask : AUDIO_CHANNEL_IN_MONO;
    if (devices) adev->in_device = devices;

    in->stream.common.get_sample_rate = in_get_sample_rate;
    in->stream.common.set_sample_rate = in_set_sample_rate;
    in->stream.common.get_buffer_size = in_get_buffer_size;
    in->stream.common.get_channels = in_get_channels;
    in->stream.common.get_format = in_get_format;
    in->stream.common.set_format = in_set_format;
    in->stream.common.standby = in_standby;
    in->stream.common.dump = in_dump;
    in->stream.common.get_device = in_get_device;
    in->stream.common.set_device = in_set_device;
    in->stream.common.set_parameters = in_set_parameters;
    in->stream.common.get_parameters = in_get_parameters;
    in->stream.common.add_audio_effect = in_add_effect;
    in->stream.common.remove_audio_effect = in_rem_effect;
    in->stream.set_gain = in_set_gain;
    in->stream.read = in_read;
    in->stream.get_input_frames_lost = in_get_frames_lost;

    if (config) {
        config->format = AUDIO_FORMAT_PCM_16_BIT;
        config->channel_mask = in->channel_mask;
        config->sample_rate = in->sample_rate;
    }
    *stream_in = &in->stream;
    return 0;
}

static void adev_close_input_stream(struct audio_hw_device *dev, struct audio_stream_in *stream) {
    (void)dev;
    if (!stream) return;
    in_standby(&stream->common);
    free(stream);
}

static int adev_close(hw_device_t *dev) {
    struct mtk_audio_device *adev = (struct mtk_audio_device *)dev;
    if (!adev) return 0;
    if (adev->mixer) mixer_close(adev->mixer);
    free(adev);
    return 0;
}

static int adev_open(const void *module, const char *name, void **device) {
    if (!name || strcmp(name, AUDIO_HARDWARE_INTERFACE) != 0) return -22;
    struct mtk_audio_device *adev = (struct mtk_audio_device *)calloc(1, sizeof(struct mtk_audio_device));
    if (!adev) return -12;

    pthread_mutex_init(&adev->lock, NULL);
    adev->mixer = mixer_open(0);
    if (adev->mixer) {
        set_mixer_val(adev->mixer, "Ext_Speaker_Amp_Switch", 0);
        set_mixer_val(adev->mixer, "Headset_Speaker_Amp_Switch", 0);
        set_mixer_val(adev->mixer, "Speaker_Amp_Switch", 0);
        set_mixer_val(adev->mixer, "Voice_Amp_Switch", 0);
        set_mixer_val(adev->mixer, "Audio_Amp_L_Switch", 0);
        set_mixer_val(adev->mixer, "Audio_Amp_R_Switch", 0);
        set_mixer_val(adev->mixer, "Headset_PGAL_GAIN", 8);
        set_mixer_val(adev->mixer, "Headset_PGAR_GAIN", 8);
        set_mixer_val(adev->mixer, "Audio_Speaker_class_Switch", 1);
        set_mixer_val(adev->mixer, "Audio_Speaker_PGA_gain", 10);
    }
    adev->out_device = AUDIO_DEVICE_OUT_SPEAKER;
    adev->in_device = AUDIO_DEVICE_IN_BUILTIN_MIC;

    adev->device.common.tag = 0x48574454U;
    adev->device.common.version = AUDIO_DEVICE_API_VERSION_2_0;
    adev->device.common.module = (hw_module_t *)module;
    adev->device.common.close = adev_close;

    adev->device.get_supported_devices = adev_get_supported_devices;
    adev->device.init_check = adev_init_check;
    adev->device.set_voice_volume = adev_set_voice_volume;
    adev->device.set_master_volume = adev_set_master_volume;
    adev->device.set_mode = adev_set_mode;
    adev->device.set_mic_mute = adev_set_mic_mute;
    adev->device.get_mic_mute = adev_get_mic_mute;
    adev->device.set_parameters = adev_set_parameters;
    adev->device.get_parameters = adev_get_parameters;
    adev->device.get_input_buffer_size = adev_get_input_buffer_size;
    adev->device.open_output_stream = adev_open_output_stream;
    adev->device.close_output_stream = adev_close_output_stream;
    adev->device.open_input_stream = adev_open_input_stream;
    adev->device.close_input_stream = adev_close_input_stream;
    adev->device.dump = adev_dump;

    *device = &adev->device.common;
    return 0;
}

static hw_module_methods_t audio_module_methods = {
    .open = adev_open,
};

hw_module_t HMI = {
    .tag = 0x48574d54U,
    .module_api_version = 1,
    .hal_api_version = 0,
    .id = AUDIO_HARDWARE_MODULE_ID,
    .name = "MT6735 TinyALSA Primary Audio HAL",
    .author = "cm11-grandppltedx",
    .methods = &audio_module_methods,
};
