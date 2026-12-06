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


def read_sleb128(buf, pos):
    result = 0
    shift = 0
    while True:
        b = buf[pos]
        pos += 1
        result |= (b & 0x7F) << shift
        shift += 7
        if (b & 0x80) == 0:
            if b & 0x40:
                result |= -(1 << shift)
            return result, pos


def unpack_aps2(blob):
    assert blob[:4] == b'APS2', f'Not APS2: {blob[:4]!r}'
    pos = 4
    num_relocs, pos = read_sleb128(blob, pos)
    r_offset, pos = read_sleb128(blob, pos)
    r_addend = 0
    out = bytearray()
    emitted = 0
    while emitted < num_relocs:
        group_size, pos = read_sleb128(blob, pos)
        group_flags, pos = read_sleb128(blob, pos)
        grouped_by_info = bool(group_flags & 1)
        grouped_by_delta = bool(group_flags & 2)
        grouped_by_addend = bool(group_flags & 4)
        has_addend = bool(group_flags & 8)

        group_delta = 0
        if grouped_by_delta:
            group_delta, pos = read_sleb128(blob, pos)
        group_info = 0
        if grouped_by_info:
            group_info, pos = read_sleb128(blob, pos)
        if has_addend and grouped_by_addend:
            delta_a, pos = read_sleb128(blob, pos)
            r_addend += delta_a

        for _ in range(group_size):
            if grouped_by_delta:
                r_offset += group_delta
            else:
                delta_o, pos = read_sleb128(blob, pos)
                r_offset += delta_o
            if grouped_by_info:
                r_info = group_info
            else:
                r_info, pos = read_sleb128(blob, pos)
            if has_addend and not grouped_by_addend:
                delta_a, pos = read_sleb128(blob, pos)
                r_addend += delta_a
            out += struct.pack('<II', r_offset & 0xFFFFFFFF, r_info & 0xFFFFFFFF)
            emitted += 1
    return bytes(out), num_relocs


def v2f(data, vaddr):
    e_phoff = struct.unpack_from('<I', data, 28)[0]
    e_phentsize, e_phnum = struct.unpack_from('<HH', data, 42)
    for i in range(e_phnum):
        p_type, p_off, p_va, _, p_fsz, p_msz, _, _ = struct.unpack_from(
            '<IIIIIIII', data, e_phoff + i * e_phentsize
        )
        if p_type == 1 and p_va <= vaddr < p_va + p_fsz:
            return p_off + (vaddr - p_va)
    raise RuntimeError(f'vaddr {hex(vaddr)} not mapped')


def fix_min_vaddr(data):
    e_phoff = struct.unpack_from('<I', data, 28)[0]
    e_phentsize, e_phnum = struct.unpack_from('<HH', data, 42)
    min_va = None
    note_idx = None
    for i in range(e_phnum):
        pt, _po, pv, _pp, _pf, _pm, _pfl, _pa = struct.unpack_from(
            '<IIIIIIII', data, e_phoff + i * e_phentsize
        )
        if pt == 1:
            min_va = pv if min_va is None else min(min_va, pv)
        elif pt == 4 and note_idx is None:
            note_idx = i
    if min_va and min_va != 0:
        if note_idx is None:
            raise RuntimeError(f'min_vaddr={hex(min_va)} != 0 and no PT_NOTE slot available')
        struct.pack_into(
            '<IIIIIIII',
            data,
            e_phoff + note_idx * e_phentsize,
            1,
            0x1000,
            0x0,
            0x0,
            0x1000,
            0x1000,
            4,
            0x1000,
        )
        return min_va
    return 0


def patch_so(src, dst):
    with open(src, 'rb') as f:
        orig = f.read()
    data = bytearray(orig)
    e_phoff = struct.unpack_from('<I', data, 28)[0]
    e_shoff = struct.unpack_from('<I', data, 32)[0]
    e_phentsize, e_phnum, e_shentsize, e_shnum = struct.unpack_from('<HHHH', data, 42)

    dynsym_fo = dynsym_sz = dynstr_fo = dynstr_sz = None
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        sh_type, _, _, sh_offset, sh_size, sh_link = struct.unpack_from('<IIIIII', data, off + 4)
        if sh_type == 11:
            dynsym_fo, dynsym_sz = sh_offset, sh_size
            str_hdr = e_shoff + sh_link * e_shentsize
            dynstr_fo = struct.unpack_from('<I', data, str_hdr + 16)[0]
            dynstr_sz = struct.unpack_from('<I', data, str_hdr + 20)[0]
            break

    dyn_off = dyn_sz = None
    last_load_idx = None
    max_va_end = 0
    max_fo_end = 0
    free_slot_idx = None
    for i in range(e_phnum):
        p_type, p_off, p_va, p_pa, p_fsz, p_msz, p_flags, p_align = struct.unpack_from(
            '<IIIIIIII', data, e_phoff + i * e_phentsize
        )
        if p_type == 2:
            dyn_off, dyn_sz = p_off, p_fsz
        if p_type == 1:
            if (p_va + p_msz) > max_va_end:
                max_va_end = p_va + p_msz
                last_load_idx = i
            if (p_off + p_fsz) > max_fo_end:
                max_fo_end = p_off + p_fsz
        elif p_type == 0x6474E551 and free_slot_idx is None:  # PT_GNU_STACK
            free_slot_idx = i
        elif p_type == 3 and free_slot_idx is None:  # PT_INTERP fallback
            free_slot_idx = i

    has_sysv_hash = False
    gnu_hash_idx = None
    aps_va = aps_sz = aps_va_idx = aps_sz_idx = None
    has_relent = False
    first_null_idx = None
    for j in range(0, dyn_sz, 8):
        tag, val = struct.unpack_from('<II', data, dyn_off + j)
        if tag == 4:
            has_sysv_hash = True
        elif tag == 0x6FFFFEF5:
            gnu_hash_idx = j
        elif tag == 0x6000000F:
            aps_va, aps_va_idx = val, j
        elif tag == 0x60000010:
            aps_sz, aps_sz_idx = val, j
        elif tag == 19:
            has_relent = True
        elif tag == 0 and first_null_idx is None:
            first_null_idx = j

    hash_bytes = b''
    if not has_sysv_hash:
        nsyms = dynsym_sz // 16
        nbucket = max(1, nsyms // 2)
        buckets = [0] * nbucket
        chains = [0] * nsyms
        strtab = orig[dynstr_fo : dynstr_fo + dynstr_sz]
        for idx in range(1, nsyms):
            st_name = struct.unpack_from('<I', orig, dynsym_fo + idx * 16)[0]
            end = strtab.find(b'\x00', st_name)
            h = elf_hash(strtab[st_name:end])
            b = h % nbucket
            chains[idx] = buckets[b]
            buckets[b] = idx
        hash_bytes = (
            struct.pack('<II', nbucket, nsyms)
            + struct.pack(f'<{nbucket}I', *buckets)
            + struct.pack(f'<{nsyms}I', *chains)
        )

    rel_bytes = b''
    num_relocs = 0
    if aps_va is not None:
        aps_fo = v2f(orig, aps_va)
        rel_bytes, num_relocs = unpack_aps2(orig[aps_fo : aps_fo + aps_sz])

    if not hash_bytes and not rel_bytes:
        fixed_va = fix_min_vaddr(data)
        os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
        with open(dst, 'wb') as f:
            f.write(data)
        print(f'{os.path.basename(src)}: unchanged (fixed_min_va={hex(fixed_va)})')
        return

    ph_pos = e_phoff + last_load_idx * e_phentsize
    p_type, p_off, p_va, p_pa, p_fsz, p_msz, p_flags, p_align = struct.unpack_from('<IIIIIIII', data, ph_pos)

    use_extra_load = (free_slot_idx is not None) and ((p_msz - p_fsz) > 0x1000)
    if use_extra_load:
        extra_start_fo = (max_fo_end + 0xFFF) & ~0xFFF
        extra_va_base = (max_va_end + 0xFFF) & ~0xFFF
        out = bytearray(orig[:max_fo_end])
        out += b'\x00' * (extra_start_fo - len(out))
    else:
        bss_start_fo = p_off + p_fsz
        bss_end_fo = p_off + p_msz
        extra_start_fo = (bss_end_fo + 0xFFF) & ~0xFFF
        out = bytearray(orig[:bss_start_fo])
        out += b'\x00' * (extra_start_fo - len(out))

    cur_fo = extra_start_fo
    if hash_bytes:
        hash_va = (extra_va_base + (cur_fo - extra_start_fo)) if use_extra_load else (p_va + (cur_fo - p_off))
        out += hash_bytes
        cur_fo = len(out)
        if gnu_hash_idx is not None:
            struct.pack_into('<II', out, dyn_off + gnu_hash_idx, 4, hash_va)
        elif first_null_idx is not None:
            struct.pack_into('<II', out, dyn_off + first_null_idx, 4, hash_va)
            first_null_idx += 8

    if rel_bytes:
        pad = ((cur_fo + 15) & ~15) - cur_fo
        out += b'\x00' * pad
        cur_fo = len(out)
        rel_va = (extra_va_base + (cur_fo - extra_start_fo)) if use_extra_load else (p_va + (cur_fo - p_off))
        out += rel_bytes
        cur_fo = len(out)
        struct.pack_into('<II', out, dyn_off + aps_va_idx, 17, rel_va)
        struct.pack_into('<II', out, dyn_off + aps_sz_idx, 18, len(rel_bytes))
        if not has_relent and first_null_idx is not None and (first_null_idx + 8) < dyn_sz:
            struct.pack_into('<II', out, dyn_off + first_null_idx, 19, 8)

    if use_extra_load:
        extra_sz = cur_fo - extra_start_fo
        slot_pos = e_phoff + free_slot_idx * e_phentsize
        struct.pack_into(
            '<IIIIIIII',
            out,
            slot_pos,
            1,
            extra_start_fo,
            extra_va_base,
            extra_va_base,
            extra_sz,
            extra_sz,
            4,
            0x1000,
        )
    else:
        new_fsz = cur_fo - p_off
        new_msz = new_fsz
        struct.pack_into('<IIIIIIII', out, ph_pos, p_type, p_off, p_va, p_pa, new_fsz, new_msz, p_flags, p_align)

    fixed_va = fix_min_vaddr(out)

    struct.pack_into('<I', out, 32, 0)
    struct.pack_into('<HH', out, 48, 0, 0)

    os.makedirs(os.path.dirname(os.path.abspath(dst)), exist_ok=True)
    with open(dst, 'wb') as f:
        f.write(out)
    print(
        f'{os.path.basename(src)}: bss_zeroed={p_msz - p_fsz:#x}, '
        f'hash={len(hash_bytes)}, relocs={num_relocs}, fixed_min_va={hex(fixed_va)}, new_size={len(out)}'
    )


def main():
    if len(sys.argv) != 3:
        raise SystemExit(f'Usage: {sys.argv[0]} <src_file_or_dir> <dst_file_or_dir>')
    src, dst = sys.argv[1], sys.argv[2]
    if os.path.isfile(src):
        patch_so(src, dst)
        return
    for dp, _, fns in os.walk(src):
        for fn in sorted(fns):
            sp = os.path.join(dp, fn)
            rel = os.path.relpath(sp, src)
            dp_out = os.path.join(dst, rel)
            with open(sp, 'rb') as f:
                magic = f.read(5)
            if len(magic) == 5 and magic[:4] == b'\x7fELF' and magic[4] == 1:
                patch_so(sp, dp_out)


if __name__ == '__main__':
    main()
