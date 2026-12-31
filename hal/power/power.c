#define LOG_TAG "MT6737TPowerHAL"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <hardware/hardware.h>
#include <hardware/power.h>
#include <log/log.h>

#define INTERACTIVE_PATH "/sys/devices/system/cpu/cpufreq/interactive/"
#define BOOSTPULSE_PATH  INTERACTIVE_PATH "boostpulse"
#define GO_HISPEED_PATH  INTERACTIVE_PATH "go_hispeed_load"
#define HISPEED_PATH     INTERACTIVE_PATH "hispeed_freq"
#define IO_IS_BUSY_PATH  INTERACTIVE_PATH "io_is_busy"

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static bool g_low_power = false;
static bool g_interactive = true;

static void sysfs_write(const char* path, const char* value) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        return;
    }
    ssize_t len = (ssize_t)strlen(value);
    (void)write(fd, value, (size_t)len);
    close(fd);
}

static void apply_cpufreq_profile_locked(void) {
    if (!g_interactive) {
        sysfs_write(GO_HISPEED_PATH, "99");
        sysfs_write(HISPEED_PATH, "819000");
        sysfs_write(IO_IS_BUSY_PATH, "0");
    } else if (g_low_power) {
        sysfs_write(GO_HISPEED_PATH, "92");
        sysfs_write(HISPEED_PATH, "1040000");
        sysfs_write(IO_IS_BUSY_PATH, "0");
    } else {
        sysfs_write(GO_HISPEED_PATH, "75");
        sysfs_write(HISPEED_PATH, "1300000");
        sysfs_write(IO_IS_BUSY_PATH, "1");
    }
}

static void power_init(struct power_module* module __unused) {
    pthread_mutex_lock(&g_lock);
    apply_cpufreq_profile_locked();
    pthread_mutex_unlock(&g_lock);
    ALOGI("Initialized MT6737T Power HAL");
}

static void power_set_interactive(struct power_module* module __unused, int on) {
    pthread_mutex_lock(&g_lock);
    g_interactive = (on != 0);
    apply_cpufreq_profile_locked();
    pthread_mutex_unlock(&g_lock);
}

static void power_hint(struct power_module* module __unused, power_hint_t hint, void* data) {
    pthread_mutex_lock(&g_lock);
    switch (hint) {
        case POWER_HINT_INTERACTION:
        case POWER_HINT_LAUNCH:
            if (g_interactive && !g_low_power) {
                sysfs_write(BOOSTPULSE_PATH, "1");
            }
            break;
        case POWER_HINT_LOW_POWER:
            g_low_power = (data != NULL && (*(int32_t*)data) != 0);
            apply_cpufreq_profile_locked();
            break;
        default:
            break;
    }
    pthread_mutex_unlock(&g_lock);
}

static void power_set_feature(struct power_module* module __unused,
                              feature_t feature __unused,
                              int state __unused) {
}

static struct hw_module_methods_t power_module_methods = {
    .open = NULL,
};

struct power_module HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = POWER_MODULE_API_VERSION_0_2,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = POWER_HARDWARE_MODULE_ID,
        .name = "MT6737T Power HAL",
        .author = "baopemp",
        .methods = &power_module_methods,
    },
    .init = power_init,
    .setInteractive = power_set_interactive,
    .powerHint = power_hint,
    .setFeature = power_set_feature,
};
