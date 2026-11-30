GNU C Library 2.7 (a header for NBL, a header and a source for libsonyc)
========================================================================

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

The CP's C library, libsonyc.so, has glibc-ports 2.7's `sigaction` for ARM
(`contrib/cp/glibc-ports-2.7`), which fills the kernel's structure as glibc declares it:
`sysdeps/unix/sysv/linux/kernel_sigaction.h` of the same release (sha256
4af48ce9601f1150608e8994a249300b9ffe91112d1749f5e7bf471c8302e7f4, from the
`glibc-2.7.tar.bz2` named above), pristine here; its license is the GNU Lesser General Public
License 2.1 or later (`contrib/cp/glibc-ports-2.7/LICENSE` is glibc 2.7's `COPYING.LIB`).

libsonyc.so's `getlogin` is glibc 2.7's `sysdeps/unix/getlogin.c` (sha256
326ff23dfa231f17ab505b5c1a15caa3509577359f8f9b95d7c44e3f52e7f967, from the same
`glibc-2.7.tar.bz2`), pristine here; the library's changes to it (the plain names of the calls,
the terminal name copied before the file is opened, a return from each branch) are
`cp/lib/libsonyc/glibc-2.7-libsonyc.patch`, with which it compiles to the library's bytes.

libsonyc.so's `lckpwdf` and `ulckpwdf` are glibc 2.7's `shadow/lckpwdf.c` (sha256
57711ca670353876d57aea93aca9fc05d36df5c8c58308fc44c6e9090a172b5b, from the same
`glibc-2.7.tar.bz2`), pristine here; the library's changes to it (NetBSD's mutex, -100 as the
descriptor of no lock, the descriptor's flags set to 0, one exit, the lock file closed only
after it was opened) are in the same patch: `ulckpwdf` compiles to the library's bytes,
`lckpwdf` to the same behaviour.

Kept: `inet/arpa/tftp.h`, `sysdeps/unix/sysv/linux/kernel_sigaction.h`,
`sysdeps/unix/getlogin.c`, `shadow/lckpwdf.c`. Left out: every other file of the release.

Built by the NBL build (`cp/nbl/Makefile`), which puts `inet` on libsa's include path, and
by `cp/lib/libsonyc/Makefile` for `sigaction`, `getlogin` and `lckpwdf`.

License: `inet/arpa/tftp.h`, the BSD license in the file (University of California);
`kernel_sigaction.h`, the LGPL as said above.
