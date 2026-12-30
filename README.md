# LineageOS 24.0 (Android 17) Device Tree for Samsung Galaxy J2 Prime / Grand Prime+ (`grandppltedx`)

Native LineageOS 24.0 (Android 17, `CP2A.260605.016`) device configuration for the Samsung Galaxy J2 Prime / Grand Prime+ (`SM-G532G`, `SM-G532F`, `SM-G532M`, `SM-G532MT`).

The earlier LineageOS 11.0 tree lives on the `cm-11.0` branch of this repository. Prebuilt binary-port alpha releases and Odin/TWRP partition packages are published at [grandppltedx-los24](https://github.com/baopemp/grandppltedx-los24).

## Device specifications

| Spec | Value |
| :--- | :--- |
| SoC | MediaTek MT6737T (`mt6735`), Quad-Core Cortex-A53 @ 1.44 GHz (32-bit `armv8-a` userspace) |
| GPU | ARM Mali-T720 MP2 (OpenGL ES 2.0 `r7p0`, 598 MHz) |
| Memory | 1.5 GB LPDDR3 + 512 MB `zram0` |
| Storage | 8 GB eMMC (repartitioned to 2 GiB `/system`, 64 MiB `/cache`, ~5.03 GiB `/data`) + microSD |
| Display | 5.0" PLS TFT, 540x960 (qHD), 59.71 Hz |
| Kernel | Linux `3.18.140-baopemp-a17` (64-bit Binder, `memfd_create` backport, XFRM IPsec ESP) |

## Repository layout

| Path | Contents |
| :--- | :--- |
| `AndroidProducts.mk`, `BoardConfig.mk`, `device.mk`, `lineage_grandppltedx.mk` | Core LineageOS 24.0 product and board configuration (`lineage_grandppltedx-cp2a-userdebug`) |
| `rootdir/` | `fstab.mt6735`, `init.mt6735.rc`, `ueventd.mt6735.rc` |
| `configs/audio/` | MT6737T `audio_policy_configuration.xml`, `audio_device.xml`, `audio_em.xml` |
| `configs/media/` | `media_codecs.xml`, `media_profiles.xml`, `mediacodec.policy`, `mtk_omx_core.cfg` |
| `configs/init/` | USB gadget modes, `mtk_perf.rc`, `mtk_wcn.rc`, `mtk_ril.rc`, `mtk_variant.rc`, and vendor HAL service overrides |
| `configs/ims/` | Samsung CSC `others.xml`, IMS feature/privapp/default permissions, hidden-API whitelist |
| `configs/keylayout/` | Hardware Home/Back/Recents and touchscreen keymaps |
| `rro_overlays/` | Soong RRO packages (`buttons_rro`, `carrierconfig_rro`, `ims_rro`, `rounded_rro`) |
| `hal/` | C/C++/Kotlin sources for MT6737T HWC, Audio, Camera, RIL, ION, Mali, and Android 17 `PhhIms` patches |
| `patches/` | Upstream Android 17 legacy-kernel patch runner and MT6737T source patches (`vold`, Bluetooth HCI, Codec2 ashmem) |
| `local_manifests/` | Trimmed 32-bit single-ABI `grandppltedx-24.0.xml` manifest pinning GLES 2 WebView 145 |
| `partitions/` | 2 GiB `/system` GPT partition tables (`pgpt_2g_sys.bin`, `pgpt_2g_sys.tar`, `sgpt_2g_sys.bin`) |
| `tools/` | Kernel configurator (`build_a17_kernel.py`), ELF section header helper (`add_shdr5.py`), and blob patchers |
| `proprietary-files.txt`, `extract-files.sh` | MT6737T proprietary blob manifest and vendor tree generator (`vendor/samsung/grandppltedx`) |

## Building from source

1. Initialize LineageOS 24.0 and install the trimmed local manifest:

```bash
mkdir -p los24/.repo/local_manifests && cd los24
repo init -u https://github.com/LineageOS/android.git -b lineage-24.0 --git-lfs --depth=1
curl -fsSL https://raw.githubusercontent.com/baopemp/android_device_samsung_grandppltedx/lineage-24.0/local_manifests/grandppltedx-24.0.xml \
    -o .repo/local_manifests/grandppltedx-24.0.xml
repo sync -c --depth=1 --no-tags --no-clone-bundle --force-sync -j4
```

2. Apply upstream legacy-kernel patches (`rINanDO/galaxys2-patches` LOS-24.0) and MT6737T source patches (`system/vold`, `packages/modules/Bluetooth`, `frameworks/av` Codec2 ashmem):

```bash
bash device/samsung/grandppltedx/patches/apply-patches.sh "$(pwd)"
```

3. Stage proprietary blobs (`vendor/samsung/grandppltedx`) from a running device via ADB or an extracted dump directory, and place your compiled `3.18.140-baopemp-a17` kernel at `device/samsung/grandppltedx/prebuilt/zImage`:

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

## Hardware status

Working on `SM-G532G` (RIL also confirmed on `SM-G532F`):

* Automatic multi-variant identity (`SM-G532G`, `SM-G532F`, `SM-G532M`, `SM-G532MT`) at `early-init`
* Display, touch, bootanimation, Material 3 Expressive UI, rounded corners, screen-aware Mali-T720 GPU boosting, 3-band RT (`SCHED_FIFO`) NEON triple-buffered framebuffer HWC (`59.71 Hz`)
* Speaker, microphone, MP3/AAC/AAudio playback (native Codec2 ashmem fallback), 1080p MP4 playback, MTK OMX hardware video codec registration (`OMX.MTK.`)
* Dual SIM modem (`MT6737T` `md1`), IMEI, 4G LTE menu and mobile data (`rmnet0`), voice calls and speakerphone (`SpeechDriverLAD`), automatic 4G/3G baseband migration on DDS switch
* Native VoLTE / IMS (`PhhIms` + `libmtk_ril_shim.so` P-CSCF/v6-to-v11/AKA bridges + `/system/csc/others.xml`): IMS PDN `rmnet1`, 3GPP USIM AKA, kernel IPsec ESP transport-mode SAs, `SIP/2.0 200 OK` registration, RFC 4566 CRLF `INVITE`/`UPDATE` SDPs
* Rear and front cameras, JPEG capture, true-color MP4 video recording, Quick Settings torch
* Wi-Fi (`wlan0`), Bluetooth (`CONSYS_6735`, A2DP unsolicited HCI opcode-mismatch and extended features page fixes in source), FM radio (`MT6627`), brightness, accelerometer/proximity sensors, vibrator, USB (ADB, MTP, PTP, RNDIS, MIDI, Accessory, Audio Source, Mass Storage), internal storage and microSD

Known limitations:

* Two-way VoLTE RTP audio requires verification on an active VoLTE-provisioned SIM
* GPS (`/dev/stpgps` + `mnld`) is not bridged yet
* MT6737T is 4G+2G DSDS hardware; the non-data standby SIM drops to 2G GSM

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
* [rINanDO/galaxys2-patches](https://github.com/rINanDO/galaxys2-patches) for the Linux 3.x/4.x Android 17 compatibility patches and `i9100` reference configuration
* [almondnguyen/android_kernel_samsung_grandppltedx](https://github.com/almondnguyen/android_kernel_samsung_grandppltedx) for the `3.18.112` MT6737T kernel base
* [phhusson/ims](https://github.com/phhusson/ims) for the userspace IMS/VoLTE stack base
