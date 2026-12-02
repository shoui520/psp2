#!/usr/bin/env python3
"""
Self-contained PSP2 Cg shader compiler, embedded GXP C-table emitter, and
Iroha .vsd archive packer for Welcome Park (wp/).

Uses Sony's psp2cgc.exe from $PSP2_SDK (native on Windows, via Wine on
macOS/Linux using tools/host.py conventions). Zero hardcoded machine paths.
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
import platform
import shutil
import struct
import subprocess
import sys
import zlib


def find_psp2cgc():
    sdk = os.environ.get("PSP2_SDK", "")
    if not sdk:
        sys.exit("wp_cgc.py: PSP2_SDK environment variable is not set")
    cgc = os.path.join(sdk, "host_tools", "bin", "psp2cgc.exe")
    if not os.path.isfile(cgc):
        sys.exit(f"wp_cgc.py: missing psp2cgc.exe at {cgc}")
    return cgc


def run_cgc_cmd(cgc_exe, args):
    if platform.system() == "Windows":
        cmd = [cgc_exe] + args
    else:
        wine = os.environ.get("WINE") or shutil.which("wine64") or shutil.which("wine")
        if not wine:
            sys.exit("wp_cgc.py: WINE not set and wine/wine64 not found on PATH")
        cmd = [wine, cgc_exe] + args
    return subprocess.run(cmd, capture_output=True, text=True)


def compile_one_cg(cgc_exe, src_path, out_gxp, profile, defines=None, entry="main", include_dirs=None, cache_dir=None):
    defines = defines or []
    include_dirs = include_dirs or []
    os.makedirs(os.path.dirname(os.path.abspath(out_gxp)), exist_ok=True)

    cache_path = None
    if cache_dir:
        os.makedirs(cache_dir, exist_ok=True)
        h = hashlib.sha256()
        h.update(profile.encode())
        h.update(entry.encode())
        h.update("\0".join(sorted(defines)).encode())
        with open(src_path, "rb") as f:
            h.update(f.read())
        for inc in include_dirs:
            if os.path.isdir(inc):
                for fn in sorted(os.listdir(inc)):
                    if fn.endswith((".cg", ".cgh", ".h")):
                        with open(os.path.join(inc, fn), "rb") as f:
                            h.update(f.read())
        cache_path = os.path.join(cache_dir, h.hexdigest() + ".gxp")
        if os.path.isfile(cache_path):
            data = open(cache_path, "rb").read()
            if data[:4] == b"GXP\x00":
                with open(out_gxp, "wb") as f:
                    f.write(data)
                return data

    args = ["-profile", profile, "-O3", "-entry", entry, "-o", out_gxp]
    for inc in include_dirs:
        args.append(f"-I{inc}")
    for d in defines:
        args.append(f"-D{d}")
    args.append(src_path)

    res = run_cgc_cmd(cgc_exe, args)
    if res.returncode != 0 or not os.path.isfile(out_gxp):
        raise RuntimeError(
            f"psp2cgc failed ({res.returncode}) for {src_path} [{profile}] {defines}:\n"
            f"{res.stdout}\n{res.stderr}"
        )
    data = open(out_gxp, "rb").read()
    if data[:4] != b"GXP\x00":
        raise RuntimeError(f"psp2cgc produced invalid GXP magic for {out_gxp}")
    if cache_path:
        with open(cache_path, "wb") as f:
            f.write(data)
    return data


def vsd_name_hash(name):
    return zlib.crc32(name.encode("ascii")) & 0xFFFFFFFF


def cmd_compile(args):
    cgc = find_psp2cgc()
    compile_one_cg(
        cgc, args.input, args.output, args.profile,
        defines=args.define or [], entry=args.entry,
        include_dirs=args.include or [], cache_dir=args.cache_dir,
    )


def cmd_embed_bundle(args):
    cgc = find_psp2cgc()
    with open(args.manifest, "r", encoding="utf-8") as f:
        spec = json.load(f)

    base_dir = os.path.dirname(os.path.abspath(args.manifest))
    include_dirs = [os.path.join(base_dir, d) for d in spec.get("include_dirs", [])]
    work_dir = args.work_dir
    os.makedirs(work_dir, exist_ok=True)
    cache_dir = args.cache_dir or os.path.join(work_dir, "_cache")

    shaders = spec["shaders"]
    compiled = [None] * len(shaders)

    def _job(idx, item):
        src = os.path.join(base_dir, item["source"])
        out_gxp = os.path.join(work_dir, f"{item['symbol']}.gxp")
        data = compile_one_cg(
            cgc, src, out_gxp, item["profile"],
            defines=item.get("defines", []),
            entry=item.get("entry", "main"),
            include_dirs=include_dirs,
            cache_dir=cache_dir,
        )
        return idx, data

    workers = max(1, min(args.jobs, 6))
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        futs = [ex.submit(_job, i, it) for i, it in enumerate(shaders)]
        for fut in concurrent.futures.as_completed(futs):
            idx, data = fut.result()
            compiled[idx] = data

    # Emit header
    os.makedirs(os.path.dirname(os.path.abspath(args.out_h)), exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(args.out_c)), exist_ok=True)
    guard = spec["header_guard"]
    prefix = spec["table_prefix"]

    with open(args.out_h, "w", encoding="utf-8") as fh:
        fh.write(f"#ifndef {guard}\n#define {guard}\n\n")
        fh.write("#include <stddef.h>\n#include <stdint.h>\n\n")
        fh.write("#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n")
        fh.write(f"typedef struct {prefix}ShaderBlob {{\n")
        fh.write("\tconst char *name;\n")
        fh.write("\tconst uint8_t *gxpData;\n")
        fh.write("\tuint32_t gxpSize;\n")
        fh.write("\tuint32_t stage;\n")
        fh.write(f"}} {prefix}ShaderBlob;\n\n")
        for it in shaders:
            fh.write(f"extern const uint8_t {it['symbol']}[];\n")
            fh.write(f"extern const uint32_t {it['symbol']}_size;\n")
        fh.write(f"\nextern const {prefix}ShaderBlob {prefix}_shaders[];\n")
        fh.write(f"extern const uint32_t {prefix}_shader_count;\n\n")
        fh.write("#ifdef __cplusplus\n}\n#endif\n\n#endif\n")

    with open(args.out_c, "w", encoding="utf-8") as fc:
        fc.write(f"#include \"{os.path.basename(args.out_h)}\"\n\n")
        for it, data in zip(shaders, compiled):
            sym = it["symbol"]
            fc.write(f"const uint8_t {sym}[{len(data)}] __attribute__((aligned(16))) = {{\n")
            for off in range(0, len(data), 16):
                chunk = data[off:off + 16]
                fc.write("\t" + ", ".join(f"0x{b:02x}" for b in chunk) + ",\n")
            fc.write("};\n")
            fc.write(f"const uint32_t {sym}_size = {len(data)}U;\n\n")

        fc.write(f"const {prefix}ShaderBlob {prefix}_shaders[{len(shaders)}] = {{\n")
        for it, data in zip(shaders, compiled):
            stage = 1 if it["profile"] == "sce_fp_psp2" else 0
            fc.write(f"\t{{ \"{it['name']}\", {it['symbol']}, {len(data)}U, {stage}U }},\n")
        fc.write("};\n")
        fc.write(f"const uint32_t {prefix}_shader_count = {len(shaders)}U;\n")

    print(f"wp_cgc.py: embedded {len(shaders)} GXP shaders -> {args.out_c}")


def cmd_pack_vsd(args):
    cgc = find_psp2cgc()
    with open(args.manifest, "r", encoding="utf-8") as f:
        spec = json.load(f)

    base_dir = os.path.dirname(os.path.abspath(args.manifest))
    include_dirs = [os.path.join(base_dir, d) for d in spec.get("include_dirs", [])]
    work_dir = args.work_dir
    os.makedirs(work_dir, exist_ok=True)
    cache_dir = args.cache_dir or os.path.join(work_dir, "_cache")

    profile = spec["profile"]
    stage_tag = spec["stage_tag"]
    entries = spec["entries"]
    flags = spec["flags"]
    aux_entries = spec["aux"]

    # Deduplicate identical (source, entry, defines) compilations while still
    # emitting every single key entry in the VSD table.
    compiled_raw = [None] * len(entries)

    def _job(idx, item):
        src = os.path.join(base_dir, item["source"])
        out_gxp = os.path.join(work_dir, f"k_{item['key']:08x}.gxp")
        data = compile_one_cg(
            cgc, src, out_gxp, profile,
            defines=item.get("defines", []),
            entry=item.get("entry", "main"),
            include_dirs=include_dirs,
            cache_dir=cache_dir,
        )
        return idx, data

    workers = max(1, min(args.jobs, 6))
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        futs = [ex.submit(_job, i, it) for i, it in enumerate(entries)]
        for fut in concurrent.futures.as_completed(futs):
            idx, data = fut.result()
            compiled_raw[idx] = data

    # Build VSD binary matching Welcome Park's exact "VSD\0" v0x9300 format:
    #   0x00: "VSD\0", 0, 0x9300, stage_tag
    #   0x10: count, table_off (0x30), data_off, flag_count
    #   0x20: flag_off, aux_count, aux_off, 0
    #   table_off: count * 16B (key, uncomp_sz, comp_sz, data_offset)
    #   flag_off : flag_count * 16B (hash, mask, shift_nvals, str_off)
    #   aux_off  : aux_count * 16B (hash, str_off, key, 0)
    #   data_off : payloads, each = 4B crc32 + zlib(raw_gxp)
    #   tail     : NUL-terminated ASCII string table for flag & aux names
    cnt = len(entries)
    tbl_off = 0x30
    flg_off = tbl_off + cnt * 16
    aux_off = flg_off + len(flags) * 16
    data_off = (aux_off + len(aux_entries) * 16 + 15) & ~15

    payloads = bytearray()
    tbl_rows = []
    for it, raw in zip(entries, compiled_raw):
        comp = zlib.compress(raw, 9)
        crc = zlib.crc32(raw) & 0xFFFFFFFF
        doff = data_off + len(payloads)
        payloads += struct.pack("<I", crc)
        payloads += comp
        tbl_rows.append((it["key"], len(raw), len(comp), doff))

    str_base = data_off + len(payloads)
    str_blob = bytearray()

    def add_str(s):
        off = str_base + len(str_blob)
        str_blob.extend(s.encode("ascii") + b"\x00")
        return off

    flg_rows = []
    for fl in flags:
        soff = add_str(fl["name"])
        h = fl.get("hash", vsd_name_hash(fl["name"]))
        flg_rows.append((h, fl["mask"], fl["shift_nvals"], soff))

    aux_rows = []
    for ax in aux_entries:
        soff = add_str(ax["name"])
        h = ax.get("hash", vsd_name_hash(ax["name"]))
        aux_rows.append((h, soff, ax["key"], 0))

    out = bytearray()
    out += struct.pack(
        "<4sIIIIIIIIIII",
        b"VSD\x00", 0, 0x9300, stage_tag,
        cnt, tbl_off, data_off, len(flags),
        flg_off, len(aux_entries), aux_off, 0,
    )
    for row in tbl_rows:
        out += struct.pack("<IIII", *row)
    for row in flg_rows:
        out += struct.pack("<IIII", *row)
    for row in aux_rows:
        out += struct.pack("<IIII", *row)
    while len(out) < data_off:
        out.append(0)
    out += payloads
    out += str_blob

    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    with open(args.output, "wb") as f:
        f.write(out)
    print(f"wp_cgc.py: packed {cnt} GXP shaders ({len(out)} B) -> {args.output}")


def main():
    ap = argparse.ArgumentParser(description="Welcome Park PSP2 Cg shader compiler & VSD packer")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_c = sub.add_parser("compile")
    p_c.add_argument("input")
    p_c.add_argument("-o", "--output", required=True)
    p_c.add_argument("-p", "--profile", required=True, choices=["sce_vp_psp2", "sce_fp_psp2"])
    p_c.add_argument("-D", "--define", action="append")
    p_c.add_argument("-I", "--include", action="append")
    p_c.add_argument("-e", "--entry", default="main")
    p_c.add_argument("--cache-dir")

    p_e = sub.add_parser("embed-bundle")
    p_e.add_argument("manifest")
    p_e.add_argument("--out-c", required=True)
    p_e.add_argument("--out-h", required=True)
    p_e.add_argument("--work-dir", required=True)
    p_e.add_argument("--cache-dir")
    p_e.add_argument("-j", "--jobs", type=int, default=4)

    p_v = sub.add_parser("pack-vsd")
    p_v.add_argument("manifest")
    p_v.add_argument("-o", "--output", required=True)
    p_v.add_argument("--work-dir", required=True)
    p_v.add_argument("--cache-dir")
    p_v.add_argument("-j", "--jobs", type=int, default=4)

    args = ap.parse_args()
    if args.cmd == "compile":
        cmd_compile(args)
    elif args.cmd == "embed-bundle":
        cmd_embed_bundle(args)
    elif args.cmd == "pack-vsd":
        cmd_pack_vsd(args)


if __name__ == "__main__":
    main()
