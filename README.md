# LineageOS 11.0 for Samsung Galaxy J2 Prime (SM-G532G)

Unofficial LineageOS 11.0 (Android 4.4.4 KitKat) device tree and builds for the Samsung Galaxy J2 Prime / Grand Prime Plus (SM-G532G, MT6737T).

Known issue: Offline charging (plugging in a charger while the phone is turned off) currently freezes on the splash screen. If this happens, pull the battery, put it back in, and turn the phone on normally.

## What Works

| Feature | Status | Notes |
| :--- | :--- | :--- |
| Display and Touch | Working | Hardware rendering and 60 fps VSYNC |
| Audio and Calls | Working | Speaker, earpiece, headset, microphone, and Bluetooth audio |
| Wi-Fi and Hotspot | Working | 2.4 GHz and 5 GHz Wi-Fi, Wi-Fi Direct, hotspot, and deep sleep |
| Bluetooth | Working | Device discovery, pairing, file transfer, and audio |
| GPS and Sensors | Working | GPS lock, accelerometer, and proximity sensor |
| Camera and Flashlight | Working | Rear 8 MP and front 5 MP photos, 720p video, rear and front flash/torch |
| Calls and Mobile Data | Working | Dual-SIM calling, SMS, and 3G/4G LTE data (no VoLTE) |
| FM Radio and DRM | Working | SpiritF FM radio (headset and speaker), Widevine L3 and ClearKey DRM |
| Storage and Hardware Keys | Working | Internal storage, microSD, USB OTG, MTP/PTP, and physical keys |
| Offline Charging | Broken | Freezes at the splash screen when charging powered off |

## Downloads

Get all files from [GitHub Releases](https://github.com/baopemp/android_device_samsung_grandppltedx/releases/latest). Every boot and recovery image includes the SEANDROIDENFORCE signature so the red SEAndroid warning never appears.

| File | Purpose |
| :--- | :--- |
| `lineage-11.0-20261211-UNOFFICIAL-grandppltedx.zip` | Flashable LineageOS 11.0 ROM zip |
| `twrp-3.6.1_9-grandpplte-patched.tar` | Odin package with original TWRP patched to skip the Unmodified System Partition prompt (for standard partitions) |
| `recovery-dual-pwrwp-651gb.tar` | Odin package bundling the 6.51 GiB partition layout and dual recovery for bootloaders with system write protection |
| `boot_trampoline.img` | Modified boot image required after installing the ROM on the 6.51 GiB dual-recovery setup |
| `pgpt_stock_restore.tar` | Optional Odin package to restore the stock 3.0 GB system / 4.0 GB data partition layout |

## Before You Start (From Stock Samsung ROM)

Back up your personal files before doing anything, because wiping and repartitioning erase all data. Most stock phones do not have TWRP installed yet, so prepare bootloader unlock first:

1. In stock Android, open Settings, About phone, Software info, and tap Build number 7 times to enable Developer options.
2. Open Developer options and turn on OEM unlock and USB debugging.
3. Power off the phone, then hold Volume Down + Home + Power and press Volume Up to enter Download Mode.
4. Check that FRP Lock says OFF on the Download Mode screen before flashing anything in Odin.

## Installation

Choose the method that matches how you want your partitions set up. Standard Install keeps Samsung's original 4 GB data partition. Expanded 6.51 GiB Install reclaims unused space from the 3 GB stock system partition and avoids bootloader write protection on system.

### Option 1: Standard Install (Stock Partitions, 4 GB Data)

1. Flash `twrp-3.6.1_9-grandpplte-patched.tar` in Odin's AP slot with Auto Reboot unchecked.
2. Once Odin says PASS, exit Download Mode by holding Volume Down + Power for about 7 seconds, then immediately hold Volume Up + Home + Power until TWRP loads.
3. In TWRP, go to Wipe, Advanced Wipe, and wipe System, Data, Cache, and Dalvik Cache (use Format Data if coming from stock Samsung firmware).
4. Copy `lineage-11.0-20261211-UNOFFICIAL-grandppltedx.zip` to the phone, install it in TWRP, and reboot to System.

### Option 2: Expanded 6.51 GiB Install (PWR_WP Workaround)

1. Put the phone into Download Mode (Volume Down + Home + Power) and open Odin on your PC.
2. Uncheck Auto Reboot in Odin Options (important so the phone does not boot Android before partitions are formatted).
3. Load `recovery-dual-pwrwp-651gb.tar` into Odin's AP slot and click Start to flash both the 6.51 GiB partition table and dual recovery.
4. Once Odin finishes, exit Download Mode (hold Volume Down + Power until the screen goes black) and immediately hold Volume Up + Home + Power to boot straight into TWRP.
5. In TWRP, format System, Cache, and Data (go to Wipe, Format Data, type yes, then also wipe System and Cache).
6. Copy and install `lineage-11.0-20261211-UNOFFICIAL-grandppltedx.zip` in TWRP.
7. Before rebooting, tap Install, tap Install Image, select `boot_trampoline.img`, choose the Boot partition, and swipe to flash it.
8. Reboot to System. Normal startup boots into LineageOS automatically, while holding Volume Up + Home + Power enters TWRP.

To return to stock partition sizes later, flash `pgpt_stock_restore.tar` in Odin's AP slot and reformat System, Cache, and Data in TWRP.

## Building

Run the GitHub Actions workflow named Build LineageOS 11.0 (KitKat) for grandppltedx from the Actions tab. Enable the `build_dual_boot` parameter when you also want the workflow to run `tools/boot_trampoline` and package the modified TWRP, dual recovery, trampoline boot image, and Odin tar bundles.
