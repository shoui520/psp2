#!/usr/bin/env python3
"""PS1 BIOS 4-mode adaptive LZSS compressor / decompressor (POPS NTSC Shell).

Format (as decoded by shell_ntsc/lzss_stub.S):
  - 4-byte little-endian header: 24-bit uncompressed size + 0x00 byte
  - Sequence of chunks of up to 30 tokens, each preceded by a 4-byte big-endian
    tag word:
      bits 31..2: 30 token flags, MSB-first (0 = 1-byte literal, 1 = 2-byte BE
                  back-reference)
      bits  1..0: mode in {0, 1, 2, 3}:
                    len_shift = 14 - mode
                    dist_mask = 0x3fff >> mode   (max_dist = dist_mask + 1)
                    max_len   = (0xffff >> len_shift) + 3
                  Each back-reference encodes:
                    ((length - 3) << len_shift) | (dist - 1)
  - Zero-padded to a 4-byte boundary.

Encoder heuristic (exact match against the Sony POPS PSX BIOS image):
  - For each chunk, simulate all 4 modes greedily for up to 30 tokens using
    the longest match in [pos - max_dist, pos - 1] (minimum length 3, nearest
    distance wins ties).
  - Select the mode maximizing input bytes covered (breaking EOF ties by fewest
    output bytes, then mode priority [0, 3, 2, 1]).
"""

import argparse
import struct
import sys


def _encode_chunk(data: bytes, pos: int, mode: int):
    n = len(data)
    len_shift = 14 - mode
    dist_mask = 0x3FFF >> mode
    max_dist = dist_mask + 1
    max_len = (0xFFFF >> len_shift) + 3

    cur = pos
    flags = 0
    payload = bytearray()
    toks = 0

    while toks < 30 and cur < n:
        lim = n - cur
        if lim > max_len:
            lim = max_len
        bl = 0
        bd = 0
        if lim >= 3:
            start = cur - max_dist
            if start < 0:
                start = 0
            pat = data[cur : cur + 3]
            q = data.rfind(pat, start, cur + 2)
            while q != -1 and q < cur:
                l = 3
                while l < lim and data[q + l] == data[cur + l]:
                    l += 1
                if l > bl:
                    bl = l
                    bd = cur - q
                    if bl == lim:
                        break
                q = data.rfind(pat, start, q + 2)

        if bl >= 3:
            flags |= 1 << (31 - toks)
            word = ((bl - 3) << len_shift) | (bd - 1)
            payload.append((word >> 8) & 0xFF)
            payload.append(word & 0xFF)
            cur += bl
        else:
            payload.append(data[cur])
            cur += 1
        toks += 1

    tag = flags | mode
    return cur - pos, toks, struct.pack(">I", tag) + bytes(payload)


def compress(data: bytes, with_trailer: bool = False) -> bytes:
    n = len(data)
    if n >= (1 << 24):
        raise ValueError(f"input too large for 24-bit header: {n}")

    out = bytearray(struct.pack("<I", n))
    pos = 0
    while pos < n:
        best_mode = 0
        best_inp, best_toks, best_chunk = _encode_chunk(data, pos, 0)
        best_key = (best_inp, -best_toks)
        for mode in (3, 2, 1):
            inp, toks, chunk = _encode_chunk(data, pos, mode)
            key = (inp, -toks)
            if key > best_key:
                best_mode = mode
                best_inp = inp
                best_toks = toks
                best_chunk = chunk
                best_key = key
        out.extend(best_chunk)
        pos += best_inp

    while len(out) & 3:
        out.append(0)

    if with_trailer:
        out.extend(struct.pack("<I", len(out)))

    return bytes(out)


def decompress(comp: bytes) -> bytes:
    if len(comp) < 4:
        raise ValueError("compressed stream too short")
    uncomp_size = comp[0] | (comp[1] << 8) | (comp[2] << 16)
    pos = 4
    out = bytearray()

    while len(out) < uncomp_size:
        tag = struct.unpack_from(">I", comp, pos)[0]
        pos += 4
        mode = tag & 3
        len_shift = 14 - mode
        dist_mask = 0x3FFF >> mode
        for k in range(30):
            if len(out) >= uncomp_size:
                break
            if ((tag >> (31 - k)) & 1) == 0:
                out.append(comp[pos])
                pos += 1
            else:
                word = (comp[pos] << 8) | comp[pos + 1]
                pos += 2
                dist = (word & dist_mask) + 1
                length = (word >> len_shift) + 3
                for _ in range(length):
                    out.append(out[-dist])

    return bytes(out)


def main() -> int:
    ap = argparse.ArgumentParser(description="PS1 BIOS 4-mode adaptive LZSS tool")
    ap.add_argument("-d", "--decompress", action="store_true", help="decompress input")
    ap.add_argument(
        "--trailer",
        action="store_true",
        help="append 4-byte LE compressed size trailer (used by lzss_stub.S)",
    )
    ap.add_argument("input", help="input binary file")
    ap.add_argument("output", help="output binary file")
    args = ap.parse_args()

    data = open(args.input, "rb").read()
    res = decompress(data) if args.decompress else compress(data, with_trailer=args.trailer)
    open(args.output, "wb").write(res)
    return 0


if __name__ == "__main__":
    sys.exit(main())
