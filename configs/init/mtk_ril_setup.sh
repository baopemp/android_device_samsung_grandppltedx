#!/system/bin/sh

MODE="${1:-post}"

sync_dir() {
    SRC="$1"
    DST="$2"
    OWN="$3"
    DMODE="$4"
    FMODE="$5"
    [ -d "$SRC" ] || return 1
    mkdir -p "$DST"
    chown "$OWN" "$DST"
    chmod "$DMODE" "$DST"
    for f in "$SRC"/*; do
        [ -f "$f" ] || continue
        base="${f##*/}"
        if [ ! -s "$DST/$base" ]; then
            cp "$f" "$DST/$base"
            chown "$OWN" "$DST/$base"
            chmod "$FMODE" "$DST/$base"
        fi
    done
    return 0
}

set_bt_addr() {
    if [ -r /efs/bluetooth/bt_addr ]; then
        BT_ADDR="$(tr -d '\r\n ' < /efs/bluetooth/bt_addr)"
        case "$BT_ADDR" in
            [0-9A-Fa-f][0-9A-Fa-f]:[0-9A-Fa-f][0-9A-Fa-f]:[0-9A-Fa-f][0-9A-Fa-f]:[0-9A-Fa-f][0-9A-Fa-f]:[0-9A-Fa-f][0-9A-Fa-f]:[0-9A-Fa-f][0-9A-Fa-f])
                setprop persist.service.bdroid.bdaddr "$BT_ADDR"
                ;;
        esac
    fi
}

link_telephony_db() {
    DE_DIR="/data/user_de/0/com.android.providers.telephony"
    CE_DIR="/data/data/com.android.providers.telephony"
    i=0
    while [ "$i" -lt 15 ]; do
        [ -f "$DE_DIR/databases/telephony.db" ] && [ -d "$CE_DIR" ] && break
        sleep 1
        i=$((i + 1))
    done
    [ -f "$DE_DIR/databases/telephony.db" ] || return 0
    [ -d "$CE_DIR" ] && [ ! -L "$CE_DIR" ] || return 0
    REAL_DE="$(readlink -f "$DE_DIR" 2>/dev/null)"
    REAL_CE="$(readlink -f "$CE_DIR" 2>/dev/null)"
    [ -n "$REAL_DE" ] && [ -n "$REAL_CE" ] && [ "$REAL_DE" != "$REAL_CE" ] || return 0
    if [ ! -e "$CE_DIR/databases" ] && [ ! -L "$CE_DIR/databases" ]; then
        ln -s "$DE_DIR/databases" "$CE_DIR/databases"
        chown -h radio:radio "$CE_DIR/databases" 2>/dev/null || true
    fi
}

mkdir -p /data/nvram/md/NVRAM/NVD_IMEI /data/nvram/md/NVRAM/CALIBRAT /data/nvram/media /data/nvram/APCFG/APRDCL /data/nvram/APCFG/APRDEB
chown root:system /data/nvram /data/nvram/APCFG /data/nvram/APCFG/APRDCL /data/nvram/APCFG/APRDEB
chmod 0775 /data/nvram /data/nvram/APCFG /data/nvram/APCFG/APRDEB
chmod 0777 /data/nvram/APCFG/APRDCL
chown media:audio /data/nvram/media
chmod 0777 /data/nvram/media
chown root:radio /data/nvram/md /data/nvram/md/NVRAM /data/nvram/md/NVRAM/NVD_IMEI /data/nvram/md/NVRAM/CALIBRAT
chmod 0770 /data/nvram/md /data/nvram/md/NVRAM /data/nvram/md/NVRAM/NVD_IMEI /data/nvram/md/NVRAM/CALIBRAT

sync_dir /nvdata/md/NVRAM/NVD_IMEI /data/nvram/md/NVRAM/NVD_IMEI root:radio 0770 0660
sync_dir /nvdata/md/NVRAM/CALIBRAT /data/nvram/md/NVRAM/CALIBRAT root:radio 0770 0660
sync_dir /nvdata/media /data/nvram/media media:audio 0777 0666
sync_dir /nvdata/APCFG/APRDCL /data/nvram/APCFG/APRDCL root:system 0777 0666
sync_dir /nvdata/APCFG/APRDEB /data/nvram/APCFG/APRDEB root:system 0775 0666

if [ -f /nvdata/fstab.mt6735 ] && [ ! -s /data/nvram/fstab.mt6735 ]; then
    cp /nvdata/fstab.mt6735 /data/nvram/fstab.mt6735
    chown root:root /data/nvram/fstab.mt6735
    chmod 0644 /data/nvram/fstab.mt6735
fi

set_bt_addr

if [ "$MODE" = "pre" ]; then
    RRO_STAMP="/data/misc/.grandppltedx_rro_stamp"
    CUR_STAMP="20261231-native2"
    if [ "$(cat "$RRO_STAMP" 2>/dev/null)" != "$CUR_STAMP" ]; then
        rm -f /data/resource-cache/*.idmap /data/system/overlays.xml /data/user_de/0/com.android.phone/files/carrierconfig-*.xml
        mkdir -p /data/misc
        echo "$CUR_STAMP" > "$RRO_STAMP"
        chmod 0644 "$RRO_STAMP"
    fi
    for cf in /data/user_de/0/com.android.phone/files/carrierconfig-*.xml; do
        if [ -f "$cf" ]; then
            if grep -q 'lte_enabled_bool.*false' "$cf" 2>/dev/null || ! grep -q 'me.phh.ims' "$cf" 2>/dev/null; then
                rm -f "$cf"
            fi
        fi
    done
fi

if [ "$MODE" = "post" ]; then
    if [ -e /dev/ccci_aud ]; then
        chown media:audio /dev/ccci_aud
        chmod 0666 /dev/ccci_aud
    fi
    link_telephony_db
fi

exit 0
