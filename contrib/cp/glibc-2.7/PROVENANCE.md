GNU C Library 2.7 (inet/arpa/tftp.h for NBL)
============================================

The devkit Communication Processor's boot loader (NBL, stage 2 of nbl.nui) has a TFTP client,
NetBSD libsa's tftp.c, which Sony compiled against the C library header of their CE Linux
toolchain, glibc 2.7's `<arpa/tftp.h>`, and not against NetBSD's own `include/arpa/tftp.h`.
glibc's `struct tftphdr` is packed, NetBSD's is not: the original's byte loads and stores of
`th_opcode`, `th_block` and `th_code` are glibc's layout. This tree is that one header,
pristine.

Upstream: the GNU C Library's git repository (https://sourceware.org/git/glibc.git), tag
`glibc-2.7`, `inet/arpa/tftp.h` (git blob 21b0559e547a871e4851cf941b76e816b288e2f2). The same
file is in the `glibc-2.7.tar.bz2` of Sony CE Linux's glibc source package
(sony-target-dev-glibc-for-dev 2.7-05000203; sha256
4224a522ac4ee0fd89eb337e7505e280dfb05e2fe1ad44339ba8874081c0451a), whose patches do not touch
it. File unchanged.

Kept: `inet/arpa/tftp.h`. Left out: every other file of the release.

Built by the NBL build (`cp/nbl/Makefile`), which puts `inet` on libsa's include path.

License: the BSD license in the file (University of California).
