#include <sys/param.h>

#include "stand.h"

/*
 * Open the directory `path' ("device:filesystem:directory") for readdir(): its descriptor, or
 * -1 and errno.
 */
int
opendir(path)
	const char *path;
{
	struct open_file *f;
	char *file;
	int fd, error;

	for (fd = 0, f = files; fd < SOPEN_MAX; fd++, f++)
		if (f->f_flags == 0)
			break;
	if (fd == SOPEN_MAX) {
		errno = EMFILE;
		return (-1);
	}

	f->f_flags = F_READ;
	if (readyfd(f, path, &file) == 0) {
		if (f->f_ops != NULL && f->f_ops->opendir != NULL) {
			if ((error = f->f_ops->opendir(f, file)) == 0)
				return (fd);
		} else
			error = ENODEV;
		if ((f->f_flags & F_NODEV) == 0 && f->f_dev->dv_close != NULL)
			f->f_dev->dv_close(f);
	} else
		error = errno;
	f->f_flags = 0;
	errno = error;
	return (-1);
}
