/*
 * opendir(): a directory stream on Linux. The stream and the entries read into it are one
 * block, as in the GNU C library.
 */

#include "namespace.h"
#include "reentrant.h"

#include <sys/types.h>
#include <sys/stat.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __weak_alias
__weak_alias(opendir,_opendir)
#endif

/* the block read at a time where the file system names none that holds an entry */
#define DIRBLKSIZ	1024

DIR *
opendir(const char *name)
{
	DIR *dirp;
	struct stat statbuf;
	size_t allocation;
	int fd;
	int saved_errno;

	if (name[0] == '\0') {
		errno = ENOENT;
		return NULL;
	}

	fd = open(name, O_RDONLY | O_NONBLOCK | O_DIRECTORY);
	if (fd < 0)
		return NULL;

	if (fstat(fd, &statbuf) < 0) {
		close(fd);
		return NULL;
	}

	if (fcntl(fd, F_SETFD, FD_CLOEXEC) < 0) {
		saved_errno = errno;
		close(fd);
		errno = saved_errno;
		return NULL;
	}

	allocation = statbuf.st_blksize;
	if (allocation < sizeof(struct dirent))
		allocation = DIRBLKSIZ;

	dirp = calloc(1, sizeof(DIR) + allocation);
	if (dirp == NULL) {
		saved_errno = errno;
		close(fd);
		errno = saved_errno;
		return NULL;
	}

	memset(dirp, 0, sizeof(DIR));
	dirp->dd_buf = (char *)(dirp + 1);
	dirp->dd_len = allocation;
	dirp->dd_fd = fd;
	dirp->dd_loc = 0;
	dirp->dd_seek = 0;
	dirp->dd_size = 0;
	mutex_init(&dirp->dd_lock, NULL);

	return dirp;
}
