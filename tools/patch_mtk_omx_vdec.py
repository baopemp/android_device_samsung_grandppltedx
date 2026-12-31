import hashlib
import os
import sys

ORIG_SHA256 = "105e6fe55b1b870eaa7cd09abdb4fe4cb3dbb75f0929df5ea00d9ea385d27f09"
PATCHED_SHA256 = "12900d838757edab44b505b46407de8229f74521e6984755562e7ccace9e252e"
EXPECTED_SIZE = 179328

PATCHES = [
    (0x00fd6c, "48", "68"),
    (0x010874, "69", "59"),
    (0x010be0, "69", "59"),
    (0x011594, "2de9f04f", "01207047"),
    (0x01380a, "41f24442", "ccf80450"),
    (0x013818, "41f24c41", "012100bf"),
    (0x01383e, "a5506550", "ccf80c10"),
    (0x0149d8, "9042", "1028"),
    (0x014a09, "83", "bb"),
    (0x0150f0, "44f80c00", "00bf00bf"),
    (0x01998c, "5868a8b3", "36e000bf"),
    (0x0199fc, "97492246d3f890307944eff75cea", "5868002840f0e58000bf00bf00bf"),
    (0x02a1fc, "04000000080000000800000010000000", "08000000100000000400000008000000"),
]


def patch_file(src_path: str, dst_path: str) -> str:
    with open(src_path, "rb") as f:
        data = bytearray(f.read())
    if len(data) != EXPECTED_SIZE:
        raise ValueError(f"Unexpected size {len(data)} != {EXPECTED_SIZE}")
    src_hash = hashlib.sha256(data).hexdigest()
    if src_hash == PATCHED_SHA256:
        if os.path.abspath(src_path) != os.path.abspath(dst_path):
            os.makedirs(os.path.dirname(os.path.abspath(dst_path)), exist_ok=True)
            with open(dst_path, "wb") as f:
                f.write(data)
        return src_hash
    if src_hash != ORIG_SHA256:
        raise ValueError(f"Unexpected source SHA-256: {src_hash}")
    for offset, old_hex, new_hex in PATCHES:
        old_bytes = bytes.fromhex(old_hex)
        new_bytes = bytes.fromhex(new_hex)
        if len(old_bytes) != len(new_bytes):
            raise ValueError(f"Length mismatch at 0x{offset:x}")
        actual = bytes(data[offset : offset + len(old_bytes)])
        if actual != old_bytes:
            raise ValueError(
                f"Mismatch at 0x{offset:x}: got {actual.hex()}, expected {old_hex}"
            )
        data[offset : offset + len(new_bytes)] = new_bytes
    os.makedirs(os.path.dirname(os.path.abspath(dst_path)), exist_ok=True)
    with open(dst_path, "wb") as f:
        f.write(data)
    return hashlib.sha256(data).hexdigest()


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.stderr.write("Usage: patch_mtk_omx_vdec.py <orig_libMtkOmxVdecEx.so> <out_libMtkOmxVdecEx.so>\n")
        sys.exit(2)
    out_hash = patch_file(sys.argv[1], sys.argv[2])
    print(f"Patched {sys.argv[2]} (sha256={out_hash})")
