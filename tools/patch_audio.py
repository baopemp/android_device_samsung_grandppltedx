import shutil, os, struct

d = r"D:\stuff\AGENT\grandppltedx-rom\los24-bringup\logs_20261229"
m = r"D:\stuff\AGENT\grandppltedx-rom\los24-bringup\mali_a17"

# 1. Patch libaudio_param_parser.so: appHandleThreadLoop (va=0xf888, file_off=0xa888) -> movs r0, #0; bx lr
src_ap = os.path.join(d, "libaudio_param_parser.so")
dst_ap = os.path.join(d, "libaudio_param_parser.patched.so")
b = bytearray(open(src_ap, "rb").read())
orig_ap = bytes(b[0xa888:0xa88c])
assert orig_ap == bytes.fromhex("bf4b2de9"), f"Unexpected appHandleThreadLoop bytes: {orig_ap.hex()}"
b[0xa888:0xa88c] = bytes.fromhex("00207047")
open(dst_ap, "wb").write(b)
print(f"Patched libaudio_param_parser.patched.so at 0xa888: {orig_ap.hex()} -> 00207047 ({len(b)} B)")

# 2. Patch audio.primary.mt6737t.so: AudioALSAPlaybackHandlerNormal::setLowLatencyMode (va=0xa1e50, file_off=0xa0e50) -> mov r0, #0; bx lr
src_au = os.path.join(m, "audio.primary.mt6737t.so")
dst_au = os.path.join(d, "audio.primary.mt6737t.patched.so")
b2 = bytearray(open(src_au, "rb").read())
orig_au = bytes(b2[0xa0e50:0xa0e58])
assert orig_au == bytes.fromhex("000052e3f0402de9"), f"Unexpected setLowLatencyMode bytes: {orig_au.hex()}"
b2[0xa0e50:0xa0e58] = bytes.fromhex("0000a0e31eff2fe1")
open(dst_au, "wb").write(b2)
print(f"Patched audio.primary.mt6737t.patched.so at 0xa0e50: {orig_au.hex()} -> 0000a0e31eff2fe1 ({len(b2)} B)")