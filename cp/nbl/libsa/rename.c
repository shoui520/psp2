#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

/*
 * Rename `from' to `to': by the file system when both are on one device, else by copying the
 * file and removing `from'. 0, or -1 and errno.
 */
int
rename(from, to)
	const char *from, *to;
{
	struct open_file *f;
	char *file, *fromfile, *tofile;
	char fromdev[32], todev[32], fsname[32];
	char buf[512];
	int fd, error, in, out, n;

	fileparse(from, fromdev, fsname, &fromfile);
	fileparse(to, todev, fsname, &tofile);

	if (strncmp(fromdev, todev, sizeof(fromdev)) == 0) {
		for (fd = 0, f = files; fd < SOPEN_MAX; fd++, f++)
			if (f->f_flags == 0)
				break;
		if (fd == SOPEN_MAX) {
			errno = EMFILE;
			return (-1);
		}

		f->f_flags = F_WRITE;
		if (readyfd(f, from, &file) != 0)
			error = errno;
		else {
			if (f->f_ops != NULL && f->f_ops->rename != NULL)
				error = f->f_ops->rename(f, fromfile, tofile);
			else
				error = ENODEV;
			if ((f->f_flags & F_NODEV) == 0 && f->f_dev->dv_close != NULL)
				f->f_dev->dv_close(f);
		}
		f->f_flags = 0;

		if (error) {
			errno = error;
			error = -1;
		}
	} else if ((in = open(from, F_READ | F_NOINFLATE)) < 0)
		error = -1;
	else if ((out = open(to, F_WRITE)) < 0) {
		close(in);
		error = -1;
	} else {
		do
			n = read(in, buf, sizeof(buf));
		while (n != 0 && write(out, buf, n) >= 0);
		close(out);
		close(in);
		error = unlink(from);
	}
	return (error);
}
