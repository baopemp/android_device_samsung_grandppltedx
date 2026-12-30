#!/system/bin/sh

MODE="${1:-early}"

em_model="$(getprop ro.boot.em.model 2>/dev/null)"
bl="$(getprop ro.boot.bootloader 2>/dev/null)"
connie_m=""

if [ -r /proc/cmdline ]; then
    for tok in $(cat /proc/cmdline); do
        case "$tok" in
            androidboot.em.model=*) [ -z "$em_model" ] && em_model="${tok#androidboot.em.model=}" ;;
            androidboot.bootloader=*) [ -z "$bl" ] && bl="${tok#androidboot.bootloader=}" ;;
            connie=SM-G532*)
                if [ -z "$connie_m" ]; then
                    connie_m="${tok#connie=}"
                    connie_m="${connie_m%%_*}"
                fi
                ;;
        esac
    done
fi

[ -z "$em_model" ] && em_model="$connie_m"

MODEL=""
case "$em_model" in
    SM-G532MT*) MODEL="SM-G532MT" ;;
    SM-G532F*)  MODEL="SM-G532F"  ;;
    SM-G532G*)  MODEL="SM-G532G"  ;;
    SM-G532M*)  MODEL="SM-G532M"  ;;
    SM-G532*)   MODEL="${em_model%%/*}" ;;
esac

if [ -z "$MODEL" ]; then
    case "$bl" in
        G532MT*) MODEL="SM-G532MT" ;;
        G532F*)  MODEL="SM-G532F"  ;;
        G532G*)  MODEL="SM-G532G"  ;;
        G532M*)  MODEL="SM-G532M"  ;;
    esac
fi

[ -z "$MODEL" ] && MODEL="SM-G532G"

case "$MODEL" in
    SM-G532F)
        DEVICE="grandppltexx"
        MARKET="Galaxy Grand Prime+"
        ;;
    SM-G532G)
        DEVICE="grandppltedx"
        MARKET="Galaxy J2 Prime"
        ;;
    SM-G532M)
        DEVICE="grandpplteub"
        MARKET="Galaxy J2 Prime"
        ;;
    SM-G532MT)
        DEVICE="grandppltedtv"
        MARKET="Galaxy J2 Prime TV"
        ;;
    *)
        DEVICE="grandpplte"
        MARKET="Galaxy J2 Prime"
        ;;
esac

if [ "$MODE" = "early" ]; then
    setprop ro.product.model "$MODEL"
    setprop ro.product.device "$DEVICE"
    setprop ro.product.name "lineage_${DEVICE}"
    for part in system vendor odm system_ext product vendor_dlkm; do
        setprop "ro.product.${part}.model" "$MODEL"
        setprop "ro.product.${part}.device" "$DEVICE"
        if [ "$part" = "system" ]; then
            setprop "ro.product.${part}.name" "lineage_${DEVICE}"
        else
            setprop "ro.product.${part}.name" "$DEVICE"
        fi
    done
    setprop ro.product.marketname "$MARKET"
    setprop ro.lineage.device "$DEVICE"
    setprop ro.lineage.version "24.0-20261225-UNOFFICIAL-${DEVICE}"
    setprop ro.lineage.display.version "24-20261225-UNOFFICIAL-${DEVICE}"
    setprop ro.build.flavor "lineage_${DEVICE}-userdebug"
    setprop ro.build.description "lineage_${DEVICE}-userdebug 17 CP2A.260605.016 20261225 test-keys"
    setprop ro.usb.product_string "$MARKET"
    exit 0
fi

if [ "$MODE" = "post" ]; then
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
fi
