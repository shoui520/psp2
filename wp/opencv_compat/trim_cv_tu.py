#!/usr/bin/env python3
"""Wrap unused (Sony-stripped) OpenCV 2.1.0 function bodies in #if 0 at build time
so contrib/opencv-2.1.0/ stays pristine and SNC 0.996 (single .text per TU) does
not pull in uncalled symbols missing from Sony's Welcome Park binary."""
import os
import sys


def load_spec(spec_path, key):
    ranges = []
    inlines = set()
    noinlines = set()
    with open(spec_path, "r", encoding="utf-8") as f:
        for raw in f:
            line = raw.split("#", 1)[0].strip()
            if not line or ":" not in line:
                continue
            k, rest = line.split(":", 1)
            if k.strip() != key:
                continue
            for tok in rest.split():
                if tok.startswith("@inline:"):
                    inlines.add(int(tok.split(":", 1)[1]))
                elif tok.startswith("@noinline:"):
                    noinlines.add(int(tok.split(":", 1)[1]))
                else:
                    s, e = tok.split("-", 1)
                    ranges.append((int(s), int(e)))
    return ranges, inlines, noinlines


def merge_ranges(ranges):
    if not ranges:
        return []
    ranges = sorted(ranges)
    merged = [ranges[0]]
    for s, e in ranges[1:]:
        ps, pe = merged[-1]
        if s <= pe + 1:
            merged[-1] = (ps, max(pe, e))
        else:
            merged.append((s, e))
    return merged


def main():
    inlines = set()
    noinlines = set()
    if len(sys.argv) >= 5 and sys.argv[1] == "--spec":
        spec_path, src_path, dst_path = sys.argv[2], sys.argv[3], sys.argv[4]
        key = os.path.basename(src_path)
        ranges, inlines, noinlines = load_spec(spec_path, key)
    elif len(sys.argv) >= 4:
        src_path, dst_path = sys.argv[1], sys.argv[2]
        ranges = []
        for spec in sys.argv[3:]:
            s, e = spec.split("-", 1)
            ranges.append((int(s), int(e)))
    else:
        sys.exit("usage: trim_cv_tu.py [--spec <file>] <src> <dst> [start-end ...]")

    ranges = merge_ranges(ranges)
    lines = open(src_path, "r", encoding="latin-1").read().splitlines(True)
    out = []
    starts = {s: e for s, e in ranges}
    ends = {e for _, e in ranges}
    for idx, line in enumerate(lines, 1):
        if idx in starts:
            out.append("#if 0 /* stripped by Sony in Welcome Park */\n")
        if idx in inlines:
            out.append("inline __attribute__((always_inline)) " + line)
        elif idx in noinlines:
            out.append("__attribute__((noinline)) " + line)
        else:
            out.append(line)
        if idx in ends:
            out.append("#endif\n")
    with open(dst_path, "w", encoding="latin-1") as f:
        f.writelines(out)


if __name__ == "__main__":
    main()
