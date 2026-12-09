#!/usr/bin/env python3
"""CoolRISC-816 (CR816 / Xemics c816) assembler, disassembler, and decoder.

Supports both raw Xemics CR816 syntax (.altregsyn 0) and GCC c816-elf-gcc
output (.altregsyn 1, %reg, msc816.inc macros/conditionals, #HIWORD/#LOWORD,
page-0 / data sections), and bit-exact 22-bit instruction round-tripping.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Dict, List, Optional, Tuple


# ---------------------------------------------------------------------------
# CoolRISC-816 ISA tables (Xemics R0105-078 & CR816 SLEIGH specification)
# ---------------------------------------------------------------------------

REG_BY_CODE = [
    "i0l", "i0h", "i1l", "i1h", "i2l", "i2h", "i3l", "i3h",
    "ipl", "iph", "stat", "r3", "r2", "r1", "r0", "a",
]
REG_TO_CODE = {name: i for i, name in enumerate(REG_BY_CODE)}
REG_TO_CODE["acc"] = 15

IX_BY_CODE = ["i0", "i1", "i2", "i3"]
IX_TO_CODE = {"i0": 0, "i1": 1, "i2": 2, "fp": 2, "i3": 3, "sp": 3}

ALU_BY_CODE: Dict[int, str] = {
    0: "CMPA",
    1: "CMP",
    2: "AND",
    3: "SUBS",
    4: "SUBD",
    5: "SUBDC",
    6: "MULA",
    7: "SUBSC",
    8: "XOR",
    10: "MOVE",
    11: "OR",
    12: "ADD",
    13: "ADDC",
    14: "MUL",
    15: "TSTPAT",
    16: "SHRA",
    17: "INC",
    18: "CMVD",
    19: "CMVS",
    20: "SHRC",
    21: "INCC",
    22: "SHR",
    24: "CPL1",
    25: "CPL2",
    26: "SHL",
    27: "DEC",
    28: "CPL2C",
    30: "SHLC",
    31: "DECC",
}
ALU_TO_CODE = {v: k for k, v in ALU_BY_CODE.items()}
ALU_TO_CODE["TSTB"] = 15

ALU_UNARY_CODES = {16, 17, 20, 21, 22, 24, 25, 26, 27, 28, 30, 31}
ALU_MODE3_ALLOWED = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15}

CC_STD = {0: "CC", 1: "VC", 2: "ZC", 4: "CS", 5: "VS", 6: "ZS", 7: "EV"}
CC_CMP = {0: "GT", 1: "GE", 2: "NE", 4: "LE", 5: "LT", 6: "EQ", 7: "EV"}
CC_TO_CODE = {
    "CC": 0, "GT": 0,
    "VC": 1, "GE": 1,
    "ZC": 2, "NE": 2,
    "CS": 4, "LE": 4,
    "VS": 5, "LT": 5,
    "ZS": 6, "EQ": 6,
    "EV": 7,
}

DIVN_ALIASES = {
    "nodiv": 0,
    "div1": 0,
    "div2": 8,
    "div4": 12,
    "div8": 14,
    "div16": 15,
}

FIXED_OPCODES = {
    0x3FFFFF: "NOP",
    0x3F3FFF: "RET",
    0x3F1FFF: "RETI",
    0x3EBFFF: "POP",
    0x2DFFFF: "PUSH",
    0x0BDFFF: "HALT",
    0x0B7FFF: "SFLAG",
}
FIXED_BY_MNEM = {v: k for k, v in FIXED_OPCODES.items()}

DATA_SECTIONS = {
    ".data", ".rodata", ".bss", ".page0_data", ".page0_bss", ".sdata", ".sbss"
}
CODE_SECTIONS = {".text", ".vectors", ".init", ".fini"}


# ---------------------------------------------------------------------------
# Disassembler (lossless 22-bit decoder)
# ---------------------------------------------------------------------------

def _fmt_ind_p8(ix: int, raw_off8: int) -> str:
    ixs = f"%{IX_BY_CODE[ix]}"
    if (raw_off8 & 0x80) == 0:
        if raw_off8 == 1:
            return f"({ixs})+"
        return f"({ixs}, {raw_off8})+"
    off = ((raw_off8 & 0x7F) ^ 0x7F) + 1
    if off == 1:
        return f"-({ixs})"
    return f"-({ixs}, {off})"


def _fmt_ind_off8(ix: int, off8: int) -> str:
    ixs = f"%{IX_BY_CODE[ix]}"
    if off8 == 0:
        return f"({ixs})"
    return f"({ixs}, 0x{off8:02x})"


def _single_bit_index(mask: int) -> Optional[int]:
    if mask != 0 and (mask & (mask - 1)) == 0:
        return mask.bit_length() - 1
    return None


def decode_word(w: int, cmp_mode: bool = False) -> Tuple[str, str, Dict]:
    """Decode one 22-bit instruction word into (mnemonic, operands, info)."""
    w &= 0x3FFFFF
    if w in FIXED_OPCODES:
        mn = FIXED_OPCODES[w]
        kind = "ret" if mn in ("RET", "RETI") else "special"
        return mn, "", {"kind": kind, "raw": w}

    if (w >> 9) == 0b0010111110111 and (w & 0xFF) == 0xFF:
        s = (w >> 8) & 1
        return "PMD", f"#{s}", {"kind": "special", "s": s, "raw": w}

    if (w >> 4) == 0b001011101111111111:
        divn = w & 0xF
        return "FREQ", f"#0x{divn:x}", {"kind": "special", "divn": divn, "raw": w}

    top3 = w >> 19
    top6 = w >> 16

    # Jcc / JUMP Addr16
    if top3 == 0b110:
        cc = (w >> 16) & 7
        addr16 = (w & 0xFFFF) ^ 0xFFFF
        if cc == 3:
            return "JUMP", f"0x{addr16:04x}", {
                "kind": "jump", "target": addr16, "uncond": True, "raw": w
            }
        cname = (CC_CMP if cmp_mode else CC_STD)[cc]
        return f"J{cname}", f"0x{addr16:04x}", {
            "kind": "branch", "cc": cc, "target": addr16, "raw": w
        }

    # Jcc / JUMP / RETS IP
    if top3 == 0b100 and (w & 0xFFFF) == 0xFFFF:
        cc = (w >> 16) & 7
        if cc == 3:
            return "RETS", "", {"kind": "ret", "ip": True, "raw": w}
        cname = (CC_CMP if cmp_mode else CC_STD)[cc]
        return f"J{cname}", "%ip", {"kind": "branch", "cc": cc, "ip": True, "raw": w}

    # CALL / CALLS Addr16 or IP
    if top6 == 0b111001:
        addr16 = (w & 0xFFFF) ^ 0xFFFF
        return "CALL", f"0x{addr16:04x}", {"kind": "call", "target": addr16, "raw": w}
    if top6 == 0b111010:
        addr16 = (w & 0xFFFF) ^ 0xFFFF
        return "CALLS", f"0x{addr16:04x}", {"kind": "calls", "target": addr16, "raw": w}
    if w == 0b101001_1111111111111111:
        return "CALL", "%ip", {"kind": "call", "ip": True, "raw": w}
    if w == 0b101010_1111111111111111:
        return "CALLS", "%ip", {"kind": "calls", "ip": True, "raw": w}

    # Mode 1: ALU reg, IndOff8
    if top3 == 0b011:
        ix = (w >> 17) & 3
        alu = (w >> 12) & 0x1F
        reg = (w >> 8) & 0xF
        off8 = w & 0xFF
        if alu in ALU_BY_CODE and alu != 15:
            mn = ALU_BY_CODE[alu]
            return mn, f"%{REG_BY_CODE[reg]}, {_fmt_ind_off8(ix, off8)}", {
                "kind": "alu", "mode": 1, "alu": alu, "mn": mn,
                "reg": reg, "ix": ix, "off8": off8, "raw": w,
            }

    # Mode 2: ALU reg, IndP8
    if top3 == 0b010:
        ix = (w >> 17) & 3
        alu = (w >> 12) & 0x1F
        reg = (w >> 8) & 0xF
        off8 = w & 0xFF
        if alu in ALU_BY_CODE and alu != 15:
            mn = ALU_BY_CODE[alu]
            return mn, f"%{REG_BY_CODE[reg]}, {_fmt_ind_p8(ix, off8)}", {
                "kind": "alu", "mode": 2, "alu": alu, "mn": mn,
                "reg": reg, "ix": ix, "off8": off8, "raw": w,
            }

    top5 = w >> 17

    # Mode 3: ALU reg, #Data8 (bit 16 == 0)
    if top5 == 0b00111 and ((w >> 16) & 1) == 0:
        alu = (w >> 12) & 0xF
        reg = (w >> 8) & 0xF
        imm8 = (w & 0xFF) ^ 0xFF
        if alu in ALU_MODE3_ALLOWED:
            if alu == 15:
                bit = _single_bit_index(imm8)
                if bit is not None:
                    return "TSTB", f"%{REG_BY_CODE[reg]}, #{bit}", {
                        "kind": "alu", "mode": 3, "alu": alu, "mn": "TSTB",
                        "reg": reg, "imm8": imm8, "bit": bit, "raw": w,
                    }
                return "TSTPAT", f"%{REG_BY_CODE[reg]}, #0x{imm8:02x}", {
                    "kind": "alu", "mode": 3, "alu": alu, "mn": "TSTPAT",
                    "reg": reg, "imm8": imm8, "raw": w,
                }
            mn = ALU_BY_CODE[alu]
            return mn, f"%{REG_BY_CODE[reg]}, #0x{imm8:02x}", {
                "kind": "alu", "mode": 3, "alu": alu, "mn": mn,
                "reg": reg, "imm8": imm8, "raw": w,
            }

    # Mode 4: ALU reg_res, reg_op1, reg_op2
    if top5 == 0b00110:
        alu = (w >> 12) & 0x1F
        reg_op2 = (w >> 8) & 0xF
        reg_op1 = (w >> 4) & 0xF
        reg_res = w & 0xF
        if alu in ALU_BY_CODE and alu != 15:
            mn = ALU_BY_CODE[alu]
            if alu in (10, 18, 19):
                if reg_op2 == 0xF:
                    return mn, f"%{REG_BY_CODE[reg_res]}, %{REG_BY_CODE[reg_op1]}", {
                        "kind": "alu", "mode": 4, "alu": alu, "mn": mn,
                        "reg": reg_res, "reg_op1": reg_op1, "reg_op2": reg_op2, "raw": w,
                    }
            if alu in ALU_UNARY_CODES:
                if reg_op2 == 0xF:
                    if reg_res == reg_op1:
                        ops = f"%{REG_BY_CODE[reg_res]}"
                    else:
                        ops = f"%{REG_BY_CODE[reg_res]}, %{REG_BY_CODE[reg_op1]}"
                    return mn, ops, {
                        "kind": "alu", "mode": 4, "alu": alu, "mn": mn,
                        "reg": reg_res, "reg_op1": reg_op1, "reg_op2": reg_op2, "raw": w,
                    }
            elif alu in (0, 1) and reg_res == 0xF:
                ops = f"%{REG_BY_CODE[reg_op2]}, %{REG_BY_CODE[reg_op1]}"
                return mn, ops, {
                    "kind": "alu", "mode": 4, "alu": alu, "mn": mn,
                    "reg": reg_op2, "reg_op1": reg_op1, "reg_op2": reg_op2, "raw": w,
                }
            else:
                if reg_res == reg_op2:
                    ops = f"%{REG_BY_CODE[reg_res]}, %{REG_BY_CODE[reg_op1]}"
                else:
                    ops = (f"%{REG_BY_CODE[reg_res]}, %{REG_BY_CODE[reg_op1]}, "
                           f"%{REG_BY_CODE[reg_op2]}")
                return mn, ops, {
                    "kind": "alu", "mode": 4, "alu": alu, "mn": mn,
                    "reg": reg_res, "reg_op1": reg_op1, "reg_op2": reg_op2, "raw": w,
                }

    # Mode 5: ALU reg, (ix, r3)
    if top5 == 0b00011 and ((w >> 2) & 0x3F) == 0x3F:
        alu = (w >> 12) & 0x1F
        reg = (w >> 8) & 0xF
        ix = w & 3
        if alu in ALU_BY_CODE and alu != 15:
            mn = ALU_BY_CODE[alu]
            return mn, f"%{REG_BY_CODE[reg]}, (%{IX_BY_CODE[ix]}, %r3)", {
                "kind": "alu", "mode": 5, "alu": alu, "mn": mn,
                "reg": reg, "ix": ix, "raw": w,
            }

    # Mode 6: ALU reg, Addr8
    if top5 == 0b00010:
        alu = (w >> 12) & 0x1F
        reg = (w >> 8) & 0xF
        addr8 = (w & 0xFF) ^ 0xFF
        if alu in ALU_BY_CODE and alu != 15:
            mn = ALU_BY_CODE[alu]
            return mn, f"%{REG_BY_CODE[reg]}, 0x{addr8:02x}", {
                "kind": "alu", "mode": 6, "alu": alu, "mn": mn,
                "reg": reg, "addr8": addr8, "raw": w,
            }

    top8 = w >> 14

    # Mode 7: MOVE (ix, r3), reg
    if top8 == 0b00001110 and (w & 0xFF) == 0xFF:
        ix = (w >> 12) & 3
        reg = (w >> 8) & 0xF
        return "MOVE", f"(%{IX_BY_CODE[ix]}, %r3), %{REG_BY_CODE[reg]}", {
            "kind": "store", "mode": 7, "ix": ix, "reg": reg, "raw": w,
        }

    # Mode 8: MOVE IndP8, reg
    if top8 == 0b00001101:
        ix = (w >> 12) & 3
        reg = (w >> 8) & 0xF
        off8 = w & 0xFF
        return "MOVE", f"{_fmt_ind_p8(ix, off8)}, %{REG_BY_CODE[reg]}", {
            "kind": "store", "mode": 8, "ix": ix, "reg": reg, "off8": off8, "raw": w,
        }

    # Mode 9: MOVE IndOff8, reg
    if top8 == 0b00001011:
        ix = (w >> 12) & 3
        reg = (w >> 8) & 0xF
        off8 = w & 0xFF
        return "MOVE", f"{_fmt_ind_off8(ix, off8)}, %{REG_BY_CODE[reg]}", {
            "kind": "store", "mode": 9, "ix": ix, "reg": reg, "off8": off8, "raw": w,
        }

    # Mode 10: MOVE Addr8, reg
    if (w >> 12) == 0b0000011011:
        reg = (w >> 8) & 0xF
        addr8 = (w & 0xFF) ^ 0xFF
        return "MOVE", f"0x{addr8:02x}, %{REG_BY_CODE[reg]}", {
            "kind": "store", "mode": 10, "reg": reg, "addr8": addr8, "raw": w,
        }

    # Mode 11: MOVE Addr8, #Data8
    if top6 == 0:
        imm8 = ((w >> 8) & 0xFF) ^ 0xFF
        addr8 = (w & 0xFF) ^ 0xFF
        return "MOVE", f"0x{addr8:02x}, #0x{imm8:02x}", {
            "kind": "store", "mode": 11, "addr8": addr8, "imm8": imm8, "raw": w,
        }

    return ".dw22", f"0x{w:06x}", {"kind": "raw", "raw": w}


def disassemble_words(words: List[int], trim_blank_tail: bool = False) -> str:
    """Disassemble a list of 22-bit words into CR816 assembly source."""
    end = len(words)
    if trim_blank_tail:
        while end > 0 and words[end - 1] == 0x3FFFFF:
            end -= 1
    lines = ["\t.cpu 816", "\t.altregsyn 1", "\t.text"]
    cmp_mode = False
    for pc in range(end):
        w = words[pc]
        mn, ops, info = decode_word(w, cmp_mode=cmp_mode)
        if ops:
            lines.append(f"\t{mn:<7} {ops} ; {pc:04x}: {w:06x}")
        else:
            lines.append(f"\t{mn} ; {pc:04x}: {w:06x}")
        cmp_mode = info.get("alu") in (0, 1)
    if end < len(words):
        lines.append(f"\t; trailing blank words ({len(words) - end} x 0x3fffff)")
    return "\n".join(lines) + "\n"


def read_if_words(path: Path) -> List[int]:
    data = path.read_bytes()
    if len(data) % 3 != 0:
        raise ValueError(f"{path}: size {len(data)} is not a multiple of 3")
    return [int.from_bytes(data[i:i + 3], "little") for i in range(0, len(data), 3)]


def words_to_bytes(words: List[int]) -> bytes:
    out = bytearray()
    for w in words:
        out.extend((w & 0x3FFFFF).to_bytes(3, "little"))
    return bytes(out)


# ---------------------------------------------------------------------------
# Expression Parser (supports constants, relocatable symbols, ~sym + N)
# ---------------------------------------------------------------------------

_TOKEN_RE = re.compile(
    r"""
    \s*(?:
        (0[xX][0-9a-fA-F]+)
      | (0[bB][01]+)
      | ([0-9]+)
      | ('(?:\\.|[^\\'])')
      | (&&|\|\||<<|>>|==|!=|<=|>=)
      | ([A-Za-z_.@$][A-Za-z0-9_.@$]*)
      | ([+\-*/%&|^~!()])
    )""",
    re.VERBOSE,
)


class ExprResult:
    __slots__ = ("const", "sym", "scale", "invert")

    def __init__(self, const: int = 0, sym: Optional[str] = None,
                 scale: int = 1, invert: bool = False):
        self.const = const
        self.sym = sym
        self.scale = scale
        self.invert = invert

    def is_const(self) -> bool:
        return self.sym is None


def _tokenize_expr(s: str) -> List[Tuple[str, str]]:
    tokens: List[Tuple[str, str]] = []
    pos = 0
    n = len(s)
    while pos < n:
        if s[pos].isspace():
            pos += 1
            continue
        m = _TOKEN_RE.match(s, pos)
        if not m or m.end() == pos:
            raise ValueError(f"bad token near {s[pos:]!r} in expression {s!r}")
        pos = m.end()
        if m.group(1):
            tokens.append(("NUM", m.group(1)))
        elif m.group(2):
            tokens.append(("NUM", m.group(2)))
        elif m.group(3):
            tokens.append(("NUM", m.group(3)))
        elif m.group(4):
            tokens.append(("CHAR", m.group(4)))
        elif m.group(5):
            tokens.append(("OP", m.group(5)))
        elif m.group(6):
            tokens.append(("ID", m.group(6)))
        else:
            tokens.append(("OP", m.group(7)))
    return tokens


def _parse_char(tok: str) -> int:
    inner = tok[1:-1]
    if inner.startswith("\\"):
        esc = {"n": 10, "r": 13, "t": 9, "b": 8, "f": 12, "v": 11,
               "\\": 92, "'": 39, '"': 34, "0": 0}
        if inner[1:] in esc:
            return esc[inner[1:]]
        raise ValueError(f"unsupported char escape {tok}")
    return ord(inner)


def _trunc_div(a: int, b: int) -> int:
    if b == 0:
        raise ValueError("division by zero")
    q = abs(a) // abs(b)
    return -q if (a < 0) ^ (b < 0) else q


class _ExprParser:
    def __init__(self, tokens: List[Tuple[str, str]],
                 resolve_sym, require_const: bool = False):
        self.toks = tokens
        self.i = 0
        self.resolve_sym = resolve_sym
        self.require_const = require_const

    def peek(self) -> Optional[Tuple[str, str]]:
        return self.toks[self.i] if self.i < len(self.toks) else None

    def next(self) -> Tuple[str, str]:
        t = self.toks[self.i]
        self.i += 1
        return t

    def parse(self) -> ExprResult:
        res = self._or_log()
        if self.i != len(self.toks):
            raise ValueError(f"unexpected token {self.toks[self.i]}")
        return res

    def _binary_const(self, lhs: ExprResult, op: str, rhs: ExprResult) -> ExprResult:
        if op == "+" and not lhs.invert and not rhs.invert:
            if rhs.is_const():
                return ExprResult(lhs.const + rhs.const, lhs.sym, lhs.scale, lhs.invert)
            if lhs.is_const():
                return ExprResult(lhs.const + rhs.const, rhs.sym, rhs.scale, rhs.invert)
        if op == "+" and lhs.invert and rhs.is_const():
            return ExprResult(lhs.const + rhs.const, lhs.sym, lhs.scale, True)
        if op == "-" and not lhs.invert and not rhs.invert:
            if rhs.is_const():
                return ExprResult(lhs.const - rhs.const, lhs.sym, lhs.scale, False)
            if lhs.sym and rhs.sym:
                # Caller may be evaluating same-section label difference
                diff = self.resolve_sym(("DIFF", lhs.sym, rhs.sym))
                if diff is not None:
                    return ExprResult(lhs.const + diff - rhs.const)
                if not self.require_const and lhs.sym == rhs.sym and lhs.scale == rhs.scale:
                    return ExprResult(lhs.const - rhs.const)
        if not lhs.is_const() or not rhs.is_const():
            raise ValueError(f"non-constant expression for operator {op}")
        a, b = lhs.const, rhs.const
        if op == "+":
            return ExprResult(a + b)
        if op == "-":
            return ExprResult(a - b)
        if op == "*":
            return ExprResult(a * b)
        if op == "/":
            return ExprResult(_trunc_div(a, b))
        if op == "%":
            return ExprResult(a % b)
        if op == "<<":
            return ExprResult(a << b)
        if op == ">>":
            return ExprResult(a >> b)
        if op == "&":
            return ExprResult(a & b)
        if op == "^":
            return ExprResult(a ^ b)
        if op == "|":
            return ExprResult(a | b)
        if op == "==":
            return ExprResult(int(a == b))
        if op == "!=":
            return ExprResult(int(a != b))
        if op == "<":
            return ExprResult(int(a < b))
        if op == "<=":
            return ExprResult(int(a <= b))
        if op == ">":
            return ExprResult(int(a > b))
        if op == ">=":
            return ExprResult(int(a >= b))
        if op == "&&":
            return ExprResult(int(bool(a) and bool(b)))
        if op == "||":
            return ExprResult(int(bool(a) or bool(b)))
        raise ValueError(f"unknown op {op}")

    def _or_log(self) -> ExprResult:
        r = self._and_log()
        while (p := self.peek()) and p[1] == "||":
            self.next()
            r = self._binary_const(r, "||", self._and_log())
        return r

    def _and_log(self) -> ExprResult:
        r = self._bit_or()
        while (p := self.peek()) and p[1] == "&&":
            self.next()
            r = self._binary_const(r, "&&", self._bit_or())
        return r

    def _bit_or(self) -> ExprResult:
        r = self._bit_xor()
        while (p := self.peek()) and p[1] == "|":
            self.next()
            r = self._binary_const(r, "|", self._bit_xor())
        return r

    def _bit_xor(self) -> ExprResult:
        r = self._bit_and()
        while (p := self.peek()) and p[1] == "^":
            self.next()
            r = self._binary_const(r, "^", self._bit_and())
        return r

    def _bit_and(self) -> ExprResult:
        r = self._eq()
        while (p := self.peek()) and p[1] == "&":
            self.next()
            r = self._binary_const(r, "&", self._eq())
        return r

    def _eq(self) -> ExprResult:
        r = self._rel()
        while (p := self.peek()) and p[1] in ("==", "!="):
            op = self.next()[1]
            r = self._binary_const(r, op, self._rel())
        return r

    def _rel(self) -> ExprResult:
        r = self._shift()
        while (p := self.peek()) and p[1] in ("<", "<=", ">", ">="):
            op = self.next()[1]
            r = self._binary_const(r, op, self._shift())
        return r

    def _shift(self) -> ExprResult:
        r = self._add()
        while (p := self.peek()) and p[1] in ("<<", ">>"):
            op = self.next()[1]
            r = self._binary_const(r, op, self._add())
        return r

    def _add(self) -> ExprResult:
        r = self._mul()
        while (p := self.peek()) and p[1] in ("+", "-"):
            op = self.next()[1]
            r = self._binary_const(r, op, self._mul())
        return r

    def _mul(self) -> ExprResult:
        r = self._unary()
        while (p := self.peek()) and p[1] in ("*", "/", "%"):
            op = self.next()[1]
            r = self._binary_const(r, op, self._unary())
        return r

    def _unary(self) -> ExprResult:
        p = self.peek()
        if p and p[0] == "OP" and p[1] in ("+", "-", "~", "!"):
            op = self.next()[1]
            v = self._unary()
            if op == "+":
                return v
            if v.is_const():
                if op == "-":
                    return ExprResult(-v.const)
                if op == "~":
                    return ExprResult(~v.const)
                return ExprResult(int(not v.const))
            if op == "~" and not v.invert and v.const == 0 and v.scale == 1:
                return ExprResult(0, v.sym, 1, True)
            if op == "-" and not v.invert and v.const == 0 and v.scale == 1:
                return ExprResult(0, v.sym, -1, False)
            raise ValueError(f"unsupported unary {op} on symbol {v.sym}")
        return self._primary()

    def _primary(self) -> ExprResult:
        p = self.peek()
        if not p:
            raise ValueError("unexpected end of expression")
        kind, val = self.next()
        if kind == "NUM":
            if val.lower().startswith("0x"):
                return ExprResult(int(val, 16))
            if val.lower().startswith("0b"):
                return ExprResult(int(val, 2))
            return ExprResult(int(val, 10))
        if kind == "CHAR":
            return ExprResult(_parse_char(val))
        if kind == "OP" and val == "(":
            r = self._or_log()
            nxt = self.peek()
            if not nxt or nxt[1] != ")":
                raise ValueError("missing ')' in expression")
            self.next()
            return r
        if kind == "ID":
            cval = self.resolve_sym(val)
            if cval is not None:
                return ExprResult(cval)
            if self.require_const:
                raise ValueError(f"undefined symbol {val!r} in constant expression")
            return ExprResult(0, val, 1, False)
        raise ValueError(f"unexpected primary {(kind, val)}")


def eval_expr(expr_str: str, resolve_sym, require_const: bool = False) -> ExprResult:
    toks = _tokenize_expr(expr_str)
    if not toks:
        raise ValueError(f"empty expression {expr_str!r}")
    return _ExprParser(toks, resolve_sym, require_const=require_const).parse()


# ---------------------------------------------------------------------------
# Preprocessor (.include, .macro/.endm, .if/.ifdef/.ifndef/.else/.endif)
# ---------------------------------------------------------------------------

def strip_comment(line: str) -> str:
    """Strip ';' comments outside string and char literals."""
    in_str = False
    in_chr = False
    esc = False
    for idx, ch in enumerate(line):
        if esc:
            esc = False
            continue
        if ch == "\\":
            if in_str or in_chr:
                esc = True
            continue
        if in_str:
            if ch == '"':
                in_str = False
            continue
        if in_chr:
            if ch == "'":
                in_chr = False
            continue
        if ch == '"':
            in_str = True
        elif ch == "'":
            in_chr = True
        elif ch == ";":
            return line[:idx]
    return line


def split_args(s: str) -> List[str]:
    """Split comma-separated arguments respecting (...) and '...' / \"...\"."""
    s = s.strip()
    if not s:
        return []
    out: List[str] = []
    cur: List[str] = []
    depth = 0
    in_str = False
    in_chr = False
    esc = False
    for ch in s:
        if esc:
            cur.append(ch)
            esc = False
            continue
        if ch == "\\" and (in_str or in_chr):
            cur.append(ch)
            esc = True
            continue
        if in_str:
            cur.append(ch)
            if ch == '"':
                in_str = False
            continue
        if in_chr:
            cur.append(ch)
            if ch == "'":
                in_chr = False
            continue
        if ch == '"':
            in_str = True
            cur.append(ch)
        elif ch == "'":
            in_chr = True
            cur.append(ch)
        elif ch == "(":
            depth += 1
            cur.append(ch)
        elif ch == ")":
            depth -= 1
            cur.append(ch)
        elif ch == "," and depth == 0:
            out.append("".join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    out.append("".join(cur).strip())
    return out


class MacroDef:
    __slots__ = ("name", "params", "body")

    def __init__(self, name: str, params: List[str], body: List[str]):
        self.name = name
        self.params = params
        self.body = body


class Preprocessor:
    def __init__(self, include_dirs: List[Path], defs: Dict[str, int]):
        self.include_dirs = include_dirs
        self.symbols: Dict[str, int] = dict(defs)
        self.macros: Dict[str, MacroDef] = {}
        self.macro_counter = 0

    def _find_include(self, filename: str, cur_file: Path) -> Path:
        cand = cur_file.parent / filename
        if cand.is_file():
            return cand
        for d in self.include_dirs:
            cand = d / filename
            if cand.is_file():
                return cand
        raise FileNotFoundError(f"cannot find include {filename!r} from {cur_file}")

    def _resolve_pp_sym(self, item) -> Optional[int]:
        if isinstance(item, str):
            return self.symbols.get(item)
        return None

    def _eval_if(self, expr: str) -> bool:
        try:
            r = eval_expr(expr, self._resolve_pp_sym, require_const=True)
            return bool(r.const)
        except ValueError:
            # Handle undefined symbols in .if gracefully only if intentional; fail loudly otherwise
            raise

    def preprocess_file(self, path: Path) -> List[Tuple[str, int, str]]:
        raw_lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        return self._process_lines([(raw, idx + 1, str(path)) for idx, raw in enumerate(raw_lines)], path)

    def _process_lines(self, items: List[Tuple[str, int, str]], cur_path: Path) -> List[Tuple[str, int, str]]:
        out: List[Tuple[str, int, str]] = []
        cond_stack: List[Tuple[bool, bool]] = []  # (parent_active, branch_taken)
        i = 0
        n = len(items)

        def is_active() -> bool:
            return all(active for active, _ in cond_stack)

        while i < n:
            raw_line, lineno, src_file = items[i]
            i += 1
            stripped = strip_comment(raw_line).strip()
            if not stripped:
                continue
            if stripped.startswith("#"):
                # Skip gcc inline-asm markers or cpp linemarkers
                continue

            # Peek directive/opcode
            m_dir = re.match(r"^(\.[A-Za-z_][A-Za-z0-9_]*)\b(.*)$", stripped)
            if m_dir:
                d = m_dir.group(1).lower()
                rest = m_dir.group(2).strip()
                if d in (".if", ".ifdef", ".ifndef"):
                    parent = is_active()
                    taken = False
                    if parent:
                        if d == ".if":
                            taken = self._eval_if(rest)
                        elif d == ".ifdef":
                            taken = rest in self.symbols
                        else:
                            taken = rest not in self.symbols
                    cond_stack.append((parent and taken, taken))
                    continue
                if d in (".elseif", ".elif"):
                    if not cond_stack:
                        raise ValueError(f"{src_file}:{lineno}: {d} without .if")
                    parent_ok = all(a for a, _ in cond_stack[:-1])
                    _, already = cond_stack[-1]
                    if not parent_ok or already:
                        cond_stack[-1] = (False, already)
                    else:
                        cond = self._eval_if(rest)
                        cond_stack[-1] = (cond, cond)
                    continue
                if d == ".else":
                    if not cond_stack:
                        raise ValueError(f"{src_file}:{lineno}: .else without .if")
                    parent_ok = all(a for a, _ in cond_stack[:-1])
                    _, already = cond_stack[-1]
                    cond_stack[-1] = (parent_ok and (not already), True)
                    continue
                if d == ".endif":
                    if not cond_stack:
                        raise ValueError(f"{src_file}:{lineno}: .endif without .if")
                    cond_stack.pop()
                    continue

            if not is_active():
                # Skip nested .macro definitions inside false conditionals
                if m_dir and m_dir.group(1).lower() == ".macro":
                    depth = 1
                    while i < n and depth > 0:
                        s2 = strip_comment(items[i][0]).strip().lower()
                        i += 1
                        if re.match(r"^\.macro\b", s2):
                            depth += 1
                        elif re.match(r"^\.endm\b", s2):
                            depth -= 1
                continue

            if m_dir:
                d = m_dir.group(1).lower()
                rest = m_dir.group(2).strip()
                if d in (".nolist", ".list"):
                    continue
                if d == ".include":
                    m_inc = re.match(r'^"([^"]+)"$', rest)
                    if not m_inc:
                        raise ValueError(f"{src_file}:{lineno}: bad .include {rest!r}")
                    inc_path = self._find_include(m_inc.group(1), Path(src_file))
                    out.extend(self.preprocess_file(inc_path))
                    continue
                if d == ".macro":
                    parts = rest.split(None, 1)
                    mname = parts[0].lower()
                    params = []
                    if len(parts) > 1:
                        params = [p.strip() for p in parts[1].split(",") if p.strip()]
                    body: List[str] = []
                    depth = 1
                    while i < n:
                        raw_b, blno, bsrc = items[i]
                        i += 1
                        sb = strip_comment(raw_b).strip()
                        if re.match(r"^\.macro\b", sb.lower()):
                            depth += 1
                        elif re.match(r"^\.endm\b", sb.lower()):
                            depth -= 1
                            if depth == 0:
                                break
                        body.append(raw_b)
                    if depth != 0:
                        raise ValueError(f"{src_file}:{lineno}: unterminated .macro {mname}")
                    self.macros[mname] = MacroDef(mname, params, body)
                    continue
                if d in (".equ", ".set"):
                    parts = split_args(rest)
                    if len(parts) == 2:
                        try:
                            val = eval_expr(parts[1], self._resolve_pp_sym, require_const=True)
                            self.symbols[parts[0]] = val.const
                        except ValueError:
                            pass
                    out.append((stripped, lineno, src_file))
                    continue

            # Check for label = expr
            m_eq = re.match(r"^([A-Za-z_.@$][A-Za-z0-9_.@$]*)\s*=\s*(.+)$", stripped)
            if m_eq:
                try:
                    val = eval_expr(m_eq.group(2), self._resolve_pp_sym, require_const=True)
                    self.symbols[m_eq.group(1)] = val.const
                except ValueError:
                    pass
                out.append((stripped, lineno, src_file))
                continue

            # Check macro invocation (skip if label prefix ends with ':')
            # First split off any leading labels so macro call on label line works
            work = stripped
            while True:
                m_lbl = re.match(r"^([A-Za-z0-9_.@$]+:)\s*(.*)$", work)
                if not m_lbl:
                    break
                out.append((m_lbl.group(1), lineno, src_file))
                work = m_lbl.group(2).strip()
            if not work:
                continue

            toks = work.split(None, 1)
            mname = toks[0].lower()
            if mname in self.macros:
                macro = self.macros[mname]
                args = split_args(toks[1]) if len(toks) > 1 else []
                # Unwrap GCC %m quoting "(%i3, 0)" -> (%i3, 0)
                clean_args: List[str] = []
                for a in args:
                    if len(a) >= 2 and a[0] == '"' and a[-1] == '"':
                        clean_args.append(a[1:-1])
                    else:
                        clean_args.append(a)
                if len(clean_args) != len(macro.params):
                    raise ValueError(
                        f"{src_file}:{lineno}: macro {mname} expects {len(macro.params)} args, "
                        f"got {len(clean_args)}: {clean_args}"
                    )
                self.macro_counter += 1
                uid = str(self.macro_counter)
                arg_map = dict(zip(macro.params, clean_args))
                expanded_items: List[Tuple[str, int, str]] = []
                for bline in macro.body:
                    s = bline.replace(r"\@", uid)
                    for pname in sorted(arg_map, key=len, reverse=True):
                        s = s.replace("\\" + pname, arg_map[pname])
                    expanded_items.append((s, lineno, f"{src_file}@{mname}"))
                out.extend(self._process_lines(expanded_items, cur_path))
                continue

            out.append((work, lineno, src_file))

        return out


# ---------------------------------------------------------------------------
# Operand Parser & Instruction Encoder
# ---------------------------------------------------------------------------

def _parse_reg(tok: str, altregsyn: bool) -> Optional[int]:
    t = tok.strip().lower()
    if t.startswith("%"):
        return REG_TO_CODE.get(t[1:])
    if altregsyn:
        return None
    return REG_TO_CODE.get(t)


def _parse_ix(tok: str, altregsyn: bool) -> Optional[int]:
    t = tok.strip().lower()
    if t.startswith("%"):
        return IX_TO_CODE.get(t[1:])
    if altregsyn:
        return None
    return IX_TO_CODE.get(t)


def _parse_ip(tok: str, altregsyn: bool) -> bool:
    t = tok.strip().lower()
    if t == "%ip":
        return True
    if not altregsyn and t == "ip":
        return True
    return False


def _eval_operand_expr(expr_str: str, resolve_sym, require_const: bool = False):
    """Evaluate operand or #HIWORD/#LOWORD expression -> (const, reloc_spec_or_None)."""
    s = expr_str.strip()
    m_hl = re.match(r"^(HIWORD|LOWORD)\s*\((.*)\)$", s, re.IGNORECASE)
    if m_hl:
        part = m_hl.group(1).lower()
        inner = m_hl.group(2).strip()
        er = eval_expr(inner, resolve_sym, require_const=require_const)
        if er.is_const():
            val = ((er.const >> 8) & 0xFF) if part == "hiword" else (er.const & 0xFF)
            return val, None
        return 0, {
            "kind": "byte8_hi" if part == "hiword" else "byte8_lo",
            "sym": er.sym,
            "addend": er.const,
            "invert_sym": er.invert,
            "scale": er.scale,
        }
    er = eval_expr(s, resolve_sym, require_const=require_const)
    if er.is_const():
        return er.const, None
    return 0, {
        "kind": "abs",
        "sym": er.sym,
        "addend": er.const,
        "invert_sym": er.invert,
        "scale": er.scale,
    }


def _parse_mem_operand(op: str, altregsyn: bool, resolve_sym):
    """Parse IndOff8 / IndP8 / IndR3 / Addr8. Returns (kind, info)."""
    s = op.strip()

    # -(ix) or -(ix, off)
    m_pre = re.match(r"^-\s*\(\s*([^,)]+)\s*(?:,\s*(.+))?\)$", s)
    if m_pre:
        ix = _parse_ix(m_pre.group(1), altregsyn)
        if ix is None:
            raise ValueError(f"invalid index register in {s!r}")
        if m_pre.group(2) is None:
            off_val = 1
        else:
            val, rel = _eval_operand_expr(m_pre.group(2), resolve_sym, require_const=True)
            if rel is not None or not (1 <= val <= 128):
                raise ValueError(f"invalid pre-decrement offset {val} in {s!r}")
            off_val = val
        enc_off = 0x80 | ((128 - off_val) & 0x7F)
        return "indp8", {"ix": ix, "off8": enc_off}

    # (ix)+ or (ix, off)+
    m_post = re.match(r"^\(\s*([^,)]+)\s*(?:,\s*(.+))?\)\s*\+$", s)
    if m_post:
        ix = _parse_ix(m_post.group(1), altregsyn)
        if ix is None:
            raise ValueError(f"invalid index register in {s!r}")
        if m_post.group(2) is None:
            off_val = 1
        else:
            val, rel = _eval_operand_expr(m_post.group(2), resolve_sym, require_const=True)
            if rel is not None or not (0 <= val <= 127):
                raise ValueError(f"invalid post-increment offset {val} in {s!r}")
            off_val = val
        return "indp8", {"ix": ix, "off8": off_val & 0x7F}

    # (ix) or (ix, r3) or (ix, off) or (r3, ix)
    m_ind = re.match(r"^\(\s*([^,)]+)\s*(?:,\s*(.+))?\)$", s)
    if m_ind:
        a = m_ind.group(1).strip()
        b = m_ind.group(2).strip() if m_ind.group(2) is not None else None
        ix_a = _parse_ix(a, altregsyn)
        if ix_a is not None:
            if b is None:
                return "indoff8", {"ix": ix_a, "off8": 0}
            if _parse_reg(b, altregsyn) == REG_TO_CODE["r3"]:
                return "indr3", {"ix": ix_a}
            val, rel = _eval_operand_expr(b, resolve_sym, require_const=True)
            if rel is not None or not (0 <= val <= 255):
                raise ValueError(f"invalid indexed offset {val} in {s!r}")
            return "indoff8", {"ix": ix_a, "off8": val & 0xFF}
        if b is not None and _parse_reg(a, altregsyn) == REG_TO_CODE["r3"]:
            ix_b = _parse_ix(b, altregsyn)
            if ix_b is not None:
                return "indr3", {"ix": ix_b}
        # Fall through to parenthesized constant expression as Addr8

    # Addr8
    val, rel = _eval_operand_expr(s, resolve_sym, require_const=False)
    if rel is None and not (0 <= val <= 0xFF):
        raise ValueError(f"8-bit direct address out of range (0x{val:x}): {s!r}")
    return "addr8", {"addr8": val & 0xFF, "reloc": rel}


def encode_insn(mnem: str, ops: List[str], altregsyn: bool, resolve_sym) -> Tuple[int, List[Dict]]:
    """Encode a single CR816 instruction into (word22, relocations)."""
    m = mnem.upper()
    relocs: List[Dict] = []

    if m == ".DW22":
        if len(ops) != 1:
            raise ValueError(".dw22 expects 1 operand")
        val, rel = _eval_operand_expr(ops[0], resolve_sym, require_const=True)
        if rel is not None or not (0 <= val <= 0x3FFFFF):
            raise ValueError(f".dw22 value out of range: {val}")
        return val, relocs

    if m in FIXED_BY_MNEM:
        if ops:
            raise ValueError(f"{m} takes no operands")
        return FIXED_BY_MNEM[m], relocs

    if m == "RETS":
        if ops:
            raise ValueError("RETS takes no operands")
        return (0b100 << 19) | (3 << 16) | 0xFFFF, relocs

    if m == "PMD":
        if len(ops) != 1 or not ops[0].startswith("#"):
            raise ValueError(f"PMD expects #0 or #1, got {ops}")
        val, _ = _eval_operand_expr(ops[0][1:], resolve_sym, require_const=True)
        if val not in (0, 1):
            raise ValueError(f"PMD operand out of range: {val}")
        return (0b0010111110111 << 9) | (val << 8) | 0xFF, relocs

    if m == "FREQ":
        if len(ops) != 1:
            raise ValueError(f"FREQ expects 1 operand, got {ops}")
        op = ops[0].strip()
        if op.lower() in DIVN_ALIASES:
            divn = DIVN_ALIASES[op.lower()]
        elif op.startswith("#"):
            arg = op[1:].strip().lower()
            if arg in DIVN_ALIASES:
                divn = DIVN_ALIASES[arg]
            else:
                divn, _ = _eval_operand_expr(arg, resolve_sym, require_const=True)
        else:
            divn, _ = _eval_operand_expr(op, resolve_sym, require_const=True)
        if not (0 <= divn <= 15):
            raise ValueError(f"FREQ divn out of range: {divn}")
        return (0b001011101111111111 << 4) | divn, relocs

    if m == "JUMP" or (m.startswith("J") and m[1:] in CC_TO_CODE):
        if len(ops) != 1:
            raise ValueError(f"{m} expects 1 operand, got {ops}")
        cc = 3 if m == "JUMP" else CC_TO_CODE[m[1:]]
        if _parse_ip(ops[0], altregsyn):
            return (0b100 << 19) | (cc << 16) | 0xFFFF, relocs
        val, rel = _eval_operand_expr(ops[0], resolve_sym, require_const=False)
        if rel is not None:
            relocs.append({"type": "CODE16_INV", "sym": rel["sym"], "addend": rel["addend"]})
            addr = 0
        else:
            if not (0 <= val <= 0xFFFF):
                raise ValueError(f"branch target 0x{val:x} out of 16-bit range")
            addr = val
        return (0b110 << 19) | (cc << 16) | (addr ^ 0xFFFF), relocs

    if m in ("CALL", "CALLS"):
        if len(ops) != 1:
            raise ValueError(f"{m} expects 1 operand, got {ops}")
        is_calls = m == "CALLS"
        if _parse_ip(ops[0], altregsyn):
            top6 = 0b101010 if is_calls else 0b101001
            return (top6 << 16) | 0xFFFF, relocs
        top6 = 0b111010 if is_calls else 0b111001
        val, rel = _eval_operand_expr(ops[0], resolve_sym, require_const=False)
        if rel is not None:
            relocs.append({"type": "CODE16_INV", "sym": rel["sym"], "addend": rel["addend"]})
            addr = 0
        else:
            if not (0 <= val <= 0xFFFF):
                raise ValueError(f"call target 0x{val:x} out of 16-bit range")
            addr = val
        return (top6 << 16) | (addr ^ 0xFFFF), relocs

    # Aliases: CLRB / SETB / INVB / TSTB / MSHL / MSHR / MSHRA / RFLAG
    if m in ("CLRB", "SETB", "INVB", "TSTB"):
        if len(ops) != 2 or not ops[1].startswith("#"):
            raise ValueError(f"{m} expects reg, #bit, got {ops}")
        reg = _parse_reg(ops[0], altregsyn)
        if reg is None:
            raise ValueError(f"{m}: invalid register {ops[0]!r}")
        bit, rel = _eval_operand_expr(ops[1][1:], resolve_sym, require_const=True)
        if rel is not None or not (0 <= bit <= 7):
            raise ValueError(f"{m}: bit index out of 0..7 range: {bit}")
        mask = 1 << bit
        if m == "CLRB":
            alu, imm = 2, (~mask) & 0xFF
        elif m == "SETB":
            alu, imm = 11, mask
        elif m == "INVB":
            alu, imm = 8, mask
        else:
            alu, imm = 15, mask
        return (0b001110 << 16) | (alu << 12) | (reg << 8) | (imm ^ 0xFF), relocs

    if m in ("MSHL", "MSHR", "MSHRA"):
        if len(ops) != 2 or not ops[1].startswith("#"):
            raise ValueError(f"{m} expects reg, #shift, got {ops}")
        reg = _parse_reg(ops[0], altregsyn)
        if reg is None:
            raise ValueError(f"{m}: invalid register {ops[0]!r}")
        sh, rel = _eval_operand_expr(ops[1][1:], resolve_sym, require_const=True)
        if rel is not None or not (0 <= sh <= 7):
            raise ValueError(f"{m}: shift out of 0..7 range: {sh}")
        if m == "MSHL":
            alu, imm = 14, (1 << sh) & 0xFF
        elif m == "MSHR":
            alu, imm = 14, (1 << (8 - sh)) & 0xFF if sh else 0
        else:
            alu, imm = 6, (1 << (8 - sh)) & 0xFF if sh else 0
        return (0b001110 << 16) | (alu << 12) | (reg << 8) | (imm ^ 0xFF), relocs

    if m == "RFLAG":
        if len(ops) != 1:
            raise ValueError(f"RFLAG expects 1 operand, got {ops}")
        m = "SHL"
        ops = ["%a" if altregsyn else "a", ops[0]]

    if m not in ALU_TO_CODE:
        raise ValueError(f"unknown mnemonic {mnem!r}")

    alu = ALU_TO_CODE[m]

    # Store forms for MOVE (<eaddr>, src)
    if m == "MOVE" and len(ops) == 2 and _parse_reg(ops[0], altregsyn) is None:
        dst_kind, dst_info = _parse_mem_operand(ops[0], altregsyn, resolve_sym)
        if ops[1].startswith("#"):
            if dst_kind != "addr8":
                raise ValueError(f"MOVE {ops[0]}, #imm requires direct 8-bit address")
            imm_val, imm_rel = _eval_operand_expr(ops[1][1:], resolve_sym, require_const=False)
            if imm_rel is None and not ((-128 <= imm_val <= 0xFF) or (0xFFFFFF80 <= imm_val <= 0xFFFFFFFF)):
                raise ValueError(f"imm8 out of range: {imm_val}")
            if dst_info["reloc"] is not None:
                relocs.append({"type": "ADDR8_INV_LO", **dst_info["reloc"]})
            if imm_rel is not None:
                relocs.append({"type": "IMM8_INV_MID", **imm_rel})
            return (((imm_val & 0xFF) ^ 0xFF) << 8) | ((dst_info["addr8"] & 0xFF) ^ 0xFF), relocs
        src_reg = _parse_reg(ops[1], altregsyn)
        if src_reg is None:
            raise ValueError(f"MOVE store expects register or imm source, got {ops[1]!r}")
        if dst_kind == "indr3":
            return (0b00001110 << 14) | (dst_info["ix"] << 12) | (src_reg << 8) | 0xFF, relocs
        if dst_kind == "indp8":
            return (0b00001101 << 14) | (dst_info["ix"] << 12) | (src_reg << 8) | dst_info["off8"], relocs
        if dst_kind == "indoff8":
            return (0b00001011 << 14) | (dst_info["ix"] << 12) | (src_reg << 8) | dst_info["off8"], relocs
        if dst_kind == "addr8":
            if dst_info["reloc"] is not None:
                relocs.append({"type": "ADDR8_INV_LO", **dst_info["reloc"]})
            return (0b0000011011 << 12) | (src_reg << 8) | ((dst_info["addr8"] & 0xFF) ^ 0xFF), relocs
        raise ValueError(f"unsupported MOVE dest {ops[0]!r}")

    # Reg-to-reg / unary / mem-to-reg ALU ops
    if len(ops) == 1:
        if alu not in ALU_UNARY_CODES:
            raise ValueError(f"{m} requires at least 2 operands")
        r = _parse_reg(ops[0], altregsyn)
        if r is None:
            raise ValueError(f"{m}: invalid register {ops[0]!r}")
        return (0b00110 << 17) | (alu << 12) | (0xF << 8) | (r << 4) | r, relocs

    if len(ops) == 3:
        if alu == 15 or alu in ALU_UNARY_CODES or alu == 10:
            raise ValueError(f"{m} does not take 3 operands")
        r_res = _parse_reg(ops[0], altregsyn)
        r_op1 = _parse_reg(ops[1], altregsyn)
        r_op2 = _parse_reg(ops[2], altregsyn)
        if None in (r_res, r_op1, r_op2):
            raise ValueError(f"{m}: 3-operand form requires 3 registers, got {ops}")
        return (0b00110 << 17) | (alu << 12) | (r_op2 << 8) | (r_op1 << 4) | r_res, relocs

    if len(ops) != 2:
        raise ValueError(f"{m}: invalid operand count {len(ops)}: {ops}")

    dst_reg = _parse_reg(ops[0], altregsyn)
    if dst_reg is None:
        raise ValueError(f"{m}: destination must be a register, got {ops[0]!r}")

    # Immediate src (#data8) -> Mode 3
    if ops[1].startswith("#"):
        if alu not in ALU_MODE3_ALLOWED:
            raise ValueError(f"{m} does not support immediate addressing")
        imm_val, imm_rel = _eval_operand_expr(ops[1][1:], resolve_sym, require_const=False)
        if imm_rel is None and not ((-128 <= imm_val <= 0xFF) or (0xFFFFFF80 <= imm_val <= 0xFFFFFFFF)):
            raise ValueError(f"{m}: immediate 0x{imm_val:x} out of 8-bit range")
        if imm_rel is not None:
            relocs.append({"type": "IMM8_INV_LO", **imm_rel})
        return (0b001110 << 16) | (alu << 12) | (dst_reg << 8) | ((imm_val & 0xFF) ^ 0xFF), relocs

    # Register src -> Mode 4
    src_reg = _parse_reg(ops[1], altregsyn)
    if src_reg is not None:
        if alu == 15:
            raise ValueError("TSTPAT/TSTB cannot take a register source")
        if alu in (0, 1):
            return (0b00110 << 17) | (alu << 12) | (dst_reg << 8) | (src_reg << 4) | 0xF, relocs
        if alu in (10, 18, 19) or alu in ALU_UNARY_CODES:
            return (0b00110 << 17) | (alu << 12) | (0xF << 8) | (src_reg << 4) | dst_reg, relocs
        return (0b00110 << 17) | (alu << 12) | (dst_reg << 8) | (src_reg << 4) | dst_reg, relocs

    # Memory src -> Mode 1, 2, 5, 6
    if alu == 15:
        raise ValueError("TSTPAT/TSTB requires an immediate mask")
    mem_kind, mem_info = _parse_mem_operand(ops[1], altregsyn, resolve_sym)
    if mem_kind == "indoff8":
        return (0b011 << 19) | (mem_info["ix"] << 17) | (alu << 12) | (dst_reg << 8) | mem_info["off8"], relocs
    if mem_kind == "indp8":
        return (0b010 << 19) | (mem_info["ix"] << 17) | (alu << 12) | (dst_reg << 8) | mem_info["off8"], relocs
    if mem_kind == "indr3":
        return (0b00011 << 17) | (alu << 12) | (dst_reg << 8) | (0x3F << 2) | mem_info["ix"], relocs
    if mem_kind == "addr8":
        if mem_info["reloc"] is not None:
            relocs.append({"type": "ADDR8_INV_LO", **mem_info["reloc"]})
        return (0b00010 << 17) | (alu << 12) | (dst_reg << 8) | ((mem_info["addr8"] & 0xFF) ^ 0xFF), relocs
    raise ValueError(f"unhandled memory operand {ops[1]!r}")


# ---------------------------------------------------------------------------
# String Unescaper for .ascii / .asciz / .string
# ---------------------------------------------------------------------------

def _unescape_asm_string(lit: str) -> bytes:
    if len(lit) < 2 or lit[0] != '"' or lit[-1] != '"':
        raise ValueError(f"bad string literal {lit!r}")
    s = lit[1:-1]
    out = bytearray()
    i = 0
    simple = {
        "n": 10, "r": 13, "t": 9, "b": 8, "f": 12, "v": 11,
        "a": 7, "\\": 92, '"': 34, "'": 39, "?": 63,
    }
    while i < len(s):
        ch = s[i]
        if ch != "\\":
            out.append(ord(ch) & 0xFF)
            i += 1
            continue
        i += 1
        if i >= len(s):
            raise ValueError(f"trailing backslash in {lit!r}")
        c = s[i]
        if c in simple:
            out.append(simple[c])
            i += 1
        elif c in "01234567":
            j = i
            while j < len(s) and j - i < 3 and s[j] in "01234567":
                j += 1
            out.append(int(s[i:j], 8) & 0xFF)
            i = j
        elif c == "x":
            m = re.match(r"[0-9a-fA-F]+", s[i + 1:])
            if not m:
                raise ValueError(f"bad hex escape in {lit!r}")
            out.append(int(m.group(0), 16) & 0xFF)
            i += 1 + len(m.group(0))
        else:
            out.append(ord(c) & 0xFF)
            i += 1
    return bytes(out)


# ---------------------------------------------------------------------------
# Two-Pass Relocatable Assembler -> .o816 JSON Object
# ---------------------------------------------------------------------------

def _norm_section(name: str) -> str:
    n = name.strip().strip('"').lower()
    if n.startswith(".text."):
        return ".text"
    if n.startswith(".rodata."):
        return ".rodata"
    if n.startswith(".data."):
        return ".data"
    if n.startswith(".bss."):
        return ".bss"
    return n


def _section_space(sec: str) -> str:
    if sec in CODE_SECTIONS:
        return "code"
    if sec in DATA_SECTIONS or sec.startswith(".page0"):
        return "data"
    return "data"


class SectionBuf:
    def __init__(self, name: str):
        self.name = name
        self.space = _section_space(name)
        self.words: List[int] = []
        self.bytes: List[int] = []
        self.size_only: int = 0
        self.relocs: List[Dict] = []

    @property
    def pos(self) -> int:
        if self.space == "code":
            return len(self.words)
        if self.name in (".bss", ".page0_bss", ".sbss"):
            return self.size_only
        return len(self.bytes)


def assemble(input_path: Path, include_dirs: Optional[List[Path]] = None,
             defs: Optional[Dict[str, int]] = None) -> Dict:
    default_inc = Path(__file__).resolve().parent.parent / "toolchains" / "c816"
    incs = list(include_dirs or [])
    if default_inc.is_dir() and default_inc not in incs:
        incs.append(default_inc)

    pp = Preprocessor(incs, defs or {})
    items = pp.preprocess_file(input_path)

    # Split label prefixes on lines and collect two-pass assembly items
    sections: Dict[str, SectionBuf] = {}
    symbols: Dict[str, Dict] = {}
    equ_syms: Dict[str, int] = dict(defs or {})
    globals_set = set()
    imports_set = set()
    altregsyn = False

    def get_sec(name: str) -> SectionBuf:
        sn = _norm_section(name)
        if sn not in sections:
            sections[sn] = SectionBuf(sn)
        return sections[sn]

    cur_sec = get_sec(".text")

    def resolve_pass1(item):
        if isinstance(item, str):
            return equ_syms.get(item)
        return None

    # Pass 1: discover labels, section sizes, and .equ/.set constants
    stmt_list: List[Tuple[str, str, int, str, bool]] = []
    # Also resolve numeric local labels (0:..9:) into synthetic unique names
    numeric_counts: Dict[str, int] = {}
    local_num_refs: List[Tuple[int, str, str]] = []

    def rewrite_num_local(arg: str, stmt_idx: int) -> str:
        # Handle 1f / 1b tokens
        def repl(m):
            num = m.group(1)
            dirch = m.group(2)
            cnt = numeric_counts.get(num, 0)
            target_idx = cnt + 1 if dirch == "f" else cnt
            return f"__Lnum_{num}_{target_idx}"
        return re.sub(r"\b([0-9])([fb])\b", repl, arg)

    for text, lineno, src_file in items:
        s = text.strip()
        # Leading labels (including numeric labels like 1:)
        while True:
            m_lbl = re.match(r"^([A-Za-z0-9_.@$]+):\s*(.*)$", s)
            if not m_lbl:
                break
            lbl = m_lbl.group(1)
            if lbl.isdigit():
                numeric_counts[lbl] = numeric_counts.get(lbl, 0) + 1
                lbl = f"__Lnum_{lbl}_{numeric_counts[lbl]}"
            symbols[lbl] = {
                "section": cur_sec.name,
                "space": cur_sec.space,
                "offset": cur_sec.pos,
                "global": lbl in globals_set,
            }
            s = m_lbl.group(2).strip()
        if not s:
            continue

        # sym = expr
        m_eq = re.match(r"^([A-Za-z_.@$][A-Za-z0-9_.@$]*)\s*=\s*(.+)$", s)
        if m_eq:
            val = eval_expr(m_eq.group(2), resolve_pass1, require_const=True)
            equ_syms[m_eq.group(1)] = val.const
            continue

        # Directives
        if s.startswith("."):
            parts = s.split(None, 1)
            d = parts[0].lower()
            rest = parts[1].strip() if len(parts) > 1 else ""
            if d == ".altregsyn":
                val = eval_expr(rest, resolve_pass1, require_const=True)
                altregsyn = bool(val.const)
                continue
            if d in (".cpu", ".file", ".ident", ".stabs", ".stabn", ".stabd",
                     ".type", ".size", ".loc", ".local"):
                continue
            if d in (".global", ".globl"):
                for g in split_args(rest):
                    globals_set.add(g)
                    if g in symbols:
                        symbols[g]["global"] = True
                continue
            if d in (".import", ".extern"):
                for imp in split_args(rest):
                    imports_set.add(imp)
                continue
            if d in (".equ", ".set"):
                args = split_args(rest)
                if len(args) != 2:
                    raise ValueError(f"{src_file}:{lineno}: bad {d} {rest!r}")
                val = eval_expr(args[1], resolve_pass1, require_const=True)
                equ_syms[args[0]] = val.const
                continue
            if d in (".text", ".vectors", ".init", ".fini", ".data", ".rodata", ".bss",
                     ".page0_data", ".page0_bss", ".sdata", ".sbss"):
                cur_sec = get_sec(d)
                continue
            if d == ".section":
                sname = rest.split(",")[0].strip()
                cur_sec = get_sec(sname)
                continue
            if d == ".comm" or d == ".lcomm":
                args = split_args(rest)
                cname = args[0]
                sz = eval_expr(args[1], resolve_pass1, require_const=True).const
                bsec = get_sec(".bss")
                symbols[cname] = {
                    "section": bsec.name,
                    "space": bsec.space,
                    "offset": bsec.pos,
                    "global": d == ".comm" or (cname in globals_set),
                }
                bsec.size_only += sz
                continue
            if d == ".align":
                # Keep simple: CR816 BIGGEST_ALIGNMENT=8 bits (1 byte); code is word-addressed
                continue
            if d in (".space", ".skip", ".zero"):
                sz = eval_expr(rest.split(",")[0], resolve_pass1, require_const=True).const
                if cur_sec.space == "code":
                    for _ in range(sz):
                        cur_sec.words.append(0x3FFFFF)
                elif cur_sec.name in (".bss", ".page0_bss", ".sbss"):
                    cur_sec.size_only += sz
                else:
                    cur_sec.bytes.extend([0] * sz)
                continue
            if d in (".byte", ".word", ".short", ".hword", ".long"):
                args = [rewrite_num_local(a, len(stmt_list)) for a in split_args(rest)]
                unit = 1 if d == ".byte" else (2 if d in (".word", ".short", ".hword") else 4)
                if cur_sec.space == "code":
                    # Inside code section, each word directive is 1 22-bit slot?
                    raise ValueError(f"{src_file}:{lineno}: data directive {d} inside code section {cur_sec.name}")
                off = cur_sec.pos
                cur_sec.bytes.extend([0] * (unit * len(args)))
                stmt_list.append((cur_sec.name, f"DATA:{d}:{off}", lineno, "\x00".join(args), altregsyn))
                continue
            if d in (".ascii", ".asciz", ".string"):
                raw_b = _unescape_asm_string(rest)
                if d in (".asciz", ".string"):
                    raw_b += b"\x00"
                if cur_sec.space == "code":
                    raise ValueError(f"{src_file}:{lineno}: string directive inside code section")
                cur_sec.bytes.extend(raw_b)
                continue
            if d == ".dw22":
                pos = cur_sec.pos
                cur_sec.words.append(0)
                stmt_list.append((cur_sec.name, f"INSN:{pos}", lineno, s, altregsyn))
                continue
            raise ValueError(f"{src_file}:{lineno}: unsupported directive {s!r}")

        # Instruction
        if cur_sec.space != "code":
            raise ValueError(f"{src_file}:{lineno}: instruction {s!r} in data section {cur_sec.name}")
        toks = s.split(None, 1)
        mnem = toks[0]
        ops = [rewrite_num_local(a, len(stmt_list)) for a in split_args(toks[1])] if len(toks) > 1 else []
        pos = cur_sec.pos
        cur_sec.words.append(0)
        stmt_list.append((cur_sec.name, f"INSN:{pos}", lineno,
                          mnem + ("\t" + "\x00".join(ops) if ops else ""), altregsyn))

    # Update any globals that were declared after definition
    for g in globals_set:
        if g in symbols:
            symbols[g]["global"] = True

    # Pass 2: encode instructions & data and record relocations
    def make_resolve_pass2(stmt_sec_name: str):
        def _res(item):
            if isinstance(item, str):
                return equ_syms.get(item)
            if isinstance(item, tuple) and len(item) == 3 and item[0] == "DIFF":
                s1 = symbols.get(item[1])
                s2 = symbols.get(item[2])
                if s1 and s2 and s1["section"] == s2["section"]:
                    return s1["offset"] - s2["offset"]
            return None
        return _res

    for sec_name, tag, lineno, payload, stmt_altreg in stmt_list:
        sec = sections[sec_name]
        resolver = make_resolve_pass2(sec_name)
        if tag.startswith("INSN:"):
            word_idx = int(tag.split(":")[1])
            if payload.lower().startswith(".dw22"):
                mnem = ".dw22"
                ops = [payload.split(None, 1)[1].strip()]
            elif "\t" in payload:
                mnem, rest_ops = payload.split("\t", 1)
                ops = rest_ops.split("\x00")
            else:
                mnem = payload
                ops = []
            w, rels = encode_insn(mnem, ops, stmt_altreg, resolver)
            sec.words[word_idx] = w
            for r in rels:
                r["offset"] = word_idx
                sec.relocs.append(r)
        elif tag.startswith("DATA:"):
            _, d, off_s = tag.split(":")
            off = int(off_s)
            unit = 1 if d == ".byte" else (2 if d in (".word", ".short", ".hword") else 4)
            args = payload.split("\x00")
            for idx, a in enumerate(args):
                boff = off + idx * unit
                val, rel = _eval_operand_expr(a, resolver, require_const=False)
                if rel is not None:
                    rtype = {1: "DATA8", 2: "DATA16_BE", 4: "DATA32_BE"}[unit]
                    sec.relocs.append({
                        "type": rtype,
                        "kind": rel["kind"],
                        "offset": boff,
                        "sym": rel["sym"],
                        "addend": rel["addend"],
                        "scale": rel["scale"],
                        "invert_sym": rel["invert_sym"],
                    })
                    val = 0
                for bidx in range(unit):
                    shift = (unit - 1 - bidx) * 8
                    sec.bytes[boff + bidx] = (val >> shift) & 0xFF

    # Serialize .o816 object
    obj_sections = {}
    for sname, sbuf in sections.items():
        if sbuf.pos == 0 and not sbuf.relocs:
            continue
        entry = {
            "space": sbuf.space,
            "relocs": sbuf.relocs,
        }
        if sbuf.space == "code":
            entry["size"] = len(sbuf.words)
            entry["words"] = sbuf.words
        elif sbuf.name in (".bss", ".page0_bss", ".sbss"):
            entry["size"] = sbuf.size_only
            entry["nobits"] = True
        else:
            entry["size"] = len(sbuf.bytes)
            entry["data_hex"] = bytes(sbuf.bytes).hex()
        obj_sections[sname] = entry

    return {
        "format": "cr816-o816-v1",
        "source": input_path.name,
        "sections": obj_sections,
        "symbols": symbols,
        "equs": {k: v for k, v in equ_syms.items() if k in globals_set},
        "imports": sorted(imports_set),
    }


def _parse_defsym(items: List[str]) -> Dict[str, int]:
    defs: Dict[str, int] = {}
    for d in items:
        if "=" in d:
            k, v = d.split("=", 1)
            defs[k.strip()] = int(v.strip(), 0)
        else:
            defs[d.strip()] = 1
    return defs


def main() -> int:
    ap = argparse.ArgumentParser(description="CoolRISC-816 assembler & disassembler")
    ap.add_argument("input", type=Path, help="Input .s assembly file or IF .bin")
    ap.add_argument("-o", "--output", type=Path, help="Output .o816 / .s path")
    ap.add_argument("-I", "--include", action="append", default=[], type=Path,
                    help="Include search directory")
    ap.add_argument("-D", "--defsym", action="append", default=[],
                    help="Define preprocessor/assembler symbol (NAME or NAME=VAL)")
    ap.add_argument("-g", action="store_true", help="Accepted for GCC driver compatibility")
    ap.add_argument("--disasm", action="store_true", help="Disassemble raw 22-bit IF binary")
    ap.add_argument("--raw-tail", action="store_true", help="Include trailing 0x3fffff NOPs")
    ap.add_argument("--verify-roundtrip", action="store_true",
                    help="Verify 100%% bit-exact decode -> assemble round-trip on IF binary")
    args = ap.parse_args()

    if args.verify_roundtrip:
        orig_bytes = args.input.read_bytes()
        words = read_if_words(args.input)
        asm_src = disassemble_words(words, trim_blank_tail=False)
        import tempfile
        with tempfile.TemporaryDirectory() as td:
            asm_p = Path(td) / "roundtrip.s"
            asm_p.write_text(asm_src, encoding="utf-8")
            obj = assemble(asm_p, args.include, _parse_defsym(args.defsym))
        re_words = obj["sections"][".text"]["words"]
        re_bytes = words_to_bytes(re_words)
        if re_bytes != orig_bytes:
            for idx, (a, b) in enumerate(zip(words, re_words)):
                if a != b:
                    mn, ops, _ = decode_word(a)
                    print(f"MISMATCH at word 0x{idx:04x}: orig=0x{a:06x} ({mn} {ops}) != re=0x{b:06x}",
                          file=sys.stderr)
                    return 1
            print(f"SIZE MISMATCH: {len(re_bytes)} != {len(orig_bytes)}", file=sys.stderr)
            return 1
        print(f"ROUNDTRIP_OK {args.input}: {len(words)} words ({len(orig_bytes)}/{len(orig_bytes)} bytes identical)")
        return 0

    if args.disasm:
        words = read_if_words(args.input)
        text = disassemble_words(words, trim_blank_tail=not args.raw_tail)
        if args.output:
            args.output.write_text(text, encoding="utf-8")
        else:
            sys.stdout.write(text)
        return 0

    obj = assemble(args.input, args.include, _parse_defsym(args.defsym))
    out_p = args.output or args.input.with_suffix(".o816")
    out_p.write_text(json.dumps(obj, separators=(",", ":")), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
