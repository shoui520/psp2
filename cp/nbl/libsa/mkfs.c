#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

#define	FIOMKFS		0x4604	/* the file system's ioctl: make it */

/*
 * Make the file system `path' names ("device:filesystem:"), as `args' says (NULL: the
 * default). 0, or -1 and errno.
 */
#line 83
int
mkfs(path, args)
	const char *path;
	void *args;
{
	char name[256];
	char devname[32];
	char fsname[32];
	char *file;
	int fd, error;

	strcpy(name, path);
	fileparse(name, devname, fsname, &file);
	*file = '\0';

	if ((fd = open(name, F_READ | F_NOINFLATE)) < 0) {
		NBL_ERR("%s:%s() cannot open %s\n", basename(__FILE__), __func__, name);
		return (-1);
	}

	if ((error = ioctl(fd, FIOMKFS, (char *)args)) < 0) {
		NBL_ERR("%s:%s() mkfs failed: %d : errno = %d\n", basename(__FILE__),
		    __func__, error, errno);
		error = -1;
	}
	close(fd);
	return (error);
}
