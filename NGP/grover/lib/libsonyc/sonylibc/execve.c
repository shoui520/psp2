/*
 * execve(): a new program image. The other threads of the process are ended first.
 */

#include <sys/types.h>

#include <unistd.h>
#include <sysdep.h>

#include "sys/cancel.h"

int
execve(const char *path, char *const argv[], char *const envp[])
{

	__libc_thr_terminate_other_threads_np();
	return INLINE_SYSCALL(execve, 3, path, argv, envp);
}
