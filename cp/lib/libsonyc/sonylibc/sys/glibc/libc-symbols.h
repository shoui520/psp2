/*
 * libc-symbols.h: glibc's symbol macros for its sources in libsonyc, read before each of
 * them as glibc's build does, on NetBSD's <sys/cdefs.h>.
 */
#ifndef _LIBC_SYMBOLS_H
#define _LIBC_SYMBOLS_H

#include <sys/cdefs.h>

#define strong_alias(name, aliasname)	__strong_alias(aliasname, name)
#define weak_alias(name, aliasname)	__weak_alias(aliasname, name)

/* pointers are plain ones (glibc's <bp-checks.h>) */
#define __ptrvalue(pointer)	(pointer)

#endif /* _LIBC_SYMBOLS_H */
