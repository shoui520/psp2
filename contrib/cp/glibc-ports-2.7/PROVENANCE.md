GNU C Library ports 2.7 (for libsonyc)
======================================

The CP's C library, libsonyc.so, makes its system calls by stubs of its own (NetBSD's SYS.h
turned to Linux). Five pieces between them are not such stubs but the GNU C Library's ARM
code, instruction for instruction: `clone` (0xccb0), `mmap` by `mmap2` (0xcd08), the two
signal restorers with their unwind entries for the signal frames of Linux 2.6.18 (0xcd50),
`syscall` (0xcd68) and `__aeabi_read_tp` (0xd088). The library names no release; glibc 2.7 is
the C library of the Sony CE Linux toolchain the CP's programs were built with, and its
restorers are the first with those frames' unwind entries (glibc-ports 2.6.1 has them too;
2.5 has the frames of before 2.6.18 only). This tree holds those five files and the two headers
of glibc's system call in line, pristine.

Upstream: `glibc-ports-2.7.tar.bz2` (sha256
3e481996259af87c3581da23481970a27de679e3c87cfa9a5a59751cd20c7b44), as in Sony CE Linux's
glibc source package (sony-target-dev-glibc-for-dev 2.7-05000203), whose patches do not touch
these files; the same archive is https://ftp.gnu.org/gnu/glibc/glibc-ports-2.7.tar.bz2.
Files unchanged, under `sysdeps/unix/sysv/linux/arm`:

| file | sha256 |
|---|---|
| `clone.S` | 8e235394808603f9e4b08c5fc76407a0701a1195450ef44294187a69f62f1f81 |
| `mmap.S` | 52933ab194184c535495bca92d99580be4755cc394bc68b81574f115fd01ec79 |
| `aeabi_read_tp.S` | 7421769ae12f38c79d25dbc2970909d7e6a7b97ffc44fd3d5cd59630ad6e89f2 |
| `eabi/syscall.S` | 9ee47258d8af78bba8f03d04813407903e9509c425a83b05c4dedb0dfd18cc3b |
| `eabi/sigrestorer.S` | e03a1ad978bef15ed43dfa0a08c7e8fee706021eba46f1db9e1c98166af258f7 |
| `sysdep.h` | 8887811d1eabb565eb710a4eb390b424be833162c37d56535e4aab71b5918008 |
| `eabi/sysdep.h` | a40e72ca19aeed879128e2ce6f907139e91ec87ca8851b36964d56920e9ef12d |

`LICENSE` is `COPYING.LIB` of `glibc-2.7.tar.bz2` in the same package (the ports archive
carries no copy of the license its files name).

Left out: every other file of the release.

Built by `cp/lib/libsonyc/Makefile`, with the library's macros standing in for glibc's
`<sysdep.h>` (`cp/lib/libsonyc/sonylibc/sys/glibc`) and what the library changes as a patch
(`cp/lib/libsonyc/glibc-ports-2.7-libsonyc.patch`): `clone` under that name only, returning
to the parent with a conditional `bx`; `mmap` as a weak symbol without a size; the restorer
for `rt_sigreturn` before the one for `sigreturn`, both hidden; `__aeabi_read_tp` exported.
All five build to the library's bytes.

The two `sysdep.h` files give the library's own C sources (`cp/lib/libsonyc/sonylibc`)
glibc's system call in line, `INTERNAL_SYSCALL` with the number in r7: the library's
wrappers written in C (`ioctl`, `brk`, `mknod`, `prctl`, ...) have that code. They are read
unchanged, through the library's `<sysdep.h>`.

License: the GNU Lesser General Public License 2.1 or later (`LICENSE`).
