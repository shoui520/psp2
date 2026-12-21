#!/usr/bin/env python3
"""Unpack Windows Driver Kit (WDK) 7.1.0 (build 7600.16385.1) from Microsoft's official
GRMWDK_EN_7600_1.ISO without running the GUI installer:

	python3 toolchains/unpack-wdk71.py GRMWDK_EN_7600_1.ISO

Extracts the MSIs required to build UMDF 1.9 / WinUSB drivers (including
sys/internal/deci/driver/usb/host_win/sce_psp2_usb.dll) into
<PSP2_TOOLCHAINS>/wdk-7600.16385.1/.

Needs 7-Zip (7zz or 7z) and, except on Windows, msiextract (msitools).
"""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]

WDK_MSIS = (
	'buildtools_x86fre',
	'buildtools_x64fre',
	'headers',
	'libs_x64fre',
	'libs_x86fre',
	'wnetlibs_x64fre',
	'vistalibs_x64fre',
	'tools_x86fre',
	'tools_x64fre',
	'tracingtool_x86fre',
	'tracingtool_x64fre',
	'wdftools_x86fre',
	'wdftools_x64fre',
)


def msi_extract(msi, out):
	if sys.platform == 'win32':
		subprocess.run(['msiexec', '/a', str(msi), '/qn', f'TARGETDIR={out}'], check=True)
		return
	tool = shutil.which('msiextract')
	if not tool:
		sys.exit('msiextract is not installed (msitools: brew install msitools, apt install msitools)')
	subprocess.run([tool, '-C', str(out), str(msi)], check=True, stdout=subprocess.DEVNULL,
		       stderr=subprocess.DEVNULL)


def main():
	if len(sys.argv) != 2:
		sys.exit(__doc__)
	iso = Path(sys.argv[1]).resolve()
	if not iso.is_file():
		sys.exit(f'{iso}: file not found')
	seven = shutil.which('7zz') or shutil.which('7z')
	if not seven:
		sys.exit('7-Zip is not installed (7zz or 7z)')
	toolchains = Path(os.environ.get('PSP2_TOOLCHAINS') or ROOT / 'toolchains' / 'install')
	out = toolchains / 'wdk-7600.16385.1'
	out.mkdir(parents=True, exist_ok=True)
	patterns = []
	for name in WDK_MSIS:
		patterns.extend((f'WDK/{name}.msi', f'WDK/{name}_cab*.cab'))
	with tempfile.TemporaryDirectory() as tmp:
		tmp = Path(tmp)
		subprocess.run([seven, 'x', '-y', f'-o{tmp}', str(iso), *patterns],
			       check=True, stdout=subprocess.DEVNULL)
		for name in WDK_MSIS:
			msi_extract(tmp / 'WDK' / f'{name}.msi', out)
	print(f'WDK 7.1.0 unpacked in {out}')


if __name__ == '__main__':
	main()
