/*
 * pathconf(): a limit of the file system a file is on (see fpathconf()). A file system
 * that cannot say leaves its error as it is.
 */

#include <sys/types.h>

#include <errno.h>
#include <unistd.h>

#include "sys/pathconf.h"

int statfs(const char *, struct statfs *);

long
pathconf(const char *path, int name)
{
	struct statfs fs;
	int saved_errno;
	int result;

	if (path[0] == '\0') {
		errno = ENOENT;
		return -1;
	}

	result = statfs(path, &fs);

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
			}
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
