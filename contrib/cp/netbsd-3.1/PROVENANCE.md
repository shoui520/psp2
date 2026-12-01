NetBSD 3.1 (for libsonyc)
=========================

The C library of the devkit Communication Processor's root file system, libsonyc.so, is
NetBSD's libc on Linux's system calls. Its `.ident` section lists the `$NetBSD$` revisions of
309 source files: 271 are NetBSD 3.1's (the netbsd-3 branch's revisions among them, the last of
2006-10-24), 3 are libcompat's of the same release, and 35 are newer: NetBSD 4.0's (the exec
family, glob, fts, nftw, popen, syslog, strerror, ip6opt, rthdr, ...) and NetBSD-current's of
2007 (err, warn, execvp, regex, the `*_ss` printf functions, gethnamaddr, getnetnamadr). The
base is NetBSD 3.1.

This tree holds what the library's build reads (`cp/lib/libsonyc/Makefile`): 343 files of
`lib/libc`, the library's sources that are this release's (303 `.c` and `.S` files, the ARM
ones of `arch/arm`; 23 of them are not in `.ident`, most carrying no revision string: the ARM
`memcpy`, `memmove`, `memset`, `bzero` and byte swaps, `fabs`, `flt_rounds`, the `rand48`
family's five, `atexit.c`, `tolower_.c`, `toupper_.c`, `_errno.c`, `wait.c`, `strrchr.c`, `ctypeio.c`, `arc4random.c`, `__sigsetops14.c`, `thread-stub.c`, all at the library's bytes, the last three with the library's changes) with the private headers they include, the system-call stubs' macros and error routine (`arch/arm/SYS.h`, `arch/arm/sys/cerror.S`, which the patch turns to Linux), the three of `lib/libcompat`
(`4.1/ftime.c`, `4.3/rexec.c`, `4.3/ruserpass.c`), and 205 headers of `include` (with
`arpa/`, `rpc/` and `rpc/rpcb_prot.x`, which rpcgen makes `rpcb_prot.h` from, `rpcsvc/`),
`sys/sys`, `sys/net`, `sys/netinet`, `sys/netinet6`, `sys/altq`, `sys/arch/arm/include` (with
`arm32/`), `sys/arch/evbarm/include` and `lib/libpthread` (`pthread.h`, `pthread_types.h`):
the ones the library's sources and the programs of /confidential include. Twelve of them
(`arpa/telnet.h`, `arpa/tftp.h`, `tzfile.h`, `net/ethertypes.h`, `net/if_ether.h`,
`netinet/icmp6.h`, `if_ether.h`, `if_inarp.h`, `in_systm.h`, `ip.h`, `ip_icmp.h`, `udp.h`)
are the ones BusyBox includes (`cp/rootfs/Makefile`), whose build also takes
`lib/libc/stdlib/strtoull.c` from here for the copy the program carries. No file of a
program's names a header's revision; the headers are taken from the release the library's
sources are from. The library's files of NetBSD 4.0 are in `contrib/cp/netbsd-4.0`, those of
NetBSD-current in `contrib/cp/netbsd-current-20070720`.

`lib/libcrypt` holds the sources of libsonycrypt.so (`cp/lib/libsonycrypt/Makefile`), which
its `.ident` names: `crypt.c` 1.22, `md5crypt.c` 1.8 and `util.c` 1.1, with `crypt.h`. Left
out: `bcrypt.c`, `blowfish.c`, `crypt-sha1.c` and `pw_gensalt.c`, which Sony's library was
built without.

`lib/libm/src` holds the sources of libsonym.so (`cp/lib/libsonym/Makefile`): 69 `.c` files
and `math_private.h`, the ones whose functions are in the library (each compiles to the
library's bytes; the library names no revision, its sources were built without
`LIBM_SCCS`). Left out: the other 99 sources of `src`, `s_lib_version.c` among them, the
`arch` and `noieee_src` folders and the manual pages.

Upstream: the NetBSD 3.1 release, `src.tgz` (`NetBSD-3.1/source/sets/src.tgz`, sha256
6887ad61b42ee5bc8be1ce1206b1f2682b94f94ada5149406d6d20a39f5bf870, MD5
0617c8b88294f916f8c399f920d0b22e as the release's `MD5` file lists it) for `include` and `lib`,
and `syssrc.tgz` (sha256 1de6647d340f05e10a61118e445ed11d259b02988b100c7e15bd08caff7ba9c6, MD5
e9b22e7fe68e57f3e690f3b58b343146) for `sys`. Files unchanged.

Also from `src.tgz`, for code the library has without a revision string in `.ident`:
`lib/libc/md/md5c.c` (MD5, at the library's bytes; nothing in the library calls it and it
exports none of it) with its header `sys/sys/md5.h` (from `syssrc.tgz`; installed as `md5.h`
too, as NetBSD's build links it), and the start code the library has itself, `___start()`:
`lib/csu/arm_elf/crt0.c` with `lib/csu/common_elf/common.c` and `common.h`, the dynamic
linker's `libexec/ld.elf_so/rtld.h` and `rtldenv.h` they include, and `elf_machdep.h` of
`sys/arch/arm/include` and `sys/arch/evbarm/include` (from `syssrc.tgz`). The patch gives the
start code the library's form: `___start()` takes the program's `main()` and the functions
that run its constructors and destructors as arguments, starts the allocator and the thread
stubs, and uses the library's `write()` and `_exit()`; `_start` itself is in the programs'
`crt1.o` (`cp/lib/libsonyc/csu/start.S`).

`include/semaphore.h` (from `src.tgz`): the header of the semaphores of Sony's thread
library, libsonypthread.so (`cp/lib/libsonypthread`); the patch gives it that library's
`sem_t` and `sem_timedwait()`.

`include/setjmp.h` with `setjmp.h` of `sys/arch/arm/include` and `sys/arch/evbarm/include`
(from `src.tgz` and `syssrc.tgz`): the library's `setjmp()` and `longjmp()` are the GNU C
Library's (`contrib/cp/glibc-ports-2.7`, `contrib/cp/glibc-2.7`), and the patch gives the
header their buffer (the registers' 64 words, whether the signal mask was saved, the mask)
and the functions their plain names, the three that jump said not to return.

The library's data that is this release's and carries no revision string in `.ident`:
`gen/infinity_ieee754.c`, `infinityf_ieee754.c` and `infinityl_dbl_ieee754.c` (`__infinity`,
`__infinityf`, `__infinityl`), `locale/_def_monetary.c`, `_def_numeric.c` and `_def_time.c`
(the C locale's tables), `thread-stub/__isthreaded.c`; all compare equal to the library's.
`gen/errno.c` is the library's `errno` itself. `string/strchr.c` builds `index.c` as `strchr`
and `strrchr.c` `rindex.c` as `strrchr`: the library has those two and neither `index`,
`rindex` nor `bcopy`; `string/bcopy.c` is here for `mempcpy`, which the library makes of it
(the Makefile's copy, changed by the patch).

What the library leaves out of files it has, the patch removes (the library's link drops
nothing: functions it neither exports nor calls are in it, `MD5Init` and `__diagassert`
among them): `net/rcmd.c`'s `ruserok`, `iruserok`, `iruserok_sa` and what only they call,
`rpc/xdr.c`'s 64-bit functions, `yp/yplib.c`'s functions but `yp_get_default_domain` (its
data stays: `_yplib_timeout`, `_yplib_rpc_timeout`, `_yplib_nerrs` are in the library's
data, unreferenced), `stdio/gets.c`'s link-time warning. The ARM assembly's functions get
their sizes (`END`, a macro the patch adds to `machine/asm.h`), as the library's symbols
have them. `lib/libpthread/pthread_types.h` has Sony's thread library's types where the
C library's own objects show them: the 44-byte mutex, and `pthread_once_t` as one word that
is zero until the routine has run (the library keeps its `once` objects in `.bss`).

Kept: those files, plus `usr.bin/yacc` (13 `.c`/`.h` files) and `usr.bin/lex` (18 files:
`.c`/`.h`, `parse.y`, `flex.skl`, `mkskel.sh`, `COPYING`) from `src.tgz`, built for the
build host by `cp/lib/libsonyc/Makefile` (with `netbsd-3.1-hosttools.patch`) to generate
`nslexer.c` and `nsparser.c` from `lib/libc/net/nslexer.l` and `nsparser.y` at the original
library's bytes. Left out: every other file of the release.

Built by `cp/lib/libsonyc/Makefile`, which installs the headers as NetBSD's build does and
compiles the sources, with what the library changes as a patch
(`cp/lib/libsonyc/netbsd-3.1-libsonyc.patch`).

libsonyld
---------

`libexec/ld.elf_so/xprintf.c` (1.17, from `src.tgz`): the CP's dynamic linker, a NetBSD 4.0
`ld.elf_so` (`contrib/cp/netbsd-4.0`), has this release's revision of the file by its `.ident`
section (NetBSD 4.0's 1.18 prints `%c` too). Unchanged; built by `cp/lib/libsonyld/Makefile`.

License: the BSD licenses in the files (`LICENSE`).
