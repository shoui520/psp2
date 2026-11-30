/*
 * lseek64(): moves an open file's position, a 64-bit one. The kernel takes the offset
 * in halves and stores the new position.
 */

#define _LARGEFILE64_SOURCE

#include <sys/types.h>

#include <unistd.h>
#include <sysdep.h>

off64_t slibc_lseek64(int, off64_t, int);

__weak_alias(lseek64,slibc_lseek64)

off64_t
slibc_lseek64(int fd, off64_t offset, int whence)
{
	off64_t result = 0;

	return (off64_t)(INLINE_SYSCALL(_llseek, 5, fd, (long)(offset >> 32), (long)offset,
	    &result, whence) ?: result);
}
