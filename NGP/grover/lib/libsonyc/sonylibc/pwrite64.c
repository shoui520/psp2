/*
 * pwrite64(): writes at a 64-bit offset, which the kernel takes in an even pair of
 * registers.
 */

#define _LARGEFILE64_SOURCE

#include <sys/types.h>

#include <unistd.h>
#include <sysdep.h>

ssize_t pwrite64(int, const void *, size_t, off64_t) __attribute__((__weak__));

ssize_t
pwrite64(int fd, const void *buf, size_t nbytes, off64_t offset)
{

	return INLINE_SYSCALL(pwrite64, 6, fd, buf, nbytes, 0, (long)offset,
	    (long)(offset >> 32));
}
