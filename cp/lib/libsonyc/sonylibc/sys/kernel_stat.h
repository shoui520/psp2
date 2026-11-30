/*
 * The kernel's struct stat64 for ARM (<asm/stat.h>, whose names are the library's own
 * struct stat and struct stat64 of <sys/stat.h>, NetBSD's), and its conversion to the
 * library's struct stat, whose inode number, size and block count are 32 bits wide.
 */
#ifndef _SONYLIBC_SYS_KERNEL_STAT_H_
#define _SONYLIBC_SYS_KERNEL_STAT_H_

#include <sys/stat.h>

#include <errno.h>

struct kernel_stat64 {
	unsigned long long	st_dev;
	unsigned char		st_dev_padding[4];
	unsigned long		st_ino_short;	/* the low half; st_ino has it whole */
	unsigned int		st_mode;
	unsigned int		st_nlink;
	unsigned long		st_uid;
	unsigned long		st_gid;
	unsigned long long	st_rdev;
	unsigned char		st_rdev_padding[4];
	long long		st_size;
	unsigned long		st_blksize;
	unsigned long long	st_blocks;	/* in 512-byte units */
	unsigned long		st_atime_sec;
	unsigned long		st_atime_nsec;
	unsigned long		st_mtime_sec;
	unsigned long		st_mtime_nsec;
	unsigned long		st_ctime_sec;
	unsigned long		st_ctime_nsec;
	unsigned long long	st_ino;
};

/* Fills *buf from the kernel's answer; -1 and EOVERFLOW where a value does not fit. */
static __inline int
kernel_stat64_conv(const struct kernel_stat64 *kernel, struct stat *buf)
{

	buf->st_dev = kernel->st_dev;
	buf->st_ino = kernel->st_ino;
	if (buf->st_ino != kernel->st_ino) {
		errno = EOVERFLOW;
		return -1;
	}
	buf->st_mode = kernel->st_mode;
	buf->st_nlink = kernel->st_nlink;
	buf->st_uid = kernel->st_uid;
	buf->st_gid = kernel->st_gid;
	buf->st_rdev = kernel->st_rdev;
	buf->st_size = kernel->st_size;
	if (buf->st_size != kernel->st_size) {
		errno = EOVERFLOW;
		return -1;
	}
	buf->st_blksize = kernel->st_blksize;
	buf->st_blocks = kernel->st_blocks;
	if (buf->st_blocks != kernel->st_blocks) {
		errno = EOVERFLOW;
		return -1;
	}
	buf->st_atimespec.tv_sec = kernel->st_atime_sec;
	buf->st_atimespec.tv_nsec = kernel->st_atime_nsec;
	buf->st_mtimespec.tv_sec = kernel->st_mtime_sec;
	buf->st_mtimespec.tv_nsec = kernel->st_mtime_nsec;
	buf->st_ctimespec.tv_sec = kernel->st_ctime_sec;
	buf->st_ctimespec.tv_nsec = kernel->st_ctime_nsec;
	return 0;
}

/* Copies the kernel's answer into the library's struct stat64, which holds all of it. */
static __inline void
kernel_stat64_copy(const struct kernel_stat64 *kernel, struct stat64 *buf)
{

	buf->st_dev = kernel->st_dev;
	buf->st_ino = kernel->st_ino;
	buf->st_mode = kernel->st_mode;
	buf->st_nlink = kernel->st_nlink;
	buf->st_uid = kernel->st_uid;
	buf->st_gid = kernel->st_gid;
	buf->st_rdev = kernel->st_rdev;
	buf->st_atimespec.tv_sec = kernel->st_atime_sec;
	buf->st_atimespec.tv_nsec = kernel->st_atime_nsec;
	buf->st_mtimespec.tv_sec = kernel->st_mtime_sec;
	buf->st_mtimespec.tv_nsec = kernel->st_mtime_nsec;
	buf->st_ctimespec.tv_sec = kernel->st_ctime_sec;
	buf->st_ctimespec.tv_nsec = kernel->st_ctime_nsec;
	buf->st_size = kernel->st_size;
	buf->st_blocks = kernel->st_blocks;
	buf->st_blksize = kernel->st_blksize;
}

#endif /* _SONYLIBC_SYS_KERNEL_STAT_H_ */
