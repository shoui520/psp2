zlib 1.1.4
==========

The devkit Communication Processor's boot loader (NBL, stage 2 of nbl.nui: " inflate 1.1.4
Copyright 1995-2002 Mark Adler ") links zlib 1.1.4's checksums and decompressor: adler32(),
crc32() (with its table) and every function of infblock.c, infcodes.c, inffast.c, inflate.c,
inftrees.c and infutil.c. It is the release itself, not NetBSD's copy in sys/lib/libz (which
replaces the error messages with zerror()). This tree is the pristine upstream release, kept to
the files a build reads.

Upstream: zlib.net's `fossils/zlib-1.1.4.tar.gz` (sha256
9e3e973174f9910fd51539ef9ce94c86a3943d4f897fab8e9adf4b19e6a8291e). Files unchanged.

Kept: `adler32.c`, `crc32.c`, `infblock.c`/`.h`, `infcodes.c`/`.h`, `inffast.c`/`.h`, `inffixed.h`,
`inflate.c`, `inftrees.c`/`.h`, `infutil.c`/`.h`, `zconf.h`, `zlib.h`, `zutil.h`, and README
(its copyright notice is the license). Left out: every other file of the release.

Built by the NBL build (`cp/nbl/Makefile`) with the CP kernel's flags, from a copy with Sony's
change (`cp/nbl/zlib-1.1.4-nbl.patch`: crc32() without its null-buffer test, and no
get_crc_table()); `cp/nbl/include` supplies the C library headers zutil.h includes. Every
function compiles to the original's bytes with Sony CE Linux's GCC 4.1.2 (5.0.2.8).

License: the zlib license (README, "Copyright notice").
