NetBSD-current, 2007 (for libsonyc)
===================================

The CP's C library, libsonyc.so (NetBSD 3.1's libc on Linux's system calls,
`contrib/cp/netbsd-3.1`, with some of NetBSD 4.0's files, `contrib/cp/netbsd-4.0`), has 15
sources of `lib/libc` whose revisions, by the library's `.ident` section, are no release's:
they are the development tree's (NetBSD-current) of the first half of 2007, the newest of
2007-07-20. They came after the netbsd-4 branch (2006-12) and are older than NetBSD 5.0's.
This tree holds those revisions, pristine, with `regex/engine.c`, which `regexec.c` includes
(no revision of it in `.ident`: 1.21, the tree's from 2007-02-08 on; 1.19 and 1.20 compile to
the same code in the library's build).

Upstream: NetBSD's CVS repository, each file at its revision through cvsweb
(`http://cvsweb.netbsd.org/bsdweb.cgi/~checkout~/src/<path>?rev=<revision>`). The RCS string
of each file was checked against the library's. Files unchanged.

| file | revision | date | sha256 |
|---|---|---|---|
| `lib/libc/gen/err.c` | 1.26 | 2007/06/18 | 0c3bcb77ce440f3b029aa7480b51f1ab4be03ac476436bedb4acbd54ea55cb22 |
| `lib/libc/gen/execvp.c` | 1.30 | 2007/07/20 | 3072006c9b6929b9457048e97e8059e6a019f805e76e733263c63a722fc9a94a |
| `lib/libc/gen/verr.c` | 1.14 | 2007/06/18 | 009d42f7c6a130fc71a9f68cfe4a18fee5d44460dabc35e669c55c89ce19c421 |
| `lib/libc/gen/vwarn.c` | 1.14 | 2007/06/18 | 708c6a4e7414da1d6ed6e4e5c5acc8a9bd4399c6c2b857cf8126ba1578b0b589 |
| `lib/libc/gen/vwarnx.c` | 1.14 | 2007/06/18 | 06f44019c3895383edddcb1dd0323cc944dfc47c4c18f9781011a0ce79d8306a |
| `lib/libc/gen/warn.c` | 1.14 | 2007/06/18 | b28e954170cf793b28052ac4139e56224c4b2953a4ea320dbe35f473d7ed5624 |
| `lib/libc/gen/warnx.c` | 1.14 | 2007/06/18 | 500495dc7c41578270304e7fc9c4b3be4ffdfae6ebd87c6eb3e410d6040891a9 |
| `lib/libc/net/gethnamaddr.c` | 1.73 | 2007/01/27 | c49a73232e062b2142b9bcecf9a0f481b8d00280934b2b6c008e9b467426c591 |
| `lib/libc/net/getnetnamadr.c` | 1.37 | 2007/01/27 | 79ad358655a6076a0920bb316394dfdf515e4b306e501d639a5240051bc87e38 |
| `lib/libc/regex/engine.c` | 1.21 | 2007/02/08 | d0d778cc025431525f3ab332d6d60e99bfd977e05b9e46cdb191f9adfe1ce230 |
| `lib/libc/regex/regcomp.c` | 1.28 | 2007/02/09 | 691415e6564b6444ca3b5bdb245080d4f9f46659eb259f7ce9cd657c4459928c |
| `lib/libc/regex/regerror.c` | 1.23 | 2007/02/09 | 5a0738689a34f4adefebed68b56c4a2d0cbb281beb88bcc6aac5a005b7c905b6 |
| `lib/libc/regex/regexec.c` | 1.20 | 2007/02/09 | 4d537140338acdbc5aab05dba2750198c4c68440b59c55fa35760d484f113551 |
| `lib/libc/regex/regfree.c` | 1.15 | 2007/02/09 | 422aa6b226e623ca13a6ad1f6db44d42c3d8e1c6268772fd8fb52efc6d4009a4 |
| `lib/libc/stdio/snprintf_ss.c` | 1.4 | 2007/02/02 | ee0d08e833235aada43b7fda8ab63fd22b032d3c6b5c34ec697957747f94a661 |
| `lib/libc/stdio/vsnprintf_ss.c` | 1.6 | 2007/02/03 | 7b29bf427767226a94656c89fe7caf5f9a887f66d8a5f294d55724f729878109 |

The private headers these files read are the releases' (`contrib/cp/netbsd-4.0` first, then
`contrib/cp/netbsd-3.1`: `regex2.h`, `utils.h`, `cclass.h`, `cname.h`, stdio's `local.h`, ...),
as are the installed ones; `gethnamaddr.c` and `getnetnamadr.c` need NetBSD 4.0's
`include/nsswitch.h` (`NS_NULL_CB`), which the library's build installs over NetBSD 3.1's.

Left out: every other file of the tree.

Built by `cp/lib/libsonyc/Makefile`, with Sony's changes as a patch
(`cp/lib/libsonyc/netbsd-current-libsonyc.patch`).

libsonyld
---------

`libexec/ld.elf_so/symbol.c`, revision 1.42 of 2007/02/23 (sha256
25f1fc80335cf41deba00435c3d6de3213fb980e8dee9d4e91060993e9070cea), from cvsweb like the files
above: the CP's dynamic linker, a NetBSD 4.0 `ld.elf_so` (`contrib/cp/netbsd-4.0`), has this
revision by its `.ident` section, the development tree's from then until the end of 2007.
Unchanged; built by `cp/lib/libsonyld/Makefile`, with Sony's changes as a patch
(`cp/lib/libsonyld/netbsd-current-libsonyld.patch`).

License: the BSD licenses in the files (`LICENSE`).
