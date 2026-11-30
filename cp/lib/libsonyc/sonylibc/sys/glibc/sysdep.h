/*
 * What the GNU C Library's ARM sources (contrib/cp/glibc-ports-2.7: clone.S, mmap.S,
 * eabi/syscall.S, eabi/sigrestorer.S, aeabi_read_tp.S) take from glibc's <sysdep.h>, said
 * with the library's own macros: NetBSD's <machine/asm.h> and SYS.h.
 */
#ifndef _SYSDEP_H_
#define _SYSDEP_H_

#include "SYS.h"
#include <kernel-features.h>

#define SYS_ify(name)		__NR_ ## name
#define C_SYMBOL_NAME(name)	name
#define PLTJMP(name)		PIC_SYM(name, PLT)
#define RETINSTR(cond, reg)	bx ## cond	reg
#define DO_CALL(name, args)	SYSTRAP(name)
#define END(name)		SYSCALL_END(name)
#define PSEUDO_END(name)	SYSCALL_END(name)

/* glibc's error routine is the library's */
#define syscall_error		CERROR
#define __syscall_error		CERROR

#endif /* _SYSDEP_H_ */
