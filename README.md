# LineageOS 11.0 for Samsung Galaxy J2 Prime (SM-G532G)

Unofficial LineageOS 11.0 (Android 4.4.4 KitKat) device tree and builds for the Samsung Galaxy J2 Prime / Grand Prime Plus (SM-G532G, MT6737T).

## What Works

| Feature | Status | Notes |
| :--- | :--- | :--- |
| Display and Graphics | Working | Hardware rendering, smooth drop shadows, 60 fps VSYNC, and hardware video overlay |
| Video Playback and Recording | Working | Hardware 1080p H.264 decoding and 720p video recording |
| Audio and Calls | Working | Speaker, earpiece, headset, microphone, Bluetooth audio, and Dual-SIM calling |
| Wi-Fi and Bluetooth | Working | 2.4 GHz and 5 GHz Wi-Fi, hotspot, Wi-Fi Direct, deep sleep, and Bluetooth |
| Mobile Data and SMS | Working | Dual-SIM SMS and 3G/4G LTE data (no VoLTE) |
| Camera and Flashlight | Working | Rear 8 MP and front 5 MP photos, 720p video, rear and front flash/torch |
| GPS and Sensors | Working | GPS lock, accelerometer, and proximity sensor |
| FM Radio and DRM | Working | SpiritF FM radio (headset and speaker), Widevine L3 and ClearKey DRM |
| Storage and Keys | Working | Internal storage, microSD, USB OTG, MTP/PTP, and all physical buttons |
| Offline Charging | Working | Animated battery percentage screen (Power or Home wakes, unplug powers off, hold Power to boot) |
| Modern TLS and Timezones | Working | System-wide TLS 1.3 (Conscrypt/BoringSSL), updated Mozilla root CA certificates, and 2026c timezone data |
| Custom Kernel | Working | Linux 3.18.140-baopemp with native logcat, 4-stream LZ4 ZRAM, deadline I/O, westwood + FQ-CoDel, and NEON crypto |

## Downloads

Download the latest release files from [GitHub Releases](https://github.com/baopemp/android_device_samsung_grandppltedx/releases/latest). Every boot and recovery image removes the red SEAndroid warning.

| File | What It Is For |
| :--- | :--- |
| LineageOS 11.0 ROM zip | Main flashable ROM installed in TWRP |
| `twrp-3.6.1_9-grandpplte-patched.tar` | Patched TWRP for Odin (standard 4 GB data layout, skips Unmodified System prompt) |
| `recovery-dual-pwrwp-651gb.tar` | Odin package with the 6.51 GiB data layout and dual recovery (for expanded storage) |
| `boot_trampoline.img` | Modified boot image flashed in TWRP right after the ROM zip on the 6.51 GiB layout |
| `pgpt_stock_restore.tar` | Optional Odin package to return to Samsung's stock 3 GB system / 4 GB data partitions |

## Preparing From Stock Samsung ROM

Back up all personal data first, because wiping and repartitioning erase everything. If your phone is still on Samsung's stock firmware without TWRP:

1. Open Settings, About phone, Software info, and tap Build number 7 times to unlock Developer options.
2. Open Developer options and turn on OEM unlock and USB debugging.
3. Turn off the phone, then hold Volume Down + Home + Power and press Volume Up to enter Download Mode.
4. Make sure FRP Lock shows OFF before flashing anything in Odin.

## Installation

Pick either Standard Install (keeps stock 4 GB internal storage) or Expanded 6.51 GiB Install (reclaims unused space from the oversized 3 GB stock system partition).

### Option 1: Standard Install (Stock 4 GB Data)

1. Open Odin, uncheck Auto Reboot in Options, put `twrp-3.6.1_9-grandpplte-patched.tar` in the AP slot, and click Start.
2. After Odin shows PASS, hold Volume Down + Power for about 7 seconds to exit Download Mode, then immediately hold Volume Up + Home + Power until TWRP opens.
3. In TWRP, go to Wipe, Format Data (type yes) if coming from stock ROM, then wipe System, Cache, and Dalvik Cache.
4. Copy the LineageOS 11.0 ROM zip to the phone, install it in TWRP, and reboot to System.

### Option 2: Expanded 6.51 GiB Install

1. Open Odin, uncheck Auto Reboot in Options, put `recovery-dual-pwrwp-651gb.tar` in the AP slot, and click Start.
2. After Odin shows PASS, hold Volume Down + Power until the screen turns black, then immediately hold Volume Up + Home + Power to boot into TWRP.
3. In TWRP, go to Wipe, Format Data (type yes), then go to Advanced Wipe and wipe System and Cache.
4. Copy the LineageOS 11.0 ROM zip and `boot_trampoline.img` to the phone, and install the ROM zip first.
5. Before rebooting, tap Install, tap Install Image, pick `boot_trampoline.img`, select Boot, and swipe to flash.
6. Reboot to System. Normal startup boots into LineageOS automatically, and holding Volume Up + Home + Power opens TWRP.

To return to Samsung's original partition sizes later, flash `pgpt_stock_restore.tar` in Odin's AP slot and reformat System, Cache, and Data in TWRP.

## Building

Run the GitHub Actions workflow named Build LineageOS 11.0 (KitKat) for grandppltedx from the Actions tab. Turn on the `build_dual_boot` option when you also want the workflow to package the patched TWRP, dual recovery, trampoline boot image, and Odin tar files. To rebuild the standalone `3.18.140-baopemp` kernel image, run the Build Custom 3.18.140-baopemp Kernel workflow.
