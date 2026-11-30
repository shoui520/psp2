zlib 1.2.3
==========

The devkit Communication Processor's root file system carries zlib 1.2.3 (`/lib/libz.so.1`),
which Sony's nblupdate program links for crc32(). This tree is the pristine upstream release,
kept to the files a build reads.

Upstream: zlib.net's `zlib-1.2.3.tar.gz` (sha256
1795c7d067a43174113fdf03447532f373e1c6c57c08d61d9e4e9be5e244b05e). Files unchanged.

Kept: `zlib.h`, `zconf.h`, and README (its copyright notice is the license). Left out: every
other file of the release.

Built by the programs' build (`cp/confidential/Makefile`): nblupdate's files include `zlib.h`.

License: the zlib license (README, "Copyright notice").
