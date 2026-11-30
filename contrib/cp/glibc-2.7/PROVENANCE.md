GNU C Library 2.7 (a header for NBL, a header and sources for libsonyc)
=======================================================================

The devkit Communication Processor's boot loader (NBL, stage 2 of nbl.nui) has a TFTP client,
NetBSD libsa's tftp.c, which Sony compiled against the C library header of their CE Linux
toolchain, glibc 2.7's `<arpa/tftp.h>`, and not against NetBSD's own `include/arpa/tftp.h`.
glibc's `struct tftphdr` is packed, NetBSD's is not: the original's byte loads and stores of
`th_opcode`, `th_block` and `th_code` are glibc's layout. This tree is that one header,
pristine.

Upstream: the GNU C Library's git repository (https://sourceware.org/git/glibc.git), tag
`glibc-2.7`, `inet/arpa/tftp.h` (git blob 21b0559e547a871e4851cf941b76e816b288e2f2). The same
file is in the `glibc-2.7.tar.bz2` of Sony CE Linux's glibc source package
(sony-target-dev-glibc-for-dev 2.7-05000203; sha256
4224a522ac4ee0fd89eb337e7505e280dfb05e2fe1ad44339ba8874081c0451a), whose patches do not touch
it. File unchanged.

The CP's C library, libsonyc.so, has glibc-ports 2.7's `sigaction` for ARM
(`contrib/cp/glibc-ports-2.7`), which fills the kernel's structure as glibc declares it:
`sysdeps/unix/sysv/linux/kernel_sigaction.h` of the same release (sha256
4af48ce9601f1150608e8994a249300b9ffe91112d1749f5e7bf471c8302e7f4, from the
`glibc-2.7.tar.bz2` named above), pristine here; its license is the GNU Lesser General Public
License 2.1 or later (`contrib/cp/glibc-ports-2.7/LICENSE` is glibc 2.7's `COPYING.LIB`).

libsonyc.so's `getlogin` is glibc 2.7's `sysdeps/unix/getlogin.c` (sha256
326ff23dfa231f17ab505b5c1a15caa3509577359f8f9b95d7c44e3f52e7f967, from the same
`glibc-2.7.tar.bz2`), pristine here; the library's changes to it (the plain names of the calls,
the terminal name copied before the file is opened, a return from each branch) are
`cp/lib/libsonyc/glibc-2.7-libsonyc.patch`, with which it compiles to the library's bytes.

libsonyc.so's `lckpwdf` and `ulckpwdf` are glibc 2.7's `shadow/lckpwdf.c` (sha256
57711ca670353876d57aea93aca9fc05d36df5c8c58308fc44c6e9090a172b5b, from the same
`glibc-2.7.tar.bz2`), pristine here; the library's changes to it (NetBSD's mutex, -100 as the
descriptor of no lock, the descriptor's flags set to 0, one exit, the lock file closed only
after it was opened) are in the same patch: `ulckpwdf` compiles to the library's bytes,
`lckpwdf` to the same behaviour.

libsonyc.so's `getifaddrs`, `freeifaddrs`, `if_nameindex`, `if_freenameindex`,
`if_nametoindex` and `if_indextoname` are the GNU C Library's netlink code,
`sysdeps/unix/sysv/linux/ifaddrs.c` (sha256
d215c9ebe8635324967c0527f0c1d7cea908a215294386337ca7dd23e712f6b0), `if_index.c` (sha256
a97959dc7e89d62b8ed4f3ed6bc510d16003a48ebc250476b12c14e241aff00d) and `netlinkaccess.h` (sha256
d964d0ce33fca6b97612bda746dd6d2f9d75f9b3c9417c61727c1523c8407445), from the same
`glibc-2.7.tar.bz2`, pristine here. The library has them in a much changed form, which the
same patch gives: no handle structure and no ioctl fallback, the request and list functions
beside the interface name functions, the entries and what they point to in two arrays, while
loops, ENOBUFS and -1 where glibc aborts or asserts. Which release Sony started from the
library does not say: 2.7 is taken because its other glibc files are 2.7's, though a response
is put on the list before its messages are looked at, as glibc 2.3 had it. `if_freenameindex`,
`if_nametoindex`, `if_indextoname`, `freeifaddrs`, the map of link indexes and the two netlink
functions compile to the library's bytes, `getifaddrs` and `if_nameindex` to the same
behaviour.

libsonyc.so's `host2netname` is the one of `sunrpc/netname.c` (sha256
c535a24a24cf480fa5ea9fb774755d0bc7b769687148dcf07a669a385156cbec, from the same
`glibc-2.7.tar.bz2`, pristine here), changed: the buffers are cleared, the host's and the
domain's name are taken for 64 characters, a name the system does not give ends the call, and
the system's name `OPSYS` is not static, so its length is counted when the function runs. The
file's other functions (`user2netname`, `getnetname`, `netname2user`, `netname2host`) go
through glibc's name service switch and are not in the library; the patch takes them out. The
function compiles to the library's bytes.

libsonyc.so's `rexec_af` (0x74334) is the one of `inet/rexec.c` (sha256
693623f2cb2827abbd854727b392383302e7b0c13b1471268c0da4d7d9d31712, from the same
`glibc-2.7.tar.bz2`, pristine here), changed: messages of its own through `warn()` where
glibc calls `perror()`, a host without a canonical name is gone on with, the address
`accept()` fills is an IPv4 one, `accept()` is not called again when a signal interrupts it,
the name, the password and the command go out in three writes, the port number is not set
before `getnameinfo()` gives it, and the declarations stand in another order. `rexec()` and
`rexecoptions` are not this file's in the library but NetBSD's (libcompat's `rexec.c`); the
patch takes them out. The function compiles to the library's bytes.

The C halves of the library's `sigsetjmp` and `siglongjmp` are `setjmp/sigjmp.c` (sha256
b043e9af2c9cdfefadfe07c1e72663f02088fea9cea1705cd9db11ed152c832e) and `setjmp/longjmp.c` (sha256
d8e230d33fc4e42c0d2a869cb23d521d9657a32fd0d91c9d7ab2edb8b75e7fc0), from the same
archive, pristine here; the assembly halves are glibc-ports' (`contrib/cp/glibc-ports-2.7`).
The patch gives them the library's form: the function is `siglongjmp` itself, with `longjmp`
and `_longjmp` as its weak names, no frame is unwound first, the value and the saved mask
are tested with an `if` and an `else`, and the routine that restores the registers has the
name `__longjmp_registers` (ours: the library has no name for it; the compiler takes any
`__longjmp` for a function that does not return and would not jump to it as the library
does). Both compile to the library's bytes (0x18ad0, 0x18b1c).

The three tables behind the library's `__ctype_b`, `__ctype_tolower` and `__ctype_toupper`
(0x79088, 0x79388, 0x79988: 384 entries each, the classes as 16-bit words, the two maps as
32-bit ones with -1 for EOF) are the C locale's of `locale/C-ctype.c` (sha256
0b208562e9300aac9af31b440b1c3db02d36cbe540663dae3dac65c69b141a1f), byte for byte, and the
pointers (0x8bd34, 128 entries into each) those of `ctype/ctype-info.c` (sha256
bf492b072a3ee6afc1120d325fe5d0030ed3bf77ef1cf2fac8d29f0e3e4072df), from the same archive,
pristine here. The library's character functions are NetBSD's; these are there for programs
built against glibc's old interface. The patch keeps the three tables, in the library's order
(classes, lower, upper), and the three pointers as plain symbols, and takes out the rest of
the locale's data and the wide-character pointers, which the library does not have.

Kept: `inet/arpa/tftp.h`, `sysdeps/unix/sysv/linux/kernel_sigaction.h`,
`sysdeps/unix/getlogin.c`, `shadow/lckpwdf.c`, `sysdeps/unix/sysv/linux/ifaddrs.c`,
`if_index.c` and `netlinkaccess.h`, `sunrpc/netname.c`, `inet/rexec.c`, `setjmp/sigjmp.c`,
`setjmp/longjmp.c`, `locale/C-ctype.c`, `ctype/ctype-info.c`. Left out: every other file of the release.

Built by the NBL build (`cp/nbl/Makefile`), which puts `inet` on libsa's include path, and
by `cp/lib/libsonyc/Makefile` for `sigaction`, `getlogin`, `lckpwdf`, `ifaddrs`,
`if_index`, `netname`, `rexec_af`, `sigjmp`, `longjmp`, `C-ctype` and `ctype-info`.

License: `inet/arpa/tftp.h`, the BSD license in the file (University of California);
`kernel_sigaction.h`, the LGPL as said above.

The interface functions are in the library under NetBSD's name scheme (the patch): each is
defined as `_name` with the public name weak, over `_name`, through NetBSD's `namespace.h`
and `__weak_alias`, as the library's symbol table has them (`_getifaddrs` global,
`getifaddrs` weak, and so for `freeifaddrs`, `if_nameindex`, `if_freenameindex`,
`if_nametoindex`, `if_indextoname`).

libsonydl.so's `dlerror` is glibc 2.7's `dlfcn/dlerror.c` (sha256
a50faee861d0c0c61acaec09d8b6dfb96973b02bf884155f9d6df3feb6470802, from the same
`glibc-2.7.tar.bz2`), pristine here: the per-thread result behind a key made once, the static
result when no key can be made, the destructor that frees a thread's result, the "out of
memory" text that is never freed. Sony's changes (the result without error number and object
name, libsonyc's thread functions, the error's text taken from the dynamic linker and copied,
in `_dlerror_record()` where glibc has `_dlerror_run()`) are
`cp/lib/libsonydl/glibc-2.7-libsonydl.patch`, with which it compiles to the library's bytes.
