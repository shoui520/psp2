#!/usr/bin/env python3
"""An AXFS image (Advanced XIP File System, version 1.9.1) as the devkit CP's root and
/confidential file systems are made.

    mkaxfs.py MANIFEST ROOT OUTPUT

MANIFEST lists every entry of the file system, one a line, the fields separated by tabs:

    <path>  d  <mode>  <uid>  <gid>
    <path>  f  <mode>  <uid>  <gid>               contents: ROOT/<path>
    <path>  l  <mode>  <uid>  <gid>  <target>
    <path>  c  <mode>  <uid>  <gid>  <major>,<minor>
    <path>  b  <mode>  <uid>  <gid>  <major>,<minor>

(mode: the permission bits, octal; the root directory is the path "/"; lines starting
with # and empty lines are skipped).

The image, as the originals have it:

* the superblock (big endian: magic, "Advanced XIP FS", the block size, the numbers of
  files and data pages, the image's size, the offsets of 18 region descriptors, the
  version), the descriptors (offset, size, compressed size, entries, bytes an entry,
  in-core flag), then the tables; a table keeps byte k of all its entries together, the
  least significant bytes first;
* inodes breadth first: the root, then each directory's entries sorted by name. A
  directory's size is the length of its entries' names with their terminators, its array
  index its first entry's inode; a device's size is its number (major << 8 | minor). An
  empty directory and a device have the number of data nodes before them as array index.
  The table of modes and owners is in the order a depth first walk meets them;
* a file's or link's data page by page, a node each: a page zlib (level 9) does not make
  smaller goes to the byte aligned region with a zero byte behind it, any other is a
  compressed block of its own. Three more nodes close the table, one of each type, with
  the regions' sizes as the last offsets;
* the data regions start at the next page: byte aligned, compressed, then the names; the
  image is filled to a whole page.
"""
import os
import struct
import sys
import zlib

MAGIC = 0x48A0E4CD
SIGNATURE = b'Advanced XIP FS\0'
VERSION = (1, 9, 1)
PAGE = 4096
XIP, COMPRESSED, BYTE_ALIGNED = 0, 1, 2
TYPES = {'d': 0o040000, 'f': 0o100000, 'l': 0o120000, 'c': 0o020000, 'b': 0o060000}
REGIONS = ('strings', 'xip', 'byte_aligned', 'compressed', 'node_type', 'node_index',
           'cnode_offset', 'cnode_index', 'banode_offset', 'cblock_offset',
           'inode_file_size', 'inode_name_offset', 'inode_num_entries', 'inode_mode_index',
           'inode_array_index', 'modes', 'uids', 'gids')
SUPERBLOCK_SIZE = 0xf4
DESCRIPTOR_SIZE = 36


class Entry:
    def __init__(self, name, kind, mode, uid, gid, argument):
        self.name = name
        self.kind = kind
        self.mode = TYPES[kind] | mode
        self.uid = uid
        self.gid = gid
        self.argument = argument
        self.children = {}


def read_manifest(path):
    root = None
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        line = line.rstrip('\n')
        if not line or line.startswith('#'):
            continue
        fields = line.split('\t')
        if len(fields) < 5 or fields[1] not in TYPES:
            raise SystemExit('%s:%d: not an entry' % (path, number))
        name, kind = fields[0], fields[1]
        mode, uid, gid = int(fields[2], 8), int(fields[3]), int(fields[4])
        argument = fields[5] if len(fields) > 5 else ''
        if name == '/':
            root = Entry('./', kind, mode, uid, gid, argument)
            continue
        if root is None:
            raise SystemExit('%s:%d: the root directory comes first' % (path, number))
        parts = name.strip('/').split('/')
        parent = root
        for part in parts[:-1]:
            if part not in parent.children:
                raise SystemExit('%s:%d: %s has no directory entry' % (path, number, part))
            parent = parent.children[part]
        entry = Entry(parts[-1], kind, mode, uid, gid, argument)
        entry.path = '/'.join(parts)
        parent.children[parts[-1]] = entry
    if root is None:
        raise SystemExit('%s: no root directory' % path)
    return root


def table(values, depth):
    """A table's bytes: byte k of every entry together, the least significant first."""
    return b''.join(bytes((value >> (8 * k)) & 0xff for value in values)
                    for k in range(depth))


def collect_modes(entry, modes):
    """The table of modes and owners, in the order a walk of the tree meets them."""
    key = (entry.mode, entry.uid, entry.gid)
    if key not in modes:
        modes.append(key)
    for name in sorted(entry.children, key=lambda n: n.encode()):
        collect_modes(entry.children[name], modes)


def build(root, tree):
    # inodes, breadth first
    inodes = [root]
    position = 0
    while position < len(inodes):
        entry = inodes[position]
        position += 1
        entry.first_child = len(inodes) if entry.children else 0
        inodes.extend(entry.children[name]
                      for name in sorted(entry.children, key=lambda n: n.encode()))

    node_type, node_index = [], []
    banode_offset, cblock_offset = [], []
    byte_aligned, compressed = bytearray(), bytearray()
    file_size, name_offset, num_entries, mode_index, array_index = [], [], [], [], []
    modes = []
    collect_modes(root, modes)
    strings = bytearray()
    for entry in inodes:
        name_offset.append(len(strings))
        strings += entry.name.encode() + b'\0'
        mode_index.append(modes.index((entry.mode, entry.uid, entry.gid)))
        if entry.kind == 'd':
            file_size.append(sum(len(name.encode()) + 1 for name in entry.children))
            num_entries.append(len(entry.children))
            array_index.append(entry.first_child or len(node_type))
            continue
        if entry.kind in 'cb':
            major, minor = (int(part) for part in entry.argument.split(','))
            file_size.append(major << 8 | minor)
            num_entries.append(0)
            array_index.append(len(node_type))
            continue
        if entry.kind == 'l':
            data = entry.argument.encode()
        else:
            data = open(os.path.join(tree, entry.path), 'rb').read()
        file_size.append(len(data))
        num_entries.append((len(data) + PAGE - 1) // PAGE)
        array_index.append(len(node_type))
        for offset in range(0, len(data), PAGE):
            page = data[offset:offset + PAGE]
            block = zlib.compress(page, 9)
            if len(block) < len(page):
                node_type.append(COMPRESSED)
                node_index.append(len(cblock_offset))
                cblock_offset.append(len(compressed))
                compressed += block
            else:
                node_type.append(BYTE_ALIGNED)
                node_index.append(len(banode_offset))
                banode_offset.append(len(byte_aligned))
                byte_aligned += page + b'\0'
    pages = len(node_type)
    # the closing nodes, one of each type
    node_type += [BYTE_ALIGNED, COMPRESSED, XIP]
    node_index += [len(banode_offset), len(cblock_offset), 0]
    banode_offset.append(len(byte_aligned))
    cblock_offset.append(len(compressed))
    cnodes = len(cblock_offset)

    tables = {
        'node_type': (node_type, 1),
        'node_index': (node_index, 4),
        'cnode_offset': ([0] * cnodes, 4),
        'cnode_index': (list(range(cnodes)), 4),
        'banode_offset': (banode_offset, 4),
        'cblock_offset': (cblock_offset, 4),
        'inode_file_size': (file_size, 4),
        'inode_name_offset': (name_offset, 4),
        'inode_num_entries': (num_entries, 4),
        'inode_mode_index': (mode_index, 4),
        'inode_array_index': (array_index, 4),
        'modes': ([mode for mode, _, _ in modes], 4),
        'uids': ([uid for _, uid, _ in modes], 4),
        'gids': ([gid for _, _, gid in modes], 4),
    }
    data = {'strings': bytes(strings), 'xip': b'', 'byte_aligned': bytes(byte_aligned),
            'compressed': bytes(compressed)}

    # the tables behind the descriptors, the data regions from the next page
    place = {}
    offset = SUPERBLOCK_SIZE + DESCRIPTOR_SIZE * len(REGIONS)
    for name in REGIONS:
        if name in tables:
            values, depth = tables[name]
            data[name] = table(values, depth)
            place[name] = (offset, len(values), depth)
            offset += len(data[name])
    offset = (offset + PAGE - 1) // PAGE * PAGE
    for name in ('xip', 'byte_aligned', 'compressed', 'strings'):
        place[name] = (offset, 0, 0)
        offset += len(data[name])
    size = (offset + PAGE - 1) // PAGE * PAGE

    image = bytearray(size)
    struct.pack_into('>I16s', image, 0, MAGIC, SIGNATURE)
    struct.pack_into('>I4Q', image, 0x3c, PAGE, len(inodes), size, pages, size)
    for number, name in enumerate(REGIONS):
        descriptor = SUPERBLOCK_SIZE + DESCRIPTOR_SIZE * number
        struct.pack_into('>Q', image, 0x60 + 8 * number, descriptor)
        where, entries, depth = place[name]
        struct.pack_into('>4QBB', image, descriptor, where, len(data[name]), 0, entries,
                         depth, 0)
        image[where:where + len(data[name])] = data[name]
    image[0xf0:0xf3] = bytes(VERSION)
    return bytes(image)


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    manifest, tree, output = sys.argv[1:]
    image = build(read_manifest(manifest), tree)
    with open(output, 'wb') as out:
        out.write(image)


if __name__ == '__main__':
    main()
