"""Compile one source with the compiler Sony used for its module.

Sony built the firmware with two compilers: GCC 4.8.3 20140320 (SCEI rev. 5.3.3), Sony's
build of CodeSourcery's GCC, reproduced by that CodeSourcery release with the project's
corrections (toolchains/build-csl.sh; kernel, LibKernel, some libraries), and SNC 3.57 from
the SDK (most user libraries and apps).
compile_one() runs either with Sony's flags; build_sony.py builds whole modules with it.

How each compiler runs on this host (natively, in Lima, in WSL2, through Wine) and where
the toolchains and the SDK are is decided by host.py.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import host  # noqa: E402

ROOT = host.ROOT
HERE = ROOT / 'tools'
TOOLCHAINS = host.toolchains()
# the project's GCC 4.8 (a Linux program); GCC48_TOOLCHAIN picks another build there,
# GCC48_DRIVER=g++ the C++ driver
GCC48 = TOOLCHAINS / os.environ.get('GCC48_TOOLCHAIN', 'csl-4.8-2014.05-strong-strd') / \
	'bin' / ('arm-none-eabi-' + os.environ.get('GCC48_DRIVER', 'gcc'))

# Sony's GCC 4.8 flags (compile_one, and the CMake build: cmake/toolchain.cmake): the target,
# the code generation, and the freestanding kernel (arm-none-eabi defaults to short enums;
# Sony's ABI has int-sized enums)
GCC48_TARGET = ('-mcpu=cortex-a9', '-mfloat-abi=softfp', '-mfpu=neon')
GCC48_CODE = ('-fno-optimize-sibling-calls', '-fno-delete-null-pointer-checks', '-fno-section-anchors',
	      '-fno-shrink-wrap')
GCC48_FREESTANDING = ('-fno-short-enums', '-ffreestanding', '-fno-builtin')

# compile_one's own Sony flags; the module's other -f options (MODULE_COMPILE_OPTIONS:
# how Sony built that module) come from the module's build
DEFAULT_F = ('-fstack-protector-strong', *GCC48_CODE, *GCC48_FREESTANDING)

# SNC: Sony's macro spellings; the tree's headers come before the SDK's
SNC_DEFINES = ('-DSCE_DEPRECATED(n)=n', '-DSCE_DEPRECATED_EX(n,c)=n',
	       '-DSCE_ALIGN(x)=__attribute__((aligned(x)))',
	       '-D__builtin_return_address(x)=__builtin_return_address()')


# a source Sony built with GCC 4.8 inside a module it built with SNC (an SDK library it links:
# libSceBase64, libSceMd5): the build defines this for that source, and the SNC launcher,
# build_sony.py and the agent's match.py compile it with GCC 4.8
GCC48_SOURCE = '-DPSP2_COMPILER_GCC48'


# a module that links with --gc-sections as Sony's did with psp2ld --strip-unused: its SNC
# objects get a section per function (elfsections.object_split_text)
STRIP_UNUSED = '-DPSP2_STRIP_UNUSED'


def source_compiler(defines, kind):
	"""The compiler of one source: GCC 4.8 where its defines say so, else the module's."""
	return 'gcc48' if GCC48_SOURCE in defines else kind


def win(p):
	"""A path as psp2snc.exe sees it on this host."""
	return host.windows_path(p)


def snc_command(opt, args):
	sdk = host.sdk()
	includes = [ROOT / 'sys/internal/include', ROOT / 'sys/internal/kernel/src/include',
		    ROOT / 'sys/sdk/target/include', ROOT / 'sys/sdk/target/include_common',
		    ROOT / 'vsh/lowlayer/include', ROOT / 'vsh/paf/internal/include',
		    ROOT / 'cmake/include', ROOT,
		    sdk / 'target/include', sdk / 'target/include_common']
	return host.windows_command([sdk / 'host_tools/build/bin/psp2snc.exe', *SNC_DEFINES, opt,
				     *args, *(f'-I{win(i)}' for i in includes)])


def file_name(src):
	"""__FILE_NAME__ of a source, as Sony's debug records name it: the path from its
	component's folder (the nearest folder above it with a CMakeLists.txt); the bare file name
	for a source outside a component (common/, contrib/, generated in a build folder)."""
	src = Path(src).resolve()
	for d in src.parents:
		if d == ROOT or ROOT not in d.parents:
			break
		if (d / 'CMakeLists.txt').exists():
			return src.relative_to(d).as_posix()
	return src.name


def _resolve_root(p):
	p = Path(p)
	if not p.is_absolute():
		cand = ROOT / p
		if cand.exists():
			return cand.resolve()
	return p.resolve()


def gcc_compile_cwd_and_src(src, includes, defines):
	"""Return (compile_dir, source_arg, cleaned_defines) for GCC 4.8 so native __FILE__
	expands to Sony's exact relative source path (including headers included via "...")."""
	src = _resolve_root(src)
	cdir = None
	csrc = None
	cleaned = []
	for d in defines:
		if d.startswith('-DPSP2_COMPILE_DIR='):
			cdir = d.split('=', 1)[1].strip('"')
		elif d.startswith('-DPSP2_COMPILE_SRC='):
			csrc = d.split('=', 1)[1].strip('"')
		else:
			cleaned.append(d)
	if cdir is not None or csrc is not None:
		base = _resolve_root(cdir) if cdir else ROOT
		rel = csrc if csrc is not None else os.path.relpath(src, base).replace(os.sep, '/')
		return base, rel, cleaned
	if src.suffix not in ('.c', '.cpp'):
		return ROOT, str(src), cleaned
	# Prefer the nearest owning component directory (with CMakeLists.txt) above src
	for d in src.parents:
		if d == ROOT or ROOT not in d.parents:
			break
		if (d / 'CMakeLists.txt').exists():
			return d, src.relative_to(d).as_posix(), cleaned
	# Shared non-module source under sys/ (e.g. robin/wlan/, fsutil/): relative to compiling module
	if (ROOT / 'sys') in src.parents:
		for inc in includes:
			if inc.startswith('-I') and len(inc) > 2:
				cand = _resolve_root(inc[2:])
				if cand != ROOT and ROOT in cand.parents and (cand / 'CMakeLists.txt').exists():
					return cand, os.path.relpath(src, cand).replace(os.sep, '/'), cleaned
	return src.parent, src.name, cleaned


def compile_argv(src, out, kind, defines, includes, opt, gcc=None, extra=(), mode='thumb',
		 stage='object', depfile=None):
	"""Raw compiler argv (Linux program for gcc48; Windows program for snc)."""
	if stage not in ('object', 'assembly') or (stage == 'assembly' and kind != 'gcc48'):
		raise ValueError('unsupported compiler output stage')
	if mode not in ('arm', 'thumb'):
		raise ValueError(f'unsupported instruction mode: {mode}')
	if kind != 'gcc48' and mode != 'thumb':
		raise ValueError('ARM source mode is not implemented for SNC')
	src, out = Path(src), Path(out)
	if kind == 'gcc48':
		_cwd, rel_src, cleaned_defs = gcc_compile_cwd_and_src(src, includes, defines)
		# a GCC 4.8 source in a module Sony built with SNC: the module's SNC options (-X..., -Wf,...)
		# are not GCC's
		extra = [e for e in extra if not e.startswith('-Wf,') and (not e.startswith('-X') or
			 e in ('-Xassembler', '-Xlinker', '-Xpreprocessor'))]
		abs_incs = [f'-I{_resolve_root(i[2:])}' if i.startswith('-I') and len(i) > 2 and not Path(i[2:]).is_absolute()
			    else i for i in includes]
		dep = ['-MMD', '-MF', str(Path(depfile).resolve())] if (depfile and stage == 'object') else []
		return [str(gcc or GCC48), '-m' + mode, *GCC48_TARGET, opt, '-std=gnu11',
			'-fstack-protector-strong' if gcc is None else '-fstack-protector',
			*GCC48_CODE, *GCC48_FREESTANDING, *extra, '-w', *cleaned_defs,
			*abs_incs, *dep,
			'-S' if stage == 'assembly' else '-c', rel_src, '-o', str(out.resolve())]
	incs = [f'-I{win(i[2:])}' if i.startswith('-I') else i for i in includes]
	extra = [f'-I{win(i[2:])}' if i.startswith('-I') and len(i) > 2 else i for i in extra]
	# -Tp: a .c source compiled as C++ (SNC's runtime, EDG's .c files); SNC takes it in
	# front of the source
	cxx = ['-Tp'] if '-Tp' in extra else []
	extra = [e for e in extra if e != '-Tp']
	# asm is a C++ keyword (the SDK's xkeycheck.h rejects redefining it)
	asm = [] if src.suffix in ('.cpp', '.cc', '.cxx') or cxx else ['-Dasm=__asm__']
	dep = ['-MD', '-MF', win(depfile)] if depfile else []
	return snc_command(opt, ['-Xthumb', *extra, *asm, *defines, *incs, *dep,
				 '-c', *cxx, win(src), '-o', win(out)])


def compile_one(src, out, kind, defines, includes, opt, gcc=None, extra=(), mode='thumb',
		stage='object', depfile=None):
	out = Path(out)
	out.parent.mkdir(parents=True, exist_ok=True)
	if depfile is not None:
		Path(depfile).parent.mkdir(parents=True, exist_ok=True)
	argv = compile_argv(src, out, kind, defines, includes, opt, gcc=gcc, extra=extra,
			    mode=mode, stage=stage, depfile=depfile)
	if kind == 'gcc48':
		compile_dir, _, _ = gcc_compile_cwd_and_src(src, includes, defines)
		cmd = host.linux_command(argv, cwd=compile_dir)
	else:
		cmd = argv
	result = subprocess.run(cmd, capture_output=True, text=True)
	if result.returncode:
		sys.stderr.write(result.stdout + result.stderr)
		return False
	return True


def compile_batch(items, workers=8):
	"""Compile many sources in parallel (one single Linux/VM batch for gcc48; parallel Wine for snc).

	Each item is a dict with keys: key, src, out, kind, defines, includes, opt,
	and optional: gcc, extra, mode, stage, depfile.
	Returns dict {key: (ok_bool, error_output)}.
	"""
	gcc_jobs, snc_jobs = [], []
	for it in items:
		out = Path(it['out'])
		out.parent.mkdir(parents=True, exist_ok=True)
		depfile = it.get('depfile')
		if depfile is not None:
			Path(depfile).parent.mkdir(parents=True, exist_ok=True)
		argv = compile_argv(it['src'], out, it['kind'], it['defines'], it['includes'], it['opt'],
				    gcc=it.get('gcc'), extra=it.get('extra', ()),
				    mode=it.get('mode', 'thumb'), stage=it.get('stage', 'object'),
				    depfile=depfile)
		if it['kind'] == 'gcc48':
			compile_dir, _, _ = gcc_compile_cwd_and_src(it['src'], it['includes'], it['defines'])
			gcc_jobs.append((str(it['key']), argv, compile_dir))
		else:
			snc_jobs.append((str(it['key']), argv))
	results = {}
	if gcc_jobs:
		batch = host.linux_batch(gcc_jobs, cwd=ROOT, workers=workers)
		for k, (rc, so, se) in batch.items():
			results[k] = (rc == 0, '' if rc == 0 else (so + se))
	if snc_jobs:
		# ensure wineserver is warm once before parallel workers spawn
		def run_snc(pair):
			k, cmd = pair
			r = subprocess.run(cmd, capture_output=True, text=True)
			return k, (r.returncode == 0, '' if r.returncode == 0 else (r.stdout + r.stderr))
		if len(snc_jobs) == 1 or workers <= 1:
			for pair in snc_jobs:
				k, v = run_snc(pair)
				results[k] = v
		else:
			with ThreadPoolExecutor(max_workers=min(workers, len(snc_jobs))) as ex:
				for k, v in ex.map(run_snc, snc_jobs):
					results[k] = v
	return results


# the programs of the GCC 4.8 toolchain the CMake build runs (toolchain())
PROGRAMS = ('gcc', 'g++', 'ar', 'ranlib', 'objcopy', 'nm', 'readelf', 'strip')


def toolchain(folder):
	"""cmake/toolchain.cmake's half: a command per GCC 4.8 program in folder that runs it on this
	host, and folder/flags.cmake naming them, with Sony's flags and the system headers."""
	folder = Path(folder)
	folder.mkdir(parents=True, exist_ok=True)
	bindir = GCC48.parent
	if not (bindir / 'arm-none-eabi-gcc').exists():
		raise host.HostError(f'GCC 4.8 is not built in {bindir.parent}: run toolchains/build-binutils.sh '
				     'and toolchains/build-csl.sh')
	lines = ['# generated by tools/sonycc.py toolchain (cmake/toolchain.cmake)']
	for program in PROGRAMS:
		path = host.linux_wrapper(bindir / f'arm-none-eabi-{program}', folder / f'arm-none-eabi-{program}')
		lines.append(f'set(PSP2_GCC48_{program.upper().replace("+", "X")} "{path.as_posix()}")')
	# the SGX543's assemblers (toolchains/build-usetools.sh), for the GPU programs gpuinit_es4
	# builds; a module that needs them stops the configure when they are not built
	for program in ('useasm', 'pdsasm'):
		built = TOOLCHAINS / 'usetools' / 'bin' / program
		if built.exists():
			path = host.linux_wrapper(built, folder / program)
			lines.append(f'set(PSP2_{program.upper()} "{path.as_posix()}")')
	lines += [f'set(PSP2_GCC48_TARGET "{" ".join(GCC48_TARGET)}")',
		  f'set(PSP2_GCC48_FLAGS "{" ".join(("-fstack-protector-strong", *GCC48_CODE, *GCC48_FREESTANDING))}")']
	(folder / 'flags.cmake').write_text('\n'.join(lines) + '\n')


def snc(argv):
	"""The compiler launcher of a module Sony built with SNC (psp2_module COMPILER snc): argv is
	the GCC command CMake made; SNC compiles its source with its defines, includes and options,
	as build_sony.py does. GNU ld reads REL objects, so SNC's RELA object is converted, and its
	COMDAT definitions are made weak (elfsections.object_comdat_weak)."""
	import buildrecipe
	import elfsections
	options = buildrecipe.compile_options(argv)
	src = Path(argv[argv.index('-c') + 1])
	out = Path(argv[argv.index('-o') + 1])
	kind = source_compiler(options['defines'], 'snc')
	if kind == 'gcc48':
		# CMake's paths are relative to the build folder; GCC 4.8 runs from the project's root
		src = Path(os.path.relpath(src.resolve(), ROOT))
		out = out.resolve()
	if not compile_one(src, out, kind, options['defines'], options['includes'], options['opt'],
			   extra=options['extra'], mode=options['mode'] if kind == 'gcc48' else 'thumb'):
		return 1
	split_flag = STRIP_UNUSED in options['defines']
	converted = False
	if os.environ.get('PSP2TOOLS_DISABLE') != '1':
		rdir = os.environ.get('PSP2_RUST_BIN')
		rcand = (Path(rdir) / 'psp2-elfsections') if rdir else None
		rbin = str(rcand) if (rcand and rcand.is_file() and os.access(rcand, os.X_OK)) else shutil.which('psp2-elfsections')
		if rbin:
			cmd = [rbin, 'object-for-ld', str(out), str(out)] + (['--split'] if split_flag else [])
			subprocess.run(cmd, check=True)
			converted = True
	if not converted:
		out.write_bytes(elfsections.object_for_ld(out.read_bytes(), split=split_flag))
	if '-MF' in argv:
		# SNC's own dependency output is not used: the object depends on its source
		Path(argv[argv.index('-MF') + 1]).write_text(f'{out}: {ROOT / src if kind == "gcc48" else src}\n')
	return 0


if __name__ == '__main__':
	# sonycc.py gcc48 ARGS...: the project's GCC 4.8 with ARGS, as this host runs it
	# (gcc48.sh, for Makefiles that want a compiler command)
	# sonycc.py toolchain FOLDER: the CMake build's commands and flags (cmake/toolchain.cmake)
	# sonycc.py snc COMPILER ARGS...: SNC in place of the GCC command (CMake's compiler launcher)
	command = sys.argv[1:2]
	try:
		if command == ['gcc48']:
			sys.exit(subprocess.run(host.linux_command([GCC48, *sys.argv[2:]])).returncode)
		if command == ['toolchain'] and len(sys.argv) == 3:
			sys.exit(toolchain(sys.argv[2]))
		if command == ['snc'] and len(sys.argv) > 3:
			sys.exit(snc(sys.argv[2:]))
	except host.HostError as e:
		sys.exit(f'sonycc.py: {e}')
	sys.exit('usage: sonycc.py gcc48 ARGS... | toolchain FOLDER | snc COMPILER ARGS...')
