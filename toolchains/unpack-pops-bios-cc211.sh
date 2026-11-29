#!/bin/bash
# Unpack Sony NEWS-OS 4.2.1R MIPS RISCompiler cc2.11 (user-supplied proprietary ISO)
# and build the open-source MIPS-I ECOFF user-mode runner (newsos_run) for the
# POPS PSX BIOS kernel and PAL shell build.
#
# Usage:
#   bash toolchains/unpack-pops-bios-cc211.sh /path/to/newsos4.2.1Rad.iso
#
# Installs to <PSP2_TOOLCHAINS>/pops-bios-cc211 (never into the source tree).
# Works natively on both Linux and macOS (requires bsdtar and a host C compiler).
set -e

R=$(cd "$(dirname "$0")/.." && pwd)
TC=${PSP2_TOOLCHAINS:-$R/toolchains/install}
ISO=${1:-$NEWSOS_ISO}
if [ -z "$ISO" ] || [ ! -f "$ISO" ]; then
	echo "Usage: $0 /path/to/newsos4.2.1Rad.iso" >&2
	echo "Sony NEWS-OS 4.2.1Rad is proprietary and must be supplied by the user." >&2
	exit 1
fi

P=${PREFIX:-$TC/pops-bios-cc211}
SYSROOT="$P/sysroot"
mkdir -p "$P/bin" "$SYSROOT"

CC_HOST=${CC_HOST:-cc}
echo "[pops-bios-cc211] Building newsos_run..."
"$CC_HOST" -O2 -Wall -o "$P/bin/newsos_run" "$R/toolchains/pops-bios/newsos_run.c" -lm

echo "[pops-bios-cc211] Unpacking CC.211 from $ISO into $SYSROOT..."
python3 - "$ISO" "$SYSROOT" <<'PY'
import io, os, stat, struct, subprocess, sys, tarfile

iso_path, dst_root = sys.argv[1], sys.argv[2]
with open(iso_path, 'rb') as f:
    f.seek(16 * 2048)
    pvd = f.read(2048)
    root_lba = struct.unpack_from('<I', pvd, 156 + 2)[0]
    root_len = struct.unpack_from('<I', pvd, 156 + 10)[0]
    f.seek(root_lba * 2048)
    dirdata = f.read(root_len)
    off = 0
    raw_z = None
    while off < len(dirdata):
        rlen = dirdata[off]
        if rlen == 0:
            off = ((off // 2048) + 1) * 2048
            continue
        nlen = dirdata[off + 32]
        name = dirdata[off + 33:off + 33 + nlen].decode('ascii', 'ignore').split(';')[0]
        if name == 'CC.211':
            lba = struct.unpack_from('<I', dirdata, off + 2)[0]
            size = struct.unpack_from('<I', dirdata, off + 10)[0]
            f.seek(lba * 2048)
            raw_z = f.read(size)
            break
        off += rlen

if raw_z is None:
    sys.stderr.write("CC.211 not found in ISO\n")
    sys.exit(1)

proc = subprocess.run(['gzip', '-dc'], input=raw_z, stdout=subprocess.PIPE, check=True)
with tarfile.open(fileobj=io.BytesIO(proc.stdout), mode='r:') as tf:
    for m in tf.getmembers():
        rel = os.path.normpath(m.name)
        if rel.startswith('..') or os.path.isabs(rel):
            continue
        out = os.path.join(dst_root, rel)
        if m.isdir():
            os.makedirs(out, exist_ok=True)
        elif m.issym():
            os.makedirs(os.path.dirname(out), exist_ok=True)
            if os.path.lexists(out):
                os.unlink(out)
            os.symlink(m.linkname, out)
        elif m.isreg():
            os.makedirs(os.path.dirname(out), exist_ok=True)
            if os.path.lexists(out):
                os.unlink(out)
            with tf.extractfile(m) as src, open(out, 'wb') as dst:
                dst.write(src.read())
            mode = (m.mode & 0o777) | 0o600
            os.chmod(out, mode)
PY

ln -sf cc2.11 "$SYSROOT/usr/lib/cmplrs/cc"

for pair in "cc211:usr/bin/cc2.11" "as211:usr/bin/as2.11" "ld211:usr/bin/ld2.11" "dis211:usr/bin/dis2.11"; do
	name="${pair%%:*}"
	rel="${pair#*:}"
	cat > "$P/bin/$name" <<EOF
#!/bin/sh
DIR=\$(CDPATH= cd -- "\$(dirname -- "\$0")/.." && pwd)
exec "\$DIR/bin/newsos_run" -r "\$DIR/sysroot" "\$DIR/sysroot/$rel" "\$@"
EOF
	chmod +x "$P/bin/$name"
done

echo "[pops-bios-cc211] Installed to $P"
