#!/usr/bin/env python3
"""Patch GCC 4.5.4 gcc/config/mep/intrinsics.md for IVC2 VLIW scheduling.

CGEN marks most IVC2 instructions VOLATILE because its descriptions omit the
control registers each instruction reads (accumulators, CSAR0/1, CC, overflow
and permute registers). GCC lowers VOLATILE to unspec_volatile, turning every
IVC2 intrinsic into a full scheduling barrier.

This self-contained patcher embeds the IVC2 control-register read/write
resource map directly (no external PDF manual or pdftotext required), adds the
explicit control-register dependencies, and lowers register-only intrinsics
from unspec_volatile to plain unspec so GCC can bundle them.

Usage: mep-ivc2-sched.py <in-intrinsics.md> <out-intrinsics.md>
"""
import re
import sys

FIRST_CCR = 80

# (ccr_reads, ccr_writes) -> IVC2 instruction mnemonics
RESOURCE_GROUPS = [
    ([], [0],
     "cpmovtocsar0"),
    ([], [15],
     "cpmovtocsar1"),
    ([4], [4],
     "cpsla3.w"),
    ([6, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31], [6, 16, 17, 18, 19, 20, 21, 22, 23],
     "cpacsuma0"),
    ([7, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31], [7, 24, 25, 26, 27, 28, 29, 30, 31],
     "cpacsuma1"),
    ([16, 17, 18, 19, 20, 21, 22, 23], [24, 25, 26, 27, 28, 29, 30, 31],
     "cpaccpa1"),
    ([16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31], [16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31],
     "cpacswp"),
    ([24, 25, 26, 27, 28, 29, 30, 31], [16, 17, 18, 19, 20, 21, 22, 23],
     "cpaccpa0"),
    ([0], [],
     "cpfsftbs0 cpmovfrcsar0"),
    ([15], [],
     "cpfsftbs1 cpmovfrcsar1"),
    ([1], [],
     "cpccadd.b cpmovfrcc cpsel"),
    ([0], [16, 17, 18, 19, 20, 21, 22, 23],
     "cpfsftba0s0.b cpfsftba0s0u.b cpfsftbla0s0.h cpfsftbua0s0.h"),
    ([0], [24, 25, 26, 27, 28, 29, 30, 31],
     "cpfmulia1s0.b cpfmulia1s0u.b cpfmulila1s0.h cpfmuliua1s0.h"),
    ([0, 6, 16, 17, 18, 19, 20, 21, 22, 23], [6, 16, 17, 18, 19, 20, 21, 22, 23],
     "cpfaca0s0.b cpfaca0s0u.b cpfacla0s0.h cpfacua0s0.h"),
    ([0, 7, 24, 25, 26, 27, 28, 29, 30, 31], [7, 24, 25, 26, 27, 28, 29, 30, 31],
     "cpfmadia1s0.b cpfmadia1s0u.b cpfmadila1s0.h cpfmadiua1s0.h"),
    ([6, 15, 16, 17, 18, 19, 20, 21, 22, 23], [6, 16, 17, 18, 19, 20, 21, 22, 23],
     "cpfaca0s1.b cpfaca0s1u.b cpfacla0s1.h cpfacua0s1.h"),
    ([7], [7, 24, 25, 26, 27, 28, 29, 30, 31],
     "cpmulslla1.h cpmulslla1.w cpmulslua1.h cpmulslua1.w"),
    ([7, 15, 24, 25, 26, 27, 28, 29, 30, 31], [7, 24, 25, 26, 27, 28, 29, 30, 31],
     "cpfmadia1s1.b cpfmadia1s1u.b cpfmadila1s1.h cpfmadiua1s1.h"),
    ([15], [16, 17, 18, 19, 20, 21, 22, 23],
     "cpfsftba0s1.b cpfsftba0s1u.b cpfsftbla0s1.h cpfsftbua0s1.h"),
    ([15], [24, 25, 26, 27, 28, 29, 30, 31],
     "cpfmulia1s1.b cpfmulia1s1u.b cpfmulila1s1.h cpfmuliua1s1.h"),
    ([24, 25, 26, 27, 28, 29, 30, 31], [7, 24, 25, 26, 27, 28, 29, 30, 31],
     "cpmadla1u.w cpmadua1u.w cpmsbla1u.w cpmsbua1u.w"),
    ([16, 17, 18, 19, 20, 21, 22, 23], [16, 17, 18, 19, 20, 21, 22, 23],
     "cpslla0 cpsllia0 cpsraa0 cpsraia0 cpsrla0 cpsrlia0"),
    ([24, 25, 26, 27, 28, 29, 30, 31], [24, 25, 26, 27, 28, 29, 30, 31],
     "cpslla1 cpsllia1 cpsraa1 cpsraia1 cpsrla1 cpsrlia1"),
    ([4, 5], [4, 5],
     "cpsadd3.h cpsadd3.w cpsla3.h cpslai3.h cpslai3.w cpssub3.h cpssub3.w"),
    ([6, 16, 17, 18, 19, 20, 21, 22, 23], [6, 16, 17, 18, 19, 20, 21, 22, 23],
     "cpaddaca0.b cpaddaca0u.b cpaddacla0.h cpaddacua0.h cpsada0.b cpsada0u.b cpsadla0.h "
     "cpsadua0.h cpsubaca0.b cpsubaca0u.b cpsubacla0.h cpsubacua0.h"),
    ([], [16, 17, 18, 19, 20, 21, 22, 23],
     "cpabsa0.b cpabsa0u.b cpabsla0.h cpabsua0.h cpadda0.b cpadda0u.b cpaddla0.h cpaddua0.h "
     "cpseta0.h cpsetla0.w cpsetua0.w cpsuba0.b cpsuba0u.b cpsubla0.h cpsubua0.h"),
    ([16, 17, 18, 19, 20, 21, 22, 23], [],
     "cpmova0.b cpmovhla0.w cpmovhua0.w cpmovla0.h cpmovlla0.w cpmovlua0.w cpmovua0.h "
     "cpmovula0.w cpmovuua0.w cppacka0.b cppacka0u.b cppackla0.h cppackla0.w cppackua0.h "
     "cppackua0.w"),
    ([24, 25, 26, 27, 28, 29, 30, 31], [],
     "cpmova1.b cpmovhla1.w cpmovhua1.w cpmovla1.h cpmovlla1.w cpmovlua1.w cpmovua1.h "
     "cpmovula1.w cpmovuua1.w cppacka1.b cppacka1u.b cppackla1.h cppackla1.w cppackua1.h "
     "cppackua1.w"),
    ([], [1],
     "cpcmpeq.b cpcmpeq.h cpcmpeq.w cpcmpeqz.b cpcmpge.b cpcmpge.h cpcmpge.w cpcmpgeu.b "
     "cpcmpgeu.w cpcmpgt.b cpcmpgt.h cpcmpgt.w cpcmpgtu.b cpcmpgtu.w cpcmpne.b cpcmpne.h "
     "cpcmpne.w cpmovtocc"),
    ([1], [1],
     "cpacmpeq.b cpacmpeq.h cpacmpeq.w cpacmpge.b cpacmpge.h cpacmpge.w cpacmpgeu.b "
     "cpacmpgeu.w cpacmpgt.b cpacmpgt.h cpacmpgt.w cpacmpgtu.b cpacmpgtu.w cpacmpne.b "
     "cpacmpne.h cpacmpne.w cpocmpeq.b cpocmpeq.h cpocmpeq.w cpocmpge.b cpocmpge.h "
     "cpocmpge.w cpocmpgeu.b cpocmpgeu.w cpocmpgt.b cpocmpgt.h cpocmpgt.w cpocmpgtu.b "
     "cpocmpgtu.w cpocmpne.b cpocmpne.h cpocmpne.w"),
    ([], [24, 25, 26, 27, 28, 29, 30, 31],
     "cpabsa1.b cpabsa1u.b cpabsla1.h cpabsua1.h cpadda1.b cpadda1u.b cpaddla1.h cpaddua1.h "
     "cpamulia1.b cpamulia1u.b cpamulila1.h cpamuliua1.h cpfmulia1.b cpfmulia1u.b "
     "cpfmulila1.h cpfmuliua1.h cpmula1.b cpmula1u.b cpmulla1.h cpmulla1.w cpmulla1u.w "
     "cpmulua1.h cpmulua1.w cpmulua1u.w cpseta1.h cpsetla1.w cpsetua1.w cpssqa1.b "
     "cpssqa1u.b cpsuba1.b cpsuba1u.b cpsubla1.h cpsubua1.h"),
    ([7, 24, 25, 26, 27, 28, 29, 30, 31], [7, 24, 25, 26, 27, 28, 29, 30, 31],
     "cpaddaca1.b cpaddaca1u.b cpaddacla1.h cpaddacua1.h cpamadia1.b cpamadia1u.b "
     "cpamadila1.h cpamadiua1.h cpfmadia1.b cpfmadia1u.b cpfmadila1.h cpfmadiua1.h "
     "cpmada1.b cpmada1u.b cpmadla1.h cpmadla1.w cpmadua1.h cpmadua1.w cpmsbla1.h "
     "cpmsbla1.w cpmsbua1.h cpmsbua1.w cpsada1.b cpsada1u.b cpsadla1.h cpsadua1.h "
     "cpsmadla1.h cpsmadla1.w cpsmadslla1.h cpsmadslla1.w cpsmadslua1.h cpsmadslua1.w "
     "cpsmadua1.h cpsmadua1.w cpsmsbla1.h cpsmsbla1.w cpsmsbslla1.h cpsmsbslla1.w "
     "cpsmsbslua1.h cpsmsbslua1.w cpsmsbua1.h cpsmsbua1.w cpssda1.b cpssda1u.b cpsubaca1.b "
     "cpsubaca1u.b cpsubacla1.h cpsubacua1.h"),
]

def build_map():
    out = {}
    for reads, writes, names in RESOURCE_GROUPS:
        rset, wset = set(reads), set(writes)
        for name in names.split():
            out[name] = (rset, wset)
    return out


def duplicate(vector):
    return re.sub(r'\(match_operand:\w+ (\d+) "[^"]*" "[^"]*"\)', r'(match_dup \1)', vector)


def patch_block(block, rmap):
    m = re.search(r'^  "([a-z0-9.]+)', block, re.M)
    if 'unspec_volatile' not in block or not m:
        return block
    entry = rmap.get(m.group(1))
    if not entry:
        return block
    reads, writes = entry
    sets = {int(r) - FIRST_CCR for r in re.findall(r'\(set \(reg:SI (\d+)\)', block)}
    uses = ''.join('\n          (reg:SI %d)' % (FIRST_CCR + r) for r in sorted(reads))
    missing = sorted(writes - sets)
    bare = re.search(r'\[\(unspec_volatile \[(.*?)\] (\d+)\)\]', block, re.S)
    if bare:
        if not missing:
            return block
        vector = bare.group(1).rstrip() + uses
        block = block.replace(bare.group(0), '[' + '\n   '.join(
            '(set (reg:SI %d)\n        (unspec:SI [%s\n        ] %s))' % (
                FIRST_CCR + r, vector if i == 0 else duplicate(vector), bare.group(2))
            for i, r in enumerate(missing)) + ']')
    else:
        block = re.sub(
            r'(unspec_volatile:(\w+) \[)(\s*\(const_int 0\))?',
            lambda u: u.group(1) + (uses if uses else (u.group(3) or '')),
            block)
        if missing:
            vector = re.search(r'unspec_volatile:\w+ \[(.*?)\] (\d+)\)', block, re.S)
            extra = ''.join(
                '\n   (set (reg:SI %d)\n        (unspec:SI [%s] %s))' % (
                    FIRST_CCR + r, duplicate(vector.group(1)), vector.group(2))
                for r in missing)
            block = re.sub(r'\)\]\n(  "CGEN_ENABLE)', ')' + extra + r']\n\1', block, count=1)
    return block.replace('unspec_volatile', 'unspec')


def main():
    if len(sys.argv) != 3:
        sys.exit(f'usage: {sys.argv[0]} <in-intrinsics.md> <out-intrinsics.md>')
    rmap = build_map()
    source = open(sys.argv[1]).read()
    parts = re.split(r'(?=^\(define_)', source, flags=re.M)
    out = ''.join(patch_block(p, rmap) if p.startswith('(define_insn') else p for p in parts)
    open(sys.argv[2], 'w').write(out)


if __name__ == '__main__':
    main()
