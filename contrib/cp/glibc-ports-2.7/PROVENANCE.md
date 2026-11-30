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

Nine C sources under `sysdeps/arm/eabi` are the library's too, pristine here: the ARM EABI's
helpers (`__aeabi_assert` at 0x3ba30 to `__aeabi_memset`) and the unwinder's table search
(`__gnu_Unwind_Find_exidx`, 0x3bc6c).

| file | sha256 |
|---|---|
| `aeabi_assert.c` | 76a2cf488ebb03098d9e0acfe35fe9d6d1a7105799ab6e36217d4fd9849442f5 |
| `aeabi_errno_addr.c` | d54284f43bd5ff827edd544a58b5c4aef65233841884375022ba85b2ab004ea9 |
| `aeabi_localeconv.c` | 00ca713d59b8d30c056b61fd4fdda96214fdbdde0b32c9267b581160d696a76d |
| `aeabi_mb_cur_max.c` | e4d8a42e8fc5da05e3aaa62f32b8b70afe182de0c9794146961333d30db6176c |
| `aeabi_memclr.c` | 54b5b49ebe3e8bf833267ac4d1d1b73411f96a1b4059ac0f725096cc0ce2c6de |
| `aeabi_memcpy.c` | 92956d5b37d2948a5ea31d4ca372e88a31aff9fbd472b2d4407beabdd057be3c |
| `aeabi_memmove.c` | 117a2f07d6d340fef24c0cf034378c100465b60ebcfaf1b5b0f6578a1936eeb8 |
| `aeabi_memset.c` | 4c09ef9d041998e6154f298a798059c1e835edfaef6e9402862227ff09eedc5f |
| `find_exidx.c` | c04461ca696769b7921bd199f87fefd198847cb4dece8cab19ec8446ea99145c |

The patch gives them the library's changes: `__aeabi_assert` calls NetBSD's `__assert13`,
`__aeabi_memclr` calls `memset`, `__aeabi_MB_CUR_MAX` reads NetBSD's `<stdlib.h>` alone, and
the table search asks the run-time linker (`_sony_rtld_exidx`) and walks no program headers.
All nine build to the library's bytes, with glibc's symbol macros read first
(`cp/lib/libsonyc/sonylibc/sys/glibc/libc-symbols.h`).

`sysdeps/unix/sysv/linux/arm/sigaction.c` (sha256
ccbfcca6ce4cfc9c7454b40169a3e333c3894d891a481ce1269e640b4d40bdd8) is the library's
`sigaction` (0x3cbf8): the kernel's real-time call alone, the restorers chosen by
`SA_SIGINFO`. The patch gives it the one name `sigaction`, drops `__libc_missing_rt_sigs`
and declares the handler type NetBSD's `<signal.h>` lacks. Same behaviour as the library's
(the library stores the chosen restorer in each branch, ours once).

The library's `_setjmp` (0xb160), `setjmp` (0xb178), `sigsetjmp` (0xb180) and the routine
`siglongjmp` jumps to (0xb168) are glibc's for ARM without a coprocessor's registers,
instruction for instruction, under `sysdeps/arm` (not the EABI's, which keep the VFP and
iWMMXt registers too):

| file | sha256 |
|---|---|
| `bsd-_setjmp.S` | 4c14acda06d516619746476998e2cdd3b75238007f06f2177c18d5258329baf7 |
| `__longjmp.S` | 171394ad8da869baf5a35bd4b2ac0e8adad10dec8ec17e08f71d55fa5e6fbac9 |
| `bsd-setjmp.S` | f97e48141f33fe9b9079966f4e68dab43114abe35d5b77a80b1ded5886373d7a |
| `setjmp.S` | fab57274ecdd9676767551a4cabd5493590d685bff7992051ed834098af10843 |
| `eabi/bits/setjmp.h` | ca92b6a20d2681bb4af04f5b5b1fca9d4ad574e9dfcb560648652becd555942e |

`eabi/bits/setjmp.h` is the buffer the two that include it are built with (64 words, as the
library's `<setjmp.h>` has it). The patch gives the function that saves the registers the
name `sigsetjmp` (glibc's is `__sigsetjmp`, with `sigsetjmp` a macro), and the one that
restores them the name `__longjmp_registers`, hidden (see `contrib/cp/glibc-2.7`). All four
build to the library's bytes; the C halves are glibc's `setjmp/sigjmp.c` and `longjmp.c`.

The ARM EABI's portability constants of the library (0x79f88-0x7a00c: `__aeabi_EDOM`,
`__aeabi_JMP_BUF_SIZE`, the `LC_`, signal and `<stdio.h>` values, `__aeabi_HUGE_VAL`,
`__aeabi_NAN`, ...) and its `__aeabi_SIG_DFL`, `__aeabi_SIG_IGN` and `__aeabi_SIG_ERR`
(absolute 0, 1, -1) are those of `sysdeps/arm/eabi`:

| file | sha256 |
|---|---|
| `aeabi_lcsts.c` | be8bce45ba139a943f51c88983b15b3d6caec8899c7d70f2392a3aaa69dac286 |
| `aeabi_math.c` | 7b2190ecbe8f7ee7c1fa31b2ee5d4f743ee431b814303a9d23728d9b25489c33 |
| `aeabi_sighandlers.S` | e70d213233a6deacefd14e34f940308fcf851f2a10368f0325677cc6e7497c21 |

glibc keeps them hidden; the library exports them, which is the patch's change. Built against
the library's NetBSD headers they give the library's values (`ERANGE` 34, `EILSEQ` 84,
`MB_LEN_MAX` 32, `TMP_MAX` 308915776, a `jmp_buf` of 50 doublewords, ...); `aeabi_math.c`'s
five are written with the compiler's constants, since NetBSD's `<math.h>` names objects of
the library for them. All compare equal to the library's.

License: the GNU Lesser General Public License 2.1 or later (`LICENSE`).
