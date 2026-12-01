util-linux 2.12r: sfdisk
========================

The devkit Communication Processor's /bin/busybox has an applet BusyBox does not have:
sfdisk, util-linux's partition table program (its messages and tables), built into BusyBox
with changes of Sony's.

Upstream: util-linux 2.12r, as Debian's `util-linux_2.12r.orig.tar.gz` (sha256
d3d70ebf15458ac15bd9930cbe516bedebfdb7ac4c679c456668eb0d56eddb2c). Files unchanged. The
program does not name the release; 2.12r's sfdisk is the one whose code it has.

Kept: `fdisk/sfdisk.c` with what it reads, `fdisk/common.h`, `fdisk/partname.c` and
`fdisk/disksize.c`, and COPYING (the release's `licenses/COPYING.GPL`). Left out: every
other file of the release.

Built by the root file system's build (`cp/rootfs/Makefile`, `busybox`) with Sony's changes
(`cp/rootfs/bin/util-linux-2.12r-sfdisk-sce.patch`), as files of BusyBox's `util-linux`
folder.

License: GPL version 2 or later (COPYING).
