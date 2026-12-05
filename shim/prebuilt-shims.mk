LOCAL_SHIM_PREBUILT_DIR := device/samsung/grandppltedx/shim/prebuilt

ifneq ($(wildcard $(LOCAL_SHIM_PREBUILT_DIR)/lib/libshim_kitkat.so),)
PRODUCT_COPY_FILES += \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libshim_kitkat.so:system/lib/libshim_kitkat.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libbt-vendor.so:system/lib/libbt-vendor.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libc++.so:system/lib/libc++.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libdpframework.so:system/lib/libdpframework.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libstagefrighthw.so:system/lib/libstagefrighthw.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libaed.so:system/lib/libaed.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libmhalImageCodec.so:system/lib/libmhalImageCodec.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libgui_ext.so:system/lib/libgui_ext.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libRScpp.so:system/lib/libRScpp.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/libion.so:system/lib/libion.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/audio.primary.mt6735.so:system/lib/hw/audio.primary.mt6735.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/hwcomposer.mt6735.so:system/lib/hw/hwcomposer.mt6735.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/lights.mt6735.so:system/lib/hw/lights.mt6735.so \
    $(LOCAL_SHIM_PREBUILT_DIR)/lib/hw/power.mt6735.so:system/lib/hw/power.mt6735.so
endif
