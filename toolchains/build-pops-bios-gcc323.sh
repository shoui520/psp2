#!/bin/bash
# GNU GCC 3.2.3 targeting mipsel-unknown-elf (MIPS-I R3000A) for the
# compressed NTSC Shell inside the POPS PSX BIOS (0x80030000..0x8003ED30,
# compiled at -O3 -G 0 -march=r3000 -mgas -msplit-addresses).
#
# Run on Linux (see common.sh):
#   python3 tools/host.py linux -- bash toolchains/build-pops-bios-gcc323.sh
#
# Requires pops-bios-binutils in $PSP2_TOOLCHAINS/pops-bios-binutils.
# Installs to <PSP2_TOOLCHAINS>/pops-bios-gcc-3.2.3.
set -e
. "$(dirname "$0")/common.sh"

V=3.2.3
P=${PREFIX:-$TC/pops-bios-gcc-$V}
BINUTILS=${POPS_BINUTILS:-$TC/pops-bios-binutils/bin}
if [ ! -x "$BINUTILS/mipsel-unknown-elf-as" ]; then
	echo "pops-bios-binutils not found in $BINUTILS; run build-pops-bios-binutils.sh first" >&2
	exit 1
fi

W=$HOME/pops-bios-build
mkdir -p "$W" && cd "$W"

TARBALL="$TC/downloads/gcc-$V.tar.bz2"
if [ ! -f "$TARBALL" ]; then
	TARBALL="$W/gcc-$V.tar.bz2"
	[ -f "$TARBALL" ] || curl -fSL "https://ftp.gnu.org/gnu/gcc/gcc-$V/gcc-$V.tar.bz2" -o "$TARBALL"
fi

SRC=$W/gcc-$V
rm -rf "$SRC"
tar -xjf "$TARBALL" -C "$W"
chmod -R u+w "$SRC"

python3 - "$SRC" <<'PY'
import glob, re, sys
for p in glob.glob(sys.argv[1] + '/**/obstack.h', recursive=True):
    s = open(p).read()
    s2 = re.sub(
        r'\*\(\(([^)]+)\s*\*\)\s*([A-Za-z0-9_]+)->next_free\)\+\+\s*=\s*([^;\\]+);',
        r'{ \1 *__p = (\1 *)\2->next_free; *__p = \3; \2->next_free = (char *)(__p + 1); }',
        s,
    )
    if s2 != s:
        open(p, 'w').write(s2)
PY

ARCH=$(uname -m)
case "$ARCH" in
	aarch64) HOST_TRIPLE=alpha-unknown-linux-gnu ;;
	*) HOST_TRIPLE=$("$SRC/config.guess" 2>/dev/null || echo "${ARCH}-unknown-linux-gnu") ;;
esac

B=$W/build-gcc-$V
rm -rf "$B" && mkdir -p "$B" && cd "$B"
export CC="gcc -std=gnu89 -O2 -fcommon -w -Wno-everything"
export MAKEINFO=true

"$SRC/configure" \
	--target=mipsel-unknown-elf \
	--host="$HOST_TRIPLE" \
	--build="$HOST_TRIPLE" \
	--prefix="$P" \
	--with-gnu-as \
	--with-gnu-ld \
	--with-as="$BINUTILS/mipsel-unknown-elf-as" \
	--with-ld="$BINUTILS/mipsel-unknown-elf-ld" \
	--enable-languages=c \
	--disable-nls \
	--disable-shared \
	--disable-threads \
	--disable-multilib \
	--without-headers \
	> configure.log 2>&1

make -j8 MAKEINFO=true all-libiberty > make-libiberty.log 2>&1 || { tail -40 make-libiberty.log; exit 1; }
make -j8 MAKEINFO=true -C gcc xgcc cc1 cpp0 specs stmp-int-hdrs > make-gcc.log 2>&1 || { tail -40 make-gcc.log; exit 1; }

GCC_LIB="$P/lib/gcc-lib/mipsel-unknown-elf/$V"
mkdir -p "$P/bin" "$GCC_LIB/include" "$P/mipsel-unknown-elf/bin"
cp -f gcc/xgcc "$P/bin/mipsel-elf-gcc"
cp -f gcc/cc1 gcc/cpp0 gcc/specs "$GCC_LIB/"
cp -f gcc/include/*.h "$GCC_LIB/include/" 2>/dev/null || true
ln -sf "$BINUTILS/mipsel-unknown-elf-as" "$P/mipsel-unknown-elf/bin/as"
ln -sf "$BINUTILS/mipsel-unknown-elf-ld" "$P/mipsel-unknown-elf/bin/ld"
ln -sf "$BINUTILS/mipsel-unknown-elf-as" "$GCC_LIB/as"
ln -sf "$BINUTILS/mipsel-unknown-elf-ld" "$GCC_LIB/ld"

cat > "$P/bin/pops-gcc323" <<'EOF'
#!/bin/sh
DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec "$DIR/bin/mipsel-elf-gcc" -B"$DIR/lib/gcc-lib/mipsel-unknown-elf/3.2.3/" "$@"
EOF
chmod +x "$P/bin/pops-gcc323"
echo "[pops-bios-gcc-3.2.3] Installed to $P"
