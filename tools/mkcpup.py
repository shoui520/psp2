#!/usr/bin/env python3
"""A CP update package ("CpUp"), the devkit Communication Processor's update as a PUP
carries it and the CP's cuiutil opens it (cp/confidential/sony/bin/cuiutil/cui.h).

    mkcpup.py --manifest LIST --root DIR -o OUTPUT [--cp-version A.B.C.D]
              [--gzip PROGRAM] [--tar-gz FILE] [--padding HEX]
              (--rsa-block FILE --modulus FILE |
               --modulus FILE --private FILE [--iv HEX --key HEX])

The package is a header of 32 bytes (magic, the CP's version, two reserved words, the
format's version, the whole size, the data's offset and size), the data, a gzip-compressed
tar archive filled to a whole block (--padding: the fill bytes, zero without it; the
original's are of no pattern, and the reader cuts them off) and encrypted with AES-128 in
CBC mode, and an RSA block of 256 bytes. The block opens (PKCS #1 type 1, exponent 65537) to
the iv, the key and the SHA-1 digest of the header, the data as stored, the iv and the key.

LIST names the archive's members in order, one a line, the fields separated by tabs:

    <name>  d|f  <mode>  <uid>  <gid>  <user>  <group>  <mtime>

(mode octal, mtime in seconds; a file's contents are DIR/<name>; lines starting with #
and empty lines are skipped). The archive is a GNU tar archive in records of 10240 bytes,
compressed by gzip at its default level with the first member's time in the gzip header
and no name. The compressed bytes are gzip's own, so the compressor is run: --gzip names
it (default: gzip; GNU gzip gives the original's bytes). --tar-gz keeps the archive.

Only the owner of the private key can make the RSA block, so it is an input:

  --rsa-block FILE     an RSA block made elsewhere (an original package's last 256
                       bytes), opened with --modulus for the iv and key; the package is
                       written with it, and the exit status is 1 when its digest is not
                       the package's;
  --private FILE       the private exponent (256 bytes, big endian) of one's own key
                       pair, --modulus its modulus: the block is made here.
"""
import argparse
import hashlib
import io
import struct
import subprocess
import sys
import tarfile

from mktrf import aes128_cbc_encrypt, make_rsa_block, open_rsa_block, read_number

CUI_MAGIC = 0x43705570			# "CpUp"
CUI_FORMAT_VERSION = 0x01000000
CUI_HEADER_SIZE = 32
CUI_BLOCK_SIZE = 16
CUI_RSA_SIZE = 256
GZIP_TIME_OFFSET = 4


def parse_version(text):
    parts = [int(part) for part in text.split('.')]
    if len(parts) != 4 or not all(0 <= part <= 255 for part in parts):
        raise argparse.ArgumentTypeError('a version is four numbers below 256')
    return parts[0] << 24 | parts[1] << 16 | parts[2] << 8 | parts[3]


def read_manifest(path):
    members = []
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        line = line.rstrip('\n')
        if not line or line.startswith('#'):
            continue
        fields = line.split('\t')
        if len(fields) != 8 or fields[1] not in ('d', 'f'):
            raise SystemExit('%s:%d: not a member line' % (path, number))
        name, kind, mode, uid, gid, user, group, mtime = fields
        members.append((name, kind, int(mode, 8), int(uid), int(gid), user, group,
                        int(mtime)))
    if not members:
        raise SystemExit('%s: no members' % path)
    return members


def make_tar(members, root):
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode='w', format=tarfile.GNU_FORMAT) as archive:
        for name, kind, mode, uid, gid, user, group, mtime in members:
            member = tarfile.TarInfo(name)
            member.mode, member.uid, member.gid = mode, uid, gid
            member.uname, member.gname, member.mtime = user, group, mtime
            if kind == 'd':
                member.type = tarfile.DIRTYPE
                archive.addfile(member)
            else:
                data = open(root + '/' + name, 'rb').read()
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
    return out.getvalue()


def compress(program, data, time):
    packed = subprocess.run([program, '-n', '-6'], input=data, stdout=subprocess.PIPE,
                            check=True).stdout
    return (packed[:GZIP_TIME_OFFSET] + struct.pack('<I', time)
            + packed[GZIP_TIME_OFFSET + 4:])


def main():
    parser = argparse.ArgumentParser(description='Pack a CP update package.')
    parser.add_argument('--manifest', required=True)
    parser.add_argument('--root', required=True)
    parser.add_argument('-o', '--output', required=True)
    parser.add_argument('--cp-version', type=parse_version, default='1.3.0.1')
    parser.add_argument('--gzip', default='gzip')
    parser.add_argument('--tar-gz', help='the archive, written here too')
    parser.add_argument('--padding', type=bytes.fromhex, default=b'',
                        help='the bytes that fill the last block')
    parser.add_argument('--rsa-block')
    parser.add_argument('--modulus', required=True)
    parser.add_argument('--private')
    parser.add_argument('--iv', type=bytes.fromhex, default=bytes(16))
    parser.add_argument('--key', type=bytes.fromhex, default=bytes(16))
    args = parser.parse_args()
    if bool(args.rsa_block) == bool(args.private):
        parser.error('one of --rsa-block and --private')
    if len(args.iv) != CUI_BLOCK_SIZE or len(args.key) != CUI_BLOCK_SIZE:
        parser.error('--iv and --key are 16 bytes')

    members = read_manifest(args.manifest)
    archive = compress(args.gzip, make_tar(members, args.root), members[0][7])
    if args.tar_gz:
        with open(args.tar_gz, 'wb') as out:
            out.write(archive)

    iv, key, digest = args.iv, args.key, None
    if args.rsa_block:
        block = open(args.rsa_block, 'rb').read()
        if len(block) != CUI_RSA_SIZE:
            parser.error('--rsa-block: not %d bytes' % CUI_RSA_SIZE)
        iv, key, digest = open_rsa_block(block, read_number(args.modulus))

    fill = -len(archive) % CUI_BLOCK_SIZE
    padding = (args.padding + bytes(fill))[:fill]
    data = aes128_cbc_encrypt(key, iv, archive + padding)
    header = struct.pack('<8I', CUI_MAGIC, args.cp_version, 0, 0, CUI_FORMAT_VERSION,
                         CUI_HEADER_SIZE + len(data) + CUI_RSA_SIZE, CUI_HEADER_SIZE,
                         len(archive))
    sha = hashlib.sha1(header + data + iv + key)
    status = 0
    if args.rsa_block:
        if sha.digest() != digest:
            sys.stderr.write('mkcpup: the RSA block signs another package\n')
            status = 1
    else:
        block = make_rsa_block(iv, key, sha.digest(), read_number(args.modulus),
                               read_number(args.private))
    with open(args.output, 'wb') as out:
        out.write(header + data + block)
    return status


if __name__ == '__main__':
    sys.exit(main())
