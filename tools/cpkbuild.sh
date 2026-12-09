#!/bin/bash
# Run make for the devkit CP's Linux (NGP/grover/) the way Sony's build ran it, so the outputs carry
# Sony's build identity:
#   * the kernel banner "(build@grover-build) ... #1 PREEMPT Thu Jan 17 16:13:33 JST 2013":
#     whoami, hostname and `date +%T` answer as Sony's build host did, and
#     KBUILD_BUILD_TIMESTAMP gives the date;
#   * IKCONFIG's config_data.gz carries Sony's gzip time (0x50f7a41f, 2013-01-17 16:11:27 JST);
#   * the tree's host tools build on any host (Sony's Makefiles ask for 32-bit code, an x86
#     build host; the flag is dropped, and the host tools do not affect what is built);
#   * modules link without a build-id note: Sony's linker predates --build-id, which the
#     kernel's Makefile adds when the linker has it.
# A kernel's build counter (.version) starts at 0 in a fresh tree: the first build is #1.
#
#   tools/cpkbuild.sh <compiler bin dir> <make dir> [make arguments...]
# Runs on Linux (python3 tools/host.py linux -- ...). The compiler is Sony CE Linux's GCC
# 4.1.2 (toolchains/build-cp-gcc.sh). Linux 2.6.23's Makefiles stop with make 3.82 and later:
# CP_MAKE names make 3.81 (toolchains/build-cp-make.sh), default the make in <compiler bin dir>.
set -e
BIN=$(cd "$1" && pwd); DIR=$2; shift 2
FAKE=$(mktemp -d)
trap 'rm -rf "$FAKE"' EXIT
cat > "$FAKE/whoami" <<'EOF'
#!/bin/sh
echo build
EOF
cat > "$FAKE/hostname" <<'EOF'
#!/bin/sh
echo grover-build
EOF
cat > "$FAKE/date" <<'EOF'
#!/bin/sh
[ "$1" = +%T ] && { echo 16:13:33; exit 0; }
exec /bin/date "$@"
EOF
cat > "$FAKE/gzip" <<'EOF'
#!/bin/sh
/bin/gzip -n "$@" | python3 -c 'import sys
d = sys.stdin.buffer.read()
sys.stdout.buffer.write(d[:4] + bytes.fromhex("1fa4f750") + d[8:] if d[:2] == b"\x1f\x8b" else d)'
EOF
cat > "$FAKE/hostcc" <<'EOF'
#!/bin/sh
for a; do
	shift
	case "$a" in -m[0-9][0-9]) ;; *) set -- "$@" "$a" ;; esac
done
exec gcc -std=gnu89 -fcommon -w "$@"
EOF
chmod +x "$FAKE"/*
export PATH=$FAKE:$BIN:$PATH
export KBUILD_BUILD_TIMESTAMP="Thu Jan 17 16:13:33 JST 2013"
${CP_MAKE:-$BIN/make} -C "$DIR" ARCH=arm CROSS_COMPILE=arm-sony-linux-gnueabi-dev- HOSTCC="$FAKE/hostcc" \
	LDFLAGS_BUILD_ID= "$@"
