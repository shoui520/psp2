#!/bin/bash
# GNU Binutils 2.27 targeting mipsel-unknown-elf (with ecoff-littlemips BFD support)
# for the POPS PSX BIOS & PAL overlay build (MIPS-I R3000A).
#
# Run on Linux (see common.sh):
#   python3 tools/host.py linux -- bash toolchains/build-pops-bios-binutils.sh
#
# Installs to <PSP2_TOOLCHAINS>/pops-bios-binutils.
set -e
. "$(dirname "$0")/common.sh"

V=2.27
P=${PREFIX:-$TC/pops-bios-binutils}
W=$HOME/pops-bios-build
mkdir -p "$W" && cd "$W"

TARBALL="$TC/downloads/binutils-$V.tar.bz2"
if [ ! -f "$TARBALL" ]; then
	TARBALL="$W/binutils-$V.tar.bz2"
	[ -f "$TARBALL" ] || wget -q "https://ftp.gnu.org/gnu/binutils/binutils-$V.tar.bz2" -O "$TARBALL"
fi

SRC=$W/binutils-$V
if [ ! -d "$SRC" ]; then
	tar -xjf "$TARBALL" -C "$W"
fi

# Vintage MIPS gas (pre-2.24) and MIPS as1 encode `move d, s` as `addu d, s, $0` (0x21),
# not `or d, s, $0` (0x25). Match Sony's PSX/POPS BIOS binaries.
python3 - "$SRC/gas/config/tc-mips.c" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
old = 'macro_build (NULL, "or", "d,v,t", dest, source, 0);'
new = 'macro_build (NULL, "addu", "d,v,t", dest, source, 0);'
if old in s:
    open(p, 'w').write(s.replace(old, new, 1))
PY

B=$W/build-binutils-$V
rm -rf "$B" && mkdir -p "$B" && cd "$B"
"$SRC/configure" \
	--target=mipsel-unknown-elf \
	--prefix="$P" \
	--disable-nls \
	--disable-werror \
	--disable-gdb \
	--disable-sim \
	--disable-multilib \
	> configure.log 2>&1

make -j8 MAKEINFO=true CFLAGS="-O2 -g0 -fcommon -Wno-implicit-function-declaration" > make.log 2>&1 || { tail -40 make.log; exit 1; }
make install MAKEINFO=true > install.log 2>&1 || { tail -40 install.log; exit 1; }
echo "[pops-bios-binutils] Installed to $P"
