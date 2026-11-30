/*
 * readdir64(): the next entry of a directory stream, with its file number and offset
 * whole.
 */

#define _LARGEFILE64_SOURCE

#include "namespace.h"
#include "reentrant.h"

#include <sys/types.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include "sys/dirent64.h"

struct dirent64 *
readdir64(DIR *dirp)
{
	struct dirent64 *dp;
	int saved_errno = errno;
	size_t reclen;
	size_t maxread;
	ssize_t bytes;

	if (dirp == NULL) {
		errno = EBADF;
		return NULL;
	}
	if (fcntl(dirp->dd_fd, F_GETFL) < 0)
		return NULL;

	mutex_lock(&dirp->dd_lock);

	do {
		if (dirp->dd_loc >= dirp->dd_size) {
			/* the block is used up: the next one */
			maxread = dirp->dd_len;
			bytes = getdents64(dirp->dd_fd, dirp->dd_buf, maxread);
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

		dp = (struct dirent64 *)(void *)&dirp->dd_buf[dirp->dd_loc];
		reclen = dp->d_reclen;
		dirp->dd_seek = dp->d_off;
		dirp->dd_loc += reclen;

		/* an entry without a file is a deleted one */
	} while (dp->d_fileno == 0);

	mutex_unlock(&dirp->dd_lock);

	return dp;
}
