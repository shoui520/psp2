#!/bin/bash
# Build the Toshiba-shaped GCC 4.5.4 for Toshiba MeP (mep-elf), for first_loader,
# Venezia (vnzimg, -mivc2) and VIP (vipimg).
#
# Self-contained (no external IVC2 manual PDF required):
#   1. Patches gcc/config/mep/intrinsics.md via mep-ivc2-sched.py (embedded IVC2
#      control-register read/write resource map) so IVC2 intrinsics schedule into
#      VLIW bundles instead of acting as unspec_volatile barriers.
#   2. Applies mep-ivc2-fixes.diff (lmcpi post-inc constraint and DCE REG_EQUIV fix).
#   3. Applies mep-toshiba.diff (Toshiba's $lp save via $0, restore/return via $1,
#      descending GR save-slot layout $tp/$8..$5/$lp, register allocation preference
#      $12..$9, and tail-call $lp slot omission).
#
# Run on Linux (see common.sh) after build-mep-binutils.sh:
#   python3 tools/host.py linux -- bash toolchains/build-mep-gcc-toshiba.sh
# Installs to <toolchains>/mep-gcc-4.5.4-toshiba.
set -e
. "$(dirname "$0")/common.sh"

V=4.5.4
W=$HOME/mep-gcc
mkdir -p "$W"
if [ ! -d "$W/gcc-$V" ]; then
	(
		cd "$W"
		[ -f "gcc-$V.tar.bz2" ] || wget -q "https://ftp.gnu.org/gnu/gcc/gcc-$V/gcc-$V.tar.bz2"
		tar xjf "gcc-$V.tar.bz2"
		cp "$HOME/mep-binutils/binutils-2.27/config.guess" "$HOME/mep-binutils/binutils-2.27/config.sub" "gcc-$V/"
	)
fi

SRC_OUT="$W/gcc-$V-toshiba"
rm -rf "$SRC_OUT" && cp -a "$W/gcc-$V" "$SRC_OUT"
python3 -I "$R/toolchains/mep-ivc2-sched.py" \
	"$W/gcc-$V/gcc/config/mep/intrinsics.md" \
	"$SRC_OUT/gcc/config/mep/intrinsics.md"
(cd "$SRC_OUT" && patch -p1) < "$R/toolchains/mep-ivc2-fixes.diff"
(cd "$SRC_OUT" && patch -p1) < "$R/toolchains/mep-toshiba.diff"
SRC="$SRC_OUT" NAME="$V-toshiba" bash "$R/toolchains/build-mep-gcc.sh"
