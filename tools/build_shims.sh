#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${1:-$REPO_ROOT/shim/prebuilt}"

mkdir -p "$OUT_DIR/lib/hw"
WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

STUB_DIR="$WORK_DIR/stub"
mkdir -p "$STUB_DIR"

CFLAGS="-march=armv7-a -mfloat-abi=softfp -mfpu=vfpv3-d16 -marm -fPIC -O2 -shared -nostdlib -fno-stack-protector -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -Wl,--hash-style=sysv -Wl,--unresolved-symbols=ignore-all"

arm-linux-gnueabi-gcc $CFLAGS -Wl,-soname,libc.so -x c - -o "$STUB_DIR/libc.so" <<< "void __stub_libc(void) {}"
arm-linux-gnueabi-gcc $CFLAGS -Wl,-soname,libdl.so -x c - -o "$STUB_DIR/libdl.so" <<< "void __stub_libdl(void) {}"

arm-linux-gnueabi-gcc $CFLAGS -Wl,-soname,libRScpp.so -o "$OUT_DIR/lib/libRScpp.so" "$REPO_ROOT/shim/rscpp_stub.c" -L"$STUB_DIR" -Wl,--no-as-needed -lc
arm-linux-gnueabi-gcc $CFLAGS -Wl,-soname,libion.so -o "$OUT_DIR/lib/libion.so" "$REPO_ROOT/shim/ion_compat.c" -L"$STUB_DIR" -Wl,--no-as-needed -lc
arm-linux-gnueabi-gcc $CFLAGS -Wl,-soname,lights.mt6735.so -o "$OUT_DIR/lib/hw/lights.mt6735.so" "$REPO_ROOT/shim/lights_mt6735.c" -L"$STUB_DIR" -Wl,--no-as-needed -lc
arm-linux-gnueabi-gcc $CFLAGS -Wl,-soname,power.mt6735.so -o "$OUT_DIR/lib/hw/power.mt6735.so" "$REPO_ROOT/shim/power_mt6735.c" -L"$STUB_DIR" -Wl,--no-as-needed -lc

NDK_CLANG=$(find /usr/local/lib/android/sdk/ndk -name "armv7a-linux-androideabi21-clang" | sort | tail -n 1)
if [ -z "$NDK_CLANG" ]; then
  echo "ERROR: armv7a-linux-androideabi21-clang not found in NDK" >&2
  exit 1
fi
NDK_NM="$(dirname "$NDK_CLANG")/llvm-nm"

"$NDK_CLANG" -shared -fPIC -O2 -Wall -Wl,-soname,libshim_kitkat.so -Wl,--hash-style=both \
  -o "$OUT_DIR/lib/libshim_kitkat.so" "$REPO_ROOT/shim/shim_kitkat.c" -ldl -llog
"$NDK_CLANG" -shared -fPIC -O2 -Wall -Wl,-soname,libbt-vendor.so -Wl,--hash-style=both \
  -o "$OUT_DIR/lib/libbt-vendor.so" "$REPO_ROOT/shim/bt_vendor_kitkat.c" -ldl
"$NDK_CLANG" -shared -fPIC -O2 -Wall -Wl,-soname,audio.primary.mt6735.so -Wl,--hash-style=both \
  -o "$OUT_DIR/lib/hw/audio.primary.mt6735.so" "$REPO_ROOT/shim/audio_mt6735_wrapper.c" -ldl
"$NDK_CLANG" -shared -fPIC -O2 -Wall -Wl,-soname,hwcomposer.mt6735.so -Wl,--hash-style=both \
  -o "$OUT_DIR/lib/hw/hwcomposer.mt6735.so" "$REPO_ROOT/shim/hwcomposer_mt6735_wrapper.c" -ldl
"$NDK_CLANG" -shared -fPIC -O2 -Wall -Wl,-soname,camera.mt6735.so -Wl,--hash-style=both \
  -o "$OUT_DIR/lib/hw/camera.mt6735.so" "$REPO_ROOT/shim/camera_mt6735_wrapper.c" -ldl -llog

for lib in "$OUT_DIR/lib/hw/audio.primary.mt6735.so" "$OUT_DIR/lib/hw/camera.mt6735.so" "$OUT_DIR/lib/hw/hwcomposer.mt6735.so" "$OUT_DIR/lib/libshim_kitkat.so" "$OUT_DIR/lib/libbt-vendor.so"; do
  if "$NDK_NM" -u "$lib" | grep -qE "stderr|stdout|__errno_location|fprintf|__fprintf_chk"; then
    echo "ERROR: unexpected glibc/stdio symbol in $lib" >&2
    "$NDK_NM" -u "$lib"
    exit 1
  fi
done

NDK_LIBCPP=$(find /usr/local/lib/android/sdk/ndk -name "libc++_shared.so" | grep "arm-linux-androideabi" | sort | tail -n 1)
if [ -z "$NDK_LIBCPP" ]; then
  echo "ERROR: arm-linux-androideabi libc++_shared.so not found in NDK" >&2
  exit 1
fi
python3 "$REPO_ROOT/tools/alias_ndk_libcpp.py" "$NDK_LIBCPP" "$OUT_DIR/lib/libc++.so"

python3 - "$OUT_DIR" << 'PY'
import os, struct, sys
out = sys.argv[1]
expected = [
    "lib/libshim_kitkat.so",
    "lib/libbt-vendor.so",
    "lib/libc++.so",
    "lib/libRScpp.so",
    "lib/libion.so",
    "lib/hw/audio.primary.mt6735.so",
    "lib/hw/camera.mt6735.so",
    "lib/hw/hwcomposer.mt6735.so",
    "lib/hw/lights.mt6735.so",
    "lib/hw/power.mt6735.so",
]
for rel in expected:
    p = os.path.join(out, rel)
    assert os.path.isfile(p), f"Missing {rel}"
    d = open(p, "rb").read()
    e_phoff = struct.unpack_from("<I", d, 28)[0]
    e_phentsize, e_phnum = struct.unpack_from("<HH", d, 42)
    loads, dyn_off, dyn_sz = [], 0, 0
    for i in range(e_phnum):
        pt, po, pv, pp, pf, pm, pfl, pa = struct.unpack_from("<IIIIIIII", d, e_phoff + i * e_phentsize)
        if pt == 1: loads.append(pv)
        elif pt == 2: dyn_off, dyn_sz = po, pf
    has_hash = any(struct.unpack_from("<II", d, dyn_off + j)[0] == 4 for j in range(0, dyn_sz, 8))
    assert min(loads) == 0 and has_hash, f"Bad KitKat ELF {rel}: min_va={min(loads)} has_hash={has_hash}"
print(f"Verified all {len(expected)} KitKat shims/HALs in {out}")
PY
