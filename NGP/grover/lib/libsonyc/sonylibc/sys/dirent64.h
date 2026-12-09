/*
 * The kernel's directory entries for the library's 64-bit calls.
 */
#ifndef _SONYLIBC_SYS_DIRENT64_H_
#define _SONYLIBC_SYS_DIRENT64_H_

#include <sys/types.h>

#include <dirent.h>

int	getdents64(int, char *, size_t);

#endif /* _SONYLIBC_SYS_DIRENT64_H_ */
