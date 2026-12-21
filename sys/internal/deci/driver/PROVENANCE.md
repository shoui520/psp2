Sony's DECI drivers for the devkit Communication Processor
==========================================================

The Linux side of the devkit's DECI bridge: Sony Computer Entertainment's own GPL code for
the CP (the GCP board, "grover", Linux 2.6.23.17-alp_nl-grover), unchanged from Sony's GPL
source release for the board, `GROVER-driver.tar.gz`
(sha256 5a8ecf3f36bf1cec5a8870f075c0b4c9d13abb2b17dfc6cbe0df12d65100cd5c). The folders are
Sony's: the modules' own messages name `sys/trunk/internal/deci/driver/usb/cp/composite.c`
and `.../deci/driver/sd/cp/sdio.c`.

| Folder | Builds | Installed on |
|---|---|---|
| `usb/cp`, `usb/common/linux`, `usb/include` | sce_usb.ko (USB DECI4p gadget; `deci_mgr_gadget.c` includes the other files) | CP `/confidential/scei/lib/sce_usb.ko` |
| `usb/host_win` | sce_psp2_usb.dll + sce_psp2_usb.inf (Windows x64 UMDF 1.9 / WinUSB DECI4p host driver, reconstructed from `USBDriver-Win64-1_80_0_70253.msi` v1.80.0.0) | Windows host `%SystemRoot%\System32\drivers\UMDF\sce_psp2_usb.dll` |
| `sd/cp` | sce_sdio.ko | CP `/confidential/scei/lib/sce_sdio.ko` |
| `gpio/cp` | sce_gpio.ko | CP `/confidential/scei/lib/sce_gpio.ko` |
| `i2c/cp` | the `i2c` program (user space, `/dev/i2c-0`) | CP `/confidential/scei/bin/i2c` |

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
* sce_psp2_usb.dll (`usb/host_win`): built with WDK 7.1.0 (`7600.16385.1`, unpacked via
  `toolchains/unpack-wdk71.py`) in the Win7 x64 Free build environment (`setenv.bat <wdk> fre x64 WIN7`,
  `build -cZ`; PDB path `c:\sys\internal\deci\driver\usb\host_win\objfre_win7_amd64\amd64\sce_psp2_usb.pdb`).
  Checked against Sony's `sce_psp2_usb.dll` v1.80.0.0: `.rsrc` (1,144 B) and `.data` (1,536 B raw)
  are byte-for-byte identical, IAT imports and `.pdata`/`.reloc` sizes are identical, 79/80 total
  functions (48/49 driver + 31/31 CRT) have instruction-for-instruction exact x64 machine code,
  and the 1 remaining function (`CMyDevice::SendSetConfiguration`) has all 80 body instructions
  identical (differing only in prologue callee-save slot placement: `push` vs shadow-space `mov`).
  Stamped `sce_psp2_usb.inf` matches Sony's original verbatim (modulo `DriverVer` build date).
