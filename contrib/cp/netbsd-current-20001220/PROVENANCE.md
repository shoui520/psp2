NetBSD-current, 2000-12-20: strptime.c
======================================

The devkit Communication Processor's /bin/busybox carries its own strptime(), which is not
the one of the CP's C library (NetBSD 3.1's): its code is that of the older
`lib/libc/time/strptime.c`, revision 1.22 of 2000-12-20, which compiles to the program's
bytes.

Upstream: NetBSD's CVS (cvsweb.netbsd.org), `src/lib/libc/time/strptime.c` revision 1.22
(sha256 63a9b5894061185f7e635aa9b417beb9b7d3ba1fc60d17ae78f7296f4bf5d23c). File unchanged.

Kept: that one file.

Built by the root file system's build (`cp/rootfs/Makefile`, `busybox`) as a file of
BusyBox's libbb, with the `namespace.h` of libsonyc's build.

License: the NetBSD Foundation's four-clause BSD license (the file's first comment).
