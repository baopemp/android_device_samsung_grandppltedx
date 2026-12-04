import gzip
import hashlib
import os
import struct
import zipfile

ZIP_PATH = r'D:\stuff\AGENT\grandppltedx-rom\cm11-artifacts.zip'
OUT_DIR = r'D:\stuff\AGENT\grandppltedx-rom\cm11_out'
os.makedirs(OUT_DIR, exist_ok=True)

if not os.path.exists(os.path.join(OUT_DIR, 'boot.img')):
    with zipfile.ZipFile(ZIP_PATH, 'r') as z:
        z.extract('boot.img', OUT_DIR)

with open(os.path.join(OUT_DIR, 'boot.img'), 'rb') as f:
    boot = f.read()

assert boot[:8] == b'ANDROID!'
ksize, kaddr, rsize, raddr, ssize, saddr, taddr, psize = struct.unpack_from('<8I', boot, 8)
header = bytearray(boot[:psize])

def align(val, p):
    return ((val + p - 1) // p) * p

k_off = psize
r_off = k_off + align(ksize, psize)
kernel = boot[k_off : k_off + ksize]
ramdisk_gz = boot[r_off : r_off + rsize]
cpio_raw = gzip.decompress(ramdisk_gz)

# Strip TRAILER!!! from cpio newc archive
trailer_sig = b'070701'
pos = 0
entries_bytes = bytearray()
found_files = []
while pos < len(cpio_raw):
    assert cpio_raw[pos:pos+6] == b'070701', f'Bad cpio magic at {pos}'
    hdr = cpio_raw[pos:pos+110]
    filesize = int(hdr[54:62], 16)
    namesize = int(hdr[94:102], 16)
    name_start = pos + 110
    name = cpio_raw[name_start : name_start + namesize - 1].decode('utf-8', errors='replace')
    data_start = align(name_start + namesize, 4)
    next_pos = align(data_start + filesize, 4)
    if name == 'TRAILER!!!':
        break
    found_files.append(name)
    entries_bytes.extend(cpio_raw[pos:next_pos])
    pos = next_pos

print(f'Original ramdisk entries: {len(found_files)} (sample: {found_files[:8]})')

def make_cpio_entry(name, content_bytes, mode=0o100644, ino=90000):
    name_b = name.encode('utf-8') + b'\x00'
    hdr = (
        f'070701'
        f'{ino:08x}'
        f'{mode:08x}'
        f'{0:08x}{0:08x}'
        f'{1:08x}{0:08x}'
        f'{len(content_bytes):08x}'
        f'{0:08x}{0:08x}{0:08x}{0:08x}'
        f'{len(name_b):08x}'
        f'{0:08x}'
    ).encode('ascii')
    buf = bytearray(hdr)
    buf.extend(name_b)
    while len(buf) % 4 != 0:
        buf.append(0)
    buf.extend(content_bytes)
    while len(buf) % 4 != 0:
        buf.append(0)
    return bytes(buf)

fstab = open(r'D:\stuff\AGENT\grandppltedx-rom\cm11-build\rootdir\fstab.mt6735', 'rb').read().replace(b'\r\n', b'\n')
init_mt6735 = open(r'D:\stuff\AGENT\grandppltedx-rom\cm11-build\rootdir\init.mt6735.rc', 'rb').read().replace(b'\r\n', b'\n')

entries_bytes.extend(make_cpio_entry('fstab.mt6735', fstab, mode=0o100640, ino=90001))
entries_bytes.extend(make_cpio_entry('init.mt6735.rc', init_mt6735, mode=0o100750, ino=90002))
entries_bytes.extend(make_cpio_entry('TRAILER!!!', b'', mode=0, ino=0))

new_ramdisk_gz = gzip.compress(bytes(entries_bytes), compresslevel=9)
struct.pack_into('<I', header, 16, len(new_ramdisk_gz))

# Recompute SHA1 id in boot header (offset 576, 32 bytes padded)
sha = hashlib.sha1()
sha.update(kernel); sha.update(struct.pack('<I', len(kernel)))
sha.update(new_ramdisk_gz); sha.update(struct.pack('<I', len(new_ramdisk_gz)))
sha.update(b''); sha.update(struct.pack('<I', 0))
digest = sha.digest()
header[576:576+20] = digest

out_boot = bytearray(header)
out_boot.extend(kernel)
out_boot.extend(b'\x00' * (align(len(kernel), psize) - len(kernel)))
out_boot.extend(new_ramdisk_gz)
out_boot.extend(b'\x00' * (align(len(new_ramdisk_gz), psize) - len(new_ramdisk_gz)))

out_boot_path = os.path.join(OUT_DIR, 'boot_cm11_patched.img')
with open(out_boot_path, 'wb') as f:
    f.write(out_boot)

print(f'Wrote {out_boot_path}: {len(out_boot)} bytes (ramdisk {rsize} -> {len(new_ramdisk_gz)} bytes)')
