/*
 * getdents(): directory entries in the library's form. The kernel's 64-bit entries are
 * read into the caller's buffer and made the library's in place, each shorter than the
 * kernel's by the halves of the file number and the offset it drops.
 */

#include <sys/types.h>

#include <dirent.h>
#include <stddef.h>
#include <string.h>
#include <sysdep.h>

/* the kernel's entry (struct linux_dirent64) */
struct kernel_dirent64 {
	u_int64_t	d_ino;
	int64_t		d_off;
	unsigned short	d_reclen;
	unsigned char	d_type;
	char		d_name[256];
};

#define KERNEL_NAME	offsetof(struct kernel_dirent64, d_name)
#define DIRENT_NAME	offsetof(struct dirent, d_name)

int
getdents(int fd, char *buf, size_t nbytes)
{
	struct kernel_dirent64 *kernel;
	struct dirent *entry;
	char *end;
	unsigned short kernel_reclen;
	size_t reclen;
	int result;

	result = INLINE_SYSCALL(getdents64, 3, fd, buf, nbytes);
	if (result < 0)
		return -1;

	end = buf + result;
	entry = (struct dirent *)buf;
	kernel = (struct kernel_dirent64 *)buf;
	while ((char *)kernel < end) {
		kernel_reclen = kernel->d_reclen;
		reclen = (kernel_reclen - KERNEL_NAME + DIRENT_NAME + 3) & ~3;
		entry->d_off = kernel->d_off;
		entry->d_fileno = kernel->d_ino;
		entry->d_reclen = reclen;
		entry->d_type = kernel->d_type;
		memmove(entry->d_name, kernel->d_name, kernel_reclen - KERNEL_NAME);
		kernel = (struct kernel_dirent64 *)((char *)kernel + kernel_reclen);
		entry = (struct dirent *)((char *)entry + reclen);
	}
	return (char *)entry - buf;
}
