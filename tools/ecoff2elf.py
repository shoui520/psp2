#!/usr/bin/env python3
"""Convert a MIPS little-endian ECOFF relocatable object (.o) produced by
Sony NEWS-OS MIPS RISCompiler cc2.11 (-EL) into a standard ELF32_REL EM_MIPS
relocatable object for linking with GNU mipsel-unknown-elf-ld.

Supports MIPSEL-BE ECOFF (magic 0x0162: big-endian headers, little-endian code/data)
and MIPSEL-LE ECOFF (magic 0x0162 little-endian headers).
"""
import struct
import sys

# ECOFF section numbers for local relocations (r_extern == 0)
R_SN_NAME = {
    1: ".text",
    2: ".rdata",
    3: ".data",
    4: ".sdata",
    5: ".sbss",
    6: ".bss",
    7: ".init",
    8: ".lit8",
    9: ".lit4",
}

# ECOFF r_type -> ELF R_MIPS_*
ECOFF_TO_ELF_RELOC = {
    1: 1,  # R_REFHALF -> R_MIPS_16
    2: 2,  # R_REFWORD -> R_MIPS_32
    3: 4,  # R_JMPADDR -> R_MIPS_26
    4: 5,  # R_REFHI   -> R_MIPS_HI16
    5: 6,  # R_REFLO   -> R_MIPS_LO16
    6: 7,  # R_GPREL   -> R_MIPS_GPREL16
    7: 8,  # R_LITERAL -> R_MIPS_LITERAL
}

# ECOFF storage classes (sc*) -> section name
SC_TO_SCN = {
    1: ".text",
    2: ".data",
    3: ".bss",
    13: ".sdata",
    14: ".sbss",
    15: ".rdata",
    22: ".init",
}

# ELF constants
SHT_NULL = 0
SHT_PROGBITS = 1
SHT_SYMTAB = 2
SHT_STRTAB = 3
SHT_NOBITS = 8
SHT_REL = 9

SHF_WRITE = 1
SHF_ALLOC = 2
SHF_EXECINSTR = 4

STB_LOCAL = 0
STB_GLOBAL = 1
STT_NOTYPE = 0
STT_OBJECT = 1
STT_FUNC = 2
STT_SECTION = 3

SHN_UNDEF = 0
SHN_ABS = 0xFFF1
SHN_COMMON = 0xFFF2


def convert(in_path: str, out_path: str) -> None:
    data = open(in_path, "rb").read()
    magic_be = struct.unpack_from(">H", data, 0)[0]
    magic_le = struct.unpack_from("<H", data, 0)[0]
    if magic_be == 0x0162:
        eh = ">"
    elif magic_le == 0x0162:
        eh = "<"
    else:
        raise ValueError(f"{in_path}: unsupported ECOFF magic (be={magic_be:#x}, le={magic_le:#x})")

    _, nscns, _, symptr, _, opthdr, _ = struct.unpack_from(eh + "HHIIIHH", data, 0)

    # Parse ECOFF sections
    ecoff_scns = []
    scn_by_name = {}
    soff = 20 + opthdr
    for i in range(nscns):
        raw_name, pa, va, sz, ptr, rptr, lptr, nrel, nln, sfl = struct.unpack_from(
            eh + "8sIIIIIIHHI", data, soff + i * 40
        )
        name = raw_name.split(b"\x00", 1)[0].decode("ascii", "replace")
        is_nobits = name in (".bss", ".sbss") or (ptr == 0 and sz > 0)
        content = bytearray(data[ptr : ptr + sz]) if (ptr != 0 and sz > 0) else bytearray()
        rels = []
        for r in range(nrel):
            rv, rinfo = struct.unpack_from(eh + "II", data, rptr + r * 8)
            if eh == ">":
                symndx = (rinfo >> 8) & 0xFFFFFF
                rtype = (rinfo >> 1) & 0xF
                ext = rinfo & 1
            else:
                symndx = rinfo & 0xFFFFFF
                rtype = (rinfo >> 27) & 0xF
                ext = (rinfo >> 31) & 1
            rels.append((rv - va, symndx, rtype, ext))
        scn = {
            "name": name,
            "va": va,
            "sz": sz,
            "nobits": is_nobits,
            "data": content,
            "rels": rels,
        }
        ecoff_scns.append(scn)
        scn_by_name[name] = scn

    # Parse ECOFF external symbols from HDRR
    ext_syms = []
    if symptr != 0:
        hdrr = struct.unpack_from(eh + "HHIIIIIIIIIIIIIIIIIIIIIII", data, symptr)
        ss_ext_off = hdrr[18]
        iext_max = hdrr[23]
        ext_off = hdrr[24]
        for e in range(iext_max):
            _, iss, val, bits = struct.unpack_from(eh + "IIII", data, ext_off + e * 16)
            end = data.find(b"\x00", ss_ext_off + iss)
            nm = data[ss_ext_off + iss : end].decode("ascii", "replace")
            if eh == ">":
                st = (bits >> 26) & 0x3F
                sc = (bits >> 21) & 0x1F
            else:
                st = bits & 0x3F
                sc = (bits >> 6) & 0x1F
            ext_syms.append({"name": nm, "val": val, "st": st, "sc": sc})

    # Map ECOFF sections -> ELF sections (skip empty sections with no rels/refs unless standard)
    # Keep all non-empty ECOFF sections (and always keep any section referenced by symbols/relocs).
    elf_scns = []
    elf_scn_idx = {}
    for scn in ecoff_scns:
        elf_name = ".rodata" if scn["name"] == ".rdata" else scn["name"]
        flags = SHF_ALLOC
        align = 4
        if scn["name"] in (".text", ".init"):
            flags |= SHF_EXECINSTR
            align = 16
        elif scn["name"] in (".data", ".sdata", ".bss", ".sbss"):
            flags |= SHF_WRITE
            align = 4
        elif scn["name"] in (".lit8",):
            align = 8
        idx = len(elf_scns) + 1  # 0 is SHT_NULL
        elf_scn_idx[scn["name"]] = idx
        elf_scns.append({
            "orig_name": scn["name"],
            "name": elf_name,
            "type": SHT_NOBITS if scn["nobits"] else SHT_PROGBITS,
            "flags": flags,
            "align": align,
            "va": scn["va"],
            "sz": scn["sz"],
            "data": scn["data"],
            "ecoff_rels": scn["rels"],
        })

    # Build ELF symbol table:
    #   0: NULL
    #   1..N: STT_SECTION local symbols for each ELF data/code section
    #   N+1..: STB_GLOBAL symbols from ECOFF ext_syms
    strtab = bytearray(b"\x00")
    def add_str(s: str) -> int:
        if not s:
            return 0
        off = len(strtab)
        strtab.extend(s.encode("ascii") + b"\x00")
        return off

    syms = [(0, 0, 0, 0, 0, 0)]  # (name_off, value, size, info, other, shndx)
    scn_sym_idx = {}
    for idx, es in enumerate(elf_scns, start=1):
        scn_sym_idx[es["orig_name"]] = len(syms)
        syms.append((0, 0, 0, (STB_LOCAL << 4) | STT_SECTION, 0, idx))

    ref_ext = set()
    for es in elf_scns:
        for _, symndx, rtype, ext in es["ecoff_rels"]:
            if rtype != 0 and ext == 1:
                ref_ext.add(symndx)

    first_global = len(syms)
    ext_to_elf_sym = {}
    for e_i, sym in enumerate(ext_syms):
        sc = sym["sc"]
        st = sym["st"]
        val = sym["val"]
        if sc == 0 and e_i not in ref_ext:
            # ECOFF puts unreferenced scNil / stStaticProc entries in ext_syms
            # for forward-declared static functions; omit them from ELF .symtab.
            continue
        if sc in (6, 21):  # scUndefined, scSUndefined
            shndx = SHN_UNDEF
            sval = 0
            stt = STT_NOTYPE
        elif sc in (17, 18):  # scCommon, scSCommon
            shndx = SHN_COMMON
            sval = 1 if val == 1 else (2 if val == 2 else 4)  # natural alignment for SHN_COMMON
            stt = STT_OBJECT
        elif sc == 5:  # scAbs
            shndx = SHN_ABS
            sval = val
            stt = STT_NOTYPE
        elif sc in SC_TO_SCN and SC_TO_SCN[sc] in elf_scn_idx:
            sname = SC_TO_SCN[sc]
            shndx = elf_scn_idx[sname]
            sval = val - scn_by_name[sname]["va"]
            stt = STT_FUNC if st == 6 else STT_OBJECT
        else:
            shndx = SHN_UNDEF
            sval = 0
            stt = STT_NOTYPE
        ssize = val if shndx == SHN_COMMON else 0
        ext_to_elf_sym[e_i] = len(syms)
        syms.append((add_str(sym["name"]), sval & 0xFFFFFFFF, ssize, (STB_GLOBAL << 4) | stt, 0, shndx))

    # Convert relocations and adjust in-place addends for local section-relative relocs
    rel_sections = []
    for s_idx, es in enumerate(elf_scns, start=1):
        erels = es["ecoff_rels"]
        if not erels:
            continue
        buf = es["data"]
        elf_rel_bytes = bytearray()

        # Pre-scan to adjust local section addends cleanly.
        # For paired R_REFHI (4) + R_REFLO (5) with ext==0, MIPS ECOFF puts the
        # full 32-bit target (va + offset) split across the hi16 and lo16 instructions!
        # Wait: multiple R_REFLO may share one R_REFHI (or vice versa), so adjust
        # HI16 using the paired LO16's signed immediate!
        pending_hi = []  # list of (off, symndx, orig_hi_imm)
        # First pass: pair each local R_REFHI with its following R_REFLO (same symndx)
        hi_adjust = {}
        lo_adjust = {}
        for r_i, (roff, symndx, rtype, ext) in enumerate(erels):
            if ext != 0:
                continue
            sname = R_SN_NAME.get(symndx)
            if not sname or sname not in scn_by_name:
                continue
            base_va = scn_by_name[sname]["va"]
            if base_va == 0:
                continue
            if rtype == 2:  # R_REFWORD
                w = struct.unpack_from("<I", buf, roff)[0]
                struct.pack_into("<I", buf, roff, (w - base_va) & 0xFFFFFFFF)
            elif rtype == 3:  # R_JMPADDR
                w = struct.unpack_from("<I", buf, roff)[0]
                tgt = (w & 0x03FFFFFF) << 2
                new_tgt = (tgt - base_va) & 0x0FFFFFFC
                struct.pack_into("<I", buf, roff, (w & 0xFC000000) | (new_tgt >> 2))
            elif rtype == 4:  # R_REFHI
                pending_hi.append((roff, symndx, base_va))
            elif rtype == 5:  # R_REFLO
                w_lo = struct.unpack_from("<I", buf, roff)[0]
                lo_s = struct.unpack("<h", struct.pack("<H", w_lo & 0xFFFF))[0]
                # Find matching pending HI16s for same symndx
                matched = [x for x in pending_hi if x[1] == symndx]
                pending_hi = [x for x in pending_hi if x[1] != symndx]
                if matched:
                    # Use first hi to compute full 32-bit addend, adjust both hi and lo
                    for hi_off, _, bva in matched:
                        w_hi = struct.unpack_from("<I", buf, hi_off)[0]
                        hi_u = w_hi & 0xFFFF
                        full = ((hi_u << 16) + lo_s) - bva
                        new_lo = full & 0xFFFF
                        new_hi = ((full + 0x8000) >> 16) & 0xFFFF
                        struct.pack_into("<I", buf, hi_off, (w_hi & 0xFFFF0000) | new_hi)
                    full = (((struct.unpack_from("<I", buf, matched[0][0])[0] & 0xFFFF) << 16))
                    # Recompute exact new_lo from original hi_u + lo_s - base_va
                    new_lo = (lo_s - base_va) & 0xFFFF
                    struct.pack_into("<I", buf, roff, (w_lo & 0xFFFF0000) | new_lo)
                else:
                    # Standalone LO16 (paired with an earlier already-adjusted HI16):
                    # low 16 bits only depend on (lo_s - base_va) & 0xFFFF!
                    new_lo = (lo_s - base_va) & 0xFFFF
                    struct.pack_into("<I", buf, roff, (w_lo & 0xFFFF0000) | new_lo)

        for roff, symndx, rtype, ext in erels:
            if rtype == 0:
                continue
            elf_rtype = ECOFF_TO_ELF_RELOC.get(rtype)
            if elf_rtype is None:
                raise ValueError(f"{in_path}: unsupported ECOFF reloc type {rtype}")
            if ext == 1:
                elf_sym = ext_to_elf_sym[symndx]
            else:
                sname = R_SN_NAME.get(symndx)
                if not sname or sname not in scn_sym_idx:
                    raise ValueError(f"{in_path}: reloc references missing local section {symndx}")
                elf_sym = scn_sym_idx[sname]
            r_info = (elf_sym << 8) | (elf_rtype & 0xFF)
            elf_rel_bytes.extend(struct.pack("<II", roff, r_info))

        if elf_rel_bytes:
            rel_sections.append((s_idx, ".rel" + es["name"], elf_rel_bytes))

    # Build .shstrtab, .symtab, .strtab, and assemble ELF32 little-endian MIPS-I file
    shstrtab = bytearray(b"\x00")
    def add_shstr(s: str) -> int:
        off = len(shstrtab)
        shstrtab.extend(s.encode("ascii") + b"\x00")
        return off

    symtab_bytes = bytearray()
    for name_off, sval, ssize, sinfo, sother, shndx in syms:
        symtab_bytes.extend(struct.pack("<IIIBBH", name_off, sval, ssize, sinfo, sother, shndx))

    # Section layout:
    # 0: NULL
    # 1..M: elf_scns
    # M+1..M+R: rel_sections
    # M+R+1: .symtab
    # M+R+2: .strtab
    # M+R+3: .shstrtab
    symtab_idx = 1 + len(elf_scns) + len(rel_sections)
    strtab_idx = symtab_idx + 1
    shstrtab_idx = strtab_idx + 1
    total_shdrs = shstrtab_idx + 1

    # Lay out file contents after 52-byte ELF header
    out = bytearray(52)
    shdrs = [struct.pack("<IIIIIIIIII", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)]

    def append_blob(blob: bytes, align: int) -> int:
        if align > 1:
            pad = (-len(out)) % align
            out.extend(b"\x00" * pad)
        off = len(out)
        out.extend(blob)
        return off

    for es in elf_scns:
        nm_off = add_shstr(es["name"])
        if es["type"] == SHT_NOBITS:
            foff = len(out)
            fsz = es["sz"]
        else:
            foff = append_blob(es["data"], es["align"])
            fsz = len(es["data"])
        shdrs.append(struct.pack(
            "<IIIIIIIIII",
            nm_off, es["type"], es["flags"], 0, foff, fsz, 0, 0, es["align"], 0
        ))

    for target_idx, rname, rbytes in rel_sections:
        nm_off = add_shstr(rname)
        foff = append_blob(rbytes, 4)
        shdrs.append(struct.pack(
            "<IIIIIIIIII",
            nm_off, SHT_REL, 0, 0, foff, len(rbytes), symtab_idx, target_idx, 4, 8
        ))

    sym_nm = add_shstr(".symtab")
    sym_foff = append_blob(symtab_bytes, 4)
    shdrs.append(struct.pack(
        "<IIIIIIIIII",
        sym_nm, SHT_SYMTAB, 0, 0, sym_foff, len(symtab_bytes), strtab_idx, first_global, 4, 16
    ))

    str_nm = add_shstr(".strtab")
    str_foff = append_blob(strtab, 1)
    shdrs.append(struct.pack(
        "<IIIIIIIIII",
        str_nm, SHT_STRTAB, 0, 0, str_foff, len(strtab), 0, 0, 1, 0
    ))

    shstr_nm = add_shstr(".shstrtab")
    shstr_foff = append_blob(shstrtab, 1)
    shdrs.append(struct.pack(
        "<IIIIIIIIII",
        shstr_nm, SHT_STRTAB, 0, 0, shstr_foff, len(shstrtab), 0, 0, 1, 0
    ))

    shoff = append_blob(b"".join(shdrs), 4)

    # ELF32 header: MIPS-I (EF_MIPS_ARCH_1 | EF_MIPS_NOREORDER = 0x00000001 | EF_MIPS_ABI_O32 = 0x1000)
    e_ident = b"\x7fELF\x01\x01\x01" + b"\x00" * 9
    ehdr = struct.pack(
        "<16sHHIIIIIHHHHHH",
        e_ident,
        1,              # ET_REL
        8,              # EM_MIPS
        1,              # EV_CURRENT
        0,              # e_entry
        0,              # e_phoff
        shoff,          # e_shoff
        0x00001001,     # EF_MIPS_NOREORDER | EF_MIPS_ABI_O32 (MIPS-I)
        52,             # e_ehsize
        0, 0,           # e_phentsize, e_phnum
        40,             # e_shentsize
        total_shdrs,    # e_shnum
        shstrtab_idx,   # e_shstrndx
    )
    out[:52] = ehdr
    with open(out_path, "wb") as f:
        f.write(out)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.stderr.write("Usage: ecoff2elf.py <in.ecoff.o> <out.elf.o>\n")
        sys.exit(1)
    convert(sys.argv[1], sys.argv[2])
