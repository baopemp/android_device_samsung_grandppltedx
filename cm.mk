$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base_telephony.mk)
$(call inherit-product, device/samsung/grandppltedx/device.mk)
$(call inherit-product, vendor/cm/config/common_full_phone.mk)

PRODUCT_NAME := cm_grandppltedx
PRODUCT_DEVICE := grandppltedx
PRODUCT_BRAND := samsung
PRODUCT_MODEL := SM-G532G
PRODUCT_MANUFACTURER := samsung
