/*
 * telldir(): where a directory stream is, for seekdir().
 */

#include <sys/types.h>

#include <dirent.h>
#include <fcntl.h>

long
telldir(const DIR *dirp)
{

	if (fcntl(dirp->dd_fd, F_GETFL) < 0)
		return -1;

	return dirp->dd_seek;
}
