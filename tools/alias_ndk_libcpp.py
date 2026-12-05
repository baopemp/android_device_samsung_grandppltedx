#!/usr/bin/env python3
import os
import struct
import sys


def elf_hash(name_bytes):
    h = 0
    for b in name_bytes:
        h = ((h << 4) + b) & 0xFFFFFFFF
        g = h & 0xF0000000
        if g:
            h ^= (g >> 24)
        h &= ~g & 0xFFFFFFFF
    return h


def add_std1_aliases(src, dst):
    with open(src, 'rb') as f:
        orig = f.read()
    e_phoff = struct.unpack_from('<I', orig, 28)[0]
    e_shoff = struct.unpack_from('<I', orig, 32)[0]
    e_phentsize, e_phnum, e_shentsize, e_shnum = struct.unpack_from('<HHHH', orig, 42)

    dynsym_fo = dynsym_sz = dynstr_fo = dynstr_sz = None
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        sh_type, _, _, sh_offset, sh_size, sh_link = struct.unpack_from('<IIIIII', orig, off + 4)
        if sh_type == 11:
            dynsym_fo, dynsym_sz = sh_offset, sh_size
            sh_str = e_shoff + sh_link * e_shentsize
            dynstr_fo = struct.unpack_from('<I', orig, sh_str + 16)[0]
            dynstr_sz = struct.unpack_from('<I', orig, sh_str + 20)[0]
            break

    dyn_off = dyn_sz = None
    last_load_idx = None
    max_va_end = 0
    for i in range(e_phnum):
        pt, po, pv, pp, pf, pm, pfl, pa = struct.unpack_from('<IIIIIIII', orig, e_phoff + i * e_phentsize)
        if pt == 2:
            dyn_off, dyn_sz = po, pf
        if pt == 1 and (pv + pm) > max_va_end:
            max_va_end = pv + pm
            last_load_idx = i

    old_dynsym = bytearray(orig[dynsym_fo : dynsym_fo + dynsym_sz])
    old_dynstr = bytearray(orig[dynstr_fo : dynstr_fo + dynstr_sz])
    nsyms_orig = dynsym_sz // 16

    added = 0
    for idx in range(1, nsyms_orig):
        st_name, st_value, st_size, st_info, st_other, st_shndx = struct.unpack_from('<IIIBBH', old_dynsym, idx * 16)
        if st_shndx == 0:
            continue
        end = old_dynstr.find(b'\x00', st_name)
        name = old_dynstr[st_name:end]
        if b'6__ndk1' in name:
            alias_name = name.replace(b'6__ndk1', b'3__1')
            new_str_off = len(old_dynstr)
            old_dynstr += alias_name + b'\x00'
            old_dynsym += struct.pack('<IIIBBH', new_str_off, st_value, st_size, st_info, st_other, st_shndx)
            added += 1

    nsyms_new = len(old_dynsym) // 16
    nbucket = max(1, nsyms_new // 2)
    buckets = [0] * nbucket
    chains = [0] * nsyms_new
    for idx in range(1, nsyms_new):
        st_name = struct.unpack_from('<I', old_dynsym, idx * 16)[0]
        end = old_dynstr.find(b'\x00', st_name)
        h = elf_hash(old_dynstr[st_name:end])
        b = h % nbucket
        chains[idx] = buckets[b]
        buckets[b] = idx
    new_hash = (
        struct.pack('<II', nbucket, nsyms_new)
        + struct.pack(f'<{nbucket}I', *buckets)
        + struct.pack(f'<{nsyms_new}I', *chains)
    )

    ph_pos = e_phoff + last_load_idx * e_phentsize
    pt, po, pv, pp, pf, pm, pfl, pa = struct.unpack_from('<IIIIIIII', orig, ph_pos)
    bss_start_fo = po + pf
    bss_end_fo = po + pm
    extra_start_fo = (bss_end_fo + 0xFFF) & ~0xFFF

    out = bytearray(orig[:bss_start_fo])
    out += b'\x00' * (extra_start_fo - len(out))

    sym_fo = len(out)
    sym_va = pv + (sym_fo - po)
    out += old_dynsym

    pad = ((len(out) + 15) & ~15) - len(out)
    out += b'\x00' * pad
    str_fo = len(out)
    str_va = pv + (str_fo - po)
    out += old_dynstr

    pad = ((len(out) + 15) & ~15) - len(out)
    out += b'\x00' * pad
    hash_fo = len(out)
    hash_va = pv + (hash_fo - po)
    out += new_hash

    new_fsz = len(out) - po
    struct.pack_into('<IIIIIIII', out, ph_pos, pt, po, pv, pp, new_fsz, new_fsz, pfl, pa)

    for j in range(0, dyn_sz, 8):
        tag, val = struct.unpack_from('<II', out, dyn_off + j)
        if tag == 4:
            struct.pack_into('<II', out, dyn_off + j, 4, hash_va)
        elif tag == 5:
            struct.pack_into('<II', out, dyn_off + j, 5, str_va)
        elif tag == 6:
            struct.pack_into('<II', out, dyn_off + j, 6, sym_va)
        elif tag == 10:
            struct.pack_into('<II', out, dyn_off + j, 10, len(old_dynstr))

    struct.pack_into('<I', out, 32, 0)
    struct.pack_into('<HH', out, 48, 0, 0)

    os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
    with open(dst, 'wb') as f:
        f.write(out)
    print(f'Added {added} std::__1 aliases (total syms {nsyms_orig} -> {nsyms_new}), size {len(out)}')


def main():
    if len(sys.argv) != 3:
        raise SystemExit(f'Usage: {sys.argv[0]} <src_libcpp_shared.so> <dst_libc++.so>')
    add_std1_aliases(sys.argv[1], sys.argv[2])


if __name__ == '__main__':
    main()
