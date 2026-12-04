# android_device_samsung_grandppltedx (LineageOS 11.0 / Android 4.4.4 KitKat)

Bare-bones, KitKat-verified LineageOS 11.0 device tree for the Samsung Galaxy J2 Prime / Grand Prime Plus (`SM-G532G`, `grandppltedx`, MediaTek `MT6737T` / `mt6735`, ARMv7 32-bit kernel `3.18.x`, Mali-T720 MP2 GPU, `540x960` qHD display).

This tree is built from scratch for `cm-11.0` rather than forked 1:1 from newer Android branches. Additional HALs, overlays, and daemons will be added incrementally only after being ported and verified on hardware.

## Provenance

* Original upstream device tree: `almondnguyen/android_device_samsung_grandppltedx` (standalone repository, `fork=false`, default branch `cm-14.1`, branches `cm-13.0` through `lineage-18.1`, no git tags).
* Reference fork for kernel and vendor blobs: `RodrigoAyuso/android_device_samsung_grandppltedx` (`fork=true`, parent `almondnguyen/android_device_samsung_grandppltedx`, default branch `cm-14.1`) and `RodrigoAyuso/android_kernel_samsung_grandppltedx` (`main`).

## Verified Working

* Boot and core userspace (`init`, `ueventd`, `servicemanager`, `SurfaceFlinger`, `zygote`, `system_server`, `com.android.systemui`, `com.cyanogenmod.trebuchet`, `sys.boot_completed=1`, root ADB).
* Hardware-accelerated Mali-T720 graphics (`EGL 1.4 Midgard-r7p0-02rel0`, `OpenGL ES 3.1`, HWUI `OpenGLRenderer` with `USE_OPENGL_RENDERER := true` and `ro.opengles.version=196608`).
* Tear-free `60 fps` display presentation (`hwcomposer.mt6735.so` with cached-ION `libion.so`, NEON 64-byte burst copy, synchronous `FBIOPAN_DISPLAY`, and `FBIOBLANK` sleep/wake).
* Backlight brightness slider and sleep backlight power-off (`lights.mt6735.so` driving `/sys/class/leds/lcd-backlight/brightness`).
* Internal storage FUSE daemon (`/storage/emulated/0` primary emulated `3.9 GB` / `3.8 GB` free) and auto-mounted removable microSD (`/storage/sdcard1`), USB `mtp,adb`, `512 MB` ZRAM swap (`/dev/block/zram0`), `1.5 GB` Dalvik heap tuning (`96m`/`256m`), and `power.mt6735.so` interactive CPU touch-boost HAL.
* Hardware video decode/encode OMX stack (`libstagefrighthw.so`, `libMtkOmxCore.so`, `libMtkOmxVdecEx.so`, `libMtkOmxVenc.so`, `/dev/Vcodec`, `media_codecs.xml`) loaded cleanly inside `mediaserver`.
* Touchscreen (`sec_touchscreen` / `bt541_ts`) and all hardware keys (`HOME` with wake via `keylayout/gpio_keys.kl`, `BACK`, `APP_SWITCH` Recents via `keylayout/sec_touchscreen.kl`, `VOLUME`, `POWER`).
* Battery/charging telemetry (`s2mu005`) and vibrator sysfs.

## Work In Progress

* MediaTek WMT combo chip (Wi-Fi, Bluetooth, GPS).
* Primary ALSA audio HAL and `audio_policy.conf`.
* Sensors (`accelerometer_sensor`, `proximity_sensor`), cellular RIL, and camera.

## Layout

* `BoardConfig.mk`, `device.mk`, `cm.mk`, `lineage.mk`, `AndroidProducts.mk`, `vendorsetup.sh`, `recovery.fstab`: Minimal `cm-11.0` product and board definitions.
* `rootdir/`: Verified `fstab.mt6735` and `init.mt6735.rc`.
* `configs/` and `keylayout/`: Pure-Mali `egl.cfg` (`0 0 mali`) and `sec_touchscreen.kl`.
* `shim/`: Pure-C KitKat Bionic compatibility shim (`libshim_kitkat.so`), HWC 1.1 display bridge (`hwcomposer.mt6735.so`), backlight HAL (`lights.mt6735.so`), cached ION wrapper (`libion.so`), `libdpframework.so`, and `libRScpp.so` stubs.
* `tools/`: ELF patching utilities (`patch_mali_all.py`, `alias_ndk_libcpp.py`, `patch_cm11_boot.py`) for running Marshmallow Mali-T720 and NDK `libc++` blobs on KitKat's linker.
