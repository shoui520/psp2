/*
 * readdir_r(): the next entry of a directory stream, copied to the caller's.
 */

#include "namespace.h"
#include "reentrant.h"

#include <sys/types.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#ifdef __weak_alias
__weak_alias(readdir_r,_readdir_r)
#endif

int
readdir_r(DIR *dirp, struct dirent *entry, struct dirent **result)
{
	struct dirent *dp;
	int saved_errno = errno;
	size_t reclen;
	size_t maxread;
	ssize_t bytes;
	int error;

	if (dirp == NULL) {
		errno = EBADF;
		return errno;
	}
	if (fcntl(dirp->dd_fd, F_GETFL) < 0)
		return errno;

	mutex_lock(&dirp->dd_lock);

	do {
		if (dirp->dd_loc >= dirp->dd_size) {
			/* the block is used up: the next one */
			maxread = dirp->dd_len;
			bytes = getdents(dirp->dd_fd, dirp->dd_buf, maxread);
			if (bytes <= 0) {
				/* the end of the directory leaves errno as it was */
				if (bytes == 0)
					errno = saved_errno;
				else
					errno = 0;
				dp = NULL;
				break;
			}
			dirp->dd_size = (size_t)bytes;
			dirp->dd_loc = 0;
		}

		dp = (struct dirent *)(void *)&dirp->dd_buf[dirp->dd_loc];
		reclen = dp->d_reclen;
		dirp->dd_seek = dp->d_off;
		dirp->dd_loc += reclen;

		/* an entry without a file is a deleted one */
	} while (dp->d_fileno == 0);

	if (dp != NULL) {
		*result = memcpy(entry, dp, reclen);
		error = 0;
	} else {
		*result = NULL;
		error = errno;
	}

	mutex_unlock(&dirp->dd_lock);

	return error;
}
