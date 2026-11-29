#!/bin/bash
# GNU make 3.81 for the devkit CP's Linux 2.6.23 kernel (cp/): make 3.82 and later stop on
# its top Makefile ("mixed implicit and normal rules"). Installed beside the CP compiler, as
# <PSP2_TOOLCHAINS>/cp-gcc-4.1.2/bin/make.
#
# Run on Linux (see common.sh):
#   python3 tools/host.py linux -- bash toolchains/build-cp-make.sh
set -e
. "$(dirname "$0")/common.sh"

V=3.81
SHA=f3e69023771e23908f5d5592954d8271d3d6af09693cecfd29cee6fde8550dc8
P=${PREFIX:-$TC/cp-gcc-4.1.2}
W=$HOME/cp-make-build
mkdir -p "$W" "$TC/downloads" && cd "$W"
[ -f "$TC/downloads/make-$V.tar.bz2" ] || curl -fSL https://ftp.gnu.org/gnu/make/make-$V.tar.bz2 -o "$TC/downloads/make-$V.tar.bz2"
echo "$SHA  $TC/downloads/make-$V.tar.bz2" | sha256sum -c -
rm -rf make-$V && tar xjf "$TC/downloads/make-$V.tar.bz2" && cd make-$V
case "$(uname -m)" in
	aarch64) HOST=--build=alpha-unknown-linux-gnu ;;
	*) HOST= ;;
esac
# glibc 2.27 and later changed the glob interface version: make 3.81 uses the system glob
# (the usual fix), not its bundled copy.
sed -i "s/_GNU_GLOB_INTERFACE_VERSION == GLOB_INTERFACE_VERSION/_GNU_GLOB_INTERFACE_VERSION >= GLOB_INTERFACE_VERSION/" glob/glob.c
CC="gcc -std=gnu89 -fcommon -O2 -w" ./configure $HOST --prefix="$P" --program-prefix= \
	--disable-nls > configure.log 2>&1 || { tail -20 configure.log; exit 1; }
make -j8 > make.log 2>&1 || { tail -30 make.log; exit 1; }
install -m 755 make "$P/bin/make"
"$P/bin/make" --version | head -1
