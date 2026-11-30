/*
 * stat64(): a file's status, with its 64-bit numbers whole. The answer is
 * copied whatever the call returned.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <sysdep.h>

#include "sys/kernel_stat.h"

int
stat64(const char *path, struct stat64 *buf)
{
	struct kernel_stat64 kernel;
	int result;

	result = INLINE_SYSCALL(stat64, 2, path, &kernel);
	kernel_stat64_copy(&kernel, buf);
	return result;
}
