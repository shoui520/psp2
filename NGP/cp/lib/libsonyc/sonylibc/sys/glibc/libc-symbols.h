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
#define attribute_hidden	__attribute__ ((visibility ("hidden")))

/* glibc's own sources see all of its declarations */
#define _GNU_SOURCE	1

/* glibc's <errno.h> has this for its own sources */
#define __set_errno(value)	(errno = (value))

#endif /* _LIBC_SYMBOLS_H */
