/*
 * lstat64(): a file's status, a symbolic link's being its own, with its 64-bit numbers
 * whole. The answer is copied whatever the call returned.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <sysdep.h>

#include "sys/kernel_stat.h"

int lstat64(const char *, struct stat64 *) __attribute__((__weak__));

int
lstat64(const char *path, struct stat64 *buf)
{
	struct kernel_stat64 kernel;
	int result;

	result = INLINE_SYSCALL(lstat64, 2, path, &kernel);
	kernel_stat64_copy(&kernel, buf);
	return result;
}
