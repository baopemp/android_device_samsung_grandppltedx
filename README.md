# LineageOS 24.0 (Android 17) Device Tree for Samsung Galaxy J2 Prime / Grand Prime+ (`grandppltedx`)

Native source-built LineageOS 24.0 (Android 17, `CP2A.260605.016`) device configuration for the Samsung Galaxy J2 Prime / Grand Prime+ (`SM-G532G`, `SM-G532F`, `SM-G532M`, `SM-G532MT`).

The earlier LineageOS 11.0 tree lives on the `cm-11.0` branch of this repository. Prebuilt binary-port alpha releases and Odin/TWRP partition packages are published at [grandppltedx-los24](https://github.com/baopemp/grandppltedx-los24).

## Device specifications

| Spec | Value |
| :--- | :--- |
| SoC | MediaTek MT6737T (`mt6735`), Quad-Core Cortex-A53 @ 1.44 GHz (32-bit `armv8-a` userspace) |
| GPU | ARM Mali-T720 MP2 (OpenGL ES 2.0 `r7p0`, 598 MHz) |
| Memory | 1.5 GB LPDDR3 + 512 MB `zram0` |
| Storage | 8 GB eMMC (repartitioned to 2 GiB `/system`, 64 MiB `/cache`, ~5.03 GiB `/data`) + microSD |
| Display | 5.0" PLS TFT, 540x960 (qHD, `240 dpi` `hdpi`), 59.71 Hz |
| Battery | 2600 mAh removable Li-Ion |
| Kernel | Linux `3.18.140-baopemp-a17` (64-bit Binder, `memfd_create` backport, XFRM IPsec ESP) |

## Source-compiled hardware layer

Every custom wrapper, shim, and platform HAL is compiled from source by Soong rather than shipped as prebuilt binaries:

* Graphics & ION: `hwcomposer.mt6735` (3-band RT `SCHED_FIFO` NEON triple-buffered framebuffer HWC), `libux` (Mali `android::Region` bridge), and native `libion` (`ion_legacy.c` for Linux 3.18) with source-patched `C2AllocatorIon.cpp` ashmem fallback
* Audio, Camera, GPS & Power: `audio.primary.mt6735`, `libmtk_aud_shim`, `camera.mt6735` (rear 8 MP Sony IMX219 AF + front 5 MP Samsung S5K5E3YX + rear & front selfie LED flash/torch), `libmtk_cam_shim` (with Soong-managed `libshim_kitkat.so` and `libskia.so` symlinks), `libmtk_gps_shim` + `libcurl.vendor` (MT6627 GPS/GLONASS via `android.hardware.gnss@1.0`), and `power.mt6735` (interactive CPU boost & battery saver profiles)
* Camera & Media: native LineageOS `Aperture` camera aligned to `SM-G532G` 720p rear/front `media_profiles.xml` (with Android 17 Camera2 `LEGACY` `CaptureResultExtras` NPE fix), plus hardware MT6737T VPU + MDP video decoding (`OMX.MTK.VIDEO.DECODER.{AVC,HEVC,MPEG4,H263,VPX,MPEG2}` up to `1080p60` / `1920x1088` High Profile Level 5 via source-compiled `libmtk_omx_shim` + `tools/patch_mtk_omx_vdec.py` outputting native `HAL_PIXEL_FORMAT_YV12`) and Codec2 `c2.android.*` fallback
* Telephony, Init & Dual SIM: native `rild` and Samsung `libril` (`android.hardware.radio@1.4`, `ISap@1.1`, `IOemHook@1.0`) with source-level `physicalSlotId` Dual-SIM assignment, `libmtk_ril_shim` (P-CSCF, `v6->v11`, USIM 3GPP AKA, LTE/DDS bridges), and native C++ `libinit_grandppltedx` (`vendor_load_properties()` multi-variant G532G/F/M/MT & `/proc/simslot_count` detection)
* Lights, Wi-Fi, Charger & System HALs: native Android 17 AIDL `android.hardware.light-service.lineage` (`SCAN_FOR_BACKLIGHT_DEVICES` for `/sys/class/backlight/panel` KTD3102 `max_brightness=306`), AIDL `android.hardware.wifi-service` + `wpa_supplicant` (with source-compiled `lib_driver_cmd_mt66xx` arming `NL80211_CMD_SET_WOWLAN` & `SETSUSPENDMODE` for screen-off Wi-Fi stability) + `hostapd` + `wificond`, `android.hardware.audio.service`, `android.hardware.bluetooth@1.0`, `android.hardware.camera.provider@2.4`, `android.hardware.gnss@1.0`, `android.hardware.health@2.1` + custom MTK framebuffer offline `mtk_charger` (without display-reset suspend hangs), `android.hardware.power@1.0`, `android.hardware.sensors@1.0`, `android.hardware.usb@1.3-service.basic`, `android.hardware.vibrator-service.legacy` + `vibrator.default`
* Overlays & Properties: source-compiled `DEVICE_PACKAGE_OVERLAYS` (`overlay/` with accurate `2600 mAh` MT6737T `power_profile.xml`, Material 3 rounded corners, VoLTE/IMS/LTE CarrierConfig, and `overlay-lineage/` hardware keys) plus separated `configs/props/system.prop` and `configs/props/vendor.prop`

## Repository layout

| Path | Contents |
| :--- | :--- |
| `AndroidProducts.mk`, `BoardConfig.mk`, `device.mk`, `lineage_grandppltedx.mk` | Core LineageOS 24.0 product and board configuration (`lineage_grandppltedx-cp2a-userdebug`) |
| `hal/` | Soong `Android.bp` and C/C++/Kotlin sources for `hwcomposer.mt6735`, `libux`, `audio.primary.mt6735`, `libmtk_aud_shim`, `camera.mt6735`, `libmtk_cam_shim`, `libmtk_gps_shim`, `libmtk_omx_shim`, `libmtk_ril_shim`, `lib_driver_cmd_mt66xx`, `mtk_charger`, `power.mt6735`, and `PhhIms` Android 17 patches |
| `init/` | Native C++ `libinit_grandppltedx` (`vendor_load_properties()`) for automatic `SM-G532G/F/M/MT` variant and single/dual-SIM detection |
| `bluetooth/`, `include/` | MT6627 Bluetooth build config (`bdroid_buildcfg.h`) and Samsung RIL 1.4 header (`include/telephony/ril.h`) |
| `overlay/`, `overlay-lineage/` | Source-compiled framework (`power_profile.xml`, `config.xml`), Telephony, CarrierConfig, and LineageSDK overlays |
| `configs/` | `props/` (`system.prop`, `vendor.prop`), `audio/`, `gps/`, `wifi/`, `hostapd/`, `media/`, `init/` (plus vendor service overrides), `ims/`, `keylayout/` |
| `rootdir/` | `fstab.mt6735`, `init.mt6735.rc`, `ueventd.mt6735.rc` |
| `patches/` | Upstream Android 17 legacy-kernel patch runner, minimal `cts/libs/json` + `hardware/samsung/ril` fetchers, and MT6737T source patches (`vold`, Bluetooth HCI, Codec2 ashmem, Dual-SIM `libril`) |
| `local_manifests/` | Trimmed 32-bit single-ABI `grandppltedx-24.0.xml` manifest pinning GLES 2 WebView 145 |
| `partitions/` | 2 GiB `/system` GPT partition tables (`pgpt_2g_sys.bin`, `pgpt_2g_sys.tar`, `sgpt_2g_sys.bin`) |
| `tools/` | Kernel configurator (`build_a17_kernel.py`), ELF section header helper (`add_shdr5.py`), framework Camera2 `LEGACY` patcher (`apply_framework_patches.py`), and deterministic stock blob patchers (`patch_audio.py`, `patch_mtk_omx_vdec.py`) |
| `proprietary-files.txt`, `extract-files.sh` | Stock Samsung/MediaTek proprietary blob manifest and vendor tree generator (`vendor/samsung/grandppltedx`) |

## Building from source

1. Initialize LineageOS 24.0 and install the trimmed local manifest:

```bash
mkdir -p los24/.repo/local_manifests && cd los24
repo init -u https://github.com/LineageOS/android.git -b lineage-24.0 --git-lfs --depth=1
curl -fsSL https://raw.githubusercontent.com/baopemp/android_device_samsung_grandppltedx/lineage-24.0/local_manifests/grandppltedx-24.0.xml \
    -o .repo/local_manifests/grandppltedx-24.0.xml
repo sync -c --depth=1 --no-tags --no-clone-bundle --force-sync -j4
```

2. Fetch minimal `cts/libs/json` + `hardware/samsung/ril` and apply all Android 17 legacy-kernel and MT6737T source patches:

```bash
bash device/samsung/grandppltedx/patches/apply-patches.sh "$(pwd)"
```

3. Extract stock Samsung/MediaTek proprietary blobs (`vendor/samsung/grandppltedx`) from a running device via ADB or a local dump, and stage your `3.18.140-baopemp-a17` kernel at `device/samsung/grandppltedx/prebuilt/zImage` (compiled from `almondnguyen/android_kernel_samsung_grandppltedx` + `linux-stable v3.18.140` using `tools/build_a17_kernel.py` and GCC 4.9, since Android 17 removed GCC 4.9 for inline Linux 3.18 builds):

```bash
bash device/samsung/grandppltedx/extract-files.sh /path/to/grandppltedx_dump
```

4. Optionally place release signing keys (`releasekey`, `platform`, `shared`, `media`) in `vendor/lineage-priv/keys/` with `keys.mk`.

5. Configure and compile:

```bash
source build/envsetup.sh
lunch lineage_grandppltedx-cp2a-userdebug
mka systemimage -j$(nproc)
```

## Partition layout (2 GiB `/system`)

| Partition | Size | Mount / Use |
| :--- | :--- | :--- |
| `mmcblk0p13` | 16 MiB | Recovery (`recovery_dual_a17.img`, dual-boot slot for Android 17 + TWRP 3.6.1) |
| `mmcblk0p14` | 16 MiB | Boot (`boot_trampoline.img`) |
| `mmcblk0p26` | 2 GiB | `/system` (ext4, system-as-root) |
| `mmcblk0p27` | 64 MiB | `/cache` |
| `mmcblk0p29` | ~5.03 GiB | `/data` and internal storage |

## Credits

* LineageOS Project for Android 17 / LineageOS 24.0
* [rINanDO/galaxys2-patches](https://github.com/rINanDO/galaxys2-patches) and [rINanDO/android_hardware_samsung](https://github.com/rINanDO/android_hardware_samsung) for the Linux 3.x/4.x Android 17 compatibility patches and Samsung RIL 1.4 HAL
* [almondnguyen/android_kernel_samsung_grandppltedx](https://github.com/almondnguyen/android_kernel_samsung_grandppltedx) and [almondnguyen/android_device_samsung_grandppltedx](https://github.com/almondnguyen/android_device_samsung_grandppltedx) for the MT6737T kernel base and stock `SM-G532G` reference configs (`power_profile.xml`, `bdroid_buildcfg.h`, Wi-Fi/hostapd overlays)
* [phhusson/ims](https://github.com/phhusson/ims) for the userspace IMS/VoLTE stack base
