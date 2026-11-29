#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

#define	FIOFSCK		0x4608	/* the file system's ioctl: check it */

/*
 * Check the file system of `path' ("device:filesystem:"); `flags' go to its check.
 * 0, or -1 and errno.
 */
#line 85
int
fsck(path, flags)
	const char *path;
	int flags;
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

	if ((error = ioctl(fd, FIOFSCK, (char *)&flags)) < 0) {
		NBL_ERR("%s:%s() fsck failed: %d : errno = %d\n", basename(__FILE__),
		    __func__, error, errno);
		error = -1;
	}
	close(fd);
	return (error);
}
