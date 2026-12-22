"""Recompile a configured module with Sony's compiler and relink it.

build_sony.py DEVPATH --build-dir DIR --output-dir DIR --compiler gcc48|snc
    [--source-compiler SOURCE=gcc48|snc ...] [--link-map FILE]

Reads CMake's actual compile/link recipes (the build configured with
cmake -S src -B DIR -DFW=<FW>), including per-source options. C and C++ objects are
compiled by sonycc.py with Sony's compiler; assembler objects and import stub
archives come from the configured build. The SDK linker and the configured packaging
steps produce a separate raw ELF/VELF. Does not change the input build.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import elfsections
import sonycc
from buildrecipe import compile_recipes, compile_options, read_flags

ROOT = sonycc.ROOT
_ELFSECTIONS_SHA = hashlib.sha256(Path(elfsections.__file__).read_bytes()).hexdigest()[:16]

try:
    _PSP2TOOLS = None if os.environ.get('PSP2TOOLS_DISABLE') == '1' else __import__('psp2tools')
except ImportError:
    _PSP2TOOLS = None


def _rust_bin(name):
    if os.environ.get('PSP2TOOLS_DISABLE') == '1':
        return None
    rdir = os.environ.get('PSP2_RUST_BIN')
    if rdir:
        cand = Path(rdir) / name
        if cand.is_file() and os.access(cand, os.X_OK):
            return str(cand)
    return shutil.which(name)


def _object_for_ld_fast(raw_bytes, split_flag):
    if _PSP2TOOLS is not None:
        return _PSP2TOOLS.object_for_ld(raw_bytes, split_flag)
    return elfsections.object_for_ld(raw_bytes, split=split_flag)


def _linked_rela_to_rel_fast(raw_bytes):
    if _PSP2TOOLS is not None:
        return _PSP2TOOLS.linked_rela_to_rel(raw_bytes)
    return elfsections.linked_rela_to_rel(raw_bytes)


def rel_path(devpath):
    """Source folder below src/ of a device path (os0:kd/sysmem.skprx -> os0/kd/sysmem)."""
    part, path = devpath.split(':', 1)
    return part + '/' + re.sub(r'\.(skprx|suprx|self|elf|bin)$', '', path)


def build_module(devpath, build_dir, output_dir, compiler, source_compilers=None,
                 link_map=None, jobs=8, reuse_objects=None, quiet=False):
    """Compile (in parallel, skipping any prebuilt paths in reuse_objects) and link a module.

    Returns (velf_or_raw_path, compiled_objects_by_source, compilers_used).
    compiled_objects_by_source maps resolved source Path -> raw compiler object Path
    (before SNC RELA->REL conversion, suitable for function verification).
    """
    source_compilers = dict(source_compilers or {})
    reuse_objects = {Path(k).resolve(): Path(v).resolve() for k, v in (reuse_objects or {}).items()}
    rel = rel_path(devpath)
    target = rel.replace('/', '_')
    cwd = Path(build_dir).resolve() / rel
    cmake = cwd / 'CMakeFiles' / (target + '.dir')
    out = Path(output_dir).resolve()
    if out == cwd or cwd in out.parents:
        raise ValueError('output must be separate from the input module build')
    out.mkdir(parents=True, exist_ok=True)
    flags = read_flags(cmake / 'flags.make')
    recipes = compile_recipes((cmake / 'build.make').read_text(), flags, cwd)
    link = shlex.split((cmake / 'link.txt').read_text())

    batch = []
    entries = []  # (link_index, source, candidate, source_kind, defines, opt, reused)
    compilers_used = set()
    for index, token in enumerate(link):
        if not token.endswith(('.o', '.obj')):
            continue
        obj = (cwd / token).resolve()
        recipe = recipes.get(obj)
        if recipe is None:
            raise ValueError(f'missing compile recipe for {obj}')
        source = (cwd / recipe[recipe.index('-c') + 1]).resolve()
        if source.suffix not in ('.c', '.cpp', '.cc', '.cxx'):
            continue
        candidate = out / obj.relative_to(cwd)
        options = compile_options(recipe)
        defines, includes = options['defines'], options['includes']
        opt, extra = options['opt'], options['extra']
        source_kind = source_compilers.pop(source, sonycc.source_compiler(defines, compiler))
        compilers_used.add(source_kind)
        reused = reuse_objects.get(source)
        entries.append((index, source, candidate, source_kind, defines, opt, reused))
        if reused is not None and reused.is_file():
            candidate.parent.mkdir(parents=True, exist_ok=True)
            if reused != candidate.resolve():
                shutil.copy2(reused, candidate)
        else:
            batch.append(dict(
                key=str(index), src=source, out=candidate, kind=source_kind,
                defines=defines, includes=includes, opt=opt, extra=extra,
                mode=options['mode'],
            ))
    if source_compilers:
        raise ValueError('source compiler selection was not present in the link recipe')

    if batch:
        results = sonycc.compile_batch(batch, workers=jobs)
        for index, source, candidate, source_kind, defines, opt, reused in entries:
            if reused is not None and reused.is_file():
                continue
            ok, err = results[str(index)]
            if not quiet:
                print(f'{source_kind} {opt} {source.relative_to(ROOT)}', flush=True)
            if not ok:
                if err:
                    sys.stderr.write(err)
                raise SystemExit(1)

    def _prepare_link_obj(entry):
        index, source, candidate, source_kind, defines, opt, reused = entry
        raw_bytes = candidate.read_bytes()
        link_obj = candidate
        if any(h['type'] in (4, 17) for h in elfsections.Sections(raw_bytes).headers):
            split_flag = sonycc.STRIP_UNUSED in defines
            converted = candidate.with_suffix('.rel.o')
            stamp_path = candidate.with_suffix('.rel.o.stamp')
            want_stamp = f'{_ELFSECTIONS_SHA}:{int(split_flag)}:{hashlib.sha256(raw_bytes).hexdigest()}'
            up_to_date = False
            if converted.is_file() and stamp_path.is_file():
                try:
                    up_to_date = (stamp_path.read_text() == want_stamp)
                except OSError:
                    up_to_date = False
            if not up_to_date:
                rel_bytes = _object_for_ld_fast(raw_bytes, split_flag)
                tmp_conv = converted.with_name(f'.{converted.name}.{os.getpid()}.tmp')
                tmp_conv.write_bytes(rel_bytes)
                os.replace(tmp_conv, converted)
                stamp_path.write_text(want_stamp)
            link_obj = converted
        return index, source, candidate, link_obj

    compiled_by_source = {}
    if len(entries) >= 8 and jobs > 1:
        with ThreadPoolExecutor(max_workers=min(jobs, 8)) as ex:
            prepared = list(ex.map(_prepare_link_obj, entries))
    else:
        prepared = [_prepare_link_obj(e) for e in entries]
    for index, source, candidate, link_obj in prepared:
        compiled_by_source[source] = candidate
        link[index] = str(link_obj)

    raw = out / target
    velf = raw.with_suffix('.velf')
    link[link.index('-o') + 1] = str(raw)
    map_path = raw.with_name(raw.name + '.map')
    link = ['-Wl,-Map=' + str(map_path) if t.startswith('-Wl,-Map=') else t for t in link]
    if link_map is not None:
        map_path = Path(link_map).resolve()
        map_path.parent.mkdir(parents=True, exist_ok=True)
        link.append('-Wl,-Map,' + str(map_path))
    subprocess.run(link, cwd=cwd, check=True)
    dbg_bin = _rust_bin('psp2-dbginfo')
    if dbg_bin:
        subprocess.run([dbg_bin, str(raw), str(map_path), str(cwd)], check=True)
    else:
        subprocess.run([sys.executable, str(ROOT / 'tools/dbginfo.py'), str(raw), str(map_path),
                        str(cwd)], check=True)
    packaged_raw = raw
    raw_elf_bytes = raw.read_bytes()
    if any(h['type'] == 4 for h in elfsections.Sections(raw_elf_bytes).headers):
        packaged_raw = raw.with_suffix('.rel.elf')
        packaged_raw.write_bytes(_linked_rela_to_rel_fast(raw_elf_bytes))
    packaging_make = cwd / 'CMakeFiles' / (target + '_velf.dir') / 'build.make'
    if not packaging_make.exists():
        return raw, compiled_by_source, compilers_used
    packaging = packaging_make.read_text()
    mkprx_marker = 'psp2-mkprx elf ' if 'psp2-mkprx elf ' in packaging else ('/mkprx.py elf ' if '/mkprx.py elf ' in packaging else None)
    sce_layout = mkprx_marker is not None
    markers = (mkprx_marker,) if sce_layout else ('vita-elf-create ', '/fixup_velf.py ', '/fixup_unwind.py ')
    mkprx_bin = _rust_bin('psp2-mkprx') if sce_layout else None
    for marker in markers:
        lines = [line.strip() for line in packaging.splitlines()
                 if '&& ' in line and marker in line]
        if not lines and marker == '/fixup_unwind.py ':
            continue
        if len(lines) != 1:
            raise ValueError(f'expected one configured packaging command for {marker}')
        line = lines[0]
        command = shlex.split(line.split('&&', 1)[1])
        if sce_layout:
            elf_idx = command.index('elf')
            if mkprx_bin:
                command = [mkprx_bin] + command[elf_idx:]
            elif command[0].endswith('psp2-mkprx'):
                command = [sys.executable, str(ROOT / 'tools/mkprx.py')] + command[elf_idx:]
        command = [str(packaged_raw) if word in (target, str(cwd / target)) else
                   str(velf) if word in (target + '.velf', str(cwd / (target + '.velf'))) else word
                   for word in command]
        subprocess.run(command, cwd=cwd, check=True)
    return velf, compiled_by_source, compilers_used


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('devpath')
    parser.add_argument('--build-dir', type=Path, required=True)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--compiler', choices=('gcc48', 'snc'), required=True)
    parser.add_argument('--source-compiler', action='append', default=[],
                        metavar='SOURCE=COMPILER',
                        help='compiler for a source in an original mixed-compiler module')
    parser.add_argument('--link-map', type=Path,
                        help='write diagnostic linker map (does not change compiler options)')
    parser.add_argument('--jobs', '-j', type=int, default=8,
                        help='parallel compiler workers (default 8)')
    parser.add_argument('--reuse-objects', type=Path,
                        help='JSON mapping {source_path: prebuilt_object_path}')
    args = parser.parse_args()
    source_compilers = {}
    for item in args.source_compiler:
        source, separator, compiler = item.rpartition('=')
        if not separator or compiler not in ('gcc48', 'snc'):
            parser.error('--source-compiler requires SOURCE=gcc48 or SOURCE=snc')
        source = Path(source).resolve()
        if not source.is_file() or source in source_compilers:
            parser.error('source compiler requires a unique existing source')
        source_compilers[source] = compiler
    reuse = json.loads(args.reuse_objects.read_text()) if args.reuse_objects else None
    try:
        out_path, _, _ = build_module(
            args.devpath, args.build_dir, args.output_dir, args.compiler,
            source_compilers=source_compilers, link_map=args.link_map,
            jobs=args.jobs, reuse_objects=reuse,
        )
    except ValueError as ex:
        parser.error(str(ex))
    print(out_path)


if __name__ == '__main__':
    main()
