Linux 2.6.23.17
===============

The devkit Communication Processor's kernel (`vmlinux.trf`, "Linux version
2.6.23.17-alp_nl-grover") is Linux 2.6.23.17 with Sony CE Linux 5.0's changes. This tree is
the pristine upstream release, kept to the files the CP kernel's build reads; Sony's changes,
and the files Sony added, are one patch in the CP's tree:
`cp/build/secure/linux/5_0_GROVER/kernel26/linux-2.6.23.17-sce.patch`.

Upstream: the linux-stable tag v2.6.23.17, as git.kernel.org's snapshot
`linux-2.6.23.17.tar.gz` (sha256
da735dbb99d362afa69a6d39324dcf85437255c78060ef3b6c5d3fc84e1d49a6). Files unchanged.

Kept: every file the build of Sony's configuration (`grover_defconfig`, targets `Image` and
`modules`) reads: the sources and headers its dependency records list, every Makefile,
Kbuild and Kconfig file, `scripts/`, `arch/arm/boot/`, `arch/arm/tools/`, and the top-level
COPYING, CREDITS, MAINTAINERS, README and REPORTING-BUGS; and the headers external modules
build against: all of `include/` but the other architectures' `include/asm-*`. Left out:
everything else (other architectures, drivers and file systems the configuration does not
build, Documentation/), and the four netfilter headers whose names differ from another's
only in case (`netfilter/xt_DSCP.h`, `xt_dscp.h`, `netfilter_ipv4/ipt_MARK.h`, `ipt_mark.h`;
nothing the configuration builds includes them), so the tree checks out on a
case-insensitive file system.

Built by `cp/Makefile` (`kernel`): the tree, Sony's patch on it, `tools/cpkbuild.sh` with
Sony CE Linux's GCC (`toolchains/build-cp-gcc.sh`). The resulting `arch/arm/boot/Image` is
byte-identical to the payload of the firmware's vmlinux.trf.

License: GPL version 2 (`COPYING`).
