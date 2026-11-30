/*
 * fstat64(): an open file's status, with its 64-bit numbers whole. The answer is
 * copied whatever the call returned.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <sysdep.h>

#include "sys/kernel_stat.h"

int
fstat64(int fd, struct stat64 *buf)
{
	struct kernel_stat64 kernel;
	int result;

	result = INLINE_SYSCALL(fstat64, 2, fd, &kernel);
	kernel_stat64_copy(&kernel, buf);
	buf->st_flags = 0;
	buf->st_gen = 0;
	return result;
}
