LOCAL_PROP_DIR := device/samsung/grandppltedx/proprietary

PRODUCT_COPY_FILES += \
    $(LOCAL_PROP_DIR)/lib/egl/libGLES_mali.so:system/lib/egl/libGLES_mali.so \
    $(LOCAL_PROP_DIR)/lib/hw/gralloc.mt6735.so:system/lib/hw/gralloc.mt6735.so \
    $(LOCAL_PROP_DIR)/lib/libged.so:system/lib/libged.so \
    $(LOCAL_PROP_DIR)/lib/libgpu_aux.so:system/lib/libgpu_aux.so \
    $(LOCAL_PROP_DIR)/lib/libgralloc_extra.so:system/lib/libgralloc_extra.so \
    $(LOCAL_PROP_DIR)/lib/libion_mtk.so:system/lib/libion_mtk.so \
    $(LOCAL_PROP_DIR)/etc/firmware/ROMv2_lm_patch_1_0_hdr.bin:system/etc/firmware/ROMv2_lm_patch_1_0_hdr.bin \
    $(LOCAL_PROP_DIR)/etc/firmware/ROMv2_lm_patch_1_1_hdr.bin:system/etc/firmware/ROMv2_lm_patch_1_1_hdr.bin \
    $(LOCAL_PROP_DIR)/etc/firmware/WIFI:system/etc/firmware/WIFI \
    $(LOCAL_PROP_DIR)/etc/firmware/WIFI_RAM_CODE_6735:system/etc/firmware/WIFI_RAM_CODE_6735 \
    $(LOCAL_PROP_DIR)/etc/firmware/WMT_SOC.cfg:system/etc/firmware/WMT_SOC.cfg \
    $(LOCAL_PROP_DIR)/etc/bluetooth/iop_bt.db:system/etc/bluetooth/iop_bt.db \
    $(LOCAL_PROP_DIR)/lib/libbluetooth_mtk.so:system/lib/libbluetooth_mtk.so \
    $(LOCAL_PROP_DIR)/lib/libbt-iopdb.so:system/lib/libbt-iopdb.so \
    $(LOCAL_PROP_DIR)/lib/libbt-iopdb_mod.so:system/lib/libbt-iopdb_mod.so \
    $(LOCAL_PROP_DIR)/lib/libbt-vendor_mtk.so:system/lib/libbt-vendor_mtk.so \
    $(LOCAL_PROP_DIR)/bin/6620_launcher:system/bin/6620_launcher \
    $(LOCAL_PROP_DIR)/bin/nvram_daemon:system/bin/nvram_daemon \
    $(LOCAL_PROP_DIR)/bin/wmt_loader:system/bin/wmt_loader \
    $(LOCAL_PROP_DIR)/bin/mtk_agpsd:system/bin/mtk_agpsd \
    $(LOCAL_PROP_DIR)/xbin/mnld:system/xbin/mnld \
    $(LOCAL_PROP_DIR)/lib/libcustom_nvram.so:system/lib/libcustom_nvram.so \
    $(LOCAL_PROP_DIR)/lib/libfile_op.so:system/lib/libfile_op.so \
    $(LOCAL_PROP_DIR)/lib/libhwm.so:system/lib/libhwm.so \
    $(LOCAL_PROP_DIR)/lib/libmnl.so:system/lib/libmnl.so \
    $(LOCAL_PROP_DIR)/lib/libnvram.so:system/lib/libnvram.so \
    $(LOCAL_PROP_DIR)/lib/libnvram_daemon_callback.so:system/lib/libnvram_daemon_callback.so \
    $(LOCAL_PROP_DIR)/lib/libnvram_platform.so:system/lib/libnvram_platform.so \
    $(LOCAL_PROP_DIR)/lib/libnvram_sec.so:system/lib/libnvram_sec.so \
    $(LOCAL_PROP_DIR)/lib/hw/gps.default.so:system/lib/hw/gps.default.so \
    $(LOCAL_PROP_DIR)/lib/hw/sensors.mt6735.so:system/lib/hw/sensors.mt6735.so
