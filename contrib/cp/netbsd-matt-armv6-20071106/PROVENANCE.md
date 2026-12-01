NetBSD, matt-armv6 branch, 2007-11-06 (for libsonyld)
=====================================================

The CP's dynamic linker, /lib/sonyld.so, is NetBSD 4.0's `ld.elf_so`
(`contrib/cp/netbsd-4.0`) with one file of a development branch: its `.ident` section lists
`xmalloc.c` at revision 1.5.16.1, the revision of NetBSD's matt-armv6 branch (the ARMv6 and
ARM11 work) of 2007/11/06. That revision gives the linker an allocator of its own, the old
BSD `malloc.c` put into `xmalloc.c`, so that it does not use the C library's.

Upstream: NetBSD's CVS repository, the file at its revision through cvsweb
(`http://cvsweb.netbsd.org/bsdweb.cgi/~checkout~/src/libexec/ld.elf_so/xmalloc.c?rev=1.5.16.1`).
The RCS string of the file was checked against the linker's. File unchanged.

| file | revision | date | sha256 |
|---|---|---|---|
| `libexec/ld.elf_so/xmalloc.c` | 1.5.16.1 | 2007/11/06 | db5e23d18433ec27a7db4d1e008b3079f92b825d04614df997324cf7a6c3a821 |

Left out: every other file of the branch.

Built by `cp/lib/libsonyld/Makefile`, unchanged.

License: the BSD licenses in the file (`LICENSE`).
