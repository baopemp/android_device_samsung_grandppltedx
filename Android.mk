GRANDPPLTEDX_DIR := $(call my-dir)

LOCAL_PATH := $(GRANDPPLTEDX_DIR)
include $(CLEAR_VARS)
LOCAL_MODULE := conscrypt-modern
LOCAL_MODULE_CLASS := JAVA_LIBRARIES
LOCAL_MODULE_SUFFIX := $(COMMON_JAVA_PACKAGE_SUFFIX)
LOCAL_MODULE_TAGS := optional
LOCAL_SRC_FILES := proprietary/framework/conscrypt-modern.jar
include $(BUILD_PREBUILT)

include $(GRANDPPLTEDX_DIR)/wifi/lib_driver_cmd_mt66xx/Android.mk
include $(GRANDPPLTEDX_DIR)/SpiritF/Android.mk
