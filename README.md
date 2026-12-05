# android_device_samsung_grandppltedx (LineageOS 11.0 / Android 4.4.4 KitKat)

Bare-bones, KitKat-verified LineageOS 11.0 device tree for the Samsung Galaxy J2 Prime / Grand Prime Plus (`SM-G532G`, `grandppltedx`, MediaTek `MT6737T` / `mt6735`, ARMv7 32-bit kernel `3.18.x`, Mali-T720 MP2 GPU, `540x960` qHD display).

This tree is built from scratch for `cm-11.0` rather than forked 1:1 from newer Android branches. Subsystems are committed and documented only after on-device verification.

## Provenance

* Reference original device tree: `almondnguyen/android_device_samsung_grandppltedx` (`cm-14.1`, `cm-13.0` through `lineage-18.1`).
* Reference fork for kernel and vendor blobs: `RodrigoAyuso/android_device_samsung_grandppltedx` (`cm-14.1`) and `RodrigoAyuso/android_kernel_samsung_grandppltedx` (`main`).

## Verified Working

* Boot and core userspace (`init`, `ueventd`, `/nvdata` NVRAM mount with `/data/nvram` symlink and `service.nvram_init=Ready`, `servicemanager`, `SurfaceFlinger`, `zygote`, `system_server`, `com.android.systemui`, `com.cyanogenmod.trebuchet`, `sys.boot_completed=1`, root ADB).
* Hardware-accelerated Mali-T720 graphics (`EGL 1.4 Midgard-r7p0-02rel0`, `OpenGL ES 3.1`, HWUI `OpenGLRenderer` with `USE_OPENGL_RENDERER := true` and `ro.opengles.version=196608`).
* Tear-free `60 fps` display presentation (`hwcomposer.mt6735.so` with cached-ION `libion.so`, NEON 64-byte burst copy, synchronous `FBIOPAN_DISPLAY`, and `FBIOBLANK` sleep/wake) plus backlight brightness control (`lights.mt6735.so`).
* Audio HAL (`audio.primary.mt6735.so` built with NDK Bionic, unity `0Db` `Audio_Speaker_PGA_gain`, zero underruns or clipping in `AudioFlinger`) and software H.264/HEVC video decoding (`libstagefright_soft_ffmpegvdec.so`, `media_codecs.xml`, `libstagefrighthw.so`).
* Wi-Fi station and SoftAP toolchain (`wmt_loader`, `6620_launcher`, `/dev/wmtWifi`, patched `libhardware_legacy.so` with `WIFI_DRIVER_STATE_CTRL_PARAM`, `nl80211` `wpa_supplicant`, `wpa_cli`, `hostapd`, `lib_driver_cmd_mt66xx`, scanning 2.4 GHz and 5 GHz APs in Settings).
* Bluetooth (`com.android.bluetooth`, `/dev/stpbt`, `libbt-vendor.so` KitKat-to-Nougat callback adapter over `libbt-vendor_mtk.so` and `libbluetooth_mtk.so`, active device discovery in Settings).
* GPS and AGPS (`mnld`, `mtk_agpsd`, `gps.default.so`, `libcurl.so`, `/sys/class/gpsdrv/mtkgps/*` permissions, Android `LocationManager` `gps` provider streaming live NMEA over `/dev/stpgps`).
* Hardware sensors (`sensors.mt6735.so`, `BMA254 Acceleration Sensor` and `STK3013 Proximity Sensor` active in `SensorService`).
* Internal storage FUSE daemon, removable microSD mount, USB `mtp,adb`, `512 MB` ZRAM swap, `power.mt6735.so`, touchscreen (`bt541_ts`), hardware keys (`gpio_keys.kl`, `sec_touchscreen.kl`), and battery/vibrator sysfs.

## Work In Progress

* Cellular RIL and camera.

## Layout

* `BoardConfig.mk`, `device.mk`, `cm.mk`, `lineage.mk`, `Android.mk`, `AndroidProducts.mk`, `vendorsetup.sh`, `recovery.fstab`: Minimal `cm-11.0` product and board definitions including `libcurl`, `libstagefright_soft_ffmpegvdec`, Wi-Fi HAL properties, proprietary blobs, and compiled shims.
* `proprietary-files.txt` and `proprietary/`: KitKat-patched Mali-T720, WCN firmware, NVRAM, Bluetooth, GPS, and sensor vendor blobs with `proprietary/proprietary-blobs.mk`.
* `rootdir/`: Verified `fstab.mt6735`, `init.mt6735.rc`, and `ueventd.mt6735.rc`.
* `configs/` and `keylayout/`: Graphics (`egl.cfg`), audio/media (`audio_policy.conf`, `media_codecs.xml`), Wi-Fi (`configs/wifi/*.conf`), AGPS (`agps_profiles_conf2.xml`), permission XMLs, and key layouts.
* `patches/`: CI source patches (`apply_cm11_patches.py`) for HWUI, Wi-Fi `WIFI_DRIVER_STATE_CTRL_PARAM`, and `external/ffmpeg`.
* `shim/`: Pure-C KitKat Bionic compatibility shim (`libshim_kitkat.so`), KitKat Bluetooth vendor callback adapter (`libbt-vendor.so`), HWC 1.1 bridge (`hwcomposer.mt6735.so`), backlight HAL (`lights.mt6735.so`), NDK TinyALSA audio HAL (`audio_mt6735.c`), stub HALs, and `prebuilt-shims.mk`.
* `wifi/`: `lib_driver_cmd_mt66xx` static library for `wpa_supplicant` and `hostapd`.
* `tools/`: Self-contained shim builder (`build_shims.sh`) and ELF patching utilities (`patch_mali_all.py`, `alias_ndk_libcpp.py`, `patch_cm11_boot.py`) for running Marshmallow/Nougat blobs on KitKat's linker.
