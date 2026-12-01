NetBSD 4.0 (for NBL and libsonyc)
=================================

NBL's ARM cache and TLB code: three of NetBSD's `sys/arch/arm/arm` files linked whole into
stage 2, after the exception reports and before the cache setup that fills their variables:
`cpufunc_asm.S` (1.13: the CP15 reads and writes, `cpufunc_control`, `get_pc_str_offset`),
`cpufunc_asm_arm11.S` (1.2: the ARM1136's TTB and TLB calls, each with its write-buffer drain)
and `cpufunc_asm_armv5.S` (1.2.24.1: the cache calls by address and by set/way, and their
`armv5_dcache_*` variables). NBL's libraries are an older NetBSD's
(`contrib/cp/netbsd-current-20021111`); these files are not in it. Their revisions are NetBSD
4.0's: `cpufunc_asm_armv5.S` has `armv5_setttb` (added to the netbsd-4 branch on 2007-02-21,
1.2.24.1), `cpufunc_asm.S` is from before the 2008 ARMv6 merge (1.14), and `cpufunc_asm_arm11.S`
from before 2007-09-15 (1.3).

Upstream: the NetBSD 4.0 release, `syssrc.tgz` (`NetBSD-4.0/source/sets/syssrc.tgz`, sha256
081ac59f10f6ba5f6aad48733b01e0228faacd48c285a26deafccd0937d5b53d). Files unchanged.

Kept: those three files and the headers they read when built for NBL (without `_KERNEL`):
`sys/arch/arm/include/asm.h` and `cpu.h`, `sys/arch/evbarm/include/asm.h` and `cpu.h` (the
build's `machine`). Left out: every other file of the release.

Built by the NBL build (`cp/nbl/Makefile`) for the ARM1136 (`-mcpu=arm1136j-s`, so that
`asm.h`'s `RET` is `bx lr` as in stage 2): each file then assembles to the original's bytes.

libsonyc
--------

The CP's C library, libsonyc.so (NetBSD 3.1's libc on Linux's system calls,
`contrib/cp/netbsd-3.1`), has some sources of later revisions; 18 of them are this release's
by the revisions its `.ident` section lists: `gen/_vwarnx.c`, `_warnx.c`, `errlist.c`,
`execl.c`, `execle.c`, `execlp.c`, `execv.c`, `fts.c`, `glob.c`, `nftw.c`, `popen.c`,
`syslog.c`, `net/ip6opt.c`, `rthdr.c`, `stdio/perror.c`, `stdlib/unsetenv.c`,
`string/strerror.c` and `strerror_r.c` (of `lib/libc`), with the private headers they read
from their own release (`include/namespace.h`, `include/extern.h`, `stdlib/local.h`): 21
files. Its floating point conversions are this release's too, David Gay's gdtoa
(`lib/libc/gdtoa`: `strtod.c`, `dtoa.c`, `dmisc.c`, `gethex.c`, `gmisc.c`, `hd_init.c`,
`hexnan.c`, `misc.c`, `smisc.c`, `strtodg.c`, `strtord.c`, `sum.c`, `ulp.c`, `gdtoa_locks.c`,
with `gdtoa.h`, `gdtoaimp.h` and the ARM's `arch/arm/gdtoa/arith.h` and `gd_qnan.h`): 18 files,
no revision of theirs in `.ident` (the files have no RCS string), every function of them the
library has at the library's bytes. The release's other gdtoa files (`gdtoa.c`, `ldtoa.c`,
`hdtoa.c`, `strtof.c`, ...) are not in the library.

Upstream: the same release's `src.tgz` (`NetBSD-4.0/source/sets/src.tgz`, sha256
6d0f598063b0ca4fd1ae14149fa2b5d5994c243316744644b85339e522327ebb). Files unchanged.

`fts.c`, `glob.c`, `nftw.c` and `syslog.c` need this release's `include/fts.h`, `ftw.h`,
`glob.h` and `sys/sys/syslog.h`, which the library's build installs over NetBSD 3.1's: 4 more
files. `fts.c` and `nftw.c` are compiled twice, the second time for `struct stat64`
(`cp/lib/libsonyc/sonylibc/fts64.c`, `nftw64.c`).

The library's sources of NetBSD-current (`contrib/cp/netbsd-current-20070720`) read this
release's private headers before NetBSD 3.1's: regex's `regex2.h`, `utils.h`, `cclass.h` and
`cname.h`, stdio's `local.h`, `fileext.h` and `wcio.h`; and `gethnamaddr.c` and
`getnetnamadr.c` its `include/nsswitch.h`, installed like the four above: 8 more files.

Built by `cp/lib/libsonyc/Makefile`, with Sony's changes as a patch
(`cp/lib/libsonyc/netbsd-4.0-libsonyc.patch`).

libsonyld
---------

The CP's dynamic linker, /lib/sonyld.so (soname libsonyld.so), is NetBSD's `ld.elf_so`. Its
`.ident` section lists the revisions of its files; ten are this release's: `debug.c` 1.6,
`headers.c` 1.20, `load.c` 1.31, `map_object.c` 1.34, `paths.c` 1.33, `reloc.c` 1.95, `rtld.c`
1.111.2.1, `search.c` 1.21 (of `libexec/ld.elf_so`, from `src.tgz`), and without a revision
string in `.ident` the ARM's `arch/arm/mdreloc.c` and `arch/arm/rtld_start.S`, with the
headers they read, `rtld.h`, `rtldenv.h` and `debug.h`: 13 files, unchanged. `xprintf.c` is
NetBSD 3.1's (`contrib/cp/netbsd-3.1`), `symbol.c` NetBSD-current's
(`contrib/cp/netbsd-current-20070720`) and `xmalloc.c` the matt-armv6 branch's
(`contrib/cp/netbsd-matt-armv6-20071106`). Left out: the other machines' folders, the
linker's Makefile, `sysident.h` (the original has no note sections) and its manual page.

Built by `cp/lib/libsonyld/Makefile`, with Sony's changes as a patch
(`cp/lib/libsonyld/netbsd-4.0-libsonyld.patch`).

License: the BSD licenses in the files (`LICENSE`).
