/*
 * glibc's <sysdep.h> for the library. What the GNU C Library's ARM assembly sources
 * (contrib/cp/glibc-ports-2.7: clone.S, mmap.S, eabi/syscall.S, eabi/sigrestorer.S,
 * aeabi_read_tp.S, the setjmp family) take from it is said with the library's own macros,
 * NetBSD's <machine/asm.h> and SYS.h.
 */
#ifndef _SYSDEP_H_
#define _SYSDEP_H_

#ifdef __ASSEMBLER__

#include "SYS.h"
#include <kernel-features.h>

#define SYS_ify(name)		__NR_ ## name
#define C_SYMBOL_NAME(name)	name
#define PLTJMP(name)		PIC_SYM(name, PLT)
#define RETINSTR(cond, reg)	bx ## cond	reg
#define LOADREGS(cond, base, reglist...)	ldm ## cond	base, reglist
#define DO_CALL(name, args)	SYSTRAP(name)
#undef END			/* NetBSD's <machine/asm.h> has one of its own */
#define END(name)		SYSCALL_END(name)
#define PSEUDO_END(name)	SYSCALL_END(name)

/* glibc's error routine is the library's */
#define syscall_error		CERROR
#define __syscall_error		CERROR

#else /* !__ASSEMBLER__ */

/*
 * For C, glibc's own macros (INLINE_SYSCALL and INTERNAL_SYSCALL: the call made in line,
 * its number in the register the EABI names), with the library's errno.
 */
#include <asm/unistd.h>
#include <errno.h>

#define __set_errno(value)	(errno = (value))

#include <arm/eabi/sysdep.h>

/*
 * The library's wrapper around a call differs from glibc's in one thing: the compiler is
 * not told that errors are unlikely.
 */
#undef INLINE_SYSCALL
#define INLINE_SYSCALL(name, nr, args...)				\
	({ unsigned int _sys_result = INTERNAL_SYSCALL(name, , nr, args);	\
	   if (INTERNAL_SYSCALL_ERROR_P(_sys_result, )) {		\
		__set_errno(INTERNAL_SYSCALL_ERRNO(_sys_result, ));	\
		_sys_result = (unsigned int)-1;				\
	   }								\
	   (int)_sys_result; })

#endif /* __ASSEMBLER__ */

#endif /* _SYSDEP_H_ */
