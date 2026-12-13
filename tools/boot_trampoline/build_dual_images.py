#!/usr/bin/env python3
import argparse
import gzip
import hashlib
import io
import os
import shutil
import struct
import subprocess
import tarfile


def find_tool(ndk_bin, base_name):
    candidates = (
        [base_name + ".exe", base_name + ".cmd", base_name]
        if os.name == "nt"
        else [base_name, base_name + ".cmd", base_name + ".exe"]
    )
    for c in candidates:
        p = os.path.join(ndk_bin, c)
        if os.path.isfile(p):
            return p
    found = shutil.which(base_name)
    if found:
        return found
    raise FileNotFoundError(f"Could not locate {base_name} in {ndk_bin} or PATH")


def compile_bin(clang, strip_bin, src, out, extra_flags):
    cmd = [clang, "-static", "-O3", "-Wall", "-Wextra", "-Wl,--wrap=madvise", src, "-o", out] + extra_flags
    subprocess.check_call(cmd)
    subprocess.check_call([strip_bin, out])
    print(f"Built {out}: {os.path.getsize(out)} bytes")


def read_img_or_tar(path, prefer_names):
    if path.lower().endswith(".tar"):
        with tarfile.open(path, "r:*") as tf:
            members = [m for m in tf.getmembers() if m.isfile()]
            for pref in prefer_names:
                for m in members:
                    if os.path.basename(m.name) == pref:
                        return tf.extractfile(m).read()
            if len(members) == 1:
                return tf.extractfile(members[0]).read()
        raise FileNotFoundError(f"Could not find {prefer_names} inside {path}")
    with open(path, "rb") as f:
        return f.read()


def write_odin_tar(out_tar, items):
    with tarfile.open(out_tar, "w", format=tarfile.USTAR_FORMAT) as tf:
        for arcname, payload in items:
            ti = tarfile.TarInfo(name=arcname)
            ti.size = len(payload)
            ti.mode = 0o644
            ti.uid = 0
            ti.gid = 0
            ti.uname = ""
            ti.gname = ""
            ti.mtime = 0
            tf.addfile(ti, io.BytesIO(payload))
    print(f"Wrote {out_tar}: {os.path.getsize(out_tar)} bytes ({', '.join(n for n, _ in items)})")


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
    for ino, (name, mode, data) in enumerate(entries, start=100):
        buf += make_cpio_entry(name, mode, data, ino)
    buf += make_cpio_entry("TRAILER!!!", 0, b"", 0)
    return bytes(buf)


def parse_and_filter_cpio(raw, drop_fn=None, transform_fn=None):
    pos = 0
    out = bytearray()
    entries = []
    while pos + 110 <= len(raw):
        if raw[pos : pos + 6] != b"070701":
            break
        hdr = raw[pos : pos + 110]
        ino = int(hdr[6:14], 16)
        mode = int(hdr[14:22], 16)
        nlink = int(hdr[38:46], 16)
        filesize = int(hdr[54:62], 16)
        devmaj = int(hdr[62:70], 16)
        devmin = int(hdr[70:78], 16)
        namesize = int(hdr[94:102], 16)
        name = raw[pos + 110 : pos + 110 + namesize - 1].decode("latin1")
        data_start = (pos + 110 + namesize + 3) & ~3
        data_end = data_start + filesize
        next_pos = (data_end + 3) & ~3
        data = raw[data_start:data_end]
        if name == "TRAILER!!!":
            break
        entries.append((hdr, name, mode, nlink, (devmaj, devmin, ino), data))
        pos = next_pos

    key_data = {}
    for _hdr, _name, mode, nlink, key, data in entries:
        if (mode & 0o170000) == 0o100000 and nlink > 1 and len(data) > 0:
            key_data[key] = data

    for hdr, name, mode, nlink, key, data in entries:
        if drop_fn and drop_fn(name):
            continue
        if (mode & 0o170000) == 0o100000 and nlink > 1 and len(data) == 0 and key in key_data:
            data = key_data[key]
        if transform_fn:
            data = transform_fn(name, data)
        name_b = name.encode("latin1") + b"\x00"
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
    return bytes(out)


def parse_bootimg(raw):
    ksize, _, rsize, _, ssize, _, _, psize, dt_size = struct.unpack_from("<9I", raw, 8)
    def align(n):
        return ((n + psize - 1) // psize) * psize
    koff = psize
    roff = koff + align(ksize)
    soff = roff + align(rsize)
    dtoff = soff + align(ssize)
    return (
        psize,
        raw[:psize],
        raw[koff : koff + ksize],
        raw[roff : roff + rsize],
        raw[soff : soff + ssize],
        raw[dtoff : dtoff + dt_size],
    )


def pack_bootimg(template_hdr, kernel, ramdisk, name_16, cmdline_b, out_path, second=b"", dt=b""):
    psize = struct.unpack_from("<I", template_hdr, 36)[0]
    hdr = bytearray(template_hdr[:psize])
    struct.pack_into("<I", hdr, 8, len(kernel))
    struct.pack_into("<I", hdr, 16, len(ramdisk))
    struct.pack_into("<I", hdr, 24, len(second))
    struct.pack_into("<I", hdr, 40, len(dt))
    hdr[48:64] = name_16.ljust(16, b"\x00")[:16]
    hdr[64:576] = cmdline_b.ljust(512, b"\x00")[:512]
    sha = hashlib.sha1()
    sha.update(kernel)
    sha.update(struct.pack("<I", len(kernel)))
    sha.update(ramdisk)
    sha.update(struct.pack("<I", len(ramdisk)))
    sha.update(second)
    sha.update(struct.pack("<I", len(second)))
    if dt:
        sha.update(dt)
        sha.update(struct.pack("<I", len(dt)))
    hdr[576:596] = sha.digest()
    hdr[596:608] = b"\x00" * 12

    def pad(b):
        if not b:
            return b""
        rem = len(b) % psize
        return b if rem == 0 else b + b"\x00" * (psize - rem)

    img = bytes(hdr) + pad(kernel) + pad(ramdisk) + pad(second) + pad(dt) + b"SEANDROIDENFORCE"
    if len(img) > 16 * 1024 * 1024:
        raise RuntimeError(f"{out_path} exceeds 16 MiB: {len(img)} bytes")
    if img[-16:] != b"SEANDROIDENFORCE" or (len(img) - 16) % psize != 0:
        raise RuntimeError(f"Invalid SEANDROIDENFORCE alignment on {out_path}")
    if out_path:
        with open(out_path, "wb") as f:
            f.write(img)
        print(f"Wrote {out_path}: {len(img)} bytes ({len(img) / 1048576:.2f} MiB)")
    return img


def make_transform_cm11(mtk_charger_bytes=None):
    def transform_cm11(name, data):
        if name == "charger" and mtk_charger_bytes is not None:
            return mtk_charger_bytes
        if name == "init.rc":
            data = data.replace(
                b"on charger\n    class_start charger\n",
                b"on charger\n    mkdir /dev/charger_ready 0755\n",
            )
            return data
        if name == "init.mt6735.rc":
            if b"class_start charger" in data:
                data = data.replace(b"class_start charger", b"start charger")
            if b"service charger /charger\n    class charger\n" in data:
                data = data.replace(
                    b"service charger /charger\n    class charger\n",
                    b"service charger /charger\n    user root\n    group root\n    disabled\n",
                )
            elif b"on charger" not in data:
                marker = b"service charger /charger"
                if marker in data:
                    chg_block = (
                        b"on charger\n"
                        b"    chmod 0666 /dev/graphics/fb0\n"
                        b"    chmod 0666 /sys/class/leds/lcd-backlight/brightness\n"
                        b"    write /sys/class/graphics/fb0/blank 0\n"
                        b"    write /sys/class/leds/lcd-backlight/brightness 128\n"
                        b"    start charger\n\n"
                    )
                    data = data.replace(marker, chg_block + marker, 1)
        return data
    return transform_cm11


def transform_twrp(name, data):
    skip_sig = b'<action function="set">tw_never_show_system_ro_page=1</action>'
    if name == "twres/portrait.xml" and skip_sig not in data:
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
        if marker in data:
            data = data.replace(marker, auto_skip, 1)
    elif name == "init.recovery.mt6735.rc" and b"/data/media/0/TWRP" not in data:
        add = (
            b"\non fs\n"
            b"    mkdir /data/media 0770 media_rw media_rw\n"
            b"    mkdir /data/media/0 0770 media_rw media_rw\n"
            b"    mkdir /data/media/0/TWRP 0775 media_rw media_rw\n"
        )
        data = data + add
    return data


def drop_twrp(name):
    if name in ("twres/fonts/DroidSansFallback.ttf", "twres/fonts/NotoSansCJKjp-Regular.ttf"):
        return True
    if "/languages/" in name and not name.endswith("/en.xml"):
        return True
    return False


def main():
    ap = argparse.ArgumentParser(
        description="Build SEANDROIDENFORCE-signed standard TWRP and PWR_WP-free dual-boot Odin packages for grandppltedx."
    )
    ap.add_argument("--cm11-boot", help="Path to CM-11.0 boot.img")
    ap.add_argument("--twrp-recovery", required=True, help="Path to TWRP recovery.img or Odin .tar")
    ap.add_argument("--ndk-bin", help="Path to Android NDK llvm prebuilt bin directory")
    ap.add_argument("--prebuilt-bins", help="Directory containing prebuilt trampoline_init and dual_init")
    ap.add_argument("--pgpt-651gb", help="Optional path to pgpt_651gb.bin or pgpt_651gb.tar")
    ap.add_argument("--pgpt-stock", help="Optional path to pgpt_stock_restore.bin or .tar")
    ap.add_argument("--standard-twrp-only", action="store_true", help="Only build standard-partition patched TWRP image and .tar")
    ap.add_argument("--out-dir", default="out_dual", help="Output directory")
    args = ap.parse_args()

    src_dir = os.path.dirname(os.path.abspath(__file__))
    os.makedirs(args.out_dir, exist_ok=True)

    twrp_img = read_img_or_tar(args.twrp_recovery, ("recovery.img",))
    _ptw, hdr_tw, kernel_tw, rd_tw_comp, second_tw, dt_tw = parse_bootimg(twrp_img)
    ramdisk_tw_raw = gzip.decompress(rd_tw_comp)

    name_tw = hdr_tw[48:64].split(b"\x00", 1)[0]
    cmd_tw = hdr_tw[64:576].split(b"\x00", 1)[0]
    tw_std_gz = gzip.compress(parse_and_filter_cpio(ramdisk_tw_raw, None, transform_twrp), compresslevel=9)
    std_twrp_path = os.path.join(args.out_dir, "twrp-3.6.1_9-grandpplte-patched.img")
    std_twrp_bytes = pack_bootimg(
        hdr_tw, kernel_tw, tw_std_gz, name_tw, cmd_tw, std_twrp_path, second=second_tw, dt=dt_tw
    )
    write_odin_tar(
        os.path.join(args.out_dir, "twrp-3.6.1_9-grandpplte-patched.tar"),
        [("recovery.img", std_twrp_bytes)],
    )

    if args.pgpt_stock:
        pgpt_stock_bytes = read_img_or_tar(args.pgpt_stock, ("pgpt.img", "pgpt_stock_restore.bin"))
        write_odin_tar(os.path.join(args.out_dir, "pgpt_stock_restore.tar"), [("pgpt.img", pgpt_stock_bytes)])

    if args.standard_twrp_only or not args.cm11_boot:
        return

    if args.prebuilt_bins:
        tramp_bin = os.path.join(args.prebuilt_bins, "trampoline_init")
        dual_bin = os.path.join(args.prebuilt_bins, "dual_init")
        chg_bin = os.path.join(args.prebuilt_bins, "mtk_charger")
        if not (os.path.isfile(tramp_bin) and os.path.isfile(dual_bin) and os.path.isfile(chg_bin)):
            raise FileNotFoundError(f"Missing prebuilt init/charger binaries in {args.prebuilt_bins}")
    else:
        if not args.ndk_bin:
            raise ValueError("Specify either --ndk-bin or --prebuilt-bins")
        clang = find_tool(args.ndk_bin, "armv7a-linux-androideabi21-clang")
        strip_bin = find_tool(args.ndk_bin, "llvm-strip")
        tramp_bin = os.path.join(args.out_dir, "trampoline_init")
        dual_bin = os.path.join(args.out_dir, "dual_init")
        chg_bin = os.path.join(args.out_dir, "mtk_charger")
        compile_bin(clang, strip_bin, os.path.join(src_dir, "trampoline_init.c"), tramp_bin, ["-lz"])
        compile_bin(clang, strip_bin, os.path.join(src_dir, "dual_init.c"), dual_bin, ["-lz"])
        compile_bin(clang, strip_bin, os.path.join(src_dir, "mtk_charger.c"), chg_bin, [])

    cm11_img = read_img_or_tar(args.cm11_boot, ("boot.img",))
    _pcm, hdr_cm, kernel_cm, rd_cm_comp, _second_cm, _dt_cm = parse_bootimg(cm11_img)
    ramdisk_cm_raw = gzip.decompress(rd_cm_comp)

    mtk_chg_bytes = open(chg_bin, "rb").read()
    cm_gz = gzip.compress(parse_and_filter_cpio(ramdisk_cm_raw, None, make_transform_cm11(mtk_chg_bytes)), compresslevel=9)
    tw_gz = gzip.compress(parse_and_filter_cpio(ramdisk_tw_raw, drop_twrp, transform_twrp), compresslevel=9)

    tramp_gz = gzip.compress(
        make_cpio(
            [
                ("init", 0o100755, open(tramp_bin, "rb").read()),
                ("boot_cm11.cpio.gz", 0o100644, cm_gz),
            ]
        ),
        compresslevel=9,
    )
    pack_bootimg(
        hdr_tw,
        kernel_cm,
        tramp_gz,
        b"SRPPI01A000KU",
        b"bootopt=64S3,32N2,32N2 androidboot.selinux=permissive",
        os.path.join(args.out_dir, "boot_trampoline.img"),
        second=second_tw,
        dt=dt_tw,
    )

    dual_gz = gzip.compress(
        make_cpio(
            [
                ("init", 0o100755, open(dual_bin, "rb").read()),
                ("boot_cm11.cpio.gz", 0o100644, cm_gz),
                ("boot_twrp.cpio.gz", 0o100644, tw_gz),
            ]
        ),
        compresslevel=1,
    )
    dual_bytes = pack_bootimg(
        hdr_tw,
        kernel_cm,
        dual_gz,
        b"SRPPI01A000RU",
        b"bootopt=64S3,32N2,32N2 androidboot.selinux=permissive",
        os.path.join(args.out_dir, "recovery_dual.img"),
        second=second_tw,
        dt=dt_tw,
    )
    write_odin_tar(os.path.join(args.out_dir, "recovery_dual.tar"), [("recovery.img", dual_bytes)])

    if args.pgpt_651gb:
        pgpt_bytes = read_img_or_tar(args.pgpt_651gb, ("pgpt.img", "pgpt_651gb.bin"))
        write_odin_tar(os.path.join(args.out_dir, "pgpt_651gb.tar"), [("pgpt.img", pgpt_bytes)])
        write_odin_tar(
            os.path.join(args.out_dir, "recovery-dual-pwrwp-651gb.tar"),
            [("pgpt.img", pgpt_bytes), ("recovery.img", dual_bytes)],
        )


if __name__ == "__main__":
    main()
