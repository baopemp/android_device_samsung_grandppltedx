DEVICE_PATH := device/samsung/grandppltedx

# Architecture (MT6737T Quad Cortex-A53, 32-bit ARMv8-A userspace)
TARGET_ARCH := arm
TARGET_ARCH_VARIANT := armv8-a
TARGET_CPU_ABI := armeabi-v7a
TARGET_CPU_ABI2 := armeabi
TARGET_CPU_VARIANT := cortex-a53
TARGET_CPU_SMP := true
ARCH_ARM_HAVE_NEON := true
ARCH_ARM_HAVE_TLS_REGISTER := true

# Platform & Bootloader
BOARD_VENDOR := samsung
VENDOR_SECURITY_PATCH := $(PLATFORM_SECURITY_PATCH)
TARGET_BOARD_PLATFORM := mt6735
TARGET_SOC := mt6737t
TARGET_BOOTLOADER_BOARD_NAME := grandpplte
TARGET_OTA_ASSERT_DEVICE := grandpplte,grandppltedx,grandppltexx,grandpplteub,grandppltedtv
TARGET_NO_BOOTLOADER := true
TARGET_NO_RADIOIMAGE := true
TARGET_NO_SEPARATE_RECOVERY := true
AB_OTA_UPDATER := false
TARGET_BOOTANIMATION_HALF_RES := true

# Native C++ vendor_init (multi-variant G532G/F/M/MT & SIM slot detection)
$(call soong_config_set,libinit,vendor_init_lib,libinit_grandppltedx)

# Charger (Samsung LPM + custom MTK framebuffer mtk_charger)
BOARD_CHARGING_MODE_BOOTING_LPM := /sys/class/power_supply/battery/batt_lp_charging
BOARD_CHARGER_SHOW_PERCENTAGE := true

# Kernel (3.18.140-baopemp)
TARGET_PREBUILT_KERNEL := $(DEVICE_PATH)/prebuilt/zImage
BOARD_KERNEL_PAGESIZE := 2048
BOARD_KERNEL_BASE := 0x40000000
BOARD_KERNEL_CMDLINE := bootopt=64S3,32N2,32N2 androidboot.selinux=permissive androidboot.init_fatal_reboot_target=recovery
BOARD_BOOTIMAGE_PARTITION_SIZE := 16777216
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 16777216

# Partitions (2.25 GiB /system, 64 MiB /cache, ~4.78 GiB /data)
TARGET_USERIMAGES_USE_EXT4 := true
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 2415919104
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_CACHEIMAGE_PARTITION_SIZE := 67108864
BOARD_USERDATAIMAGE_PARTITION_SIZE := 5128585216
BOARD_FLASH_BLOCK_SIZE := 4096
BOARD_ROOT_EXTRA_FOLDERS := efs nvdata metadata misc protect_f protect_s
BOARD_ROOT_EXTRA_SYMLINKS := /data/tombstones:/tombstones
TARGET_FS_CONFIG_GEN := $(DEVICE_PATH)/config.fs
TARGET_RECOVERY_FSTAB := $(DEVICE_PATH)/rootdir/fstab.mt6735

# Properties
TARGET_SYSTEM_PROP += $(DEVICE_PATH)/configs/props/system.prop
TARGET_VENDOR_PROP += $(DEVICE_PATH)/configs/props/vendor.prop

# Build rules & VINTF
PRODUCT_ENFORCE_VINTF_MANIFEST_OVERRIDE := true
BUILD_BROKEN_DUP_RULES := true
BUILD_BROKEN_ELF_PREBUILT_PRODUCT_COPY_FILES := true
DEVICE_MANIFEST_FILE := $(DEVICE_PATH)/manifest.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE += $(DEVICE_PATH)/framework_compatibility_matrix.xml

# Graphics, Legacy 3.18 Kernel, Backlight & Memory (1.5 GB RAM)
USE_OPENGL_RENDERER := true
NUM_FRAMEBUFFER_SURFACE_BUFFERS := 3
TARGET_USES_GRALLOC1 := false
TARGET_RUNNING_WITHOUT_SYNC_FRAMEWORK := true
$(call soong_config_set_bool,libui,legacy_gralloc,true)
$(call soong_config_set_bool,libion,legacy_impl,true)
$(call soong_config_set_bool,lineagelight,scan_for_backlight_devices,true)
$(call soong_config_set,netd,direct_connect_rule,true)
$(call soong_config_set,art,has_memfd_backport,true)
OVERRIDE_ENABLE_UFFD_GC := false
MALLOC_SVELTE := true

# Native Source-Compiled Samsung RIL (rild + libril @1.4, Dual-SIM daemon pair)
$(call soong_config_set_bool,ril,use_aosp_rild,true)
$(call soong_config_set,ril,samsung_libril,true)
$(call soong_config_set,ril,samsung_modem_type,xmm6260)

# Audio, Bluetooth, Wi-Fi (MT6627 / CONSYS_6735) & SELinux
USE_XML_AUDIO_POLICY_CONF := 1
BOARD_HAVE_BLUETOOTH := true
BOARD_BLUETOOTH_BDROID_BUILDCFG_INCLUDE_DIR := $(DEVICE_PATH)/bluetooth
WPA_SUPPLICANT_VERSION := VER_0_8_X
BOARD_WPA_SUPPLICANT_DRIVER := NL80211
BOARD_WPA_SUPPLICANT_PRIVATE_LIB := lib_driver_cmd_mt66xx
$(call soong_config_set,wpa_supplicant_8,board_wpa_supplicant_private_lib,lib_driver_cmd_mt66xx)
BOARD_HOSTAPD_DRIVER := NL80211
WIFI_DRIVER_FW_PATH_PARAM := "/dev/wmtWifi"
WIFI_DRIVER_FW_PATH_AP := "AP"
WIFI_DRIVER_FW_PATH_STA := "STA"
WIFI_DRIVER_FW_PATH_P2P := "P2P"
WIFI_DRIVER_STATE_CTRL_PARAM := "/dev/wmtWifi"
WIFI_DRIVER_STATE_ON := "1"
WIFI_DRIVER_STATE_OFF := "0"
WIFI_HIDL_FEATURE_DISABLE_AP_MAC_RANDOMIZATION := true
WIFI_HIDL_UNIFIED_SUPPLICANT_SERVICE_RC_ENTRY := true
BOARD_VENDOR_SEPOLICY_DIRS += $(DEVICE_PATH)/sepolicy/vendor
SELINUX_IGNORE_NEVERALLOWS := true
