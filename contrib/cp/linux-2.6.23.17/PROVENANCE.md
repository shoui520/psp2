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

Kept: exactly the files the CP's build opens (traced with `strace -e trace=file` over a clean
`make -C cp`, the kernel's `Image` and `modules` with Sony's configuration, SCE's three DECI
modules and the SDM driver's objects), and COPYING. Left out: every other file of the
release (21,000 of them: other architectures, drivers and file systems the configuration
does not build, the Makefiles and Kconfig files of folders it never enters, headers nothing
includes, the developer scripts, Documentation/). When a build needs another file, it is
added from the same release.

Built by `cp/Makefile` (`kernel`): the tree, Sony's patch on it, `tools/cpkbuild.sh` with
Sony CE Linux's GCC (`toolchains/build-cp-gcc.sh`). The resulting `arch/arm/boot/Image` is
byte-identical to the payload of the firmware's vmlinux.trf.

License: GPL version 2 (`COPYING`).
