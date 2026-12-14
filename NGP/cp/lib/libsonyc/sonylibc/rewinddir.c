/*
 * rewinddir(): a directory stream back at its first entry.
 */

#include "reentrant.h"

#include <sys/types.h>

#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

void
rewinddir(DIR *dirp)
{

	if (fcntl(dirp->dd_fd, F_GETFL) < 0)
		return;

	mutex_lock(&dirp->dd_lock);
	lseek(dirp->dd_fd, 0, SEEK_SET);
	dirp->dd_size = 0;
	dirp->dd_loc = 0;
	dirp->dd_seek = 0;
	mutex_unlock(&dirp->dd_lock);
}
