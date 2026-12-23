Vendored upstream source
========================

Open-source code Sony built into the firmware, kept pristine and built from here.
Each project was identified in the modules that contain it, and its version pinned
from the version strings in those binaries or by compiling candidate releases and
keeping the one that matches. Sony's changes live with the consuming module as patches or marked SCE code,
never in these trees.

Each tree keeps only the files a build reads, unchanged, with the upstream license.
Its README, PROVENANCE.md or ORIGIN names the upstream release (archive and checksum,
or repository and revision) and what was left out, so every file can be checked against
upstream. When a build needs another file, add it from the same release.

| Tree | Upstream | Kept | Built by |
|---|---|---|---|
| bsd-stdio-net2-5.47 | 4.3BSD Net/2 `vfprintf.c` 5.47 | the file | sysclib (`bsd_prnt.c` + patch) |
| bsd-stdlib-7.0.0 | FreeBSD 7.0 `strtoll.c` | the file | sysclib |
| bsd-string-1998 | FreeBSD 7.0 `strlcpy.c` | the file | sysclib |
| cp/glibc-2.7 | GNU C Library 2.7 (tag glibc-2.7) | `inet/arpa/tftp.h`, the packed TFTP header Sony built libsa's tftp.c with, `kernel_sigaction.h`, and the sources libsonyc has in a changed form: `getlogin.c`, `lckpwdf.c`, the netlink `ifaddrs.c`, `if_index.c` and `netlinkaccess.h`, `sunrpc/netname.c`, `inet/rexec.c`, `setjmp/sigjmp.c` and `longjmp.c`, and the C locale's character tables (`locale/C-ctype.c`, `ctype/ctype-info.c`) (`PROVENANCE.md`) | the CP's boot loader, NBL (`cp/nbl/Makefile`); libsonyc's `sigaction`, `getlogin`, `lckpwdf`, `getifaddrs`, interface name functions, `host2netname`, `rexec_af`, `siglongjmp`, the signal mask's half of `sigsetjmp` and the tables behind `__ctype_b`, `__ctype_tolower` and `__ctype_toupper` (`cp/lib/libsonyc/Makefile`, `glibc-2.7-libsonyc.patch`); `dlfcn/dlerror.c` for libsonydl's `dlerror` (`cp/lib/libsonydl/Makefile`, `glibc-2.7-libsonydl.patch`) |
| cp/i2c-tools-3.0.0 | i2c-tools 3.0.0 (git.kernel.org, tag v3.0.0) | `eepromer/eeprom.c` (`PROVENANCE.md`) | the CP's `/etc/eeprom/eeprom` (`cp/rootfs/Makefile`, with `cp/rootfs/etc/eeprom/i2c-tools-3.0.0-eeprom-sce.patch`) |
| cp/linux-2.6.23.17 | Linux 2.6.23.17 (linux-stable) | the files the devkit CP's build opens: the kernel and the modules built against it (traced; `PROVENANCE.md`) | the CP kernel (`cp/Makefile`, with `cp/build/secure/linux/5_0_GROVER/kernel26/linux-2.6.23.17-sce.patch`) and the CP modules built against it |
| cp/netbsd-current-20021111 | NetBSD-current, 2002-11-11 (git mirror, commit 0722fc85) | libkern's files NBL links (28 C files, `arch/arm/divsi3.S`, `memcpy.S`, `memset.S`), `libkern.h`, `quad.h`, libsa's files NBL links so far (31 C files and its headers), `dev/clock_subr.c`, `usr.bin/ftp/complete.c`, `include/stringlist.h` and the `sys/sys`, `net`, `netinet`, `lib/libz`, `arch/arm/include` and `arch/evbarm/include` headers they read, LICENSE (`PROVENANCE.md`) | the CP's boot loader, NBL (`cp/nbl/Makefile`, with `cp/nbl/netbsd-current-20021111-nbl.patch`) |
| cp/netbsd-3.1 | NetBSD 3.1 | the sources and headers of the CP's C library, libsonyc, that are this release's: NetBSD 3.1's libc on Linux's system calls (`PROVENANCE.md`) | libsonyc's headers and objects (`cp/lib/libsonyc/Makefile`, with `netbsd-3.1-libsonyc.patch`); libsonycrypt, the release's `lib/libcrypt` (`cp/lib/libsonycrypt/Makefile`, with `netbsd-3.1-libsonycrypt.patch`); libsonym, 69 sources of the release's `lib/libm` (`cp/lib/libsonym/Makefile`, with `netbsd-3.1-libsonym.patch`) |
| cp/netbsd-current-20070720 | NetBSD-current, 2007 (CVS, each file at the revision libsonyc's `.ident` names) | 15 sources of `lib/libc` (err, warn, execvp, regex, `snprintf_ss`, `vsnprintf_ss`, gethnamaddr, getnetnamadr) and `regex/engine.c` (`PROVENANCE.md`: revisions and checksums) | libsonyc (`cp/lib/libsonyc/Makefile`, with `netbsd-current-libsonyc.patch`); the dynamic linker's `symbol.c` (`cp/lib/libsonyld/Makefile`, with `netbsd-current-libsonyld.patch`) |
| cp/netbsd-matt-armv6-20071106 | NetBSD's matt-armv6 branch (CVS, the revision sonyld.so's `.ident` names) | `libexec/ld.elf_so/xmalloc.c` 1.5.16.1, the dynamic linker's own allocator (`PROVENANCE.md`) | the CP's dynamic linker (`cp/lib/libsonyld/Makefile`) |
| cp/freebsd-current-20081201 | FreeBSD-current, 2008-12-01 (git conversion, commit d7ba3e42) | libc's allocator, jemalloc: `lib/libc/stdlib/malloc.c` and `rb.h` (`PROVENANCE.md`) | libsonyc's allocator (`cp/lib/libsonyc/Makefile`, with Sony's port as `freebsd-current-libsonyc.patch`) |
| cp/glibc-ports-2.7 | GNU C Library ports 2.7 (`glibc-ports-2.7.tar.bz2`) | the ARM `clone.S`, `mmap.S`, `eabi/syscall.S`, `eabi/sigrestorer.S`, `aeabi_read_tp.S`, `sysdep.h`, `eabi/sysdep.h`, and the EABI's `aeabi_*.c` helpers and constants, `aeabi_sighandlers.S`, `find_exidx.c`, the ARM `sigaction.c`, and the ARM `setjmp.S`, `bsd-setjmp.S`, `bsd-_setjmp.S`, `__longjmp.S` with `eabi/bits/setjmp.h` (`PROVENANCE.md`) | libsonyc's system calls that are not stubs, the system call in line of its C wrappers, and its `setjmp` family (`cp/lib/libsonyc/Makefile`, with the library's changes as `glibc-ports-2.7-libsonyc.patch`) |
| cp/netbsd-4.0 | NetBSD 4.0 | three `sys/arch/arm/arm` cache and TLB files with the four headers they read, and libsonyc's sources of this release (`PROVENANCE.md`) | the CP's boot loader, NBL (`cp/nbl/Makefile`); libsonyc (`cp/lib/libsonyc/Makefile`, with `netbsd-4.0-libsonyc.patch`); the CP's dynamic linker, `libexec/ld.elf_so` (`cp/lib/libsonyld/Makefile`, with `netbsd-4.0-libsonyld.patch`) |
| cp/openssl-0.9.8g | OpenSSL 0.9.8g | what the libraries' build reads: `Configure`, the makefiles, `crypto/`, `ssl/`, `engines/`, `util/`, `apps/`, `tools/`, LICENSE; tests, documentation and other systems' folders left out (`PROVENANCE.md`) | the CP's libcrypto, libssl and engines (`cp/rootfs/Makefile`, with Debian's diff and `cp/rootfs/openssl-0.9.8g-sce.patch`), the CP's SDM driver (`cp/build/secure/linux/5_0_GROVER/drivers26/snsc/sdm/sdmdrv`: AES), cuiutil (headers) |
| cp/openssl-0.9.8g-debian | Debian's source package openssl 0.9.8g-1 (snapshot.debian.org) | its packaging diff, uncompressed (`PROVENANCE.md`) | the CP's libcrypto, libssl and engines (`cp/rootfs/Makefile`) |
| cp/openssl-0.9.8k | OpenSSL 0.9.8k | bn and rsa: the 19 sources NBL links and the headers they read, LICENSE (`PROVENANCE.md`) | the CP's boot loader, NBL (`cp/nbl/Makefile`, with `cp/nbl/openssl-0.9.8k-nbl.patch`) |
| cp/zlib-1.1.4 | zlib 1.1.4 | adler32.c and the decompressor (`infblock`, `infcodes`, `inffast`, `inflate`, `inftrees`, `infutil`), their headers, README (`PROVENANCE.md`) | the CP's boot loader, NBL (`cp/nbl/Makefile`) |
| cp/zlib-1.2.3 | zlib 1.2.3 | the library's 12 sources, its two example programs and 11 headers, README (`PROVENANCE.md`) | the CP's `/usr/lib/libz.so.1.2.3` and `/usr/lib/optinfo/zlib` (`cp/rootfs/Makefile`) and Sony's nblupdate program (`cp/confidential/Makefile`) |
| cp/busybox-1.4.2 | BusyBox 1.4.2 (`busybox-1.4.2.tar.bz2`) | the release without `docs/`, `testsuite/` and `examples/` (`PROVENANCE.md`) | the CP's `/bin/busybox` (`cp/rootfs/Makefile`, with `cp/rootfs/bin/busybox-1.4.2-sce.patch` and `busybox.config`) |
| cp/busybox-1.5.1 | BusyBox 1.5.1 (`busybox-1.5.1.tar.bz2`) | `editors/sed.c`, the sed applet Sony's BusyBox 1.4.2 has, LICENSE (`PROVENANCE.md`) | the CP's `/bin/busybox` (`cp/rootfs/Makefile`) |
| cp/util-linux-2.12r | util-linux 2.12r (Debian's orig tarball) | `fdisk/sfdisk.c`, `common.h`, `partname.c`, `disksize.c`, COPYING (`PROVENANCE.md`) | the sfdisk applet of the CP's `/bin/busybox` (`cp/rootfs/Makefile`, with `cp/rootfs/bin/util-linux-2.12r-sfdisk-sce.patch`) |
| cp/netbsd-current-20001220 | NetBSD-current, 2000-12-20 (CVS) | `lib/libc/time/strptime.c` 1.22 (`PROVENANCE.md`) | the strptime() the CP's `/bin/busybox` carries (`cp/rootfs/Makefile`) |
| bzip2-1.0.4 | bzip2 1.0.4 | the decompressor: `bzlib.c`, `decompress.c`, `huffman.c`, `crctable.c`, `randtable.c` and their headers | bbmc (updater, with patches) |
| cjson-70984d4 | DaveGamble/cJSON (git `70984d4`, 2015-02-09) | `cJSON.c`, `cJSON.h`, `LICENSE`, `README` (`PROVENANCE.md`) | PS4 Link Gaikai Player (`vsh/app/ps4link/remoteplay/Gaikai`) |
| curl-7.24.0 | cURL 7.24.0 (`curl-7_24_0`) | `include/curl/`, `lib/` C sources and headers, `COPYING`, `README` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |
| dlmalloc-2.8.3 | Doug Lea's malloc 2.8.3 | `malloc.c` | libkernel (heap) |
| dlmalloc-2.8.4 | Doug Lea's malloc 2.8.4 | `malloc.c` | sysmem, libpaf |
| dlmalloc-2.8.6 | Doug Lea's malloc 2.8.6 | `malloc.c` | the WebKit processes (`vsh/browsercore/psp2/SceWebKitProcess`) |
| gcc-4.8-2014.05 | Sourcery CodeBench Lite 2014.05-28 GCC, the base of Sony's GCC | the ARM runtime files libkernel reads | libkernel (through `toolchains/libgcc`) |
| freetype-2.4.3 | FreeType 2.4.3 (tag VER-2-4-3) | the public headers, the license files and the sources of the modules psp2swu contains (`PROVENANCE.md`) | psp2swu (with `freetype-2.4.3-sce.patch`) |
| freetype-2.4.9 | FreeType 2.4.9 (tag VER-2-4-9) | the public headers, the license files and the sources of the modules libSceFt2 and ScePsp2Compat contain (`PROVENANCE.md`) | libSceFt2 (with `freetype-sce.patch`), libpvf (the API it calls in libSceFt2), `ScePsp2Compat` |
| giflib-4.1.6 | GIFLIB 4.1.6 | the decoder (`dgif_lib.c`), `gif_err.c`, `gifalloc.c`, their headers, COPYING, README (`PROVENANCE.md`) | libpaf (`vsh/paf/src/misc/image/giflib`, with Sony's patch) |
| icu-4.0.1 | ICU4C 4.0.1 (`release-4-0-1`) | `source/common/` and `source/i18n/` C/C++ sources and headers, `license.html`, `readme.html` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`, `U_DISABLE_RENAMING=1`) |
| img-sgx-ddk-1.7.862890 | Imagination SGX DDK for Linux 1.7 | the full import (not trimmed yet) | gpu_es4, gpuinit_es4, gpucoredump_es4 (through the shared SGX headers) |
| jpeg-8c | IJG libjpeg 8c | the library sources libpaf links, headers, README, change.log | libpaf (`vsh/paf/src/misc/image/libjpeg`, with Sony's patch) |
| libjpeg-turbo-1.3.1 | libjpeg-turbo 1.3.1 (IJG libjpeg 8d API) | library C sources and headers, ARM/NEON SIMD (`simd/jsimd_arm.c`, `simd/jsimd_arm_neon.S`), `LICENSE.txt`, `README*` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |
| libmd5-rfc-2002-04-13 | L. Peter Deutsch's MD5 (`md5.c` 1.6, 2002-04-13) | `md5.c`, `md5.h` (`PROVENANCE.md`) | libfios2 (`md5_digest.c`, little-endian, `memcpy` bound to its own `sceClibMemcpy`) |
| libpng-1.5.10 | libpng 1.5.10 | the library sources libpaf and ScePsp2Compat link, headers, `arm/filter_neon.S`, LICENSE, README | libpaf (`vsh/paf/src/misc/image/libpng`, with Sony's configuration), `ScePsp2Compat` |
| libxml2-2.8.0 | GNOME libxml2 2.8.0 | top-level library C sources and headers, `include/libxml/`, `Copyright`, `COPYING`, `README`, `AUTHORS` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |
| netbsd-2.1, netbsd-3.0 | NetBSD `syssrc` 2.1 and 3.0 | the network stack files and the system headers net_ps reads | net_ps, net_ps_dev, wlanbt (through `net_ps/include`) |
| opencv-2.1.0 | OpenCV 2.1.0 (`OpenCV-2.1.0.tar.bz2`, includes bundled `3rdparty/flann`) | `include/opencv/`, `3rdparty/flann/`, and the `src/cxcore/` and `src/cv/` sources Welcome Park links, `license.txt`, `README` (`PROVENANCE.md`) | Welcome Park (`wp/prog/wp`) |
| openssl-1.0.1l | OpenSSL 1.0.1l (`OpenSSL_1_0_1l`, 2015-01-15) | `e_os.h`, `e_os2.h`, `include/openssl/`, non-test C sources/headers under `crypto/`, `ssl/`, and `engines/ccgost/`, `LICENSE`, `README` (`PROVENANCE.md`) | PS4 Link Gaikai Player (`vsh/app/ps4link/remoteplay/Gaikai`, `openssl.cmake`), `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |
| opus-1.1 | Opus 1.1 (`opus-1.1.tar.gz`) | `include/`, decoder and common sources/headers under `src/`, `celt/`, `silk/`, `COPYING`, `README` (`PROVENANCE.md`) | PS4 Link Gaikai Player (`vsh/app/ps4link/remoteplay/Gaikai`, `opus.cmake`) |
| pixman-0.28.2 | pixman 0.28.2 (identical to 0.28.0 on ARM) | `pixman/` common and ARM/NEON C/H/S sources, `COPYING`, `README`, `AUTHORS` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |
| protobuf-2.4.1 | Google Protocol Buffers 2.4.1 (`protobuf-2.4.1.tar.gz`) | runtime C++ sources and headers under `src/google/protobuf/`, `io/`, `stubs/`, `COPYING.txt`, `README.txt`, `CHANGES.txt` (`PROVENANCE.md`) | PS4 Link Gaikai Player (`vsh/app/ps4link/remoteplay/Gaikai`, `protobuf.cmake`) |
| rt2860-7bc30c23 | Linux staging rt2860 `cmm_wpa.c` | the file | bootimage wlanbt |
| stm32f10x-fwlib-2.0.3 | ST's STM32F10x Firmware Library V2.0.3 | the drivers motionC uses | `NGP/barkley/` (`src/STM32/EWARMv5`, with `src/STM32/Libraries/fwlib.patch`) |
| sce-cairo-1.12.2 | Sony's published cairo 1.12.2 source package (`cairo-200.zip`, LGPL 2.1 / MPL 1.1) | `src/*.c`, `src/*.h` (incl. `cairo-features.h` and backend-to-user additions), `COPYING*`, `README`, `AUTHORS` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |
| sce-dtrace-cddl-2015.01 | Sony's CDDL DTrace sources (the Vita SDK's libdtrace source package, 2015/01) | the kernel driver files and their headers | deci4p_dtracep |
| sce-libical-0.48 | Sony's published libical 0.48 source package (`libical.zip`, MPL 1.0 / LGPL 2.1) | the C library and `icalstringset` sources and headers (`PROVENANCE.md`) | libical, libicalss (`vsh/app/common/src/libical`) |
| sce-webkit-361 | Sony's published Manx WebKit 537.73 source package (`webkit-361.zip`, 3.61–3.65, plus `DerivedSources_psp2/` from `webkit-367.zip`) | `Source/{WTF,JavaScriptCore,WebCore,WebKit/manx,WebKit2/UIProcess/InspectorServer,Platform,gyp}/`, `Tools/manx/`, `DerivedSources_psp2/` (text files only; covers WebKit, `dtoa`, and PCRE/YARR) (`PROVENANCE.md`) | `SceWebKitModule` (`vsh/browsercore/psp2/SceWebKitModule`) |
| silk-1.0.8 | Skype's fixed-point SILK SDK 1.0.8, as FreeSWITCH v1.2.0 carries it | the library sources, interface headers, COPYING, readme.txt (`PROVENANCE.md`) | vnzimg (Venezia's SILK codec, with Sony's files in `firmware/application/silk`) |
| sqlite-3.6.23.1 | SQLite 3.6.23.1 amalgamation | `sqlite3.c`, `sqlite3.h` | libSceSqlite |
| sqlite-3.7.6.3 | SQLite 3.7.6.3 source archive | what configure and the amalgamation build read | sqlite |
| sqlite-3.7.14 | SQLite 3.7.14 amalgamation (`sqlite-amalgamation-3071400.zip`) | `sqlite3.c`, `sqlite3.h`, `sqlite3ext.h` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |
| squish-1.11 | Simon Brown's libsquish 1.11 | the library sources and headers (`PROVENANCE.md`) | libpaf (`squish.h` for the DXT filters, and the library itself with Sony's NEON Vec4: `vsh/paf/src/misc/image/squish`) |
| ssleay-0.9.1b | Eric Young's SSLeay 0.9.1b, retained in OpenSSL's historical repository | LHASH, STACK, ex-data, BIO core/socket/memory/formatting, buffer management, SSL state/alert diagnostics, connection access/I/O/error classification, SSL3 lifetime/buffer setup, session allocation/access, runtime callbacks, memory-control state and their headers (`PROVENANCE.md`) | libssl (with separate SSL-C adaptation patches) |
| tiff-3.9.5 | LibTIFF 3.9.5 | the library sources libpaf links, headers, COPYRIGHT, README, VERSION (`PROVENANCE.md`) | libpaf (`vsh/paf/src/misc/image/libtiff`, with Sony's patch) |
| ucdn-9812c5f | grigorig/ucdn (git `9812c5f`, 2014-07-09) | `ucdn.c`, `ucdn.h`, `unicodedata_db.h`, `README`, `LICENSE` (`PROVENANCE.md`) | the package checker (`vsh/app/game_manual/checker`) |
| usrsctp-9ad9077 | sctplab/usrsctp (git `9ad9077`) | `usrsctplib/` C sources and headers (`PROVENANCE.md`) | PS4 Link Gaikai Player (`vsh/app/ps4link/remoteplay/Gaikai`, `usrsctp.cmake`) |
| xnu-1456.1.26 | Apple's xnu (Mac OS X 10.6), FreeBSD's blist and 4.4BSD's qsort | `bsd/dev/dtrace/blist.c`, `blist.h`, `bsd/kern/qsort.c` (`PROVENANCE.md`) | deci4p_dtracep (with patches in `dtrace/bsd/`) |
| zlib-1.2.5 | zlib 1.2.5 | the library sources | post_ss_mgr (`post_ss_mgr/zlib`), libhttp, libpaf (`vsh/paf/src/misc/zlib`) |
| zlib-1.2.6 | zlib 1.2.6 | the library sources and headers, `README` (`PROVENANCE.md`) | `ScePsp2Compat` (`vsh/browsercore/psp2/ScePsp2Compat`) |

The devkit Communication Processor (`NGP/cp/`, board codename Grover) runs Linux and much open-source code; its trees
are kept together in `contrib/cp/`.

Upstream code that no module builds from yet is not vendored; it is added here when a
module first compiles from it. Search for uses with `#include` as well as CMake: gpu_es4
includes the SGX DDK's headers by relative path.
