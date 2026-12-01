zlib 1.2.3
==========

The devkit Communication Processor's root file system carries zlib 1.2.3 (`/lib/libz.so.1`),
which Sony's nblupdate program links for crc32(). This tree is the pristine upstream release,
kept to the files a build reads.

Upstream: zlib.net's `zlib-1.2.3.tar.gz` (sha256
1795c7d067a43174113fdf03447532f373e1c6c57c08d61d9e4e9be5e244b05e). Files unchanged.

Kept: the library's 12 sources (`adler32.c`, `compress.c`, `crc32.c`, `gzio.c`, `uncompr.c`,
`deflate.c`, `trees.c`, `zutil.c`, `inflate.c`, `infback.c`, `inftrees.c`, `inffast.c`), its
two example programs (`example.c`, `minigzip.c`: the root file system has their objects), its
headers (`zlib.h`, `zconf.h`, `zconf.in.h`, `crc32.h`, `deflate.h`, `inffast.h`, `inffixed.h`,
`inflate.h`, `inftrees.h`, `trees.h`, `zutil.h`), and README (its copyright notice is the
license). Left out: every other file of the release (the build files, the ports and
`contrib/`).

Built by the root file system's build (`cp/rootfs/Makefile`: `/usr/lib/libz.so.1.2.3` and
`/usr/lib/optinfo/zlib`), in a copy where `zconf.h` is made of `zconf.in.h` as the release's
configure script makes it, and by the programs' build (`cp/confidential/Makefile`:
nblupdate's files include `zlib.h`).

License: the zlib license (README, "Copyright notice").
