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

typedef struct hwc_composer_device_1 {
    hw_device_t common;
    int (*prepare)(struct hwc_composer_device_1 *dev, size_t numDisplays, void **displays);
    int (*set)(struct hwc_composer_device_1 *dev, size_t numDisplays, void **displays);
    int (*eventControl)(struct hwc_composer_device_1 *dev, int disp, int event, int enabled);
    int (*blank_or_power)(struct hwc_composer_device_1 *dev, int disp, int arg);
    int (*query)(struct hwc_composer_device_1 *dev, int what, int *value);
    void (*registerProcs)(struct hwc_composer_device_1 *dev, const void *procs);
    void (*dump)(struct hwc_composer_device_1 *dev, char *buff, int buff_len);
    int (*getDisplayConfigs)(struct hwc_composer_device_1 *dev, int disp, uint32_t *configs, size_t *numConfigs);
    int (*getDisplayAttributes)(struct hwc_composer_device_1 *dev, int disp, uint32_t config,
                                const uint32_t *attributes, int32_t *values);
    void *reserved_proc[4];
} hwc_composer_device_1_t;

typedef struct hwc_wrapper_dev {
    hwc_composer_device_1_t device;
    hwc_composer_device_1_t *real;
    void *real_dso;
} hwc_wrapper_dev_t;

static void sanitize_displays(size_t numDisplays, void **displays) {
    if (!displays) return;
    for (size_t d = 0; d < numDisplays; d++) {
        uint8_t *disp = (uint8_t *)displays[d];
        if (!disp) continue;
        /* hwc_display_contents_1_t: numHwLayers at +0x10, hwLayers[] at +0x14 (each 0x60 bytes) */
        size_t numLayers = *(const size_t *)(disp + 0x10);
        if (numLayers > 64) continue;
        uint8_t *layers = disp + 0x14;
        for (size_t i = 0; i < numLayers; i++) {
            /* Zero KitKat reserved[20] (+0x4c..0x5f) where HWC 1.4/1.5 reads surfaceDamage */
            memset(layers + i * 0x60 + 0x4c, 0, 20);
        }
    }
}

static int w_prepare(hwc_composer_device_1_t *dev, size_t numDisplays, void **displays) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    sanitize_displays(numDisplays, displays);
    return w->real->prepare ? w->real->prepare(w->real, numDisplays, displays) : 0;
}

static int w_set(hwc_composer_device_1_t *dev, size_t numDisplays, void **displays) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    sanitize_displays(numDisplays, displays);
    return w->real->set ? w->real->set(w->real, numDisplays, displays) : 0;
}

static int w_eventControl(hwc_composer_device_1_t *dev, int disp, int event, int enabled) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    return w->real->eventControl ? w->real->eventControl(w->real, disp, event, enabled) : -22;
}

static int w_blank(hwc_composer_device_1_t *dev, int disp, int blank) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    if (!w->real->blank_or_power) return 0;
    /* HWC 1.4 setPowerMode: 0 = HWC_POWER_MODE_OFF, 2 = HWC_POWER_MODE_NORMAL */
    int mode = blank ? 0 : 2;
    return w->real->blank_or_power(w->real, disp, mode);
}

static int w_query(hwc_composer_device_1_t *dev, int what, int *value) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    return w->real->query ? w->real->query(w->real, what, value) : -22;
}

static void w_registerProcs(hwc_composer_device_1_t *dev, const void *procs) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    if (w->real->registerProcs) w->real->registerProcs(w->real, procs);
}

static void w_dump(hwc_composer_device_1_t *dev, char *buff, int buff_len) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    if (w->real->dump) {
        w->real->dump(w->real, buff, buff_len);
    } else if (buff && buff_len > 0) {
        buff[0] = '\0';
    }
}

static int w_getDisplayConfigs(hwc_composer_device_1_t *dev, int disp, uint32_t *configs, size_t *numConfigs) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    return w->real->getDisplayConfigs ? w->real->getDisplayConfigs(w->real, disp, configs, numConfigs) : -22;
}

static int w_getDisplayAttributes(hwc_composer_device_1_t *dev, int disp, uint32_t config,
                                  const uint32_t *attributes, int32_t *values) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    return w->real->getDisplayAttributes ? w->real->getDisplayAttributes(w->real, disp, config, attributes, values) : -22;
}

static int w_close(hw_device_t *dev) {
    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)dev;
    int r = 0;
    if (w->real && w->real->common.close) {
        r = w->real->common.close(&w->real->common);
    }
    free(w);
    return r;
}

static int wrapper_open(const void *module, const char *id, void **device) {
    void *dso = dlopen("/system/lib/hw/hwcomposer.mt6737t.so", RTLD_NOW);
    if (!dso) return -19;
    hw_module_t *real_mod = (hw_module_t *)dlsym(dso, "HMI");
    if (!real_mod || !real_mod->methods || !real_mod->methods->open) return -19;

    hwc_composer_device_1_t *real_dev = NULL;
    int r = real_mod->methods->open(real_mod, id, (void **)&real_dev);
    if (r != 0 || !real_dev) return r ? r : -19;

    hwc_wrapper_dev_t *w = (hwc_wrapper_dev_t *)calloc(1, sizeof(hwc_wrapper_dev_t));
    if (!w) return -12;

    w->device.common.tag = 0x48574454U;
    w->device.common.version = 0x01030001U; /* HWC_DEVICE_API_VERSION_1_3 */
    w->device.common.module = (hw_module_t *)module;
    w->device.common.close = w_close;
    w->device.prepare = w_prepare;
    w->device.set = w_set;
    w->device.eventControl = w_eventControl;
    w->device.blank_or_power = w_blank;
    w->device.query = w_query;
    w->device.registerProcs = w_registerProcs;
    w->device.dump = w_dump;
    w->device.getDisplayConfigs = w_getDisplayConfigs;
    w->device.getDisplayAttributes = w_getDisplayAttributes;
    w->real = real_dev;
    w->real_dso = dso;

    *device = &w->device.common;
    return 0;
}

static hw_module_methods_t wrapper_methods = {
    .open = wrapper_open,
};

hw_module_t HMI = {
    .tag = 0x48574d54U,
    .module_api_version = 1,
    .hal_api_version = 0,
    .id = "hwcomposer",
    .name = "MT6737T Proprietary HWC 1.4->1.3 Wrapper",
    .author = "lineage11-grandppltedx",
    .methods = &wrapper_methods,
};
