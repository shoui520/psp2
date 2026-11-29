Sony's DECI drivers for the devkit Communication Processor
==========================================================

The Linux side of the devkit's DECI bridge: Sony Computer Entertainment's own GPL code for
the CP (the GCP board, "grover", Linux 2.6.23.17-alp_nl-grover), unchanged from Sony's GPL
source release for the board, `GROVER-driver.tar.gz`
(sha256 5a8ecf3f36bf1cec5a8870f075c0b4c9d13abb2b17dfc6cbe0df12d65100cd5c). The folders are
Sony's: the modules' own messages name `sys/trunk/internal/deci/driver/usb/cp/composite.c`
and `.../deci/driver/sd/cp/sdio.c`.

| Folder | Builds | Installed on the CP |
|---|---|---|
| `usb/cp`, `usb/common/linux`, `usb/include` | sce_usb.ko (USB DECI4p gadget; `deci_mgr_gadget.c` includes the other files) | /confidential/scei/lib/sce_usb.ko |
| `sd/cp` | sce_sdio.ko | /confidential/scei/lib/sce_sdio.ko |
| `gpio/cp` | sce_gpio.ko | /confidential/scei/lib/sce_gpio.ko |
| `i2c/cp` | the `i2c` program (user space, `/dev/i2c-0`) | /confidential/scei/bin/i2c |

The modules build against the CP kernel with Sony CE Linux's compilers
(`make -C cp modules`; `toolchains/build-cp-gcc.sh`): sce_gpio and sce_sdio with
"4.1.2 20100202 (Sony CE Linux 5.0.2.8)", sce_usb with "4.1.2 20090317 (Sony CE Linux
5.0.2.2)", as each original's `.comment` says.

One change from the release, to the build Sony shipped: four messages of `sd/cp/sdio.c`
print the buffer address as `0x%p` in the firmware's sce_sdio.ko (lines 693, 766, 1131,
1209), `%p` in the release.

Checked against the firmware (2026-11-29 07:10 GMT):
* sce_gpio.ko and sce_sdio.ko: the stripped modules are byte-identical to the originals
  (srcversion included).
* sce_usb.ko: every section but `.text` is identical, srcversion included (the same source);
  in `.text`, three functions (`deci_ntf_new`, `node_cdev_func_ev_work2`, `node_cdev_read`)
  differ in register allocation only, and the code after them is shifted. Both compiler
  builds give the same code, so the difference is in Sony's 5.0.2.2 compiler, which the
  recipe does not reproduce exactly.
