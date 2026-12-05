LOCAL_PATH := $(call my-dir)

ifeq ($(BOARD_WLAN_DEVICE),MediaTek)

include $(CLEAR_VARS)
LOCAL_MODULE := lib_driver_cmd_mt66xx
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := driver_cmd_nl80211.c
include $(BUILD_STATIC_LIBRARY)

endif
