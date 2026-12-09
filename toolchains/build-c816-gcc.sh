#!/bin/bash
# GNU GCC 4.4.7 cross-compiler targeting c816-unknown-elf (Xemics / TI CoolRISC 816)
# for re-compiling the bq27520 Abby fuel-gauge firmware in NGP/abby/.
# Uses the Raisonance/CSEM c816 backend vendored in toolchains/c816/.
#
# Run on Linux (see common.sh):
#   python3 tools/host.py linux -- bash toolchains/build-c816-gcc.sh
# Installs to <PSP2_TOOLCHAINS>/c816-gcc-4.4.7.
set -e
. "$(dirname "$0")/common.sh"

V=4.4.7
P=${PREFIX:-$TC/c816-gcc-$V}
C816_SRC=$R/toolchains/c816
W=$HOME/c816-gcc-build
mkdir -p "$W" "$TC/downloads" "$P/bin" && cd "$W"

TARBALL="$TC/downloads/gcc-$V.tar.bz2"
if [ ! -f "$TARBALL" ]; then
	curl -fSL "https://ftp.gnu.org/gnu/gcc/gcc-$V/gcc-$V.tar.bz2" -o "$TARBALL"
fi

SRC=$W/gcc-$V
rm -rf "$SRC"
tar -xjf "$TARBALL" -C "$W"
chmod -R u+w "$SRC"

# Install c816 backend into gcc/config/c816
mkdir -p "$SRC/gcc/config/c816"
for f in c816.c c816.h c816.md constraints.md c816.opt c816-modes.def \
         c816-protos.h csem-elf.h crt0.s lib1funcs.asm msc816.inc \
         t-c816 float-c816.h limits-c816.h va-cr816.h; do
	cp "$C816_SRC/$f" "$SRC/gcc/config/c816/$f"
done

# Wire c816 target in config.sub, config.gcc, and remove legacy CRLF/GCC4.4 build blockers
python3 - "$SRC" <<'PY'
import glob, re, sys
from pathlib import Path

src = Path(sys.argv[1])

# 1. config.sub: recognize c816 / csem targets
sub_p = src / 'config.sub'
sub = sub_p.read_text()
if 'c816' not in sub:
	if '| c4x | clipper' not in sub or '| c4x-* | c54x-*' not in sub:
		raise RuntimeError('could not find anchor in config.sub')
	sub = sub.replace('| c4x | clipper', '| c4x | c816 | clipper', 1)
	sub = sub.replace('| c4x-* | c54x-*', '| c4x-* | c816-* | c54x-*', 1)
	sub_p.write_text(sub)

# 2. gcc/config.gcc: wire c816-*-elf*
cfg_p = src / 'gcc' / 'config.gcc'
cfg = cfg_p.read_text()
if 'c816-*-elf*' not in cfg:
	needle = 'crx-*-elf)'
	entry = '''c816-*-elf*)
	tm_file="c816/c816.h"
	tmake_file="c816/t-c816"
	extra_modes=c816/c816-modes.def
	use_fixproto=no
	;;
crx-*-elf)'''
	if needle not in cfg:
		raise RuntimeError('could not find anchor in gcc/config.gcc')
	cfg_p.write_text(cfg.replace(needle, entry, 1))

# 3. GCC 4.4.7 obstack.h & modern host compiler compatibility
for p in glob.glob(str(src / '**' / 'obstack.h'), recursive=True):
	s = open(p).read()
	s2 = re.sub(
		r'\*\(\(([^)]+)\s*\*\)\s*([A-Za-z0-9_]+)->next_free\)\+\+\s*=\s*([^;\\]+);',
		r'{ \1 *__p = (\1 *)\2->next_free; *__p = \3; \2->next_free = (char *)(__p + 1); }',
		s,
	)
	if s2 != s:
		open(p, 'w').write(s2)

# 4. Fix texi2pod / cfns / reload / c816.c compatibility for modern host GCC
cfns = src / 'gcc' / 'cp' / 'cfns.h'
if cfns.is_file():
	txt = cfns.read_text()
	txt = re.sub(r'#ifdef __GNUC__\s*\n__inline\s*\n#endif\s*\n(const char \*libc_name_p)', r'\1', txt)
	cfns.write_text(txt)

# 5. c816.c / c816.h tiny GCC-4.4.7 / host-cc1 fixes (zero functional change):
#    Wait for any 4.4.0->4.4.7 delta: make sure c816_handle_option / debug hooks match.
PY

# Dummy cross-binutils placeholders so gcc configure & cc1 build succeed;
# real assembly and linking are performed by tools/as816.py and tools/ld816.py.
DUMMY_BIN=$W/dummy-bin
mkdir -p "$DUMMY_BIN"
for t in as ld ar ranlib nm objcopy objdump strip; do
	printf '#!/bin/sh\nexit 0\n' > "$DUMMY_BIN/c816-elf-$t"
	chmod +x "$DUMMY_BIN/c816-elf-$t"
done
export AS_FOR_TARGET="$DUMMY_BIN/c816-elf-as"
export LD_FOR_TARGET="$DUMMY_BIN/c816-elf-ld"
export AR_FOR_TARGET="$DUMMY_BIN/c816-elf-ar"
export RANLIB_FOR_TARGET="$DUMMY_BIN/c816-elf-ranlib"

ARCH=$(uname -m)
case "$ARCH" in
	aarch64) HOST_TRIPLE=alpha-unknown-linux-gnu ;;
	*) HOST_TRIPLE=$("$SRC/config.guess" 2>/dev/null || echo "${ARCH}-unknown-linux-gnu") ;;
esac

B=$W/build-gcc-$V
rm -rf "$B" && mkdir -p "$B" && cd "$B"
export CC="gcc -std=gnu89 -fgnu89-inline -O2 -fcommon -w"
export CXX="g++ -std=gnu++98 -fpermissive -O2 -fcommon -w"
export MAKEINFO=true

"$SRC/configure" \
	--build="$HOST_TRIPLE" --host="$HOST_TRIPLE" \
	--target=c816-unknown-elf \
	--prefix="$P" \
	--program-prefix=c816-elf- \
	--with-as="$AS_FOR_TARGET" \
	--with-ld="$LD_FOR_TARGET" \
	--enable-languages=c \
	--disable-nls --disable-werror --disable-multilib --disable-shared \
	--disable-threads --disable-libssp --disable-libmudflap --disable-libgomp \
	--disable-decimal-float --disable-fixed-point --disable-libquadmath \
	--without-headers --with-newlib \
	> configure.log 2>&1 || { tail -40 configure.log; exit 1; }

make -j8 all-gcc MAKEINFO=true > make.log 2>&1 || { tail -60 make.log; exit 1; }
make install-gcc MAKEINFO=true > install.log 2>&1
"$P/bin/c816-elf-gcc" --version | head -1
