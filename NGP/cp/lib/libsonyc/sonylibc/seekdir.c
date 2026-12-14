/*
 * seekdir(): a directory stream at the place telldir() told.
 */

#include "reentrant.h"

#include <sys/types.h>

#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

void
seekdir(DIR *dirp, long pos)
{

	if (fcntl(dirp->dd_fd, F_GETFL) < 0)
		return;

	mutex_lock(&dirp->dd_lock);
	lseek(dirp->dd_fd, pos, SEEK_SET);
	dirp->dd_size = 0;
	dirp->dd_loc = 0;
	dirp->dd_seek = pos;
	mutex_unlock(&dirp->dd_lock);
}
