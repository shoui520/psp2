#include "stand.h"

/*
 * Close a directory opened by opendir(): its file system's closedir, then the device.
 */
int
closedir(fd)
	int fd;
{
	struct open_file *f = &files[fd];
	int err1, err2;

	if ((unsigned)fd >= SOPEN_MAX || !(f->f_flags & F_READ)) {
		errno = EBADF;
		return (-1);
	}
	if (f->f_ops->closedir == NULL) {
		errno = ENODEV;
		return (-1);
	}
	err1 = f->f_ops->closedir(f);
	if (!(f->f_flags & F_NODEV) && f->f_dev->dv_close != NULL)
		err2 = f->f_dev->dv_close(f);
	else
		err2 = 0;
	f->f_flags = 0;
	if (err1) {
		errno = err1;
		return (-1);
	}
	if (err2) {
		errno = err2;
		return (-1);
	}
	return (0);
}
