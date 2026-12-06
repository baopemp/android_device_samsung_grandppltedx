#!/usr/bin/env python3
import argparse
import os
import struct
import tarfile
import uuid
import zlib

DISK_SECTORS = 15269888
LAST_LBA = DISK_SECTORS - 1
DISK_GUID = uuid.UUID("9D1107BD-80F1-402A-A2E1-763D02221F14").bytes_le
BASIC_DATA_GUID = uuid.UUID("EBD0A0A2-B9E5-4433-87C0-68B6B72699C7").bytes_le

OVERRIDES_651GB = {
    26: (393216, 1572863),    # system:   576 MiB
    27: (1572864, 1605631),   # cache:    16 MiB
    28: (1605632, 1607679),   # hidden:   1 MiB
    29: (1607680, 15261695),  # userdata: 6,667 MiB (6.51 GiB)
}


def build_pgpt(parts):
    raw = bytearray(34 * 512)
    struct.pack_into(
        "<BBBBBBBBII",
        raw,
        446,
        0x00, 0x00, 0x02, 0x00,
        0xEE, 0xFF, 0xFF, 0xFF,
        1, DISK_SECTORS - 1,
    )
    struct.pack_into("<H", raw, 510, 0xAA55)

    for idx, (_pid, pname, flba, llba) in enumerate(parts):
        off = 1024 + idx * 128
        tguid = bytearray(BASIC_DATA_GUID)
        tag = b"ANDROID " + pname.encode("ascii")[:8]
        tguid[: len(tag)] = tag
        raw[off : off + 16] = tguid
        struct.pack_into("<QQQ", raw, off + 32, flba, llba, 0)
        name_u16 = pname.encode("utf-16le")
        raw[off + 56 : off + 56 + len(name_u16)] = name_u16

    pcrc = zlib.crc32(raw[1024 : 1024 + 34 * 128]) & 0xFFFFFFFF
    struct.pack_into(
        "<8sIIIIQQQQ",
        raw,
        512,
        b"EFI PART", 0x00010000, 512, 0, 0,
        1, LAST_LBA, 34, 15269854,
    )
    raw[512 + 56 : 512 + 72] = DISK_GUID
    struct.pack_into("<QIII", raw, 512 + 72, 2, 34, 128, pcrc)
    hcrc = zlib.crc32(raw[512:1024]) & 0xFFFFFFFF
    struct.pack_into("<I", raw, 512 + 16, hcrc)
    return raw, pcrc, hcrc


def main():
    ap = argparse.ArgumentParser(
        description="Build Odin-flashable pgpt_651gb.tar (576 MiB /system, 6.51 GiB /data) and pgpt_stock_restore.tar from stock PIT."
    )
    ap.add_argument("--pit", required=True, help="Path to stock GRANDPPLTE PIT file")
    ap.add_argument("--out-dir", default="out_gpt", help="Output directory")
    args = ap.parse_args()

    os.makedirs(args.out_dir, exist_ok=True)
    pit = open(args.pit, "rb").read()
    magic, count = struct.unpack_from("<II", pit, 0)
    assert magic == 0x12349876 and count == 34, f"Unexpected PIT header: magic=0x{magic:x} count={count}"

    stock_parts = []
    for i in range(count):
        off = 28 + i * 132
        _bt, _dt, pid, _attr, _uattr, blk_off, blk_cnt, _foff, _fsz = struct.unpack_from("<9I", pit, off)
        pname = pit[off + 36 : off + 68].split(b"\x00", 1)[0].decode("ascii")
        if 1 <= pid <= 29:
            flba = blk_off
            llba = 15261695 if pid == 29 else (blk_off + blk_cnt - 1)
            stock_parts.append((pid, pname, flba, llba))
    stock_parts.sort()

    parts_651 = [
        (pid, pname, *OVERRIDES_651GB[pid]) if pid in OVERRIDES_651GB else (pid, pname, flba, llba)
        for (pid, pname, flba, llba) in stock_parts
    ]
    for a, b in zip(parts_651, parts_651[1:]):
        assert a[3] < b[2], f"Partition overlap: {a} vs {b}"

    for label, parts in [("pgpt_651gb", parts_651), ("pgpt_stock_restore", stock_parts)]:
        raw, pcrc, hcrc = build_pgpt(parts)
        bin_p = os.path.join(args.out_dir, f"{label}.bin")
        tar_p = os.path.join(args.out_dir, f"{label}.tar")
        with open(bin_p, "wb") as f:
            f.write(raw)
        with tarfile.open(tar_p, "w", format=tarfile.USTAR_FORMAT) as tf:
            tf.add(bin_p, arcname="pgpt.img")
        print(f"Wrote {tar_p} ({len(raw)} B, pcrc=0x{pcrc:08x}, hcrc=0x{hcrc:08x})")


if __name__ == "__main__":
    main()
