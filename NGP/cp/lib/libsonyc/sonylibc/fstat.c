/*
 * fstat(): an open file's status, from the kernel's 64-bit call.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <sysdep.h>

#include "sys/kernel_stat.h"

int
fstat(int fd, struct stat *buf)
{
	struct kernel_stat64 kernel;
	int result;

	result = INLINE_SYSCALL(fstat64, 2, fd, &kernel);
	if (result < 0)
		return -1;
	if (kernel_stat64_conv(&kernel, buf) < 0)
		return -1;
	return result;
}
