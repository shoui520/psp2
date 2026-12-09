#!/usr/bin/env python3
"""CoolRISC-816 (CR816 / Xemics c816) relocatable linker.

Links .o816 JSON objects produced by tools/as816.py together with ROM
symbol tables, places code (.vectors/.text/.init/.fini) in 16K x 22-bit
instruction flash (49,152 bytes) and data sections in 16-bit data space,
resolves all relocations, and emits a padded 49,152-byte IF binary.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Dict, List, Optional, Set, Tuple


IF_WORDS = 16384
BLANK_WORD = 0x3FFFFF
CODE_ORDER = [".vectors", ".init", ".text", ".fini"]


def _load_rom_syms(paths: List[Path], extra_defs: List[str]) -> Dict[str, Tuple[str, int]]:
    syms: Dict[str, Tuple[str, int]] = {}
    for p in paths:
        for raw in p.read_text(encoding="utf-8").splitlines():
            line = raw.split("#", 1)[0].split(";", 1)[0].strip()
            if not line:
                continue
            parts = line.replace("=", " ").split()
            if len(parts) < 2:
                raise ValueError(f"{p}: malformed symbol line {raw!r}")
            name, addr_s = parts[0], parts[1]
            space = parts[2] if len(parts) >= 3 else "code"
            syms[name] = (space, int(addr_s, 0))
    for d in extra_defs:
        if "=" not in d:
            raise ValueError(f"--defsym requires NAME=ADDR, got {d!r}")
        name, addr_s = d.split("=", 1)
        syms[name.strip()] = ("code", int(addr_s.strip(), 0))
    return syms


def _select_needed_libs(primary_objs: List[Dict], lib_objs: List[Dict],
                        ext_syms: Dict[str, Tuple[str, int]]) -> List[Dict]:
    """Pull in library objects lazily until all undefined globals are satisfied."""
    defined: Set[str] = set(ext_syms)
    needed_refs: Set[str] = set()

    def scan(obj: Dict) -> None:
        for sname, sinfo in obj["symbols"].items():
            if sinfo.get("global"):
                defined.add(sname)
        for sname in obj.get("equs", {}):
            defined.add(sname)
        for sec in obj["sections"].values():
            for rel in sec.get("relocs", []):
                sym = rel["sym"]
                if sym not in obj["symbols"] and sym not in obj.get("equs", {}):
                    needed_refs.add(sym)

    for o in primary_objs:
        scan(o)

    lib_by_global: Dict[str, int] = {}
    for idx, lo in enumerate(lib_objs):
        for sname, sinfo in lo["symbols"].items():
            if sinfo.get("global") and sname not in lib_by_global:
                lib_by_global[sname] = idx

    chosen_idx: Set[int] = set()
    changed = True
    while changed:
        changed = False
        for sym in sorted(needed_refs - defined):
            if sym in lib_by_global:
                idx = lib_by_global[sym]
                if idx not in chosen_idx:
                    chosen_idx.add(idx)
                    scan(lib_objs[idx])
                    changed = True

    return [lib_objs[i] for i in sorted(chosen_idx)]


def _build_data_init_words(
    base_pc: int,
    blobs: List[Tuple[int, bytes]],
    zero_ranges: List[Tuple[int, int]],
    softcall: bool = True,
) -> List[int]:
    """Generate compact CR816 startup code to zero BSS and initialize RAM data sections.

    Clobbers %a, %i0, %i1; emits clean 1-byte / range zeroing followed by
    contiguous non-zero writes for initialized .page0_data/.data/.rodata.
    """
    words: List[int] = []

    def emit_mov_imm(reg: int, imm: int) -> None:
        words.append((0b001110 << 16) | (10 << 12) | (reg << 8) | ((imm & 0xFF) ^ 0xFF))

    for start, size in zero_ranges:
        if size <= 0:
            continue
        end = start + size
        if size <= 4:
            emit_mov_imm(1, start >> 8)    # i0h
            emit_mov_imm(0, start)         # i0l
            emit_mov_imm(15, 0)            # a = 0
            for _ in range(size):
                words.append((0b00001101 << 14) | (0 << 12) | (15 << 8) | 0x01)  # MOVE (%i0)+, %a
        else:
            emit_mov_imm(1, start >> 8)    # i0h
            emit_mov_imm(0, start)         # i0l
            emit_mov_imm(3, end >> 8)      # i1h
            emit_mov_imm(2, end)           # i1l
            # Match TI's exact memset loop pattern at 0x002b..0x0031:
            #   JUMP cmp_pc; loop: a=0; (%i0)+=a; cmp_pc: CMP i0h, i1h; JGT done; JLT loop; CMP i0l, i1l; JLT loop
            cmp_pc = base_pc + len(words) + 3
            loop_pc = base_pc + len(words) + 1
            done_pc = base_pc + len(words) + 8
            words.append((0b110 << 19) | (3 << 16) | (cmp_pc ^ 0xFFFF))        # JUMP cmp_pc
            emit_mov_imm(15, 0)                                                 # a = 0
            words.append((0b00001101 << 14) | (0 << 12) | (15 << 8) | 0x01)     # MOVE (%i0)+, %a
            words.append((0b00110 << 17) | (1 << 12) | (1 << 8) | (3 << 4) | 15)  # CMP %i0h, %i1h
            words.append((0b110 << 19) | (0 << 16) | (done_pc ^ 0xFFFF))        # JGT done_pc
            words.append((0b110 << 19) | (5 << 16) | (loop_pc ^ 0xFFFF))        # JLT loop_pc
            words.append((0b00110 << 17) | (1 << 12) | (0 << 8) | (2 << 4) | 15)  # CMP %i0l, %i1l
            words.append((0b110 << 19) | (5 << 16) | (loop_pc ^ 0xFFFF))        # JLT loop_pc

    for base, data in blobs:
        n = len(data)
        i = 0
        while i < n:
            if data[i] == 0:
                i += 1
                continue
            addr = base + i
            emit_mov_imm(1, addr >> 8)     # i0h
            emit_mov_imm(0, addr)          # i0l
            while i < n:
                if data[i] == 0:
                    z = 0
                    while i + z < n and data[i + z] == 0:
                        z += 1
                    if z >= 3:
                        break
                emit_mov_imm(15, data[i])  # a = data[i]
                words.append((0b00001101 << 14) | (0 << 12) | (15 << 8) | 0x01)  # MOVE (%i0)+, %a
                i += 1
    words.append(0x23FFFF if softcall else 0x3F3FFF)  # RETS or RET
    return words


def link_objects(
    obj_paths: List[Path],
    lib_paths: List[Path],
    rom_syms: Dict[str, Tuple[str, int]],
    code_base: int = 0x0000,
    page0_base: int = 0x0080,
    page0_end: int = 0x0100,
    data_base: int = 0x0100,
    ram_end: Optional[int] = None,
    rodata_base: Optional[int] = None,
    emit_data_init: bool = False,
    softcall: bool = True,
) -> Tuple[bytes, List[Tuple[str, str, int, str]], Dict[str, Tuple[int, int]]]:
    primary_objs = [json.loads(p.read_text(encoding="utf-8")) for p in obj_paths]
    lib_objs = [json.loads(p.read_text(encoding="utf-8")) for p in lib_paths]
    objs = primary_objs + _select_needed_libs(primary_objs, lib_objs, rom_syms)

    # 1. Assign addresses to every section piece across all objects
    placements: List[Dict[str, Tuple[str, int, int]]] = [{} for _ in objs]
    layout_summary: Dict[str, List[int]] = {}

    def record_summary(name: str, start: int, size: int) -> None:
        if name not in layout_summary:
            layout_summary[name] = [start, start + size]
        else:
            layout_summary[name][0] = min(layout_summary[name][0], start)
            layout_summary[name][1] = max(layout_summary[name][1], start + size)

    # Code space
    cur_code = code_base
    has_vectors = any(".vectors" in o["sections"] for o in objs)
    if has_vectors and code_base != 0:
        cur_code = 0x0000
    for sname in CODE_ORDER:
        for oi, o in enumerate(objs):
            if sname in o["sections"]:
                sec = o["sections"][sname]
                sz = sec["size"]
                placements[oi][sname] = ("code", cur_code, sz)
                record_summary(sname, cur_code, sz)
                cur_code += sz
    # Any non-standard code sections
    for oi, o in enumerate(objs):
        for sname, sec in o["sections"].items():
            if sec["space"] == "code" and sname not in CODE_ORDER:
                sz = sec["size"]
                placements[oi][sname] = ("code", cur_code, sz)
                record_summary(sname, cur_code, sz)
                cur_code += sz

    if cur_code > IF_WORDS:
        raise ValueError(f"code overflow: {cur_code} words > {IF_WORDS} max")

    # Page-0 data space (.page0_data, .page0_bss)
    cur_p0 = page0_base
    for sname in (".page0_data", ".page0_bss"):
        for oi, o in enumerate(objs):
            if sname in o["sections"]:
                sec = o["sections"][sname]
                sz = sec["size"]
                placements[oi][sname] = ("data", cur_p0, sz)
                record_summary(sname, cur_p0, sz)
                cur_p0 += sz
    if cur_p0 > page0_end:
        raise ValueError(f"page0 overflow: 0x{cur_p0:04x} > 0x{page0_end:04x}")

    # General data / BSS sections
    cur_data = data_base
    for sname in (".data", ".sdata", ".bss", ".sbss"):
        for oi, o in enumerate(objs):
            if sname in o["sections"]:
                sec = o["sections"][sname]
                sz = sec["size"]
                placements[oi][sname] = ("data", cur_data, sz)
                record_summary(sname, cur_data, sz)
                cur_data += sz

    # Catch any extra writable data sections
    for oi, o in enumerate(objs):
        for sname, sec in o["sections"].items():
            if sec["space"] == "data" and sname not in placements[oi] and sname != ".rodata":
                sz = sec["size"]
                placements[oi][sname] = ("data", cur_data, sz)
                record_summary(sname, cur_data, sz)
                cur_data += sz

    if ram_end is not None and cur_data > ram_end:
        raise ValueError(f"RAM data overflow: 0x{cur_data:04x} > 0x{ram_end:04x}")

    # .rodata (placed at explicit --rodata-base or immediately after data/bss)
    cur_ro = rodata_base if rodata_base is not None else cur_data
    for oi, o in enumerate(objs):
        if ".rodata" in o["sections"]:
            sec = o["sections"][".rodata"]
            sz = sec["size"]
            placements[oi][".rodata"] = ("data", cur_ro, sz)
            record_summary(".rodata", cur_ro, sz)
            cur_ro += sz

    # 2. Build global and per-object symbol tables
    global_syms: Dict[str, Tuple[str, int, str]] = {
        name: (space, addr, "<rom>") for name, (space, addr) in rom_syms.items()
    }
    local_syms: List[Dict[str, Tuple[str, int]]] = [{} for _ in objs]

    for oi, o in enumerate(objs):
        src_name = o.get("source", f"obj{oi}")
        for sname, sinfo in o["symbols"].items():
            sec_name = sinfo["section"]
            if sec_name not in placements[oi]:
                continue
            space, base, _ = placements[oi][sec_name]
            addr = base + sinfo["offset"]
            if sinfo.get("global"):
                if sname in global_syms:
                    prev_space, prev_addr, prev_src = global_syms[sname]
                    raise ValueError(
                        f"duplicate global symbol {sname!r}: {prev_src} (0x{prev_addr:04x}) "
                        f"and {src_name} (0x{addr:04x})"
                    )
                global_syms[sname] = (space, addr, src_name)
            else:
                local_syms[oi][sname] = (space, addr)
    for eqname, eqval in o.get("equs", {}).items():
            if eqname in global_syms:
                raise ValueError(f"duplicate global equ symbol {eqname!r}")
            global_syms[eqname] = ("abs", eqval, src_name)

    if emit_data_init and "_c816_init_data" not in global_syms:
        global_syms["_c816_init_data"] = ("code", cur_code, "<linker>")

    # 3. Emit sections and apply relocations
    if_words = [BLANK_WORD] * IF_WORDS
    rodata_blobs: List[Tuple[int, bytes]] = []
    data_blobs: List[Tuple[int, bytes]] = []
    zero_ranges: List[Tuple[int, int]] = []
    unresolved: List[str] = []

    def lookup_sym(oi: int, name: str) -> Optional[Tuple[str, int]]:
        if name in local_syms[oi]:
            return local_syms[oi][name]
        if name in global_syms:
            sp, addr, _ = global_syms[name]
            return (sp, addr)
        return None

    for oi, o in enumerate(objs):
        src_name = o.get("source", f"obj{oi}")
        for sname, sec in o["sections"].items():
            space, base, sz = placements[oi][sname]
            if space == "code":
                buf = list(sec["words"])
                for rel in sec.get("relocs", []):
                    res = lookup_sym(oi, rel["sym"])
                    if res is None:
                        unresolved.append(f"{src_name}:{sname}+0x{rel['offset']:04x} -> {rel['sym']}")
                        continue
                    tspace, taddr = res
                    val = taddr
                    if rel.get("invert_sym"):
                        val = (~val) & 0xFFFF
                    val = val * rel.get("scale", 1) + rel.get("addend", 0)
                    off = rel["offset"]
                    w = buf[off]
                    rtype = rel["type"]
                    vkind = rel.get("kind", "abs")
                    if rtype == "CODE16_INV":
                        if tspace not in ("code", "abs"):
                            raise ValueError(
                                f"{src_name}: CODE16_INV reloc target {rel['sym']!r} is in {tspace!r}"
                            )
                        val16 = val & 0xFFFF
                        buf[off] = (w & ~0xFFFF) | (val16 ^ 0xFFFF)
                    elif rtype in ("IMM8_INV_LO", "IMM8_INV_MID", "ADDR8_INV_LO"):
                        if vkind == "byte8_hi":
                            b = (val >> 8) & 0xFF
                        elif vkind == "byte8_lo":
                            b = val & 0xFF
                        else:
                            if rtype == "ADDR8_INV_LO":
                                if tspace not in ("data", "abs"):
                                    raise ValueError(
                                        f"{src_name}: ADDR8 reloc {rel['sym']!r} in {tspace!r}"
                                    )
                                if not (0 <= val <= 0xFF):
                                    raise ValueError(
                                        f"{src_name}: page-0 address overflow for {rel['sym']!r}: 0x{val:x}"
                                    )
                            b = val & 0xFF
                        if rtype == "IMM8_INV_MID":
                            buf[off] = (w & ~0xFF00) | ((b ^ 0xFF) << 8)
                        else:
                            buf[off] = (w & ~0xFF) | (b ^ 0xFF)
                    else:
                        raise ValueError(f"{src_name}: unexpected code reloc type {rtype}")
                for idx, w in enumerate(buf):
                    if_words[base + idx] = w & 0x3FFFFF
            elif not sec.get("nobits"):
                bbuf = bytearray.fromhex(sec["data_hex"])
                for rel in sec.get("relocs", []):
                    res = lookup_sym(oi, rel["sym"])
                    if res is None:
                        unresolved.append(f"{src_name}:{sname}+0x{rel['offset']:04x} -> {rel['sym']}")
                        continue
                    _, taddr = res
                    val = taddr
                    if rel.get("invert_sym"):
                        val = (~val) & 0xFFFF
                    val = val * rel.get("scale", 1) + rel.get("addend", 0)
                    off = rel["offset"]
                    rtype = rel["type"]
                    vkind = rel.get("kind", "abs")
                    if rtype == "DATA8":
                        if vkind == "byte8_hi":
                            bbuf[off] = (val >> 8) & 0xFF
                        elif vkind == "byte8_lo":
                            bbuf[off] = val & 0xFF
                        else:
                            bbuf[off] = val & 0xFF
                    elif rtype == "DATA16_BE":
                        bbuf[off] = (val >> 8) & 0xFF
                        bbuf[off + 1] = val & 0xFF
                    elif rtype == "DATA32_BE":
                        for bi in range(4):
                            bbuf[off + bi] = (val >> (24 - 8 * bi)) & 0xFF
                    else:
                        raise ValueError(f"{src_name}: unexpected data reloc type {rtype}")
                if sname == ".rodata":
                    rodata_blobs.append((base, bytes(bbuf)))
                else:
                    data_blobs.append((base, bytes(bbuf)))
            elif sec.get("nobits"):
                zero_ranges.append((base, sz))

    if unresolved:
        raise ValueError("unresolved symbols:\n  " + "\n  ".join(sorted(set(unresolved))))

    if emit_data_init:
        init_words = _build_data_init_words(
            cur_code, data_blobs + rodata_blobs, zero_ranges, softcall=softcall
        )
        if cur_code + len(init_words) > IF_WORDS:
            raise ValueError(
                f"code overflow with _c816_init_data: {cur_code + len(init_words)} > {IF_WORDS}"
            )
        for idx, w in enumerate(init_words):
            if_words[cur_code + idx] = w & 0x3FFFFF
        record_summary(".text_init", cur_code, len(init_words))
        cur_code += len(init_words)

    out_bytes = bytearray()
    for w in if_words:
        out_bytes.extend((w & 0x3FFFFF).to_bytes(3, "little"))

    sym_rows: List[Tuple[str, str, int, str]] = []
    for sname, (space, addr, src) in sorted(global_syms.items(), key=lambda kv: (kv[1][0], kv[1][1], kv[0])):
        sym_rows.append((space, sname, addr, src))

    sec_map = {k: (v[0], v[1] - v[0]) for k, v in layout_summary.items()}
    return bytes(out_bytes), sym_rows, sec_map


def main() -> int:
    ap = argparse.ArgumentParser(description="CoolRISC-816 relocatable linker")
    ap.add_argument("objects", nargs="+", type=Path, help="Input .o816 object files")
    ap.add_argument("-o", "--output", required=True, type=Path, help="Output 49152-byte IF binary")
    ap.add_argument("--lib", action="append", default=[], type=Path,
                    help="Library .o816 object linked only if referenced")
    ap.add_argument("--rom-syms", action="append", default=[], type=Path,
                    help="TSV/text file of external ROM symbols")
    ap.add_argument("--defsym", action="append", default=[],
                    help="Define external symbol NAME=ADDR")
    ap.add_argument("--symtab", type=Path, help="Write linked symbols TSV")
    ap.add_argument("--code-base", type=lambda s: int(s, 0), default=0x0000)
    ap.add_argument("--page0-base", type=lambda s: int(s, 0), default=0x0080)
    ap.add_argument("--page0-end", type=lambda s: int(s, 0), default=0x0100)
    ap.add_argument("--data-base", type=lambda s: int(s, 0), default=0x0100)
    ap.add_argument("--ram-end", type=lambda s: int(s, 0), default=None)
    ap.add_argument("--rodata-base", type=lambda s: int(s, 0), default=None)
    ap.add_argument("--emit-data-init", action="store_true",
                    help="Generate _c816_init_data code helper for BSS zeroing and initialized RAM/rodata")
    ap.add_argument("--no-softcall", action="store_true",
                    help="Use hardware RET instead of RETS in linker-generated stubs")
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()

    rom_syms = _load_rom_syms(args.rom_syms, args.defsym)
    if_bytes, sym_rows, sec_map = link_objects(
        args.objects,
        args.lib,
        rom_syms,
        code_base=args.code_base,
        page0_base=args.page0_base,
        page0_end=args.page0_end,
        data_base=args.data_base,
        ram_end=args.ram_end,
        rodata_base=args.rodata_base,
        emit_data_init=args.emit_data_init,
        softcall=not args.no_softcall,
    )
    args.output.write_bytes(if_bytes)
    if args.symtab:
        lines = ["space\taddr\tname\tsource"]
        for space, name, addr, src in sym_rows:
            lines.append(f"{space}\t0x{addr:04x}\t{name}\t{src}")
        args.symtab.write_text("\n".join(lines) + "\n", encoding="utf-8")

    if args.verbose:
        for sname, (start, size) in sorted(sec_map.items()):
            unit = "words" if sname in CODE_ORDER else "bytes"
            print(f"  {sname:<12s} start=0x{start:04x}  size={size} {unit}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
