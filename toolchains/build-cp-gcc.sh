#!/bin/bash
# Sony CE Linux 5.0's cross compiler for the devkit CP (cp/): GCC 4.1.2 with Sony's patch set
# (the sony-cross-gcc-for-dev 4.1.2-05000204 source RPM, in cp-gcc-4.1.2/ with its spec),
# applied in the spec's order. The source RPM is not from the CP's own GPL release (which
# has only its kernel and SCE's drivers) but from Sony's release for the NW-E06x/S76x/A86x
# Walkman players, built on the same NEC EMMA Mobile 1 and Sony CE Linux 5.0; with it the
# CP's kernel and modules rebuild byte-identical, so it is the CP's compiler. With GNU
# binutils 2.18, for arm-sony-linux-gnueabi with the tool prefix arm-sony-linux-gnueabi-dev-.
# The originals' .comment reads "GCC: (GNU) 4.1.2 20100202 (Sony CE Linux 5.0.2.8)"; the
# version suffix is set to it.
# Sony's binutils is older than 2.18 (its modules carry no .note.gnu.build-id, which the
# kernel's Makefile asks for when the linker has --build-id); 2.18 with the note switched off
# (tools/cpkbuild.sh) links the kernel and the modules byte-identical to Sony's.
#
# Sony shipped code from an earlier build of the same compiler too,
# "4.1.2 20090317 (Sony CE Linux 5.0.2.2)" (sce_usb.ko, zlib, parts of sdmdrv and of the
# programs). The spec's changelog has one entry after 2009-03-17, the pr27144 patch
# (2010-01-25): CP_GCC=5.0.2.2 builds the recipe without it (an inference from the
# changelog: no 5.0.2.2 source RPM was released), with that suffix, into
# <PSP2_TOOLCHAINS>/cp-gcc-4.1.2-5.0.2.2.
#
# This stage is the freestanding C and C++ compilers (no C library yet): enough for the kernel,
# the kernel modules, NBL and the programs' objects (dfcpm is C++ that uses no C++ library).
#
# Run on Linux (see common.sh):
#   python3 tools/host.py linux -- bash toolchains/build-cp-gcc.sh
# Installs to <PSP2_TOOLCHAINS>/cp-gcc-4.1.2.
set -e
. "$(dirname "$0")/common.sh"

GV=4.1.2
GSHA=cfc0efbcc6fcde0d416a32dfb246c9df022515a312683fac412578c4fd09a9bc
BV=2.18
BSHA=4515254f55ec3d8c4d91e7633f3850ff28f60652b2d90dc88eef47c74c194bc9
TARGET=arm-sony-linux-gnueabi
TP=$TARGET-dev-
case "${CP_GCC:-5.0.2.8}" in
	5.0.2.8) SUFFIX=" 20100202 (Sony CE Linux 5.0.2.8)"; DROP=; NAME=cp-gcc-$GV ;;
	5.0.2.2) SUFFIX=" 20090317 (Sony CE Linux 5.0.2.2)"; DROP=gcc41-pr27144.patch; NAME=cp-gcc-$GV-5.0.2.2 ;;
	*) echo "CP_GCC: 5.0.2.8 or 5.0.2.2" >&2; exit 1 ;;
esac
P=${PREFIX:-$TC/$NAME}
PATCHES=$R/toolchains/cp-gcc-$GV
W=$HOME/$NAME-build
mkdir -p "$W" "$TC/downloads" && cd "$W"

fetch() {	# fetch <file> <url> <sha256>
	[ -f "$TC/downloads/$1" ] || curl -fSL "$2" -o "$TC/downloads/$1"
	echo "$3  $TC/downloads/$1" | sha256sum -c -
}
fetch binutils-$BV.tar.bz2 https://ftp.gnu.org/gnu/binutils/binutils-$BV.tar.bz2 $BSHA
fetch gcc-$GV.tar.bz2 https://ftp.gnu.org/gnu/gcc/gcc-$GV/gcc-$GV.tar.bz2 $GSHA

# config.guess of these releases does not know aarch64: build as a 64-bit little-endian host
# they do know (the pops-bios recipes do the same).
case "$(uname -m)" in
	aarch64) HOST=alpha-unknown-linux-gnu ;;
	*) HOST= ;;
esac
HOSTOPT=${HOST:+--build=$HOST --host=$HOST}
export CC="gcc -std=gnu89 -fgnu89-inline -fcommon -O2 -g0 -w"
export MAKEINFO=true

# binutils (kept when installed already: SKIP_BINUTILS=1)
if [ -z "$SKIP_BINUTILS" ]; then
	rm -rf binutils-$BV build-binutils && tar xjf "$TC/downloads/binutils-$BV.tar.bz2" && mkdir build-binutils
	cd build-binutils
	../binutils-$BV/configure $HOSTOPT --target=$TARGET --prefix="$P" --program-prefix=$TP \
		--with-sysroot="$P/$TARGET/sysroot" --disable-nls --disable-werror --disable-multilib \
		> configure.log 2>&1 || { tail -30 configure.log; exit 1; }
	make -j8 MAKEINFO=true > make.log 2>&1 || { tail -40 make.log; exit 1; }
	make install MAKEINFO=true > install.log 2>&1
	cd "$W"
fi
# gcc looks for the target tools without the -dev- prefix
for t in ar as ld nm objcopy objdump ranlib strip; do
	export $(echo $t | tr a-z A-Z)_FOR_TARGET="$P/bin/$TP$t"
done

# gcc: Sony's %prep (sony-cross-gcc-for-dev.spec), then its version suffix
rm -rf gcc-$GV build-gcc && tar xjf "$TC/downloads/gcc-$GV.tar.bz2" && mkdir build-gcc
cd gcc-$GV
python3 - "$PATCHES/sony-cross-gcc-for-dev.spec" > "$W/patches.lst" <<'PY'
import re, sys
spec = open(sys.argv[1]).read()
files = dict(re.findall(r'^Patch(\d+):\s*(\S+)', spec, re.M))
prep = spec.split('%prep', 1)[1].split('%build', 1)[0]
skip = False
for line in prep.splitlines():
	line = line.strip()
	if line.startswith('%if'):
		skip = '"mips"' in line		# the target is ARM
	elif line.startswith('%endif'):
		skip = False
	elif not skip:
		m = re.match(r'%patch(\d+)\s+(-p\d)', line)
		if m:
			print(files[m.group(1)], m.group(2))
PY
while read -r f strip; do
	[ "$f" = "$DROP" ] && continue
	patch -s $strip < "$PATCHES/$f" || { echo "patch $f failed" >&2; exit 1; }
done < "$W/patches.lst"
sed -i "s,define VERSUFFIX.*,define VERSUFFIX \"$SUFFIX\";," gcc/version.c
cd "$W/build-gcc"
PATH=$P/bin:$PATH ../gcc-$GV/configure $HOSTOPT --target=$TARGET --prefix="$P" \
	--program-transform-name="s,^,$TP," --with-cpu=arm926ej-s \
	--with-as="$P/bin/${TP}as" --with-ld="$P/bin/${TP}ld" \
	--enable-languages=c,c++ --without-headers --disable-shared --disable-threads \
	--disable-multilib --disable-nls --disable-libssp --disable-libmudflap \
	--enable-__cxa_atexit \
	> configure.log 2>&1 || { tail -30 configure.log; exit 1; }
PATH=$P/bin:$PATH make -j8 MAKEINFO=true all-gcc > make.log 2>&1 || { tail -40 make.log; exit 1; }
PATH=$P/bin:$PATH make MAKEINFO=true install-gcc > install.log 2>&1 || { tail -40 install.log; exit 1; }
"$P/bin/${TP}gcc" --version | head -1
echo "[$NAME] installed to $P"
