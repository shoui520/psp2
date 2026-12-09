#include <sys/param.h>

#include "stand.h"

/*
 * Remove the directory `path' from the file system it names: 0, or -1 and errno.
 */
int
rmdir(path)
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

	f->f_flags = F_WRITE;
	if (readyfd(f, path, &file) != 0)
		error = errno;
	else {
		if (f->f_ops != NULL && f->f_ops->rmdir != NULL)
			error = f->f_ops->rmdir(f, file);
		else
			error = ENODEV;
		if ((f->f_flags & F_NODEV) == 0 && f->f_dev->dv_close != NULL)
			f->f_dev->dv_close(f);
	}
	f->f_flags = 0;

	if (error) {
		errno = error;
		return (-1);
	}
	return (0);
}
