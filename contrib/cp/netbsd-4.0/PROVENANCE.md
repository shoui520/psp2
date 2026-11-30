NetBSD 4.0 (for NBL)
====================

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

NetBSD 4.0 (for libsonyc's headers)
-----------------------------------

The C library of the CP's root file system, libsonyc.so, is NetBSD 4.0's libc on Linux's
system calls (its `.ident` section lists 309 `$NetBSD$` revisions, the newest of 2007-07-20).
The programs built against it read NetBSD 4.0's headers: 96 files of `include` (with `arpa/`),
`sys/sys`, `sys/netinet`, `sys/netinet6`, `sys/arch/arm/include` (with `arm32/`),
`sys/arch/evbarm/include`, `common/include/prop` and `lib/libpthread` (`pthread.h`, `pthread_types.h`), the ones the programs of /confidential
include.

Upstream: the NetBSD 4.0 release, `src.tgz` (`NetBSD-4.0/source/sets/src.tgz`, sha256
6d0f598063b0ca4fd1ae14149fa2b5d5994c243316744644b85339e522327ebb) for `include`, `common` and
`lib`, and `syssrc.tgz` (above) for `sys`. Files unchanged.

Built by `cp/lib/libsonyc/Makefile`, which installs them as NetBSD's build does, with what
the library changes for Linux as a patch (`cp/lib/libsonyc/netbsd-4.0-libsonyc.patch`).

License: the BSD licenses in the files (`LICENSE`).
