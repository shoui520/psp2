#!/usr/bin/env python3
"""A TRF image, the container of the devkit CP's kernel and file system images
(cp/nbl/tlp/tlp.h is its reader's description).

    mktrf.py --data FILE -o OUTPUT [--type N] [--load-addr N] [--entry N]
             [--reserved FILE] [--encrypt]
             [--rsa-block FILE --modulus FILE | --modulus FILE --private FILE
              [--iv HEX --key HEX]]

The image is a header of 0x120 bytes (magic, version, flags, the whole size, the data's
offset and size, load address, entry point, 260 bytes the reader does not look at:
--reserved, else zero), the data, filled with zero bytes to an AES block, and for a signed
image an RSA block of 256 bytes. The block opens (PKCS #1 type 1, exponent 65537) to the
image's AES iv and key and the SHA-1 digest of the header, the data as stored and, for an
encrypted image, the key and the iv.

Only the owner of the private key can make the RSA block, so it is an input:

  --rsa-block FILE     an RSA block made elsewhere (an original image's last 256 bytes),
                       opened with --modulus for the iv and key; the image is written with
                       it, and the exit status is 1 when its digest is not the image's;
  --private FILE       the private exponent (256 bytes, big endian) of one's own key pair,
                       --modulus its modulus: the block is made here.

Without either the image is unsigned, which the loader takes only when it does not verify.
"""
import argparse
import hashlib
import struct
import sys

TRF_MAGIC = 0x23642745
TRF_VERSION = 0x100
TRF_HEADER_SIZE = 0x120
TRF_RSA_SIZE = 256
TRF_AES_BLOCK = 16
TRF_SIGNED = 0x0001
TRF_ENCRYPTED = 0x0002
TRF_TYPE_SHIFT = 8
RSA_EXPONENT = 65537
RESERVED_SIZE = TRF_HEADER_SIZE - 28


def gf_double(value):
    value <<= 1
    return value ^ 0x11b if value & 0x100 else value


def make_sbox():
    """The AES S-box: the inverse in GF(2^8), then the affine map."""
    exp, log = [0] * 255, [0] * 256
    value = 1
    for power in range(255):
        exp[power] = value
        log[value] = power
        value ^= gf_double(value)		# times 3, a generator
    sbox = [0x63] * 256
    for byte in range(1, 256):
        inverse = exp[(255 - log[byte]) % 255]
        result = 0x63
        for shift in range(5):
            result ^= (inverse << shift | inverse >> (8 - shift)) & 0xff
        sbox[byte] = result
    return sbox


SBOX = make_sbox()


def aes128_expand_key(key):
    words = [list(key[i:i + 4]) for i in range(0, 16, 4)]
    rcon = 1
    for index in range(4, 44):
        word = list(words[index - 1])
        if index % 4 == 0:
            word = [SBOX[byte] for byte in word[1:] + word[:1]]
            word[0] ^= rcon
            rcon = gf_double(rcon)
        words.append([a ^ b for a, b in zip(words[index - 4], word)])
    return [sum(words[i:i + 4], []) for i in range(0, 44, 4)]


def aes128_encrypt_block(round_keys, block):
    state = [a ^ b for a, b in zip(block, round_keys[0])]
    for number in range(1, 11):
        state = [SBOX[byte] for byte in state]
        state = [state[(index + 4 * (index % 4)) % 16] for index in range(16)]
        if number != 10:
            mixed = []
            for column in range(0, 16, 4):
                a = state[column:column + 4]
                every = a[0] ^ a[1] ^ a[2] ^ a[3]
                mixed += [a[i] ^ every ^ gf_double(a[i] ^ a[(i + 1) % 4])
                          for i in range(4)]
            state = mixed
        state = [a ^ b for a, b in zip(state, round_keys[number])]
    return bytes(state)


def aes128_cbc_encrypt(key, iv, data):
    round_keys = aes128_expand_key(key)
    out = bytearray()
    previous = iv
    for offset in range(0, len(data), TRF_AES_BLOCK):
        block = bytes(a ^ b for a, b in zip(data[offset:offset + TRF_AES_BLOCK], previous))
        previous = aes128_encrypt_block(round_keys, block)
        out += previous
    return bytes(out)


def read_number(path):
    data = open(path, 'rb').read()
    if len(data) != TRF_RSA_SIZE:
        raise SystemExit('%s: not %d bytes' % (path, TRF_RSA_SIZE))
    return int.from_bytes(data, 'big')


def open_rsa_block(block, modulus):
    plain = pow(int.from_bytes(block, 'big'), RSA_EXPONENT, modulus)
    plain = plain.to_bytes(TRF_RSA_SIZE, 'big')
    body = plain[-52:]
    if plain[:2] != b'\x00\x01' or plain[2:-53].strip(b'\xff') or plain[-53] != 0:
        raise SystemExit('the RSA block does not open with this modulus')
    return body[:16], body[16:32], body[32:]


def make_rsa_block(iv, key, digest, modulus, private):
    body = iv + key + digest
    plain = b'\x00\x01' + b'\xff' * (TRF_RSA_SIZE - 3 - len(body)) + b'\x00' + body
    return pow(int.from_bytes(plain, 'big'), private, modulus).to_bytes(TRF_RSA_SIZE, 'big')


def main():
    parser = argparse.ArgumentParser(description='Pack a TRF image.')
    parser.add_argument('--data', required=True)
    parser.add_argument('-o', '--output', required=True)
    parser.add_argument('--type', type=lambda s: int(s, 0), default=1,
                        help='the image type (0: an executable; default 1)')
    parser.add_argument('--load-addr', type=lambda s: int(s, 0), default=0)
    parser.add_argument('--entry', type=lambda s: int(s, 0), default=0)
    parser.add_argument('--reserved', help='the header\'s last %d bytes' % RESERVED_SIZE)
    parser.add_argument('--encrypt', action='store_true')
    parser.add_argument('--rsa-block')
    parser.add_argument('--modulus')
    parser.add_argument('--private')
    parser.add_argument('--iv', type=bytes.fromhex, default=bytes(16))
    parser.add_argument('--key', type=bytes.fromhex, default=bytes(16))
    args = parser.parse_args()

    data = open(args.data, 'rb').read()
    size = len(data)
    data += bytes(-size % TRF_AES_BLOCK)
    reserved = bytes(RESERVED_SIZE)
    if args.reserved:
        reserved = open(args.reserved, 'rb').read()
        if len(reserved) != RESERVED_SIZE:
            parser.error('--reserved: not %d bytes' % RESERVED_SIZE)
    signed = bool(args.rsa_block or args.private)
    if signed and not args.modulus:
        parser.error('a signed image needs --modulus')
    if args.encrypt and not signed:
        parser.error('an encrypted image carries its key in the RSA block')
    if len(args.iv) != 16 or len(args.key) != 16:
        parser.error('--iv and --key are 16 bytes')

    iv, key, digest = args.iv, args.key, None
    if args.rsa_block:
        block = open(args.rsa_block, 'rb').read()
        if len(block) != TRF_RSA_SIZE:
            parser.error('--rsa-block: not %d bytes' % TRF_RSA_SIZE)
        iv, key, digest = open_rsa_block(block, read_number(args.modulus))

    flags = args.type << TRF_TYPE_SHIFT
    if signed:
        flags |= TRF_SIGNED
    if args.encrypt:
        flags |= TRF_ENCRYPTED
        data = aes128_cbc_encrypt(key, iv, data)
    total = TRF_HEADER_SIZE + len(data) + (TRF_RSA_SIZE if signed else 0)
    header = struct.pack('<IHH5I', TRF_MAGIC, TRF_VERSION, flags, total, TRF_HEADER_SIZE,
                         size, args.load_addr, args.entry) + reserved
    image = header + data

    status = 0
    if signed:
        sha = hashlib.sha1(image)
        if args.encrypt:
            sha.update(key + iv)
        if args.rsa_block:
            if sha.digest() != digest:
                sys.stderr.write('mktrf: the RSA block signs another image\n')
                status = 1
        else:
            block = make_rsa_block(iv, key, sha.digest(), read_number(args.modulus),
                                   read_number(args.private))
        image += block
    with open(args.output, 'wb') as out:
        out.write(image)
    return status


if __name__ == '__main__':
    sys.exit(main())
