FreeBSD-current, 2008-12-01 (for libsonyc)
==========================================

The allocator of the CP's C library, libsonyc.so (`malloc`, `calloc`, `realloc`, `free`,
`posix_memalign`, `malloc_usable_size`, `_malloc_prefork`, `_malloc_postfork`,
`_malloc_thread_cleanup`: 0x1babc..0x26f98, 46 KiB), is not NetBSD's but FreeBSD's jemalloc,
`lib/libc/stdlib/malloc.c` with its red-black trees (`rb.h`), ported to the library by Sony.
The library names no revision of it (the file's `__FBSDID` is not in `.ident`); the code fixes
it between two changes of FreeBSD's development tree:

* 2008-12-01 or later: `_malloc_prefork()` takes the arena locks before `arenas_lock`, in the
  loop that change brought ("Fix a lock order reversal bug that could cause deadlock during
  fork(2)"); the magazines (2008-08-27) are there.
* before 2009-09-12: `posix_memalign()` has no test for a size of 0 (FreeBSD r196861, in
  FreeBSD 8.0).

No change to the file lies between those but the one of 2009-09-10 that defines
`MALLOC_PRODUCTION` for the 8.0 branch. This tree holds the revision of 2008-12-01, pristine.

Upstream: FreeBSD's source repository (https://github.com/freebsd/freebsd-src, the git
conversion of its Subversion history), commit d7ba3e423a9a2ef65b371e1dffcdf9217b485948
(2008-12-01), `lib/libc/stdlib/malloc.c` (git blob 270d64198fcf0a083d3c0a4dc377a1245046e9e4,
sha256 dfe75ed84f9fcef275a4984ea5412cc9e6ed1f542a7e2f65f3a81a0042e5a8ea) and `rb.h` (git blob
80875b02ae866a7573937e3c743599d2751eeb8b, sha256
dbee56ff7ab3ebe86d0ec5d6925d82ab8cc6afa0a3aa26e650439769d204d577). Files unchanged.

Left out: every other file of the tree.

Built by `cp/lib/libsonyc/Makefile`, with Sony's port as a patch
(`cp/lib/libsonyc/freebsd-current-libsonyc.patch`): `MALLOC_PRODUCTION`, no `MALLOC_DSS`,
thread-local storage on ARM, the library's mutexes for FreeBSD's spin locks, Linux's
`/proc/cpuinfo` for the number of CPUs, `MADV_DONTNEED`, `errno` kept across the
`/etc/malloc.conf` lookup, no `utrace`, and `initialize_malloc()`.

License: the BSD license in the files (`LICENSE`).
