Sony CE Linux 5.0 for grover: the kernel
=========================================

`linux-2.6.23.17-sce.patch` is everything Sony changed in, or added to, Linux 2.6.23.17
(`contrib/cp/linux-2.6.23.17`) for the CP's kernel, "2.6.23.17-alp_nl-grover": Sony CE
Linux 5.0's kernel changes (the snsc drivers, the mach-mp200 / EMMA Mobile1 port, LTT,
AXFS, the grover board), and Sony's configuration (`.config`, `arch/arm/configs/grover_defconfig`).

It is the difference between that release and Sony's GPL source release for the board,
`GROVER-linux-2.6.tar.gz` (sha256
539a4d81dedb7943282cf4633bebb51261af6d1afbef533ea81ad4ebcc2f6d98, the tree `linux/kernel26`),
over the files the kernel's build reads. Sony's release is not reverse engineered: the
patch reproduces it file for file.

The folder: Sony's own messages place the SDM driver in
`build/secure/linux/5_0_GROVER/drivers26/snsc/sdm/sdmdrv`; the release's kernel tree is
`kernel26`, beside it.

`make -C cp kernel` applies the patch and builds; the Image is byte-identical to the
firmware's (vmlinux.trf, from its data offset 0x120).
