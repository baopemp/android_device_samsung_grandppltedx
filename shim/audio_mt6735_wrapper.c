#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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
    return w->real->set_parameters ? w->real->set_parameters(w->real, kv_pairs) : 0;
}
static char *w_get_parameters(const void *dev, const char *keys) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    return w->real->get_parameters ? w->real->get_parameters(w->real, keys) : strdup("");
}
static size_t w_get_input_buffer_size(const void *dev, const void *config) {
    const audio_hw_device_v2_t *w = (const audio_hw_device_v2_t *)dev;
    return w->real->get_input_buffer_size ? w->real->get_input_buffer_size(w->real, config) : 0;
}
static int w_open_output_stream(void *dev, int handle, uint32_t devices, uint32_t flags,
                                void *config, void **stream_out) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->open_output_stream(w->real, handle, devices, flags, config, stream_out, "");
}
static void w_close_output_stream(void *dev, void *stream_out) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    if (w->real->close_output_stream) w->real->close_output_stream(w->real, stream_out);
}
static int w_open_input_stream(void *dev, int handle, uint32_t devices, void *config,
                               void **stream_in) {
    audio_hw_device_v2_t *w = (audio_hw_device_v2_t *)dev;
    return w->real->open_input_stream(w->real, handle, devices, config, stream_in, 0, "", 1);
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
