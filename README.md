# LineageOS 11.0 (Android 4.4.4 KitKat) for Samsung Galaxy J2 Prime (`grandppltedx`)

Self-contained LineageOS 11.0 device tree, KitKat compatibility shims, pre-patched vendor blobs, and `PWR_WP`-free `6.51 GiB` userdata tools for the Samsung Galaxy J2 Prime / Grand Prime Plus (`SM-G532G`, MediaTek `MT6737T` / `mt6735`, ARMv7 32-bit, Mali-T720 MP2, `540x960` qHD, 8 GB eMMC).

This repository requires no phone dump to build: all verified proprietary blobs, NDK shims, source patches, and GitHub Actions workflows are included directly in the tree.

## Current Status

| Subsystem | Status | Notes |
| :--- | :--- | :--- |
| Boot, UI, Storage, USB | Working | Cold boot to `sys.boot_completed=1`, internal FUSE + microSD (`sdcard1`), `mtp,adb`, `512 MB` ZRAM, root ADB |
| Graphics & Display | Working | Mali-T720 MP2 (`EGL 1.4`, `OpenGL ES 3.1`), stock MediaTek HWC 1.4 via KitKat 1.3 wrapper (`hwcomposer.mt6735.so`), zero-copy `HWC` overlays at `59.89 fps` VSYNC |
| Audio & Microphone | Working | Stock proprietary `audio.primary.mt6737t.so` via KitKat 2.0-to-3.0 wrapper (`audio.primary.mt6735.so`), zero-underrun playback and live mic capture |
| Wi-Fi & Wi-Fi Direct | Working | `/efs` factory MAC (no `NVRAM WARNING`), 2.4 GHz and 5 GHz `nl80211` station, `p2p0`, `hostapd`, WoWLAN `ANY` + `SETSUSPENDMODE` / ARP offload deep sleep |
| Bluetooth | Working | `com.android.bluetooth`, `/dev/stpbt`, `libbt-vendor.so` KitKat callback bridge, active discovery |
| GPS & Sensors | Working | `mnld`, `mtk_agpsd`, `gps.default.so` NMEA via `LocationManager`, `BMA254` accelerometer, `STK3013` proximity |
| Hardware Video | Working | Stock MTK OMX (`OMX.MTK.VIDEO.ENCODER.AVC`, `libstagefrighthw.so`), FFmpeg H.264/VP9 multi-threaded software decoders, clean `OMXNodeInstance` teardown |
| Telephony / Dual-SIM | Working | Stabilized `md1img` (`/protect_f`, `/protect_s`, `/nvdata`), `libsec-ril.so` + `libsec-ril-dsds.so`, `SamsungQualcommRIL` DSDS (VoLTE requires Android 5.0+ IMS framework) |
| Hardware Buttons | Working | Device overlay tailored to `SM-G532G` (Power, Home, Back, Recents, Volume; hides unsupported Backlight, Menu, and Search) |
| Camera & Flashlight | Working | Rear 8 MP / front 5 MP JPEG and 720p H.264/AAC MP4 (`camera.mt6735.so` wrapper over `camera.mt6737t.so`); dual rear/front `Torch` with high-brightness and Quick Settings tile |
| FM Radio & DRM | Working | Rootless `SpiritF` (`fm.a2d.sf`) with wired headset and speaker routing, plus Widevine L3 (`libwvdrmengine.so`) and ClearKey DRM |

## Downloads (Releases)

Prebuilt, on-device verified binaries are published on the [GitHub Releases](https://github.com/baopemp/android_device_samsung_grandppltedx/releases/latest) page:

| File | Purpose | Target Slot / Tool |
| :--- | :--- | :--- |
| `lineage-11.0-20261206-UNOFFICIAL-grandppltedx.zip` | Complete `release-keys` signed LineageOS 11.0 ROM (stock HWC, Audio, MTK OMX, Dual-SIM RIL, Buttons overlay) | TWRP Install |
| `twrp-3.6.1_9-grandpplte-patched.img` | Patched standalone TWRP for stock `4.0 GiB` `/data` users (auto-skips Unmodified System Partition prompt) | Odin / TWRP Recovery |
| `recovery_dual.img` | Dual-slot LineageOS 11.0 + patched TWRP (skips read-only prompt, persists settings, `PWR_WP`-free, `SEANDROIDENFORCE`) | `recovery` (`mmcblk0p13`) |
| `boot_trampoline.img` | Fast normal-boot trampoline to enter `boot_mode == 2` without `PWR_WP` (`SEANDROIDENFORCE`) | `boot` (`mmcblk0p14`) |
| `pgpt_651gb.tar` | Optional repartition table (`576 MiB` `/system`, `16 MiB` `/cache`, `6.51 GiB` `/data`) | Odin `AP` slot |
| `pgpt_stock_restore.tar` | Restores stock Samsung GPT (`3.0 GiB` `/system`, `4.0 GiB` `/data`) | Odin `AP` slot |
| `SHA256SUMS.txt` | SHA-256 verification checksums for all release files | Host verification |

## Installation Guide (Any `SM-G532G` / `grandppltedx`)

Always back up your internal storage and `EFS` before flashing. Ensure OEM Unlock / FRP Lock is `OFF` in Download Mode (`VolDown + Home + Power`).

### Option A: Standard Install (Stock Partition Layout, `4.0 GiB` `/data`)

1. Flash TWRP (`recovery_dual.img` or any `grandpplte` TWRP) and boot into TWRP (`VolUp + Home + Power`).
2. Wipe `System`, `Data`, `Cache`, and `Dalvik Cache` (or Format Data if coming from stock TouchWiz).
3. Copy `lineage-11.0-20261206-UNOFFICIAL-grandppltedx.zip` to the phone and install it in TWRP.
4. Reboot to System. First boot takes roughly 60 seconds for initial dexopt.

### Option B: Expanded `6.51 GiB` `/data` Install (Recommended, `+2.50 GiB` Reclaimed)

Stock `lk.bin` write-protects the `3.0 GiB` `system` region (`PWR_WP`) on normal boot (`boot_mode == 0`), but skips `system` `PWR_WP` on recovery boot (`boot_mode == 2`) when header byte `0x3b != 'K'`. Using `boot_trampoline.img` + `recovery_dual.img` unlocks the full `6.51 GiB` `/data` with zero bootloader modifications and zero brick risk:

1. In TWRP, flash `recovery_dual.img` to the `Recovery` partition (`mmcblk0p13`), then reboot into Download Mode (`VolDown + Home + Power`).
2. In Odin, load `pgpt_651gb.tar` into the `AP` slot and click Start. The phone reboots into TWRP with the new layout (`576 MiB` `/system`, `16 MiB` `/cache`, `1 MiB` `/hidden`, `6.51 GiB` `/data`).
3. In TWRP, format `System`, `Cache`, and `Data` as `ext4` (optionally run `tune2fs -m 0` on `mmcblk0p26` and `mmcblk0p29` via ADB shell for `0%` reserved blocks).
4. Install `lineage-11.0-20261206-UNOFFICIAL-grandppltedx.zip` in TWRP.
5. Flash `boot_trampoline.img` to the `Boot` partition (`mmcblk0p14`) in TWRP (`Install` -> `Install Image` -> `Boot`).
6. Reboot to System. Normal power-on and `adb reboot` automatically trampoline into LineageOS 11.0 without `PWR_WP`; `adb reboot recovery` or `VolUp + Home + Power` enters TWRP directly.

To revert to the stock partition table at any time, flash `pgpt_stock_restore.tar` in Odin's `AP` slot and reformat `System`, `Cache`, and `Data` in TWRP.

## Building From Source

### Method 1: One-Click GitHub Actions CI (Recommended)

1. Fork this repository on GitHub.
2. Open the **Actions** tab and select **Build LineageOS 11.0 (KitKat) for grandppltedx**.
3. Click **Run workflow** (optionally configure the `ANDROID_SIGNING_KEYS_B64` repository secret to sign builds with your own `release-keys`; forks without the secret automatically fall back to `test-keys`).
4. Wait for the job to complete and download the `lineage11-grandppltedx-artifacts` artifact containing the flashable OTA zip and `boot.img`.

For fast shim/HAL-only iteration (`~15` seconds), run the **Build KitKat Shims** workflow.

### Method 2: Local Build (Ubuntu 22.04 x86_64)

1. Install build prerequisites (OpenJDK 7 or 8 for `cm-11.0`, `gcc-arm-linux-gnueabi`, Android NDK, `repo`, `ccache`, `python2`, `python3`, `bc`, `bison`, `flex`, `gperf`, `libxml2-utils`, `lzop`, `zlib1g-dev`):

```bash
sudo apt-get update
sudo apt-get install -y git-core gnupg flex bison gperf build-essential zip curl \
  zlib1g-dev gcc-multilib g++-multilib libc6-dev-i386 lib32ncurses5-dev \
  x11proto-core-dev libx11-dev lib32z1-dev ccache libgl1-mesa-dev libxml2-utils \
  xsltproc unzip lzop bc python3 gcc-arm-linux-gnueabi
```

2. Sync the `cm-11.0` source tree and clone this device tree into `device/samsung/grandppltedx`:

```bash
mkdir -p ~/cm11 && cd ~/cm11
repo init -u https://github.com/LineageOS/android.git -b cm-11.0 --depth=1
repo sync -c -j$(nproc) --no-tags --no-clone-bundle
git clone -b cm-11.0 https://github.com/baopemp/android_device_samsung_grandppltedx.git device/samsung/grandppltedx
```

3. Apply the required KitKat source patches and compile the NDK/GCC compatibility shims and HALs:

```bash
python3 device/samsung/grandppltedx/patches/apply_cm11_patches.py .
bash device/samsung/grandppltedx/tools/build_shims.sh device/samsung/grandppltedx/shim/prebuilt
```

4. Build the flashable OTA zip:

```bash
export USE_CCACHE=1
source build/envsetup.sh
lunch cm_grandppltedx-userdebug
make -j$(nproc) otapackage
```

The output flashable zip is written to `out/target/product/grandppltedx/cm_grandppltedx-ota-*.zip`.

### Building `boot_trampoline.img`, `recovery_dual.img`, and `pgpt_651gb.tar`

```bash
python3 tools/boot_trampoline/build_dual_images.py \
  --cm11-boot path/to/boot.img \
  --twrp-recovery path/to/twrp.img \
  --ndk-bin /path/to/android-ndk/toolchains/llvm/prebuilt/linux-x86_64/bin \
  --out-dir out_dual

python3 tools/boot_trampoline/rebuild_pgpt_651gb.py \
  --pit path/to/GRANDPPLTE.pit \
  --out-dir out_gpt
```

## Repository Layout

* `BoardConfig.mk`, `device.mk`, `cm.mk`, `lineage.mk`, `Android.mk`, `AndroidProducts.mk`, `vendorsetup.sh`, `recovery.fstab`: Product, board, partition, and recovery configuration.
* `rootdir/`: Verified `fstab.mt6735` (including `/efs` and `/nvdata` mounts), `init.mt6735.rc`, and `ueventd.mt6735.rc`.
* `configs/` and `keylayout/`: Graphics (`egl.cfg`), audio/media (`audio_policy.conf`, `media_codecs.xml`), Wi-Fi (`configs/wifi/`), AGPS (`agps_profiles_conf2.xml`), permission XMLs, and key layouts.
* `proprietary/` and `proprietary-files.txt`: KitKat-patched Mali-T720, WCN firmware, NVRAM, Bluetooth, GPS, and sensor blobs with `proprietary-blobs.mk`.
* `shim/`: Pure-C KitKat Bionic shim (`libshim_kitkat.so`), Bluetooth vendor callback adapter (`libbt-vendor.so`), MediaTek HWC/Audio/Camera KitKat wrappers (`hwcomposer.mt6735.so`, `audio.primary.mt6735.so`, `camera.mt6735.so`), backlight/power/ION/stub HALs, and `prebuilt-shims.mk`.
* `wifi/lib_driver_cmd_mt66xx/`: `nl80211` driver command library for `wpa_supplicant` and `hostapd` (WoWLAN `ANY`, `SETSUSPENDMODE` forwarding, and signed WEXT RSSI parsing).
* `patches/`: Tree patcher (`apply_cm11_patches.py`) for HWUI, Wi-Fi `WIFI_DRIVER_STATE_CTRL_PARAM`, GPS init property permissions, `OMXNodeInstance` free-ordering fix, `mkbootimg` `SEANDROIDENFORCE`, dual-flash `Torch`, and `external/ffmpeg`.
* `tools/`: Self-contained shim builder (`build_shims.sh`), ELF patchers (`patch_mali_all.py`, `alias_ndk_libcpp.py`), and `boot_trampoline/` (`trampoline_init.c`, `dual_init.c`, `build_dual_images.py`, `rebuild_pgpt_651gb.py`).
* `.github/workflows/`: Unified `build-cm11.yml` OTA pipeline and fast `build-shim.yml` shim verification workflow.
