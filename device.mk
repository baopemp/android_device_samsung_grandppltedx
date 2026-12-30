DEVICE_PATH := device/samsung/grandppltedx

# Preopt & 2 GiB /system fit
PRODUCT_DEX_PREOPT_GENERATE_DM_FILES := true
PRODUCT_DEX_PREOPT_DEFAULT_COMPILER_FILTER := verify
PRODUCT_DEXPREOPT_SPEED_APPS += \
    Launcher3QuickStepGo \
    LineageSetupWizard \
    SystemUI
DONT_UNCOMPRESS_PRIV_APPS_DEXS := true

# Core apps, IMS, RRO overlays & removals
PRODUCT_PACKAGES += \
    Launcher3QuickStepGo \
    OpenCamera \
    FMRadio \
    PhhIms \
    RemovePackages \
    grandppltedx_rounded_rro \
    grandppltedx_buttons_rro \
    grandppltedx_carrierconfig_rro \
    grandppltedx_ims_rro

# HAL services
PRODUCT_PACKAGES += \
    android.hardware.audio@7.0-impl \
    android.hardware.audio.effect@7.0-impl \
    android.hardware.audio.service \
    audio.r_submix.default \
    audio.usb.default \
    audio.bluetooth.default \
    android.hardware.bluetooth.audio@2.0-impl \
    android.hardware.bluetooth@1.0-impl \
    android.hardware.bluetooth@1.0-service \
    android.hardware.camera.provider@2.4-impl \
    android.hardware.camera.provider@2.4-service \
    camera.device@1.0-impl \
    android.hardware.graphics.allocator@2.0-impl \
    android.hardware.graphics.allocator@2.0-service \
    android.hardware.graphics.mapper@2.0-impl \
    android.hardware.graphics.composer@2.1-impl \
    android.hardware.graphics.composer@2.1-service \
    android.hardware.keymaster@3.0-impl \
    android.hardware.keymaster@3.0-service \
    android.hardware.gatekeeper@1.0-service.software \
    android.hardware.health@2.1-service \
    android.hardware.health@2.1-impl \
    android.hardware.power@1.0-impl \
    android.hardware.power@1.0-service \
    android.hardware.sensors@1.0-impl \
    android.hardware.sensors@1.0-service \
    android.hardware.usb@1.3-service.basic \
    android.hardware.vibrator-service.legacy \
    android.hardware.drm@1.0-impl \
    android.hardware.drm@1.0-service-lazy

# Rootdir & keylayouts
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/rootdir/fstab.mt6735:root/fstab.mt6735 \
    $(DEVICE_PATH)/rootdir/init.mt6735.rc:root/init.mt6735.rc \
    $(DEVICE_PATH)/rootdir/ueventd.mt6735.rc:root/ueventd.mt6735.rc \
    $(DEVICE_PATH)/configs/keylayout/gpio_keys.kl:$(TARGET_COPY_OUT_SYSTEM)/usr/keylayout/gpio_keys.kl \
    $(DEVICE_PATH)/configs/keylayout/sec_touchscreen.kl:$(TARGET_COPY_OUT_SYSTEM)/usr/keylayout/sec_touchscreen.kl

# Audio configuration
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/audio/audio_device.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/audio_device.xml \
    $(DEVICE_PATH)/configs/audio/audio_device.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_device.xml \
    $(DEVICE_PATH)/configs/audio/audio_em.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/audio_em.xml \
    $(DEVICE_PATH)/configs/audio/audio_em.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_em.xml \
    $(DEVICE_PATH)/configs/audio/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_configuration.xml \
    frameworks/av/media/libeffects/data/audio_effects.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_effects.xml \
    frameworks/av/services/audiopolicy/config/bluetooth_audio_policy_configuration_7_0.xml:$(TARGET_COPY_OUT_VENDOR)/etc/bluetooth_audio_policy_configuration_7_0.xml \
    frameworks/av/services/audiopolicy/config/audio_policy_volumes.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_volumes.xml \
    frameworks/av/services/audiopolicy/config/default_volume_tables.xml:$(TARGET_COPY_OUT_VENDOR)/etc/default_volume_tables.xml

# Media & OMX configuration
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/media/media_codecs.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs.xml \
    $(DEVICE_PATH)/configs/media/media_profiles.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_profiles.xml \
    $(DEVICE_PATH)/configs/media/mediacodec.policy:$(TARGET_COPY_OUT_VENDOR)/etc/seccomp_policy/mediacodec.policy \
    $(DEVICE_PATH)/configs/media/mtk_omx_core.cfg:$(TARGET_COPY_OUT_SYSTEM)/etc/mtk_omx_core.cfg \
    $(DEVICE_PATH)/configs/media/mtk_omx_core.cfg:$(TARGET_COPY_OUT_VENDOR)/etc/mtk_omx_core.cfg

# Init scripts & vendor HAL service overrides
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/init/init.mt6735.usb.rc:root/init.mt6735.usb.rc \
    $(DEVICE_PATH)/configs/init/mtk_perf.rc:$(TARGET_COPY_OUT_SYSTEM)/etc/init/mtk_perf.rc \
    $(DEVICE_PATH)/configs/init/mtk_variant.rc:$(TARGET_COPY_OUT_SYSTEM)/etc/init/mtk_variant.rc \
    $(DEVICE_PATH)/configs/init/mtk_variant_init.sh:$(TARGET_COPY_OUT_SYSTEM)/bin/mtk_variant_init.sh \
    $(DEVICE_PATH)/configs/init/mtk_wcn.rc:$(TARGET_COPY_OUT_SYSTEM)/etc/init/mtk_wcn.rc \
    $(DEVICE_PATH)/configs/init/mtk_wifi_init.sh:$(TARGET_COPY_OUT_SYSTEM)/bin/mtk_wifi_init.sh \
    $(DEVICE_PATH)/configs/init/mtk_ril.rc:$(TARGET_COPY_OUT_SYSTEM)/etc/init/mtk_ril.rc \
    $(DEVICE_PATH)/configs/init/mtk_ril_setup.sh:$(TARGET_COPY_OUT_SYSTEM)/bin/mtk_ril_setup.sh \
    $(DEVICE_PATH)/configs/init/rild.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/rild.rc \
    $(DEVICE_PATH)/configs/init/vendor/android.hardware.audio.service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.audio.service.rc \
    $(DEVICE_PATH)/configs/init/vendor/android.hardware.bluetooth@1.0-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.bluetooth@1.0-service.rc \
    $(DEVICE_PATH)/configs/init/vendor/android.hardware.camera.provider@2.4-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.camera.provider@2.4-service.rc \
    $(DEVICE_PATH)/configs/init/vendor/android.hardware.media.omx@1.0-service.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/android.hardware.media.omx@1.0-service.rc

# IMS / VoLTE permissions & CSC
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/ims/others.xml:$(TARGET_COPY_OUT_SYSTEM)/csc/others.xml \
    $(DEVICE_PATH)/configs/ims/android.hardware.telephony.ims.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/permissions/android.hardware.telephony.ims.xml \
    $(DEVICE_PATH)/configs/ims/privapp-permissions-phhims.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/permissions/privapp-permissions-phhims.xml \
    $(DEVICE_PATH)/configs/ims/default-permissions-phhims.xml:$(TARGET_COPY_OUT_PRODUCT)/etc/default-permissions/default-permissions-phhims.xml \
    $(DEVICE_PATH)/configs/ims/hiddenapi-package-whitelist-phhims.xml:$(TARGET_COPY_OUT_SYSTEM)/etc/sysconfig/hiddenapi-package-whitelist-phhims.xml

# Hardware permissions
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.bluetooth.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth.xml \
    frameworks/native/data/etc/android.hardware.bluetooth_le.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.bluetooth_le.xml \
    frameworks/native/data/etc/android.hardware.camera.flash-autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.flash-autofocus.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml \
    frameworks/native/data/etc/android.hardware.camera.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.xml \
    frameworks/native/data/etc/android.hardware.sensor.accelerometer.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.accelerometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.proximity.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.sensor.proximity.xml \
    frameworks/native/data/etc/android.hardware.telephony.gsm.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.telephony.gsm.xml \
    frameworks/native/data/etc/android.hardware.touchscreen.multitouch.jazzhand.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.touchscreen.multitouch.jazzhand.xml \
    frameworks/native/data/etc/android.hardware.usb.accessory.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.accessory.xml \
    frameworks/native/data/etc/android.hardware.usb.host.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.usb.host.xml \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.direct.xml \
    frameworks/native/data/etc/android.hardware.wifi.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.wifi.xml \
    frameworks/native/data/etc/handheld_core_hardware.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/handheld_core_hardware.xml

# Verified System & Vendor properties
PRODUCT_SYSTEM_PROPERTIES += \
    is_expressive_design_enabled=true \
    debug.hwui.use_partial_updates=false \
    debug.hwui.app_memory_policy=extremelowram \
    persist.sys.sf.disable_blurs=1 \
    persist.dbg.ims_volte_enable=1 \
    persist.dbg.volte_avail_ovr=1 \
    ro.mtk_ims_support=1 \
    ro.mtk_volte_support=1 \
    ro.telephony.default_network=9,9 \
    persist.log.tag.AdbDebuggingManager=S \
    ro.bt.bdaddr_path=/efs/bluetooth/bt_addr \
    pm.dexopt.bg-dexopt=speed-profile \
    pm.dexopt.install=verify \
    pm.dexopt.install-bulk=verify

PRODUCT_VENDOR_PROPERTIES += \
    debug.renderengine.backend=gles \
    debug.sf.enable_gl_backpressure=0 \
    ro.hardware.egl=mali \
    ro.opengles.version=131072 \
    ro.zygote.disable_gl_preload=true \
    ro.bq.gpu_to_cpu_unsupported=1 \
    debug.hwui.render_dirty_regions=false \
    persist.media.treble_omx=true \
    wifi.interface=wlan0 \
    ro.hw_timeout_multiplier=2 \
    ro.config.small_battery=true \
    ro.adb.nonblocking_ffs=false

# Low-RAM Go defaults, Dalvik heap & proprietary vendor tree
$(call inherit-product, $(SRC_TARGET_DIR)/product/product_launched_with_k.mk)
$(call inherit-product, build/make/target/product/go_defaults.mk)
$(call inherit-product, frameworks/native/build/phone-xhdpi-1024-dalvik-heap.mk)
$(call inherit-product, vendor/samsung/grandppltedx/grandppltedx-vendor.mk)
