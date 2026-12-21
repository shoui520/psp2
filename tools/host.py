"""How this host runs the project's compilers, decided from the operating system.

The project's GCC 4.8 and MeP toolchains are Linux programs, and Sony's SNC (psp2snc.exe)
and Renesas' CA78K0R (the syscon's compiler) are Windows programs:

  host      Linux toolchains                      Windows programs
  Linux     run natively                          through Wine (required)
  macOS     in a Lima VM (limactl required)       through Wine (required)
  Windows   through WSL2's bash (required)        run natively

A missing requirement stops with an error that says what to install; nothing falls back
silently. On macOS the VM must mount the project at the same path (Lima's default for
the home folder); on Windows, paths are translated to WSL's /mnt/<drive>/ form.

Locations, from the environment:
  PSP2_TOOLCHAINS   built toolchains (the recipes in toolchains/ install there); default
                    toolchains/install
  PSP2_SDK          the Sony PSP2 SDK's "SDK Software/PSVITA/sdk" folder (required for SNC)
  PSP2_LIMA         the Lima instance on macOS (default psp2)
  WINE              the Wine program (default: wine64 or wine on PATH)

  python3 host.py check                 report what this host will use
  python3 host.py linux -- PROG ARGS    run a Linux program (used by the shell wrappers)
  python3 host.py windows -- PROG ARGS  run a Windows program
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path, PureWindowsPath
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import threading

ROOT = Path(__file__).resolve().parents[1]
SYSTEM = {'linux': 'linux', 'darwin': 'macos', 'win32': 'windows', 'cygwin': 'windows',
	  'msys': 'windows'}.get(sys.platform, sys.platform)


class HostError(SystemExit):
	"""A requirement of this host is missing."""


def toolchains():
	if os.environ.get('PSP2_TOOLCHAINS'):
		return Path(os.environ['PSP2_TOOLCHAINS'])
	return ROOT / 'toolchains' / 'install'


def sdk():
	"""The SDK's PSVITA/sdk folder (host_tools/, target/)."""
	if os.environ.get('PSP2_SDK'):
		return Path(os.environ['PSP2_SDK'])
	raise HostError('the Sony PSP2 SDK is not found: set PSP2_SDK to its '
			'"SDK Software/PSVITA/sdk" folder')


# --- Linux programs -------------------------------------------------------------------

_checked = {}
_checked_lock = threading.Lock()


def _lima_instance():
	with _checked_lock:
		if 'lima' in _checked:
			return _checked['lima']
		if not shutil.which('limactl'):
			raise HostError('macOS runs the project\'s Linux toolchains in a Lima VM, and limactl '
					'is not installed (https://lima-vm.io)')
		name = os.environ.get('PSP2_LIMA', 'psp2')
		status = subprocess.run(['limactl', 'list', name, '--format', '{{.Status}}'],
					capture_output=True, text=True).stdout.strip()
		if not status:
			raise HostError(f'the Lima instance "{name}" does not exist: create one that mounts '
					f'{ROOT} at the same path (or set PSP2_LIMA)')
		if status != 'Running':
			raise HostError(f'the Lima instance "{name}" is {status.lower()}: limactl start {name}')
		_checked['lima'] = name
		return name


def _wsl():
	if 'wsl' in _checked:
		return _checked['wsl']
	wsl = shutil.which('wsl.exe') or shutil.which('wsl')
	if not wsl or subprocess.run([wsl, '-e', 'bash', '-c', 'true'],
				     capture_output=True).returncode:
		raise HostError('Windows runs the project\'s Linux toolchains in WSL2, and no WSL2 '
				'distribution with bash was found (wsl --install)')
	_checked['wsl'] = wsl
	return wsl


_DRIVE = re.compile(r'(?<![A-Za-z0-9])([A-Za-z]):[\\/]([^\s"\';]*)')


def wsl_path(text):
	"""C:\\x\\y (or C:/x/y) anywhere in an argument -> /mnt/c/x/y."""
	return _DRIVE.sub(lambda m: f'/mnt/{m.group(1).lower()}/' + m.group(2).replace('\\', '/'),
			  str(text))


def _lima_ssh():
	"""(ssh_exe, ssh_config, host) when Lima's ControlMaster SSH socket is live, else None."""
	with _checked_lock:
		if 'lima_ssh' in _checked:
			return _checked['lima_ssh']
	inst = _lima_instance()
	with _checked_lock:
		if 'lima_ssh' in _checked:
			return _checked['lima_ssh']
		ssh = shutil.which('ssh')
		lima_dir = Path.home() / '.lima' / inst
		cfg, sock = lima_dir / 'ssh.config', lima_dir / 'ssh.sock'
		if ssh and cfg.is_file() and sock.exists():
			r = subprocess.run([ssh, '-F', str(cfg), '-o', 'BatchMode=yes', f'lima-{inst}', 'true'],
					   capture_output=True)
			if r.returncode == 0:
				_checked['lima_ssh'] = (ssh, str(cfg), f'lima-{inst}')
				return _checked['lima_ssh']
		_checked['lima_ssh'] = None
		return None


def linux_command(argv, cwd=None):
	"""The command that runs the Linux program argv on this host."""
	argv = [str(a) for a in argv]
	cwd = str(cwd or os.getcwd())
	if SYSTEM == 'linux':
		return argv
	# the recipes install into PSP2_TOOLCHAINS: the Linux side sees this host's setting
	tc = os.environ.get('PSP2_TOOLCHAINS')
	if SYSTEM == 'macos':
		env = ['env', f'PSP2_TOOLCHAINS={tc}'] if tc else []
		fast = _lima_ssh()
		if fast is not None:
			ssh, cfg, target = fast
			remote = f'cd {shlex.quote(cwd)} && exec {shlex.join([*env, *argv])}'
			return [ssh, '-F', cfg, '-T', '-o', 'BatchMode=yes', target, remote]
		return ['limactl', 'shell', '--workdir', cwd, _lima_instance(), '--', *env, *argv]
	if SYSTEM == 'windows':
		env = ['env', f'PSP2_TOOLCHAINS={wsl_path(tc)}'] if tc else []
		return [_wsl(), '--cd', wsl_path(cwd), '-e', *env, *map(wsl_path, argv)]
	raise HostError(f'unsupported host system: {sys.platform}')


_BATCH_RUNNER = r"""
import concurrent.futures, json, subprocess, sys
req = json.loads(sys.stdin.read())
jobs = req['jobs']
workers = max(1, int(req.get('workers', 8)))
def run_one(item):
    key, argv, cwd = item
    r = subprocess.run(argv, cwd=cwd, capture_output=True, text=True)
    return key, r.returncode, r.stdout, r.stderr
out = {}
if len(jobs) <= 1 or workers == 1:
    for item in jobs:
        k, rc, so, se = run_one(item)
        out[k] = [rc, so, se]
else:
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(workers, len(jobs))) as ex:
        for k, rc, so, se in ex.map(run_one, jobs):
            out[k] = [rc, so, se]
sys.stdout.write(json.dumps(out))
"""


def linux_batch(commands, cwd=None, workers=8):
	"""Run multiple Linux commands in parallel inside a single Linux/VM/WSL session.

	commands: iterable of (key, argv) or (key, argv, item_cwd).
	Returns dict {key: (returncode, stdout, stderr)}.
	"""
	default_cwd = str(cwd or os.getcwd())
	items = []
	for entry in commands:
		if len(entry) == 2:
			key, argv = entry
			icwd = default_cwd
		else:
			key, argv, icwd = entry
			icwd = str(icwd or default_cwd)
		argv = [str(a) for a in argv]
		if SYSTEM == 'windows':
			argv = [wsl_path(a) for a in argv]
			icwd = wsl_path(icwd)
		items.append([str(key), argv, icwd])
	if not items:
		return {}
	if SYSTEM == 'linux':
		def run_one(item):
			key, argv, icwd = item
			r = subprocess.run(argv, cwd=icwd, capture_output=True, text=True)
			return key, (r.returncode, r.stdout, r.stderr)
		if len(items) == 1 or workers <= 1:
			return dict(run_one(it) for it in items)
		with ThreadPoolExecutor(max_workers=min(workers, len(items))) as ex:
			return dict(ex.map(run_one, items))
	payload = json.dumps({'jobs': items, 'workers': workers})
	cmd = linux_command(['python3', '-c', _BATCH_RUNNER], cwd=default_cwd)
	proc = subprocess.run(cmd, input=payload, capture_output=True, text=True)
	if proc.returncode != 0:
		raise RuntimeError(f'linux_batch failed ({proc.returncode}): {proc.stderr[-400:]}')
	raw = json.loads(proc.stdout)
	return {k: tuple(v) for k, v in raw.items()}


def linux_wrapper(program, path):
	"""Write path: a command that runs the Linux program on this host from the current folder
	(a build tool such as CMake takes one program per tool, without arguments). Returns the
	path written (.cmd on Windows)."""
	path = Path(path)
	if SYSTEM == 'windows':
		path = path.with_suffix('.cmd')
		path.write_text(f'@"{sys.executable}" -I "{Path(__file__).resolve()}" linux -- '
				f'"{program}" %*\r\n')
		return path
	if SYSTEM == 'linux':
		run = f'exec "{program}" "$@"'
	elif SYSTEM == 'macos':
		inst = _lima_instance()
		exec_py = ('import os,sys;'
		           'a=sys.stdin.buffer.read().split(b"\\0")[:-1];'
		           'os.execv(sys.argv[1],[sys.argv[1]]+[x.decode("utf-8","surrogateescape") for x in a])')
		run = (f'n=0; for a in "$@"; do n=$((n + ${{#a}} + 1)); done\n'
		       f'if [ "$n" -gt 4000 ]; then\n'
		       f'  printf \'%s\\0\' "$@" | limactl shell --workdir "$PWD" {inst} -- python3 -c \'{exec_py}\' "{program}"\n'
		       f'  exit $?\n'
		       f'fi\n'
		       f'exec limactl shell --workdir "$PWD" {inst} -- "{program}" "$@"')
	else:
		raise HostError(f'unsupported host system: {sys.platform}')
	path.write_text(f'#!/bin/sh\n{run}\n')
	path.chmod(0o755)
	return path


# --- Windows programs (psp2snc.exe, CA78K0R) -------------------------------------------

_WINE_DISABLED_SERVICES = (
	'winemenubuilder.exe,services.exe,plugplay.exe,winedevice.exe,'
	'explorer.exe,svchost.exe,rpcss.exe=d'
)


def _wine():
	with _checked_lock:
		if 'wine' in _checked:
			return _checked['wine']
		wine = os.environ.get('WINE') or shutil.which('wine64') or shutil.which('wine')
		if not wine or not Path(wine).exists():
			raise HostError('psp2snc.exe and CA78K0R are Windows programs, and Wine is not '
					'installed (or set WINE to the wine program)')
		os.environ.setdefault('WINEDEBUG', '-all')
		os.environ.setdefault('WINEDLLOVERRIDES', _WINE_DISABLED_SERVICES)
		# Keep a persistent wineserver alive between compiles, and only run wineboot when
		# the prefix has never been initialized (avoiding repeated winedevice/services spawns).
		server = Path(wine).with_name('wineserver')
		quiet = dict(stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
		pfx = Path(os.environ.get('WINEPREFIX') or (Path.home() / '.wine'))
		if server.exists() and subprocess.run([str(server), '-p'], **quiet).returncode == 0:
			if not (pfx / 'system.reg').is_file():
				subprocess.run([wine, 'wineboot'], **quiet)
		_checked['wine'] = wine
		return wine


_WIN_PATH_CACHE = {}


def windows_path(p):
	"""A path as a Windows program sees it: native on Windows, Wine's Z: drive (= /) elsewhere."""
	s = os.fspath(p)
	if SYSTEM == 'windows':
		return str(PureWindowsPath(s))
	key = s if os.path.isabs(s) else (os.getcwd(), s)
	cached = _WIN_PATH_CACHE.get(key)
	if cached is not None:
		return cached
	res = 'Z:' + str(Path(s).resolve()).replace('/', '\\')
	if len(_WIN_PATH_CACHE) > 8192:
		_WIN_PATH_CACHE.clear()
	_WIN_PATH_CACHE[key] = res
	return res


def windows_command(argv):
	"""The command that runs the Windows program argv (psp2snc.exe, CA78K0R) on this host."""
	argv = [str(a) for a in argv]
	if SYSTEM == 'windows':
		return argv
	if SYSTEM in ('linux', 'macos'):
		return [_wine(), *argv]
	raise HostError(f'unsupported host system: {sys.platform}')


# --- command line ---------------------------------------------------------------------

def main():
	args = sys.argv[1:]
	if args[:1] in (['linux'], ['windows']) and '--' in args:
		argv = args[args.index('--') + 1:]
		try:
			command = linux_command(argv) if args[0] == 'linux' else windows_command(argv)
			return subprocess.run(command).returncode
		except HostError as e:
			sys.stderr.write(f'host.py: {e}\n')
			return 1
	if args == ['check']:
		print('system:     ', SYSTEM)
		print('toolchains: ', toolchains())
		for name, probe in (('linux', lambda: linux_command(['true'])[:-1] or 'native'),
				    ('psp2snc', lambda: windows_command(['psp2snc.exe'])[:-1] or 'native'),
				    ('sdk', sdk)):
			try:
				print(f'{name + ":":12}', probe())
			except HostError as e:
				print(f'{name + ":":12} MISSING: {e}')
		return 0
	sys.stderr.write(__doc__)
	return 2


if __name__ == '__main__':
	sys.exit(main())
