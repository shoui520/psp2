NetBSD 3.1 (for libsonyc)
=========================

The C library of the devkit Communication Processor's root file system, libsonyc.so, is
NetBSD's libc on Linux's system calls. Its `.ident` section lists the `$NetBSD$` revisions of
309 source files: 271 are NetBSD 3.1's (the netbsd-3 branch's revisions among them, the last of
2006-10-24), 3 are libcompat's of the same release, and 35 are newer, NetBSD-current's as of
2007-07-20 (err, warn and the exec family, glob, fts, nftw, popen, syslog, regex, the
`*_ss` printf functions, strerror, gethnamaddr, getnetnamadr, ip6opt, rthdr). The base is
NetBSD 3.1.

So far this tree holds the headers the programs built against the library read: 96 files of
`include` (with `arpa/`), `sys/sys`, `sys/netinet`, `sys/netinet6`, `sys/arch/arm/include`
(with `arm32/`), `sys/arch/evbarm/include` and `lib/libpthread` (`pthread.h`,
`pthread_types.h`), the ones the programs of /confidential include. No file of a program's
names a header's revision; the headers are taken from the release the library's sources are
from.

Upstream: the NetBSD 3.1 release, `src.tgz` (`NetBSD-3.1/source/sets/src.tgz`, sha256
6887ad61b42ee5bc8be1ce1206b1f2682b94f94ada5149406d6d20a39f5bf870, MD5
0617c8b88294f916f8c399f920d0b22e as the release's `MD5` file lists it) for `include` and `lib`,
and `syssrc.tgz` (sha256 1de6647d340f05e10a61118e445ed11d259b02988b100c7e15bd08caff7ba9c6, MD5
e9b22e7fe68e57f3e690f3b58b343146) for `sys`. Files unchanged.

Kept: those 96 headers. Left out: every other file of the release (the library's own sources
come when it is built).

Built by `cp/lib/libsonyc/Makefile`, which installs them as NetBSD's build does, with what
the library changes for Linux as a patch (`cp/lib/libsonyc/netbsd-3.1-libsonyc.patch`).

License: the BSD licenses in the files (`LICENSE`).
