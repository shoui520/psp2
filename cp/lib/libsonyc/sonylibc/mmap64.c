/*
 * mmap64(): maps a file from a 64-bit offset, which the kernel takes in pages.
 */

#define _LARGEFILE64_SOURCE

#include <sys/types.h>
#include <sys/mman.h>

#include <sysdep.h>

#define MMAP2_PAGE_SHIFT	12	/* the unit of mmap2()'s offset */

void *
mmap64(void *addr, size_t len, int prot, int flags, int fd, off64_t offset)
{

	if (offset & ((1 << MMAP2_PAGE_SHIFT) - 1)) {
		errno = EINVAL;
		return MAP_FAILED;
	}
	return (void *)INLINE_SYSCALL(mmap2, 6, addr, len, prot, flags, fd,
	    (long)(offset >> MMAP2_PAGE_SHIFT));
}
