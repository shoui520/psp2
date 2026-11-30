/*
 * fpathconf(): a limit of the file system an open file is on. Linux has no call for it:
 * the answers are the kernel's constants, but for the two that the
 * second extended file system widens.
 */

#include <sys/types.h>

#include <errno.h>
#include <unistd.h>

#include "sys/pathconf.h"
#include "sys/syscall.h"

long
fpathconf(int fd, int name)
{
	struct statfs fs;
	int saved_errno;
	int result;

	if (fd < 0) {
		errno = EBADF;
		return -1;
	}

	result = __syscall_fstatfs(fd, &fs);

	switch (name) {
	case _PC_LINK_MAX:
		if (result < 0) {
			if (errno == ENOSYS)
				return LINUX_LINK_MAX;
			return -1;
		}
		if (fs.f_type == EXT2_SUPER_MAGIC)
			return EXT2_LINK_MAX;
		return LINUX_LINK_MAX;

	case _PC_MAX_CANON:
		return LINUX_MAX_CANON;

	case _PC_MAX_INPUT:
		return LINUX_MAX_INPUT;

	case _PC_NAME_MAX:
		saved_errno = errno;
		if (result < 0) {
			if (errno == ENOSYS) {
				errno = saved_errno;
				return LINUX_NAME_MAX;
			} else if (errno == ENODEV)
				errno = EINVAL;
			return -1;
		}
		return LINUX_NAME_MAX;

	case _PC_PATH_MAX:
		return LINUX_PATH_MAX;

	case _PC_PIPE_BUF:
		return LINUX_PIPE_BUF;

	case _PC_CHOWN_RESTRICTED:
		return _POSIX_CHOWN_RESTRICTED;

	case _PC_NO_TRUNC:
		return _POSIX_NO_TRUNC;

	case _PC_VDISABLE:
		return LINUX_VDISABLE;

	case _PC_SYNC_IO:
		return -1;

	case _PC_FILESIZEBITS:
		if (result < 0) {
			if (errno == ENOSYS)
				return FILESIZEBITS_DEFAULT;
			return -1;
		}
		if (fs.f_type == EXT2_SUPER_MAGIC)
			return FILESIZEBITS_EXT2;
		return FILESIZEBITS_DEFAULT;

	default:
		errno = EINVAL;
		return -1;
	}
}
