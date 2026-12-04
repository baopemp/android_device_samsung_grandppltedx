#include <stddef.h>
#include <stdint.h>

extern int open(const char *path, int flags, ...);
extern int close(int fd);
extern long write(int fd, const void *buf, size_t count);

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

typedef struct power_module {
    hw_module_t common;
    void (*init)(struct power_module *module);
    void (*setInteractive)(struct power_module *module, int on);
    void (*powerHint)(struct power_module *module, int hint, void *data);
    void (*setFeature)(struct power_module *module, int feature, int state);
    void *reserved_proc[3];
} power_module_t;

static int boostpulse_fd = -1;

static void sysfs_write(const char *path, const char *s, size_t len) {
    int fd = open(path, O_WRONLY);
    if (fd >= 0) {
        write(fd, s, len);
        close(fd);
    }
}

static void power_init(power_module_t *module) {
    (void)module;
    boostpulse_fd = open("/sys/devices/system/cpu/cpufreq/interactive/boostpulse", O_WRONLY);
}

static void power_set_interactive(power_module_t *module, int on) {
    (void)module;
    if (on) {
        sysfs_write("/sys/devices/system/cpu/cpufreq/interactive/timer_rate", "20000\n", 6);
        sysfs_write("/sys/devices/system/cpu/cpufreq/interactive/go_hispeed_load", "75\n", 3);
    } else {
        sysfs_write("/sys/devices/system/cpu/cpufreq/interactive/timer_rate", "50000\n", 6);
        sysfs_write("/sys/devices/system/cpu/cpufreq/interactive/go_hispeed_load", "95\n", 3);
    }
}

static void power_hint(power_module_t *module, int hint, void *data) {
    (void)module;
    (void)data;
    if (hint == 2 || hint == 1) {
        if (boostpulse_fd < 0) {
            boostpulse_fd = open("/sys/devices/system/cpu/cpufreq/interactive/boostpulse", O_WRONLY);
        }
        if (boostpulse_fd >= 0) {
            if (write(boostpulse_fd, "1", 1) < 0) {
                close(boostpulse_fd);
                boostpulse_fd = -1;
            }
        }
    }
}

static void power_set_feature(power_module_t *module, int feature, int state) {
    (void)module;
    (void)feature;
    (void)state;
}

static hw_module_methods_t power_module_methods = {
    .open = (void *)0,
};

power_module_t HMI = {
    .common = {
        .tag = 0x48574d54U,
        .module_api_version = 2,
        .hal_api_version = 0,
        .id = "power",
        .name = "MT6735 Interactive Power HAL",
        .author = "cm11-grandppltedx",
        .methods = &power_module_methods,
    },
    .init = power_init,
    .setInteractive = power_set_interactive,
    .powerHint = power_hint,
    .setFeature = power_set_feature,
};
