#include <stddef.h>
#include <stdint.h>

extern int open(const char *path, int flags, ...);
extern int close(int fd);
extern long write(int fd, const void *buf, size_t count);
extern void *calloc(size_t nmemb, size_t size);
extern void free(void *ptr);
extern int strcmp(const char *a, const char *b);

#define O_WRONLY 1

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

struct light_state_t {
    unsigned int color;
    int flashMode;
    int flashOnMS;
    int flashOffMS;
    int brightnessMode;
};

struct light_device_t {
    hw_device_t common;
    int (*set_light)(struct light_device_t *dev, const struct light_state_t *state);
};

static int write_int(const char *path, int val) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) return -1;
    char buf[16];
    int len = 0;
    if (val <= 0) {
        buf[len++] = '0';
    } else {
        char tmp[16];
        int t = 0;
        int v = val;
        while (v > 0 && t < 12) {
            tmp[t++] = (char)('0' + (v % 10));
            v /= 10;
        }
        while (t > 0) {
            buf[len++] = tmp[--t];
        }
    }
    buf[len++] = '\n';
    long w = write(fd, buf, (size_t)len);
    close(fd);
    return (w > 0) ? 0 : -1;
}

static int set_light_backlight(struct light_device_t *dev, const struct light_state_t *state) {
    (void)dev;
    if (!state) return -22;
    unsigned int c = state->color;
    int r = (int)((c >> 16) & 0xFFU);
    int g = (int)((c >> 8) & 0xFFU);
    int b = (int)(c & 0xFFU);
    int brightness = ((77 * r) + (150 * g) + (29 * b)) >> 8;
    if (brightness < 0) brightness = 0;
    if (brightness > 255) brightness = 255;
    return write_int("/sys/class/leds/lcd-backlight/brightness", brightness);
}

static int set_light_noop(struct light_device_t *dev, const struct light_state_t *state) {
    (void)dev;
    (void)state;
    return 0;
}

static int close_lights(hw_device_t *dev) {
    if (dev) free(dev);
    return 0;
}

static int open_lights(const void *module, const char *name, void **device) {
    if (!name || !device) return -22;
    int (*set_fn)(struct light_device_t *, const struct light_state_t *) = (void *)0;
    if (strcmp(name, "backlight") == 0) {
        set_fn = set_light_backlight;
    } else if (strcmp(name, "buttons") == 0 || strcmp(name, "notifications") == 0 ||
               strcmp(name, "battery") == 0 || strcmp(name, "attention") == 0 ||
               strcmp(name, "keyboard") == 0) {
        set_fn = set_light_noop;
    } else {
        return -22;
    }
    struct light_device_t *dev = (struct light_device_t *)calloc(1, sizeof(struct light_device_t));
    if (!dev) return -12;
    dev->common.tag = 0x48574454U;
    dev->common.version = 0;
    dev->common.module = (hw_module_t *)module;
    dev->common.close = close_lights;
    dev->set_light = set_fn;
    *device = &dev->common;
    return 0;
}

static hw_module_methods_t lights_module_methods = {
    .open = open_lights,
};

hw_module_t HMI = {
    .tag = 0x48574d54U,
    .module_api_version = 1,
    .hal_api_version = 0,
    .id = "lights",
    .name = "MT6735 Backlight HAL",
    .author = "cm11-grandppltedx",
    .methods = &lights_module_methods,
};
