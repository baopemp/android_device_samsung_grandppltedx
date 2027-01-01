#!/system/bin/sh
if [ ! -s /data/vendor/wifi/wpa/wpa_supplicant.conf ]; then
  mkdir -p /data/vendor/wifi/wpa/sockets
  cat << 'EOF' > /data/vendor/wifi/wpa/wpa_supplicant.conf
update_config=1
eapol_version=1
ap_scan=1
fast_reauth=1
pmf=0
EOF
  chown -R wifi:wifi /data/vendor/wifi/wpa 2>/dev/null || true
  chmod 0770 /data/vendor/wifi/wpa /data/vendor/wifi/wpa/sockets 2>/dev/null || true
  chmod 0660 /data/vendor/wifi/wpa/wpa_supplicant.conf 2>/dev/null || true
fi
for i in 1 2 3 4 5 6 7 8 9 10; do
  [ -e /dev/wmtWifi ] && break
  sleep 1
done
sleep 1
if [ -e /dev/wmtWifi ]; then
  chown wifi:wifi /dev/wmtWifi 2>/dev/null || true
  chmod 0660 /dev/wmtWifi 2>/dev/null || true
  echo 1 > /dev/wmtWifi
  sleep 2
  if [ "$(settings get global wifi_on 2>/dev/null)" = "1" ]; then
    svc wifi enable >/dev/null 2>&1 || true
  fi
fi
if [ -e /dev/stpbt ]; then
  chown bluetooth:bluetooth /dev/stpbt 2>/dev/null || true
  chmod 0666 /dev/stpbt 2>/dev/null || true
fi
setprop vendor.mtk.wcn.ready 1
