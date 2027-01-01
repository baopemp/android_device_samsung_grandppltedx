# LineageOS 24.0 for Samsung Galaxy J2 Prime / Grand Prime+ (grandppltedx)

Unofficial native, source-compiled LineageOS 24.0 (Android 17, `CP2A.260605.016`) device tree and builds for the Samsung Galaxy J2 Prime / Grand Prime+ (`SM-G532G`, `SM-G532F`, `SM-G532M`, `SM-G532MT`, MT6737T).

The earlier LineageOS 11.0 (Android 4.4.4 KitKat) tree lives on the `cm-11.0` branch of this repository.

## What Works

| Feature | Status | Notes |
| :--- | :--- | :--- |
| Display and Graphics | Working | Mali-T720 OpenGL ES 2.0, pure zero-copy 3-buffer async HWC (`59.71 Hz`, zero missed frames), Material 3 Expressive UI, Wallpaper & style |
| Video Playback and Recording | Working | Hardware MT6737T VPU decoders (`OMX.MTK.VIDEO.DECODER.*` up to 1080p60) and `c2.android.avc.encoder` |
| Audio and Calls | Working | Speaker, earpiece, headset, microphone, Dual-SIM calling, and VoLTE (`PhhIms`) |
| Wi-Fi and Hotspot | Working | 2.4 GHz and 5 GHz Wi-Fi (`wlan0`), screen-off deep sleep, and hotspot |
| Bluetooth | Partial | Pairing and bonding work; A2DP/HFP profiles and `0x0811` HCI fix are merged on `lineage-24.0` for the next build |
| Mobile Data and SMS | Working | Dual-SIM (`4G+2G` DSDS), LTE mobile data, SMS, and IMS/VoLTE registration |
| Camera and Flashlight | Working | LineageOS Aperture (rear 8 MP, front 5 MP, 720p video) and rear/front flash torch |
| GPS and Sensors | Partial | MT6627 GPS/GLONASS (`gnss@1.0` + `mnld`) works; `BMA254` auto-rotate and `STK3013` proximity `input` group fix is merged for the next build |
| FM Radio and DRM | Working | Native MT6627 FM radio (`com.android.fmradio`, echo fix merged for next build) and ClearKey DRM |
| Storage and Keys | Working | FUSE internal storage (~5.03 GiB `/data`), microSD, MTP/PTP/RNDIS, and all physical buttons |
| Offline Charging | Working | Custom `mtkfb`-safe animated battery percentage charger (`mtk_charger`) |
| Google Apps and Magisk | Working | Custom Linux 3.18 Core `MindTheGapps 17.0.0 ARM` zip and dual-boot `Magisk v31.1` recovery image |
| Custom Kernel | Working | Linux `3.18.140-baopemp` with 64-bit Binder, `memfd_create` backport, XFRM IPsec ESP, 4-stream LZ4 ZRAM, `deadline` I/O, `westwood` + `FQ-CoDel`, and NEON crypto |

## Downloads

Download the latest release files from [GitHub Releases](https://github.com/baopemp/android_device_samsung_grandppltedx/releases/latest). Every boot and recovery image removes the red SEAndroid warning.

| File | What It Is For |
| :--- | :--- |
| `lineage-24.0-*-UNOFFICIAL-grandppltedx-2g.zip` | Main flashable LineageOS 24.0 ROM installed in TWRP (requires 2 GiB `/system` layout) |
| `recovery-dual-a17-2g.tar` | Odin package bundling the 2 GiB `/system` partition layout (`pgpt.img`) and dual recovery (`recovery.img`) |
| `boot_trampoline.img` | Modified boot image flashed in TWRP right after the ROM zip on the 2 GiB dual-recovery layout |
| `MindTheGapps-17.0.0-arm-core-grandppltedx.zip` | Optional Linux 3.18-compatible Core Google Apps (GMS + Play Store, keeps Wallpaper & style and Settings search) |
| `recovery_dual_a17_magisk.img` | Optional Magisk `v31.1`-patched dual recovery image flashed to Recovery in TWRP for root |
| `pgpt_stock_restore.tar` | Optional Odin package to return to Samsung's stock 3 GB system / 4 GB data partitions |

## Preparing From Stock Samsung ROM

Back up all personal data first, because wiping and repartitioning erase everything. If your phone is still on Samsung's stock firmware without TWRP:

1. Open Settings, About phone, Software info, and tap Build number 7 times to unlock Developer options.
2. Open Developer options and turn on OEM unlock and USB debugging.
3. Turn off the phone, then hold Volume Down + Home + Power and press Volume Up to enter Download Mode.
4. Make sure FRP Lock shows OFF before flashing anything in Odin.

## Installation (2 GiB `/system` Layout)

LineageOS 24.0 uses a 2 GiB `/system` partition (`~5.03 GiB` `/data`) and the dual-boot recovery layout so Samsung's stock bootloader write protection never blocks booting.

1. Open Odin, uncheck Auto Reboot in Options, put `recovery-dual-a17-2g.tar` in the AP slot, and click Start.
2. After Odin shows PASS, hold Volume Down + Power until the screen turns black, then immediately hold Volume Up + Home + Power to boot into TWRP.
3. In TWRP, go to Wipe, Format Data (type `yes`), then go to Advanced Wipe and wipe System and Cache.
4. Copy `lineage-24.0-*-UNOFFICIAL-grandppltedx-2g.zip` and `boot_trampoline.img` to the phone, and install the ROM zip first.
5. Before rebooting, tap Install, tap Install Image, pick `boot_trampoline.img`, select **Boot**, and swipe to flash.
6. If you want Google Apps or Magisk, follow the optional steps below before rebooting; otherwise tap Reboot to System. Normal startup boots into LineageOS automatically, and holding Volume Up + Home + Power opens TWRP.

### Optional: Google Apps (MindTheGapps 17.0.0 ARM Core)

Standard `MindTheGapps-17.0.0-arm` ships an EROFS `com.google.android.gmssystem.prodvic.apex` that Linux 3.18 cannot mount and exceeds 2 GiB `/system`. Use `MindTheGapps-17.0.0-arm-core-grandppltedx.zip` from Releases instead:

1. Copy `MindTheGapps-17.0.0-arm-core-grandppltedx.zip` to the phone.
2. In TWRP, flash it right after the LineageOS 24.0 ROM zip and `boot_trampoline.img`, before booting Android for the first time.
3. Reboot to System. Google Play Services and Play Store are active on first boot while keeping Wallpaper & style and Settings search intact.

### Optional: Root with Magisk v31.1

Do not flash a standard Magisk zip directly in TWRP, because it patches `boot_trampoline.img` instead of the Android 17 ramdisk inside dual recovery.

1. Copy `recovery_dual_a17_magisk.img` to the phone and boot into TWRP.
2. Tap Install, tap Install Image, pick `recovery_dual_a17_magisk.img`, select **Recovery**, and swipe to flash.
3. Reboot to System and install `Magisk-v31.1.apk` from [topjohnwu/Magisk](https://github.com/topjohnwu/Magisk/releases). If Magisk prompts for Additional Setup, let it complete without flashing directly to Boot.

To return to Samsung's original partition sizes later, flash `pgpt_stock_restore.tar` in Odin's AP slot and reformat System, Cache, and Data in TWRP.

## Building From Source

1. Initialize LineageOS 24.0 with the trimmed single-ABI local manifest:

```bash
mkdir -p los24/.repo/local_manifests && cd los24
repo init -u https://github.com/LineageOS/android.git -b lineage-24.0 --git-lfs --depth=1
curl -fsSL https://raw.githubusercontent.com/baopemp/android_device_samsung_grandppltedx/lineage-24.0/local_manifests/grandppltedx-24.0.xml \
    -o .repo/local_manifests/grandppltedx-24.0.xml
repo sync -c --depth=1 --no-tags --no-clone-bundle --force-sync -j4
```

2. Fetch `cts/libs/json` + `hardware/samsung/ril` and apply all Android 17 legacy-kernel and MT6737T source patches:

```bash
bash device/samsung/grandppltedx/patches/apply-patches.sh "$(pwd)"
```

3. Extract proprietary blobs (`vendor/samsung/grandppltedx`) and stage the `3.18.140-baopemp` kernel (`tools/build_kernel.py` + GCC 4.9) at `device/samsung/grandppltedx/prebuilt/zImage`:

```bash
bash device/samsung/grandppltedx/extract-files.sh /path/to/grandppltedx_dump
```

4. Configure and build:

```bash
source build/envsetup.sh
lunch lineage_grandppltedx-cp2a-userdebug
mka systemimage -j$(nproc)
```

## Credits

* LineageOS Project for Android 17 / LineageOS 24.0
* [rINanDO/galaxys2-patches](https://github.com/rINanDO/galaxys2-patches) and [rINanDO/android_hardware_samsung](https://github.com/rINanDO/android_hardware_samsung) for Linux 3.x/4.x Android 17 patches and Samsung RIL 1.4 HAL
* [almondnguyen/android_kernel_samsung_grandppltedx](https://github.com/almondnguyen/android_kernel_samsung_grandppltedx) and [almondnguyen/android_device_samsung_grandppltedx](https://github.com/almondnguyen/android_device_samsung_grandppltedx) for the MT6737T kernel base and stock reference configs
* [phhusson/ims](https://github.com/phhusson/ims) for the userspace IMS/VoLTE stack base
