import gzip
import hashlib
import os
import struct
import subprocess

BASE = r"D:\stuff\AGENT\grandppltedx-rom\logs\boot_trampoline"
NDK_BIN = r"D:\stuff\AGENT\_tools\android-sdk\ndk\30.0.16248370\toolchains\llvm\prebuilt\windows-x86_64\bin"
CLANG = os.path.join(NDK_BIN, "armv7a-linux-androideabi21-clang.cmd")
STRIP = os.path.join(NDK_BIN, "llvm-strip.exe")

def compile_bin(src, out, extra_flags):
    cmd = [CLANG, "-static", "-Os", "-Wall", "-Wextra", src, "-o", out] + extra_flags
    print("Compiling:", " ".join(cmd))
    subprocess.check_call(cmd)
    subprocess.check_call([STRIP, out])
    print(f"Built {out}: {os.path.getsize(out)} bytes")

def make_cpio_entry(name, mode, data, ino=1):
    name_b = name.encode("ascii") + b"\x00"
    hdr = (
        f"070701"
        f"{ino:08x}"
        f"{mode:08x}"
        f"{0:08x}{0:08x}"
        f"{1:08x}{0:08x}"
        f"{len(data):08x}"
        f"{0:08x}{0:08x}"
        f"{0:08x}{0:08x}"
        f"{len(name_b):08x}"
        f"{0:08x}"
    ).encode("ascii")
    out = hdr + name_b
    out += b"\x00" * ((4 - (len(out) & 3)) & 3)
    out += data
    out += b"\x00" * ((4 - (len(out) & 3)) & 3)
    return out

def make_cpio(entries):
    buf = bytearray()
    ino = 100
    for name, mode, data in entries:
        buf += make_cpio_entry(name, mode, data, ino)
        ino += 1
    buf += make_cpio_entry("TRAILER!!!", 0, b"", 0)
    return bytes(buf)

def parse_and_filter_cpio(raw, drop_fn=None, transform_fn=None):
    pos = 0
    out = bytearray()
    # Track hardlinks (dev, ino) -> expand if needed
    entries = []
    while pos + 110 <= len(raw):
        if raw[pos:pos+6] != b"070701":
            break
        hdr = raw[pos:pos+110]
        ino = int(hdr[6:14], 16)
        mode = int(hdr[14:22], 16)
        nlink = int(hdr[38:46], 16)
        filesize = int(hdr[54:62], 16)
        devmaj = int(hdr[62:70], 16)
        devmin = int(hdr[70:78], 16)
        namesize = int(hdr[94:102], 16)
        name = raw[pos+110:pos+110+namesize-1].decode("latin1")
        data_start = (pos + 110 + namesize + 3) & ~3
        data_end = data_start + filesize
        next_pos = (data_end + 3) & ~3
        data = raw[data_start:data_end]
        if name == "TRAILER!!!":
            break
        entries.append((hdr, name, mode, nlink, (devmaj, devmin, ino), data))
        pos = next_pos

    # Resolve any hardlinks by mapping key -> non-empty data
    key_data = {}
    hardlink_count = 0
    for hdr, name, mode, nlink, key, data in entries:
        if (mode & 0o170000) == 0o100000 and nlink > 1:
            hardlink_count += 1
            if len(data) > 0:
                key_data[key] = data

    dropped = 0
    for hdr, name, mode, nlink, key, data in entries:
        if drop_fn and drop_fn(name):
            dropped += 1
            continue
        if (mode & 0o170000) == 0o100000 and nlink > 1 and len(data) == 0 and key in key_data:
            data = key_data[key]
        if transform_fn:
            data = transform_fn(name, data)
        name_b = name.encode("latin1") + b"\x00"
        # Rebuild header with updated filesize and nlink=1
        new_hdr = (
            hdr[:38]
            + f"{1:08x}".encode("ascii")
            + hdr[46:54]
            + f"{len(data):08x}".encode("ascii")
            + hdr[62:94]
            + f"{len(name_b):08x}".encode("ascii")
            + hdr[102:110]
        )
        chunk = new_hdr + name_b
        chunk += b"\x00" * ((4 - (len(chunk) & 3)) & 3)
        chunk += data
        chunk += b"\x00" * ((4 - (len(chunk) & 3)) & 3)
        out += chunk

    out += make_cpio_entry("TRAILER!!!", 0, b"", 0)
    print(f"  parsed={len(entries)} hardlinks={hardlink_count} dropped={dropped} out_raw={len(out)/1048576:.2f} MiB")
    return bytes(out)

def pack_bootimg(template_hdr, kernel, ramdisk, name_16, cmdline_b, out_path):
    psize = struct.unpack_from("<I", template_hdr, 36)[0]
    hdr = bytearray(template_hdr[:psize])
    struct.pack_into("<I", hdr, 8, len(kernel))
    struct.pack_into("<I", hdr, 16, len(ramdisk))
    struct.pack_into("<I", hdr, 24, 0)
    hdr[48:64] = name_16.ljust(16, b"\x00")[:16]
    hdr[64:576] = cmdline_b.ljust(512, b"\x00")[:512]
    sha = hashlib.sha1()
    sha.update(kernel)
    sha.update(struct.pack("<I", len(kernel)))
    sha.update(ramdisk)
    sha.update(struct.pack("<I", len(ramdisk)))
    sha.update(struct.pack("<I", 0))
    hdr[576:596] = sha.digest()
    hdr[596:608] = b"\x00" * 12

    def pad(b):
        rem = len(b) % psize
        return b if rem == 0 else b + b"\x00" * (psize - rem)

    img = bytes(hdr) + pad(kernel) + pad(ramdisk)
    if len(img) > 16 * 1024 * 1024:
        raise RuntimeError(f"{out_path} exceeds 16 MiB: {len(img)} bytes")
    with open(out_path, "wb") as f:
        f.write(img)
    print(f"Wrote {out_path}: {len(img)} bytes ({len(img)/1048576:.2f} MiB), byte[0x3b]=0x{img[0x3b]:02x}")

def main():
    tramp_bin = os.path.join(BASE, "trampoline_init")
    dual_bin = os.path.join(BASE, "dual_init")
    compile_bin(os.path.join(BASE, "trampoline_init.c"), tramp_bin, [])
    compile_bin(os.path.join(BASE, "dual_init.c"), dual_bin, ["-lz"])

    cm11_img = open(os.path.join(BASE, "cm11_boot_backup.img"), "rb").read()
    twrp_img = open(os.path.join(BASE, "twrp_recovery_backup.img"), "rb").read()

    ksize_cm, _, rsize_cm, _, _, _, _, psize_cm = struct.unpack_from("<8I", cm11_img, 8)
    koff_cm = psize_cm
    roff_cm = koff_cm + ((ksize_cm + psize_cm - 1) // psize_cm) * psize_cm
    kernel_cm = cm11_img[koff_cm:koff_cm + ksize_cm]
    ramdisk_cm_raw = gzip.decompress(cm11_img[roff_cm:roff_cm + rsize_cm])

    ksize_tw, _, rsize_tw, _, _, _, _, psize_tw = struct.unpack_from("<8I", twrp_img, 8)
    koff_tw = psize_tw
    roff_tw = koff_tw + ((ksize_tw + psize_tw - 1) // psize_tw) * psize_tw
    ramdisk_tw_raw = gzip.decompress(twrp_img[roff_tw:roff_tw + rsize_tw])

    print("Processing CM-11.0 ramdisk...")
    cm_cpio = parse_and_filter_cpio(ramdisk_cm_raw)
    cm_gz = gzip.compress(cm_cpio, compresslevel=9)
    print(f"  boot_cm11.cpio.gz: {len(cm_gz)/1048576:.2f} MiB")

    print("Processing TWRP ramdisk (trimming CJK fallback fonts + non-en XMLs)...")
    def drop_twrp(name):
        if name in ("twres/fonts/DroidSansFallback.ttf", "twres/fonts/NotoSansCJKjp-Regular.ttf"):
            return True
        if "/languages/" in name and not name.endswith("/en.xml"):
            return True
        return False
    def transform_twrp(name, data):
        if name == "twres/portrait.xml":
            marker = b'<page name="system_readonly">'
            auto_skip = (
                b'<page name="system_readonly">\n'
                b'\t\t\t<action>\n'
                b'\t\t\t\t<action function="set">tw_never_show_system_ro_page=1</action>\n'
                b'\t\t\t\t<action function="set">tw_mount_system_ro=0</action>\n'
                b'\t\t\t\t<action function="mountsystemtoggle">0</action>\n'
                b'\t\t\t\t<action function="page">main</action>\n'
                b'\t\t\t</action>\n'
            )
            assert marker in data, "system_readonly page not found in portrait.xml"
            data = data.replace(marker, auto_skip, 1)
            print("  Patched twres/portrait.xml: auto-skip system_readonly & enable RW")
        elif name == "init.recovery.mt6735.rc":
            add = (
                b"\non fs\n"
                b"    mkdir /data/media 0770 media_rw media_rw\n"
                b"    mkdir /data/media/0 0770 media_rw media_rw\n"
                b"    mkdir /data/media/0/TWRP 0775 media_rw media_rw\n"
            )
            data = data + add
            print("  Patched init.recovery.mt6735.rc: ensure /data/media/0/TWRP exists")
        return data

    tw_cpio = parse_and_filter_cpio(ramdisk_tw_raw, drop_twrp, transform_twrp)
    tw_gz = gzip.compress(tw_cpio, compresslevel=9)
    print(f"  boot_twrp.cpio.gz: {len(tw_gz)/1048576:.2f} MiB")

    # 1. Build boot_trampoline.img (goes into boot / mmcblk0p14)
    tramp_cpio = make_cpio([
        ("init", 0o100755, open(tramp_bin, "rb").read()),
    ])
    tramp_gz = gzip.compress(tramp_cpio, compresslevel=9)
    pack_bootimg(
        cm11_img,
        kernel_cm,
        tramp_gz,
        b"SRPPI01A000KU",
        b"bootopt=64S3,32N2,32N2 androidboot.selinux=permissive",
        os.path.join(BASE, "boot_trampoline.img"),
    )

    # 2. Build recovery_dual.img (goes into recovery / mmcblk0p13, byte[0x3b]='R' = 0x52!)
    dual_cpio = make_cpio([
        ("init", 0o100755, open(dual_bin, "rb").read()),
        ("boot_cm11.cpio.gz", 0o100644, cm_gz),
        ("boot_twrp.cpio.gz", 0o100644, tw_gz),
    ])
    dual_gz = gzip.compress(dual_cpio, compresslevel=1)
    pack_bootimg(
        cm11_img,
        kernel_cm,
        dual_gz,
        b"SRPPI01A000RU",
        b"bootopt=64S3,32N2,32N2 androidboot.selinux=permissive",
        os.path.join(BASE, "recovery_dual.img"),
    )

if __name__ == "__main__":
    main()
