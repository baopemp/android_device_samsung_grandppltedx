import struct, sys
def patch(src, dst):
    d = bytearray(open(src, 'rb').read())
    assert d[:4] == b'\x7fELF' and d[4] == 1 and d[5] == 1
    e_shnum = struct.unpack_from('<H', d, 48)[0]
    e_shstrndx = struct.unpack_from('<H', d, 50)[0]
    if e_shnum > 0 and e_shstrndx < e_shnum:
        open(dst, 'wb').write(d)
        return False
    e_phoff = struct.unpack_from('<I', d, 28)[0]
    e_phentsize, e_phnum = struct.unpack_from('<HH', d, 42)
    dyn_off = dyn_va = dyn_sz = 0
    for i in range(e_phnum):
        p_type, p_off, p_va, p_pa, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from('<8I', d, e_phoff + i * e_phentsize)
        if p_type == 2:
            dyn_off, dyn_va, dyn_sz = p_off, p_va, p_filesz
    dt = {}
    for off in range(dyn_off, dyn_off + dyn_sz, 8):
        tag, val = struct.unpack_from('<II', d, off)
        if tag == 0: break
        dt[tag] = val
    def va_to_off(va):
        for i in range(e_phnum):
            p_type, p_off, p_va, p_pa, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from('<8I', d, e_phoff + i * e_phentsize)
            if p_type == 1 and p_va <= va < p_va + p_filesz:
                return p_off + (va - p_va)
        return 0
    strtab_off, strtab_sz = va_to_off(dt[5]), dt[10]
    symtab_off, symsz = va_to_off(dt[6]), dt.get(11, 16)
    shstrtab = b'\x00.dynamic\x00.dynstr\x00.dynsym\x00.shstrtab\x00'
    while len(d) % 4: d.append(0)
    shstr_off = len(d); d.extend(shstrtab)
    while len(d) % 4: d.append(0)
    sh_off = len(d)
    sh = bytearray()
    sh.extend(struct.pack('<10I', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0))
    sh.extend(struct.pack('<10I', 1, 6, 3, dyn_va, dyn_off, dyn_sz, 2, 0, 4, 8))
    sh.extend(struct.pack('<10I', 10, 3, 2, dt[5], strtab_off, strtab_sz, 0, 0, 1, 0))
    sh.extend(struct.pack('<10I', 18, 11, 2, dt[6], symtab_off, max(symsz, (strtab_off - symtab_off) if strtab_off > symtab_off else 16), 2, 1, 4, symsz))
    sh.extend(struct.pack('<10I', 26, 3, 0, 0, shstr_off, len(shstrtab), 0, 0, 1, 0))
    d.extend(sh)
    struct.pack_into('<I', d, 32, sh_off)
    struct.pack_into('<HHH', d, 46, 40, 5, 4)
    open(dst, 'wb').write(d)
    return True
print(patch(sys.argv[1], sys.argv[2]))
