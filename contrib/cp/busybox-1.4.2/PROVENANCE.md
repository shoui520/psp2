BusyBox 1.4.2
=============

The devkit Communication Processor's root file system has /bin/busybox, which prints
"BusyBox v1.4.2 (2009-03-17 21:45:22 JST)", with every command of /bin, /sbin and /usr
a link to it. This tree is the pristine upstream release, kept to the files a build reads.

Upstream: busybox.net's `busybox-1.4.2.tar.bz2` (sha256
da1a9b1cd2bb2bb3a8fbebb8b72e0ef18ce9afcd3e0f6f4bc7f8ab8ed6c69b0f). Files unchanged.

Kept: 691 files, the build system (`Makefile*`, `Config.in`, `scripts/`, `applets/`,
`arch/`), every applet folder, `include/`, `libbb/`, `libpwdgrp/`, and `AUTHORS`, `INSTALL`,
`LICENSE`, `README`, `TODO`. Left out: `docs/`, `testsuite/` and `examples/`, which the
program's build does not read.

Built by the root file system's build (`cp/rootfs/Makefile`, `busybox`) with BusyBox's own
makefiles, Sony's configuration (`cp/rootfs/bin/busybox.config`) and Sony's changes
(`cp/rootfs/bin/busybox-1.4.2-sce.patch`), together with `editors/sed.c` of BusyBox 1.5.1
(`contrib/cp/busybox-1.5.1`), util-linux's sfdisk (`contrib/cp/util-linux-2.12r`) and
NetBSD's strptime and strtoull (`contrib/cp/netbsd-current-20001220`,
`contrib/cp/netbsd-3.1`).

License: GPL version 2 (LICENSE).
