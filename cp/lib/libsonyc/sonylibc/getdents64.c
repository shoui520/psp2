/*
 * getdents64(): directory entries with 64-bit file numbers and offsets. The kernel's
 * entries are the library's but for their length, which the library has a multiple of
 * eight: they are made so in place.
 */

#define _LARGEFILE64_SOURCE

#include <sys/types.h>

#include <dirent.h>
#include <stddef.h>
#include <string.h>
#include <sysdep.h>

#include "sys/dirent64.h"

/* what the kernel writes */
struct kernel_dirent64 {
	u_int64_t	d_ino;
	int64_t		d_off;
	unsigned short	d_reclen;
	unsigned char	d_type;
	char		d_name[256];
};

#define DIRENT64_NAME	offsetof(struct kernel_dirent64, d_name)

int
getdents64(int fd, char *buf, size_t nbytes)
{
	struct kernel_dirent64 *kernel;
	struct dirent64 *entry;
	char *end;
	unsigned short kernel_reclen;
	size_t reclen;
	int result;

	result = INLINE_SYSCALL(getdents64, 3, fd, buf, nbytes);
	if (result < 0)
		return -1;

	end = buf + result;
	entry = (struct dirent64 *)buf;
	kernel = (struct kernel_dirent64 *)buf;
	while ((char *)kernel < end) {
		kernel_reclen = kernel->d_reclen;
		reclen = (kernel_reclen + 7) & ~7;
		entry->d_type = kernel->d_type;
		entry->d_off = kernel->d_off;
		memcpy(&entry->d_fileno, &kernel->d_ino, sizeof(entry->d_fileno));
		entry->d_reclen = reclen;
		memmove(entry->d_name, kernel->d_name, kernel_reclen - DIRENT64_NAME);
		kernel = (struct kernel_dirent64 *)((char *)kernel + kernel_reclen);
		entry = (struct dirent64 *)((char *)entry + reclen);
	}
	return (char *)entry - buf;
}
