/*
 * closedir(): the end of a directory stream.
 */

#include "namespace.h"
#include "reentrant.h"

#include <sys/types.h>

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

#ifdef __weak_alias
__weak_alias(closedir,_closedir)
#endif

int
closedir(DIR *dirp)
{
	int fd;

	if (dirp == NULL) {
		errno = EINVAL;
		return -1;
	}

	mutex_lock(&dirp->dd_lock);
	fd = dirp->dd_fd;
	mutex_unlock(&dirp->dd_lock);
	mutex_destroy(&dirp->dd_lock);

	free(dirp);

	return close(fd);
}
