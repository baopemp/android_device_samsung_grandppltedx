import struct
import tarfile
import uuid
import zlib

PIT_PATH = r'D:\stuff\Android\Galaxy J2 Prime\stock\GRANDPPLTE_CIS_SER.pit'
OUT_DIR = r'D:\stuff\AGENT\grandppltedx-rom'

DISK_SECTORS = 15269888
LAST_LBA = DISK_SECTORS - 1
DISK_GUID = uuid.UUID('9D1107BD-80F1-402A-A2E1-763D02221F14').bytes_le
BASIC_DATA_GUID = uuid.UUID('EBD0A0A2-B9E5-4433-87C0-68B6B72699C7').bytes_le

with open(PIT_PATH, 'rb') as f:
    pit = f.read()

magic, count = struct.unpack_from('<II', pit, 0)
assert magic == 0x12349876 and count == 34

stock_parts = []
for i in range(count):
    off = 28 + i * 132
    bt, dt, pid, attr, uattr, blk_off, blk_cnt, f_off, f_sz = struct.unpack_from('<9I', pit, off)
    pname = pit[off+36:off+68].split(b'\x00', 1)[0].decode('ascii')
    if 1 <= pid <= 29:
        flba = blk_off
        llba = 15261695 if pid == 29 else (blk_off + blk_cnt - 1)
        stock_parts.append((pid, pname, flba, llba))
stock_parts.sort()

def build_pgpt(parts):
    raw = bytearray(34 * 512)
    struct.pack_into('<BBBBBBBBII', raw, 446,
                     0x00, 0x00, 0x02, 0x00,
                     0xEE, 0xFF, 0xFF, 0xFF,
                     1, DISK_SECTORS - 1)
    struct.pack_into('<H', raw, 510, 0xAA55)

    for idx, (pid, pname, flba, llba) in enumerate(parts):
        off = 1024 + idx * 128
        tguid = bytearray(BASIC_DATA_GUID)
        tag = b'ANDROID ' + pname.encode('ascii')[:8]
        tguid[:len(tag)] = tag
        raw[off:off+16] = tguid
        struct.pack_into('<QQQ', raw, off + 32, flba, llba, 0)
        name_u16 = pname.encode('utf-16le')
        raw[off+56:off+56+len(name_u16)] = name_u16

    pcrc = zlib.crc32(raw[1024:1024 + 34 * 128]) & 0xFFFFFFFF
    struct.pack_into('<8sIIIIQQQQ', raw, 512,
                     b'EFI PART', 0x00010000, 512, 0, 0,
                     1, LAST_LBA, 34, 15269854)
    raw[512+56:512+72] = DISK_GUID
    struct.pack_into('<QIII', raw, 512 + 72, 2, 34, 128, pcrc)
    hcrc = zlib.crc32(raw[512:1024]) & 0xFFFFFFFF
    struct.pack_into('<I', raw, 512 + 16, hcrc)
    return raw, pcrc, hcrc

overrides_651gb = {
    26: (393216,  1572863),   # system:   576 MiB (was 3080 MiB)
    27: (1572864, 1605631),   # cache:    16 MiB  (was 64 MiB)
    28: (1605632, 1607679),   # hidden:   1 MiB   (was 4 MiB)
    29: (1607680, 15261695),  # userdata: 6667 MiB = 6.511 GiB (was 4112 MiB)
}

parts_651 = [(pid, pname, *overrides_651gb[pid]) if pid in overrides_651gb else (pid, pname, flba, llba)
             for (pid, pname, flba, llba) in stock_parts]

# Verify zero overlaps
for a, b in zip(parts_651, parts_651[1:]):
    assert a[3] < b[2], f"Overlap: {a} vs {b}"

raw_651, pcrc_651, hcrc_651 = build_pgpt(parts_651)
bin_p = f'{OUT_DIR}\\pgpt_651gb.bin'
tar_p = f'{OUT_DIR}\\pgpt_651gb.tar'
with open(bin_p, 'wb') as f:
    f.write(raw_651)
with tarfile.open(tar_p, 'w', format=tarfile.USTAR_FORMAT) as tf:
    tf.add(bin_p, arcname='pgpt.img')

for pid, pname, flba, llba in parts_651:
    if pid >= 25:
        print(f"p{pid:02d} {pname:10s}: {flba:8d}..{llba:8d} ({(llba-flba+1)/2048.0:7.1f} MiB)")
print(f"Wrote {tar_p} ({len(raw_651)} B, pcrc=0x{pcrc_651:08x}, hcrc=0x{hcrc_651:08x})")
