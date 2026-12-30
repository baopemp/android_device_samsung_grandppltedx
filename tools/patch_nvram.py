import struct
src = r"D:\stuff\AGENT\grandppltedx-rom\los24-bringup\logs_20261229\libnvram.so"
dst = r"D:\stuff\AGENT\grandppltedx-rom\los24-bringup\logs_20261229\libnvram.patched.so"
d = bytearray(open(src, "rb").read())
orig = bytes(d[0x3c9e:0x3ca8])
print("ORIG 0x3c9e..0x3ca8:", orig.hex())
# Verify expected instructions:
# 3c9e: 485a       ldr r0, [pc, #0x168]
# 3ca0: 5831       ldr r1, [r6, r0]
# 3ca2: 2084       movs r0, #0x84
# 3ca4: 680a       ldr r2, [r1]
# 3ca6: 4350       muls r0, r2, r0
assert orig == bytes.fromhex("5a48315884200a685043"), f"unexpected bytes: {orig.hex()}"
# Patch to: movw r0, #0x3000 (12288 B, holds 93 entries of 0x84 B); nop; nop; nop
# Thumb-2 movw r0, #0x3000: imm4=3, i=0, imm3=0, rd=0, imm8=0 -> 0xf243 0x0000 -> LE: 43 f2 00 00
# nop = 0xbf00 -> LE: 00 bf
patch = bytes.fromhex("43f2000000bf00bf00bf")
d[0x3c9e:0x3ca8] = patch
print("NEW  0x3c9e..0x3ca8:", bytes(d[0x3c9e:0x3ca8]).hex())
open(dst, "wb").write(d)
