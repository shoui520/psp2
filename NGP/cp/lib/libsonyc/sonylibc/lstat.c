/*
 * lstat(): a file's status, a symbolic link's being its own, from the kernel's 64-bit
 * call.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <sysdep.h>

#include "sys/kernel_stat.h"

int
lstat(const char *path, struct stat *buf)
{
	struct kernel_stat64 kernel;
	int result;

	result = INLINE_SYSCALL(lstat64, 2, path, &kernel);
	if (result >= 0 && kernel_stat64_conv(&kernel, buf) < 0)
		return -1;
	return result;
}
