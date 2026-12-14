#include <sys/param.h>

#include "stand.h"

/*
 * The next entry of the directory `fd' (from opendir()): its name in `name' and its stat in
 * `sb'. 0, or -1 at the end or on an error.
 */
int
readdir(fd, name, sb)
	int fd;
	char *name;
	struct stat *sb;
{
	struct open_file *f = &files[fd];

	if ((unsigned)fd >= SOPEN_MAX || !(f->f_flags & F_READ)) {
		errno = EBADF;
		return (-1);
	}
	if (f->f_ops->readdir == NULL) {
		errno = ENODEV;
		return (-1);
	}
	if (f->f_ops->readdir(f, name, sb) != 0)
		return (-1);
	return (0);
}
