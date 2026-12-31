#!/system/bin/sh

MODEL="$(getprop ro.product.model 2>/dev/null)"
MARKET="$(getprop ro.product.marketname 2>/dev/null)"

[ -z "$MODEL" ] && MODEL="SM-G532G"
[ -z "$MARKET" ] && MARKET="Galaxy J2 Prime"

if [ -w /sys/class/android_usb/android0/iProduct ]; then
    printf '%s' "$MODEL" > /sys/class/android_usb/android0/iProduct 2>/dev/null
fi

cur_dev="$(settings get global device_name 2>/dev/null)"
cur_bt="$(settings get secure bluetooth_name 2>/dev/null)"
marker="/data/vendor/.variant_applied"
prev_var=""
[ -r "$marker" ] && prev_var="$(cat "$marker" 2>/dev/null)"

if [ -z "$cur_dev" ] || [ "$cur_dev" = "null" ] || [ "$cur_dev" = "Android" ] || { [ "$prev_var" != "$MODEL" ] && [ "$cur_dev" = "SM-G532G" ] && [ "$MODEL" != "SM-G532G" ]; }; then
    settings put global device_name "$MODEL" 2>/dev/null
fi
if [ -z "$cur_bt" ] || [ "$cur_bt" = "null" ] || [ "$cur_bt" = "Android" ] || { [ "$prev_var" != "$MODEL" ] && [ "$cur_bt" = "Galaxy J2 Prime" ] && [ "$MARKET" != "Galaxy J2 Prime" ]; }; then
    settings put secure bluetooth_name "$MARKET" 2>/dev/null
fi

mkdir -p /data/vendor 2>/dev/null
printf '%s\n' "$MODEL" > "$marker" 2>/dev/null
