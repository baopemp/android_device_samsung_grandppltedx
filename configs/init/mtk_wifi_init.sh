#!/system/bin/sh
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
