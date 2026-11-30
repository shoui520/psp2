#!/bin/bash
# GNU GCC 2.7.2 targeting mipsel-unknown-ecoff (MIPS-I R3000A) for the
# GCC-compiled portions of the POPS PSX BIOS PAL Shell overlay
# (0x80030000..0x80031FFF and 0x80039800..0x8003E9F0, Psy-Q ccpsx 2.7.2 era).
#
# Run on Linux (see common.sh):
#   python3 tools/host.py linux -- bash toolchains/build-pops-bios-gcc272.sh
#
# Requires pops-bios-binutils in $PSP2_TOOLCHAINS/pops-bios-binutils.
# Installs to <PSP2_TOOLCHAINS>/pops-bios-gcc-2.7.2.
set -e
. "$(dirname "$0")/common.sh"

V=2.7.2.3
P=${PREFIX:-$TC/pops-bios-gcc-2.7.2}
BINUTILS=${POPS_BINUTILS:-$TC/pops-bios-binutils/bin}
if [ ! -x "$BINUTILS/mipsel-unknown-elf-as" ]; then
	echo "pops-bios-binutils not found in $BINUTILS; run build-pops-bios-binutils.sh first" >&2
	exit 1
fi

W=$HOME/pops-bios-build
mkdir -p "$W" && cd "$W"

TARBALL="$TC/downloads/gcc2/gcc-$V.tar.gz"
[ -f "$TARBALL" ] || TARBALL="$TC/downloads/gcc-$V.tar.gz"
if [ ! -f "$TARBALL" ]; then
	TARBALL="$W/gcc-$V.tar.gz"
	[ -f "$TARBALL" ] || curl -fSL "https://gcc.gnu.org/pub/gcc/old-releases/gcc-2/gcc-$V.tar.gz" -o "$TARBALL"
fi

SRC=$W/gcc-$V
rm -rf "$SRC"
tar -xzf "$TARBALL" -C "$W"
chmod -R u+w "$SRC"

# Apply Cygnus gcc-2.7.2-970404 (Psy-Q ccpsx) backports for POPS PSX BIOS PAL Shell.
patch -p1 -d "$SRC" < "$R/toolchains/pops-bios-gcc272-cygnus.diff"

# Fix GNU C lvalue-cast increments in vintage obstack.h and sys_nerr in gcc.c for modern glibc/GCC hosts.
python3 - "$SRC/obstack.h" "$SRC/gcc.c" <<'PY'
import re, sys
p = sys.argv[1]
s = open(p).read()
s2 = re.sub(
    r'\*\(\(([^)]+)\s*\*\)\s*([A-Za-z0-9_]+)->next_free\)\+\+\s*=\s*([^;\\]+);',
    r'{ \1 *__p = (\1 *)\2->next_free; *__p = \3; \2->next_free = (char *)(__p + 1); }',
    s,
)
open(p, 'w').write(s2)

gc = sys.argv[2]
g = open(gc).read()
g = g.replace('errno < sys_nerr', '1')
open(gc, 'w').write(g)
PY

# Choose matching 64-bit or 32-bit little-endian vintage host triple.
ARCH=$(uname -m)
case "$ARCH" in
	aarch64|x86_64|alpha*) HOST_TRIPLE=alpha-dec-osf1 ;;
	*) HOST_TRIPLE=i586-unknown-linux ;;
esac

B=$W/build-gcc-$V
rm -rf "$B" && mkdir -p "$B" && cd "$B"
CC_FLAGS="gcc -std=gnu89 -O2 -fcommon -DHAVE_STRERROR -w -Wno-implicit-function-declaration -Wno-implicit-int -Wno-return-type -Wno-int-conversion -Wno-incompatible-pointer-types"

CC="$CC_FLAGS" "$SRC/configure" \
	--target=mipsel-unknown-ecoff \
	--host="$HOST_TRIPLE" \
	--build="$HOST_TRIPLE" \
	--prefix="$P" \
	> configure.log 2>&1

make -j8 xgcc cc1 cpp CLIB="" X_CFLAGS="" CC="$CC_FLAGS" > make.log 2>&1 || { tail -40 make.log; exit 1; }

GCC_LIB="$P/lib/gcc-lib/mipsel-unknown-ecoff/$V"
mkdir -p "$P/bin" "$GCC_LIB" "$P/mipsel-unknown-ecoff/bin"
cp -f xgcc "$P/bin/mipsel-ecoff-gcc"
cp -f cpp "$GCC_LIB/cpp"
cp -f cc1 "$GCC_LIB/cc1"
ln -sf "$BINUTILS/mipsel-unknown-elf-as" "$P/mipsel-unknown-ecoff/bin/as"
ln -sf "$BINUTILS/mipsel-unknown-elf-ld" "$P/mipsel-unknown-ecoff/bin/ld"
ln -sf "$BINUTILS/mipsel-unknown-elf-as" "$GCC_LIB/as"
ln -sf "$BINUTILS/mipsel-unknown-elf-ld" "$GCC_LIB/ld"
printf '#!/bin/sh\nexit 0\n' > "$GCC_LIB/mips-tfile"
chmod +x "$GCC_LIB/mips-tfile"

# Wrapper invoking cpp + cc1 + mipsel-unknown-elf-as cleanly for R3000A C code.
cat > "$P/bin/pops-gcc272" <<EOF
#!/bin/sh
DIR=\$(CDPATH= cd -- "\$(dirname -- "\$0")/.." && pwd)
exec "\$DIR/bin/mipsel-ecoff-gcc" -B"\$DIR/lib/gcc-lib/mipsel-unknown-ecoff/$V/" "\$@"
EOF
chmod +x "$P/bin/pops-gcc272"
echo "[pops-bios-gcc-2.7.2] Installed to $P"
