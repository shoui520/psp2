#include <sys/param.h>

#include "stand.h"

/*
 * Set the times of `path', in the file system it names, to `times': 0, or -1 and errno.
 */
int
utimes(path, times)
	const char *path;
	const void *times;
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
		if (f->f_ops != NULL && f->f_ops->utimes != NULL)
			error = f->f_ops->utimes(f, file, times);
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
