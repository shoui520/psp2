/*
 * ftruncate64(): sets an open file's length, a 64-bit one. The kernel takes the length
 * in an even pair of registers.
 */

#define _LARGEFILE64_SOURCE

#include <sys/types.h>

#include <unistd.h>
#include <sysdep.h>

int
ftruncate64(int fd, off64_t length)
{

	return INLINE_SYSCALL(ftruncate64, 4, fd, 0, (long)length, (long)(length >> 32));
}
