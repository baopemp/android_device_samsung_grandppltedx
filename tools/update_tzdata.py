#!/usr/bin/env python3
import os
import shutil
import struct
import subprocess
import sys
import urllib.request

TZDATA_URLS = [
    "https://raw.githubusercontent.com/LineageOS/android_system_timezone/lineage-24.2/output_data/iana/tzdata",
    "https://raw.githubusercontent.com/LineageOS/android_system_timezone/lineage-22.2/output_data/iana/tzdata",
]


def convert_tzif_to_fat(tz):
    if tz[:4] != b"TZif":
        raise RuntimeError(f"Invalid TZif magic: {tz[:4]!r}")
    isgmt, isstd, leap, timecnt, typecnt, charcnt = struct.unpack(">6I", tz[20:44])
    if timecnt > 0:
        return tz

    v1_body = timecnt * 4 + timecnt + typecnt * 6 + charcnt + leap * 8 + isstd + isgmt
    v2_off = 44 + v1_body
    if tz[v2_off : v2_off + 4] != b"TZif":
        raise RuntimeError(f"Invalid TZif v2 magic at {v2_off}: {tz[v2_off:v2_off+8]!r}")
    isgmt2, isstd2, leap2, timecnt2, typecnt2, charcnt2 = struct.unpack(
        ">6I", tz[v2_off + 20 : v2_off + 44]
    )

    p = v2_off + 44
    times64 = struct.unpack(f">{timecnt2}q", tz[p : p + timecnt2 * 8])
    p += timecnt2 * 8
    tidx2 = tz[p : p + timecnt2]
    p += timecnt2
    ttinfos = tz[p : p + typecnt2 * 6]
    p += typecnt2 * 6
    abbrevs = tz[p : p + charcnt2]
    p += charcnt2
    p += leap2 * 12
    isstds = tz[p : p + isstd2]
    p += isstd2
    isgmts = tz[p : p + isgmt2]

    times32 = []
    tidx32 = bytearray()
    for t, idx in zip(times64, tidx2):
        if -2147483648 <= t <= 2147483647:
            times32.append(t)
            tidx32.append(idx)

    v1_hdr = tz[v2_off : v2_off + 20] + struct.pack(
        ">6I", isgmt2, isstd2, 0, len(times32), typecnt2, charcnt2
    )
    v1_data = (
        struct.pack(f">{len(times32)}i", *times32)
        + bytes(tidx32)
        + ttinfos
        + abbrevs
        + isstds
        + isgmts
    )
    return v1_hdr + v1_data + tz[v2_off:]


def download_modern_tzdata():
    last_err = None
    for url in TZDATA_URLS:
        try:
            try:
                req = urllib.request.Request(
                    url, headers={"User-Agent": "grandppltedx-cm11-builder/1.0"}
                )
                with urllib.request.urlopen(req, timeout=60) as resp:
                    data = resp.read()
            except Exception:
                curl = shutil.which("curl")
                if not curl:
                    raise
                proc = subprocess.run([curl, "-fsSL", url], capture_output=True, check=True)
                data = proc.stdout
            if data[:6] == b"tzdata":
                return url, data
            raise RuntimeError(f"Unexpected tzdata header from {url}: {data[:12]!r}")
        except Exception as err:
            last_err = err
    raise RuntimeError(f"Failed to download modern tzdata: {last_err}")


def main():
    if len(sys.argv) != 2:
        raise SystemExit(f"Usage: {sys.argv[0]} <cm11_root>")
    cm11_root = sys.argv[1]
    tzdata_path = os.path.join(cm11_root, "bionic", "libc", "zoneinfo", "tzdata")
    if not os.path.isfile(tzdata_path):
        raise RuntimeError(f"Expected KitKat tzdata file not found: {tzdata_path}")

    with open(tzdata_path, "rb") as f:
        kitkat = f.read()
    _, _, _, kk_ztab_off = struct.unpack(">12s3I", kitkat[:24])
    ztab_bytes = kitkat[kk_ztab_off:]
    if len(ztab_bytes) < 1000:
        raise RuntimeError(f"Unexpected KitKat zone.tab size: {len(ztab_bytes)}")

    src_url, modern = download_modern_tzdata()
    mag, idx_off, data_off, _ = struct.unpack(">12s3I", modern[:24])
    entries = []
    seen = {}
    for pos in range(idx_off, data_off, 52):
        nm_raw = modern[pos : pos + 40]
        off, ln, raw_utc = struct.unpack(">3I", modern[pos + 40 : pos + 52])
        tz_fat = convert_tzif_to_fat(modern[data_off + off : data_off + off + ln])
        entries.append((nm_raw, tz_fat, raw_utc))
        nm = nm_raw.split(b"\x00", 1)[0].decode("ascii")
        _, _, _, tc, _, _ = struct.unpack(">6I", tz_fat[20:44])
        seen[nm] = tc

    for req_zone in ("America/New_York", "Asia/Ho_Chi_Minh", "Europe/Kyiv", "Europe/London"):
        if seen.get(req_zone, 0) <= 0:
            raise RuntimeError(f"Sanity check failed for {req_zone}: v1_timecnt={seen.get(req_zone)}")

    new_idx = bytearray()
    new_data = bytearray()
    for nm_raw, tz_fat, raw_utc in entries:
        new_idx += nm_raw + struct.pack(">3I", len(new_data), len(tz_fat), raw_utc)
        new_data += tz_fat

    new_data_off = 24 + len(new_idx)
    new_ztab_off = new_data_off + len(new_data)
    out_bytes = (
        struct.pack(">12s3I", mag, 24, new_data_off, new_ztab_off)
        + bytes(new_idx)
        + bytes(new_data)
        + ztab_bytes
    )

    tmp_path = tzdata_path + ".new"
    with open(tmp_path, "wb") as f:
        f.write(out_bytes)
    os.replace(tmp_path, tzdata_path)

    ver = mag.decode("ascii").rstrip("\x00")
    print(
        f"Updated {tzdata_path} to KitKat fat {ver} from {src_url} "
        f"({len(out_bytes)} B, {len(entries)} zones, ztab={len(ztab_bytes)} B)"
    )


if __name__ == "__main__":
    main()
