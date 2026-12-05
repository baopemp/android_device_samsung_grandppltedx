import gzip
import hashlib
import os
import struct
import zipfile

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOTDIR = os.path.join(REPO_ROOT, 'rootdir')
ZIP_PATH = os.path.join(os.path.dirname(REPO_ROOT), 'cm11-artifacts.zip')
OUT_DIR = os.path.join(os.path.dirname(REPO_ROOT), 'cm11_out')
os.makedirs(OUT_DIR, exist_ok=True)

boot_src = os.path.join(OUT_DIR, 'boot.img')
if not os.path.exists(boot_src):
    with zipfile.ZipFile(ZIP_PATH, 'r') as z:
        z.extract('boot.img', OUT_DIR)

with open(boot_src, 'rb') as f:
    boot = f.read()

assert boot[:8] == b'ANDROID!'
ksize, kaddr, rsize, raddr, ssize, saddr, taddr, psize = struct.unpack_from('<8I', boot, 8)
assert ssize == 0
header = bytearray(boot[:psize])


def align(val, p):
    return ((val + p - 1) // p) * p


def parse_cpio(raw):
    pos = 0
    entries = []
    while pos + 110 <= len(raw):
        hdr = raw[pos : pos + 110]
        assert hdr[:6] == b'070701', f'Bad cpio magic at {pos}'
        fields = [int(hdr[6 + i * 8 : 14 + i * 8], 16) for i in range(13)]
        ino, mode, uid, gid, nlink, mtime, fsize, devmaj, devmin, rdevmaj, rdevmin, nsize, _ = fields
        name = raw[pos + 110 : pos + 110 + nsize - 1].decode('utf-8', errors='replace')
        pos = align(pos + 110 + nsize, 4)
        data = raw[pos : pos + fsize]
        pos = align(pos + fsize, 4)
        if name == 'TRAILER!!!':
            break
        entries.append([name, ino, mode, uid, gid, nlink, mtime, devmaj, devmin, rdevmaj, rdevmin, data])
    return entries


def build_cpio(entries):
    buf = bytearray()
    next_ino = 300000
    for idx, ent in enumerate(entries):
        name, ino, mode, uid, gid, nlink, _mtime, devmaj, devmin, rdevmaj, rdevmin, data = ent
        if ino == 0:
            ino = next_ino + idx
        nbytes = name.encode('utf-8') + b'\x00'
        hdr = (
            f'070701{ino:08x}{mode:08x}{uid:08x}{gid:08x}{nlink:08x}'
            f'{0:08x}{len(data):08x}{devmaj:08x}{devmin:08x}{rdevmaj:08x}'
            f'{rdevmin:08x}{len(nbytes):08x}{0:08x}'
        ).encode('ascii')
        buf.extend(hdr)
        buf.extend(nbytes)
        while len(buf) % 4:
            buf.append(0)
        buf.extend(data)
        while len(buf) % 4:
            buf.append(0)
    trailer = b'TRAILER!!!\x00'
    buf.extend(
        f'070701{0:08x}{0:08x}{0:08x}{0:08x}{1:08x}{0:08x}{0:08x}{0:08x}{0:08x}{0:08x}{0:08x}{len(trailer):08x}{0:08x}'.encode('ascii')
    )
    buf.extend(trailer)
    while len(buf) % 512:
        buf.append(0)
    return bytes(buf)


def lf_bytes(path):
    with open(path, 'rb') as f:
        return f.read().replace(b'\r\n', b'\n')


k_off = psize
r_off = k_off + align(ksize, psize)
kernel = boot[k_off : k_off + ksize]
entries = parse_cpio(gzip.decompress(boot[r_off : r_off + rsize]))

replacements = {
    'fstab.mt6735': (0o100640, lf_bytes(os.path.join(ROOTDIR, 'fstab.mt6735'))),
    'init.mt6735.rc': (0o100750, lf_bytes(os.path.join(ROOTDIR, 'init.mt6735.rc'))),
    'ueventd.mt6735.rc': (0o100644, lf_bytes(os.path.join(ROOTDIR, 'ueventd.mt6735.rc'))),
}
seen = set()
for ent in entries:
    if ent[0] in replacements:
        ent[2], ent[11] = replacements[ent[0]]
        seen.add(ent[0])
    elif ent[0] == 'nvdata':
        seen.add('nvdata')

for name, (mode, data) in replacements.items():
    if name not in seen:
        entries.append([name, 0, mode, 0, 0, 1, 0, 0, 0, 0, 0, data])

if 'nvdata' not in seen:
    entries.append(['nvdata', 0, 0o040771, 0, 1000, 2, 0, 0, 0, 0, 0, b''])

new_ramdisk_gz = gzip.compress(build_cpio(entries), compresslevel=9, mtime=0)
struct.pack_into('<I', header, 16, len(new_ramdisk_gz))

sha = hashlib.sha1()
sha.update(kernel); sha.update(struct.pack('<I', len(kernel)))
sha.update(new_ramdisk_gz); sha.update(struct.pack('<I', len(new_ramdisk_gz)))
sha.update(b''); sha.update(struct.pack('<I', 0))
header[576:608] = sha.digest().ljust(32, b'\x00')

out_boot = bytearray(header)
out_boot.extend(kernel.ljust(align(len(kernel), psize), b'\x00'))
out_boot.extend(new_ramdisk_gz.ljust(align(len(new_ramdisk_gz), psize), b'\x00'))

out_boot_path = os.path.join(OUT_DIR, 'boot_cm11_patched.img')
with open(out_boot_path, 'wb') as f:
    f.write(out_boot)

print(f'Wrote {out_boot_path}: {len(out_boot)} bytes (ramdisk {rsize} -> {len(new_ramdisk_gz)} bytes)')
