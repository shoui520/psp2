#!/usr/bin/env python3
"""Generate LLIntAssembly.h for PSP2 C-loop LLInt from contrib/sce-webkit-361.

Runs Sony's offlineasm Ruby pipeline:
  1. generate_offset_extractor.rb -> <out_dir>/LLIntDesiredOffsets.h
  2. compile LLIntOffsetsExtractor.cpp via tools/sonycc.py (psp2snc)
  3. asm.rb -> <out_dir>/LLIntAssembly.h

Skips regeneration when LLIntAssembly.h is newer than LowLevelInterpreter*.asm.
"""
import os
import subprocess
import sys
from pathlib import Path


def main():
	if len(sys.argv) != 3:
		sys.stderr.write("usage: gen_llint.py <repo_root> <out_dir>\n")
		return 2

	root = Path(sys.argv[1]).resolve()
	out_dir = Path(sys.argv[2]).resolve()
	out_dir.mkdir(parents=True, exist_ok=True)

	webkit = root / "contrib" / "sce-webkit-361"
	jsc = webkit / "Source" / "JavaScriptCore"
	wtf = webkit / "Source" / "WTF"
	ds_jsc = webkit / "DerivedSources_psp2" / "JavaScriptCore"
	inc_wc = root / "sys" / "internal" / "include" / "webcore"
	compat_icu_cfg = root / "vsh" / "browsercore" / "psp2" / "ScePsp2Compat" / "config" / "icu"
	icu_src = root / "contrib" / "icu-4.0.1" / "source"
	mod_cfg = root / "vsh" / "browsercore" / "psp2" / "SceWebKitModule" / "config"

	asm_main = jsc / "llint" / "LowLevelInterpreter.asm"
	asm_inputs = [
		asm_main,
		jsc / "llint" / "LowLevelInterpreter32_64.asm",
		jsc / "llint" / "LowLevelInterpreter64.asm",
		jsc / "llint" / "LLIntOffsetsExtractor.cpp",
		Path(__file__).resolve(),
	]
	out_asm = out_dir / "LLIntAssembly.h"
	if out_asm.is_file():
		out_mt = out_asm.stat().st_mtime
		if all(not p.is_file() or p.stat().st_mtime <= out_mt for p in asm_inputs):
			return 0

	sys.path.insert(0, str(root / "tools"))
	import host  # noqa: E402
	import sonycc  # noqa: E402

	desired = out_dir / "LLIntDesiredOffsets.h"
	obj = out_dir / "LLIntOffsetsExtractor.o"

	subprocess.run(
		[
			"ruby",
			str(jsc / "offlineasm" / "generate_offset_extractor.rb"),
			str(asm_main),
			str(desired),
		],
		cwd=str(webkit),
		check=True,
	)

	sdk = host.sdk()
	defines = [
		"-DNDEBUG",
		"-DSN_TARGET_PSP2",
		"-D__SNC__",
		"-D__PSP2__",
		"-DWTF_PLATFORM_MANX=1",
		"-DWTF_USE_ICU_UNICODE=1",
		"-DWTF_USE_JSVALUE32_64=1",
		"-DUSE_SYSTEM_MALLOC",
		"-DHAVE_INTTYPES_H=1",
		"-DHAVE_MEMORY_H=1",
		"-DHAVE_PTHREAD_H=1",
		"-DHAVE_STDBOOL_H=1",
		"-DHAVE_STDINT_H=1",
		"-DHAVE_STDLIB_H=1",
		"-DHAVE_STRINGS_H=1",
		"-DHAVE_STRING_H=1",
		"-DHAVE_SYS_STAT_H=1",
		"-DHAVE_SYS_TYPES_H=1",
		"-DHAVE_UNISTD_H=1",
		"-DHAVE_VASPRINTF=0",
		"-DHAVE__BOOL=1",
		"-DSTDC_HEADERS=1",
		"-DENABLE_ASSEMBLER=0",
		"-DENABLE_ASSEMBLER_WX_EXCLUSIVE=0",
		"-DENABLE_JIT=0",
		"-DENABLE_YARR_JIT=0",
		"-DENABLE_LLINT=1",
		"-DBUILDING_JavaScriptCore",
	]
	includes = [
		f"-I{mod_cfg}",
		f"-I{out_dir}",
		f"-I{jsc}",
		f"-I{webkit / 'Source'}",
		f"-I{wtf}",
		f"-I{wtf / 'wtf'}",
		f"-I{jsc / 'API'}",
		f"-I{jsc / 'assembler'}",
		f"-I{jsc / 'bytecode'}",
		f"-I{jsc / 'bytecompiler'}",
		f"-I{jsc / 'debugger'}",
		f"-I{jsc / 'dfg'}",
		f"-I{jsc / 'disassembler'}",
		f"-I{jsc / 'disassembler' / 'udis86'}",
		f"-I{jsc / 'ForwardingHeaders'}",
		f"-I{jsc / 'heap'}",
		f"-I{jsc / 'interpreter'}",
		f"-I{jsc / 'jit'}",
		f"-I{jsc / 'jit_detached'}",
		f"-I{jsc / 'llint'}",
		f"-I{jsc / 'parser'}",
		f"-I{jsc / 'profiler'}",
		f"-I{jsc / 'runtime'}",
		f"-I{jsc / 'tools'}",
		f"-I{jsc / 'yarr'}",
		f"-I{ds_jsc}",
		f"-I{inc_wc}",
		f"-I{inc_wc / 'psp2-compat'}",
		f"-I{compat_icu_cfg}",
		f"-I{icu_src / 'common'}",
		f"-I{icu_src / 'i18n'}",
		f"-I{sdk / 'target'}",
		f"-I{sdk / 'target' / 'include'}",
		f"-I{sdk / 'target' / 'include_common'}",
	]
	extra = [
		"-Xssp=strong",
		"-Xstd=cpp11",
		"--multibyte_chars",
		"-fno-exceptions",
		"-fno-rtti",
		"--diag_suppress=68,112,129,186,369,613,1614,1773,1778,1786",
	]
	ok = sonycc.compile_one(
		jsc / "llint" / "LLIntOffsetsExtractor.cpp",
		obj,
		"snc",
		defines,
		includes,
		"-O2",
		extra=extra,
	)
	if not ok:
		return 1

	subprocess.run(
		[
			"ruby",
			str(jsc / "offlineasm" / "asm.rb"),
			str(asm_main),
			str(obj),
			str(out_asm),
		],
		cwd=str(webkit),
		check=True,
	)
	return 0


if __name__ == "__main__":
	sys.exit(main())
