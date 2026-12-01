#!/bin/bash
# The devkit CP's compiler runtime libraries (cp/, the root file system's /lib):
#   libsonygcc_s.so.1         GCC 4.1.2's libgcc_s
#   libsonystdc++.so.6.0.8    its libstdc++
#   libsonysupc++.so.6.0.8    libstdc++'s libsupc++ as a shared library of its own
# They come from the compiler built a second time, against the CP's C library (libsonyc,
# cp/lib/libsonyc): build-cp-gcc.sh's compiler is freestanding and has no shared libgcc and
# no C++ library. What the originals show of Sony's build, and this recipe does:
# * the libraries carry Sony's names (their sonames, and each other's in what they need);
#   libgcc_s has GCC's symbol versions without the GNU C library's node (GLIBC_2.0), and
#   every library the GNU hash table (cp-gcc-libs/libsony.diff, ours);
# * libstdc++ is configured for Linux (config/os/gnu-linux) over a C library that is not
#   the GNU one: it reads the character classes through __ctype_b, __ctype_tolower and
#   __ctype_toupper, which libsonyc has from glibc beside NetBSD's tables. libsonyc's
#   headers do not declare them and have no <features.h>; cp-gcc-libs/features.h and
#   ctype-gnu.h (ours) add them to the copy of the headers the compiler is built against;
# * no wide characters (libsonyc has no <wctype.h>), no large-file calls, no symbol
#   versions in the C++ libraries, the generic locale model;
# * libstdc++ is built on its own in a folder inside its sources: two names of the
#   originals carry the path ../../libsupc++/ of guard.cc and vec.cc, with the checksum of
#   the random seed GCC named their anonymous namespaces with. -frandom-seed gives a seed
#   of the same checksum (0xf7a49f6d, 0x923494c0);
# * the C++ libraries take their arithmetic helpers from the static libgcc and only the
#   unwinder from libsonygcc_s.
#
# Run on Linux (see common.sh), after build-cp-gcc.sh (it uses its source tree) and after
# cp/'s libsonyc, libsonym and libsonypthread are built:
#   python3 tools/host.py linux -- env CP_OUT=<cp's OUT> bash toolchains/build-cp-gcc-libs.sh
# Writes the three libraries to $CP_OUT/gcclibs/lib (GCCLIBS_OUT), with this build's
# static libgcc.a and libgcc_eh.a: a program that needs libsonygcc_s is linked with them
# (build-cp-gcc.sh's libgcc.a has the unwinder inside).
set -e
. "$(dirname "$0")/common.sh"

GV=4.1.2
TARGET=arm-sony-linux-gnueabi
TP=$TARGET-dev-
P=${PREFIX:-$TC/cp-gcc-$GV}
OURS=$R/toolchains/cp-gcc-libs
W=$HOME/cp-gcc-$GV-build
SRC=$W/gcc-$GV
B=$W/build-gcc-libs
SR=$W/sysroot
D=$SRC/libstdc++-v3/build
[ -n "$CP_OUT" ] || { echo "CP_OUT: the folder cp/ was built into" >&2; exit 1; }
[ -d "$SRC" ] || { echo "$SRC: run build-cp-gcc.sh first" >&2; exit 1; }
O=${GCCLIBS_OUT:-$CP_OUT/gcclibs/lib}
for f in libsonyc/lib/libsonyc.so libsonym/lib/libsonym.so \
		libsonypthread/lib/libsonypthread.so; do
	[ -f "$CP_OUT/$f" ] || { echo "$CP_OUT/$f: build cp's libraries first" >&2; exit 1; }
done

# what the compiler is built against: libsonyc's headers and the libraries, under the
# names GCC's build links (-lc, -lm, -lpthread)
rm -rf "$SR" && mkdir -p "$SR/usr/include" "$SR/usr/lib" "$SR/lib"
cp -a "$CP_OUT/libsonyc/include/." "$SR/usr/include/"
cat "$OURS/ctype-gnu.h" >> "$SR/usr/include/ctype.h"
cp "$OURS/features.h" "$SR/usr/include/features.h"
cp "$CP_OUT"/libsonyc/lib/crt1.o "$CP_OUT"/libsonyc/lib/crti.o "$CP_OUT"/libsonyc/lib/crtn.o \
	"$SR/usr/lib/"
cp "$CP_OUT/libsonyc/lib/libsonyc.so" "$CP_OUT/libsonyc/lib/libsonyld.so" \
	"$CP_OUT/libsonym/lib/libsonym.so" "$CP_OUT/libsonypthread/lib/libsonypthread.so" "$SR/lib/"
echo 'GROUP ( libsonyc.so )' > "$SR/usr/lib/libc.so"
echo 'GROUP ( libsonym.so )' > "$SR/usr/lib/libm.so"
echo 'GROUP ( libsonypthread.so )' > "$SR/usr/lib/libpthread.so"

cd "$SRC"
grep -q libsonygcc_s gcc/config/t-slibgcc-elf-ver || patch -s -p1 < "$OURS/libsony.diff"

# the compiler again, with the shared libgcc
case "$(uname -m)" in
	aarch64) HOST=alpha-unknown-linux-gnu ;;
	*) HOST=$(sh "$SRC/config.guess") ;;
esac
(
	for t in ar as ld nm objcopy objdump ranlib strip; do
		export $(echo $t | tr a-z A-Z)_FOR_TARGET="$P/bin/$TP$t"
	done
	export CC="gcc -std=gnu89 -fgnu89-inline -fcommon -O2 -g0 -w"
	export MAKEINFO=true
	rm -rf "$B" && mkdir "$B" && cd "$B"
	PATH=$P/bin:$PATH ../gcc-$GV/configure --build=$HOST --host=$HOST --target=$TARGET \
		--prefix="$P" --program-transform-name="s,^,$TP," --with-cpu=arm926ej-s \
		--with-as="$P/bin/${TP}as" --with-ld="$P/bin/${TP}ld" \
		--enable-languages=c,c++ --with-sysroot="$SR" --enable-shared --enable-threads=posix \
		--disable-multilib --disable-nls --disable-libssp --disable-libmudflap \
		--enable-__cxa_atexit > configure.log 2>&1 || { tail -30 configure.log; exit 1; }
	PATH=$P/bin:$PATH make -j8 MAKEINFO=true all-gcc > make.log 2>&1 ||
		{ tail -60 make.log; exit 1; }
)

# libstdc++ on its own, in a folder inside its sources. libsonyc.so leaves two names of its
# resolver's lexer undefined, which the configure script's link tests must not stop at.
XGCC="$B/gcc/xgcc -B$B/gcc/"
IGNORE=-Wl,--unresolved-symbols=ignore-in-shared-libs
rm -rf "$D" && mkdir "$D" && cd "$D"
(
	export CC="$XGCC" CXX="$XGCC -shared-libgcc -nostdinc++" CPP="$XGCC -E"
	export CFLAGS="-g -O2" CXXFLAGS="-g -O2" LDFLAGS="$IGNORE"
	export AR=$P/bin/${TP}ar AS=$P/bin/${TP}as LD=$P/bin/${TP}ld NM=$P/bin/${TP}nm \
		RANLIB=$P/bin/${TP}ranlib STRIP=$P/bin/${TP}strip OBJDUMP=$P/bin/${TP}objdump
	../configure --build=$HOST --host=$TARGET --prefix=/usr \
		--enable-shared --disable-symvers --disable-nls --disable-multilib \
		> configure.log 2>&1 || { tail -30 configure.log; exit 1; }
	# the Linux configuration takes the large-file calls for granted; libsonyc has none
	sed -i 's|^#define _GLIBCXX_USE_LFS 1|/* #undef _GLIBCXX_USE_LFS */|' config.h
	make -j8 > make.log 2>&1 ||
		{ grep -n 'error:\|\*\*\*' make.log | head -20 | cut -c1-400; exit 1; }
)

# guard.cc and vec.cc again, with the seeds of the originals' names
seed() {	# seed <file> <seed>
	line=$(grep -- "-c ../../libsupc++/$1.cc  -fPIC -DPIC -o $1.o" "$D/make.log" | head -1)
	[ -n "$line" ] || { echo "no compile line for $1.cc" >&2; exit 1; }
	( cd "$D/libsupc++" && eval "$line -frandom-seed=$2" )
}
seed guard aaaaababbbbbabbababbbabbabaaaabbaaaaaaaa
seed vec bbaaabbbaaabaaaabbbabaababbbbbbaaaaaaaaa

# the libraries, linked from the objects libtool's link of libstdc++.so took, in its order
objects() {	# objects <archive> <folder>: the archive's members, as the folder's objects
	for o in $("$P/bin/${TP}ar" t "$1"); do
		echo "$2/$o"
	done
}
SUPC=$(objects "$D/libsupc++/.libs/libsupc++convenience.a" "$D/libsupc++")
MATH=$(objects "$D/libmath/.libs/libmath.a" "$D/libmath")
STD=$(grep -- '-o .libs/libstdc++.so.6.0.8' "$D/make.log" | head -1 | tr ' ' '\n' |
	grep '^\.libs/.*\.o$' | sed "s|^|$D/src/|")
[ -n "$STD" ] || { echo "no link line for libstdc++.so" >&2; exit 1; }
HEAD="-shared -nostdlib $SR/usr/lib/crti.o $B/gcc/crtbeginS.o"
LIBS="-L$B/gcc -L$SR/lib -L$SR/usr/lib"
GCCLIBS="-lgcc -Wl,--as-needed -lgcc_s -Wl,--no-as-needed"
TAIL="$GCCLIBS -lc $GCCLIBS $B/gcc/crtendS.o $SR/usr/lib/crtn.o -Wl,-O1 -Wl,-z,relro"
TAIL="$TAIL -Wl,--hash-style=gnu $IGNORE"
mkdir -p "$O"
$XGCC $HEAD $STD $MATH $SUPC $LIBS -lm $TAIL -Wl,-soname,libsonystdc++.so.6 \
	-o "$D/libsonystdc++.so.6.0.8"
$XGCC $HEAD $SUPC $LIBS $TAIL -Wl,-soname,libsonysupc++.so.6 -o "$D/libsonysupc++.so.6.0.8"
"$P/bin/${TP}strip" -o "$O/libsonystdc++.so.6.0.8" "$D/libsonystdc++.so.6.0.8"
"$P/bin/${TP}strip" -o "$O/libsonysupc++.so.6.0.8" "$D/libsonysupc++.so.6.0.8"
"$P/bin/${TP}strip" -o "$O/libsonygcc_s.so.1" "$B/gcc/libgcc_s.so.1"
# the static libgcc that goes with the shared one: without the unwinder
cp "$B/gcc/libgcc.a" "$B/gcc/libgcc_eh.a" "$O/"
ln -sf libsonystdc++.so.6.0.8 "$O/libsonystdc++.so.6"
ln -sf libsonysupc++.so.6.0.8 "$O/libsonysupc++.so.6"
echo "[cp-gcc-libs] written to $O"
