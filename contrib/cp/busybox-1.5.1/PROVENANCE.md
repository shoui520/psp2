BusyBox 1.5.1: editors/sed.c
============================

The sed applet of the devkit Communication Processor's /bin/busybox (BusyBox 1.4.2) is not
1.4.2's: its code is that of the later `editors/sed.c`, the file of BusyBox 1.5.1, which
compiles to the program's bytes in 1.4.2's tree. The file is the same in 1.5.2; which
source Sony took it from is not known.

Upstream: busybox.net's `busybox-1.5.1.tar.bz2` (sha256
b47c8c9f047cec4ee42559509909df8f910597539fdfb4b2de05404c3092337f). File unchanged.

Kept: `editors/sed.c` and LICENSE. Left out: every other file of the release.

Built by the root file system's build (`cp/rootfs/Makefile`, `busybox`), which puts the
file in place of 1.4.2's.

License: GPL version 2 (LICENSE).
