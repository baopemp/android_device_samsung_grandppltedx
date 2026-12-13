LOCAL_SHIM_PREBUILT_DIR := device/samsung/grandppltedx/shim/prebuilt

ifneq ($(wildcard $(LOCAL_SHIM_PREBUILT_DIR)/lib/libshim_kitkat.so),)
PRODUCT_COPY_FILES += \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libshim_kitkat.so:system/lib/libshim_kitkat.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libbt-vendor.so:system/lib/libbt-vendor.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libc++.so:system/lib/libc++.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libRScpp.so:system/lib/libRScpp.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libion.so:system/lib/libion.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/audio.primary.mt6735.so:system/lib/hw/audio.primary.mt6735.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/camera.mt6735.so:system/lib/hw/camera.mt6735.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/hwcomposer.mt6735.so:system/lib/hw/hwcomposer.mt6735.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/lights.mt6735.so:system/lib/hw/lights.mt6735.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/power.mt6735.so:system/lib/hw/power.mt6735.so
endif

ifneq ($(wildcard $(LOCAL_SHIM_PREBUILT_DIR)/charger),)
PRODUCT_COPY_FILES += \
    $(LOCAL_SHIM_PREBUILT_DIR)/charger:root/charger
endif
