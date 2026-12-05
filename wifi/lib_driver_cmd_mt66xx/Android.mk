LOCAL_PATH := $(call my-dir)

ifeq ($(BOARD_WLAN_DEVICE),MediaTek)

include $(CLEAR_VARS)
LOCAL_MODULE := lib_driver_cmd_mt66xx
LOCAL_MODULE_TAGS := optional
LOCAL_SHARED_LIBRARIES := libc libcutils
LOCAL_SRC_FILES := driver_cmd_nl80211.c
LOCAL_C_INCLUDES := \
	$(LOCAL_PATH) \
	external/wpa_supplicant_8/src \
	external/wpa_supplicant_8/src/common \
	external/wpa_supplicant_8/src/drivers \
	external/wpa_supplicant_8/src/utils \
	external/wpa_supplicant_8/wpa_supplicant
include $(BUILD_STATIC_LIBRARY)

endif
