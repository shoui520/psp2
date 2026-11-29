#!/usr/bin/env python3
"""Pack the devkit CP's boot loader, nbl.nui: the miniboot and NBL (stage 2).

  python3 tools/mknui.py --miniboot miniboot.bin --nbl nbl.bin -o nbl.nui
                         [--seed N] [--iv N] [--key N] [--salt N] [--target N]

The image (cp/miniboot/miniboot.c is its reader):
  * NBL, chained-XOR encrypted: each word is the plain word XOR key XOR the word before
    it as stored (iv before the first);
  * the miniboot's parameter block, its last 32 bytes: salt, the miniboot's crc32 (taken
    with the block in place, this field 0), NBL's size and its crc32 as stored, iv, key, and
    the encrypted part of NBL (offset 0, all of it). The block itself is encrypted the same
    way with the two keys the board's seed gives (an LCRNG, two steps), so that it opens
    only on the board whose strapping pins read seed (board_id());
  * the update container nblupdate reads (update.c chk_hdr(), chk_crc()): a 64-byte header,
    magic, version, target, the crc32 of the whole file with this field 0, its size, and the
    offset of a table of 16-byte entries (byte 3 of the first word is the entry's type, 0xff
    ends the table; then the data's offset, its size, and where it goes), then the data:
    the miniboot and NBL.
"""
import argparse
import struct
import zlib

NUI_MAGIC = 0xe624c469
NUI_VERSION = 0x00010000
NUI_HEADER_SIZE = 0x40
NUI_TABLE_OFFSET = 0x20
NUI_TYPE_NBL = 0x00
NUI_TYPE_END = 0xff

MINIBOOT_SIZE = 0x1000
PARAM_OFFSET = MINIBOOT_SIZE - 32

LCRNG_MUL = 1103515245
LCRNG_ADD = 12345


def crc32(data):
	return zlib.crc32(data) & 0xffffffff


def lcrng(value):
	return (value * LCRNG_MUL + LCRNG_ADD) & 0xffffffff


def xor_encrypt(data, iv, key):
	words = struct.unpack('<%dI' % (len(data) // 4), data)
	out = []
	prev = iv
	for word in words:
		prev = word ^ key ^ prev
		out.append(prev)
	return struct.pack('<%dI' % len(out), *out)


def pack(miniboot, nbl, seed, iv, key, salt, target):
	if len(miniboot) != MINIBOOT_SIZE:
		raise SystemExit('the miniboot is %d bytes, not %d' % (len(miniboot), MINIBOOT_SIZE))
	nbl += bytes(-len(nbl) % 4)
	stored = xor_encrypt(nbl, iv, key)

	param = [salt, 0, len(nbl), crc32(stored), iv, key, 0, len(nbl)]
	image = bytearray(miniboot)
	image[PARAM_OFFSET:] = struct.pack('<8I', *param)
	param[1] = crc32(bytes(image))
	key1 = lcrng(seed)
	key2 = lcrng(key1)
	image[PARAM_OFFSET:] = xor_encrypt(struct.pack('<8I', *param), key1, key2)

	data = bytes(image) + stored
	total = NUI_HEADER_SIZE + len(data)
	header = struct.pack('<8I', NUI_MAGIC, NUI_VERSION, target, 0, 0, total, NUI_TABLE_OFFSET, 0)
	header += struct.pack('<4I', NUI_TYPE_NBL << 24, NUI_HEADER_SIZE, len(data), 0)
	header += struct.pack('<4I', NUI_TYPE_END << 24, 0, 0, 0)
	nui = bytearray(header + data)
	struct.pack_into('<I', nui, 12, crc32(bytes(nui)))
	return bytes(nui)


def main():
	p = argparse.ArgumentParser(description='pack nbl.nui')
	num = lambda s: int(s, 0)
	p.add_argument('--miniboot', required=True)
	p.add_argument('--nbl', required=True)
	p.add_argument('-o', '--output', required=True)
	p.add_argument('--seed', type=num, default=0x5a, help="the board's id (grover: 0x5a)")
	p.add_argument('--iv', type=num, default=0)
	p.add_argument('--key', type=num, default=0)
	p.add_argument('--salt', type=num, default=0)
	p.add_argument('--target', type=num, default=0x0a03)
	a = p.parse_args()
	with open(a.miniboot, 'rb') as f:
		miniboot = f.read()
	with open(a.nbl, 'rb') as f:
		nbl = f.read()
	with open(a.output, 'wb') as f:
		f.write(pack(miniboot, nbl, a.seed, a.iv, a.key, a.salt, a.target))


if __name__ == '__main__':
	main()
