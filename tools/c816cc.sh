#!/bin/sh
# Portable wrapper for c816-elf-gcc (GCC 4.4.7 CoolRISC-816 cross compiler).
set -e
TOOLS_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$TOOLS_DIR/.." && pwd)
TC=${PSP2_TOOLCHAINS:-$ROOT/toolchains/install}
CC="$TC/c816-gcc-4.4.7/bin/c816-elf-gcc"

if [ ! -x "$CC" ]; then
	echo "error: c816-elf-gcc not found at $CC" >&2
	echo "build it with: python3 tools/host.py linux -- bash toolchains/build-c816-gcc.sh" >&2
	exit 1
fi

exec python3 "$TOOLS_DIR/host.py" linux -- "$CC" "$@"
