#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

#define	FIOSTATFS	0x4609	/* the file system's ioctl: its statistics */

/*
 * The statistics of the file system of `path' ("device:filesystem:"), into `buf'.
 * 0, or -1 and errno.
 */
#line 83
int
statfs(path, buf)
	const char *path;
	void *buf;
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

	if ((error = ioctl(fd, FIOSTATFS, buf)) < 0) {
		NBL_ERR("%s:%s() statfs failed: %d : errno = %d\n", basename(__FILE__),
		    __func__, error, errno);
		error = -1;
	}
	close(fd);
	return (error);
}
