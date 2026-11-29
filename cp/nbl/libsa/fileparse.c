#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

/*
 * Split "device:filesystem:file" (or "filesystem:file", or "file") into its parts; the
 * number of colons in `path'.
 */
int
fileparse(path, devname, fsname, file)
	const char *path;
	char *devname, *fsname;
	char **file;
{
	const char *p;
	int colons, n;
	char c;

	colons = 0;
	for (p = path; (c = *p) != '\0'; p++)
		if (c == ':')
			colons++;

	if (colons > 1) {
		while ((c = *path++) != ':')
			*devname++ = c;
		n = colons - 1;
	} else
		n = colons;
	*devname = '\0';

	if (n > 0)
		while ((c = *path++) != ':')
			*fsname++ = c;
	*fsname = '\0';

	*file = (char *)path;
	return (colons);
}

/*
 * Open the device `path' names in `f', with its file system; `file' is the rest of the
 * name. 0, or -1 and errno.
 */
int
readyfd(f, path, file)
	struct open_file *f;
	const char *path;
	char **file;
{
	char devname[32];
	char fsname[32];
	int error, i;

	fileparse(path, devname, fsname, file);
	f->f_dev = NULL;
	f->f_ops = NULL;
	f->f_offset = 0;

	if ((error = devopen(f, devname)) != 0) {
		errno = error;
		return (-1);
	}
	if ((f->f_flags & F_NODEV) == 0 && f->f_dev == NULL) {
		errno = EINVAL;
		return (-1);
	}
	if (fsname[0] == '\0')
		return (0);

	for (i = 0; i < nfsys; i++)
		if (strcmp(fsname, file_system[i].fs_name) == 0)
			break;
	if (i == nfsys) {
		printf("%s:%s: Cannot find file system '%s'\n", basename(__FILE__), __func__,
		    fsname);
		if ((f->f_flags & F_NODEV) == 0 && f->f_dev->dv_close != NULL)
			f->f_dev->dv_close(f);
		errno = ENOENT;
		return (-1);
	}
	f->f_ops = &file_system[i];
	return (0);
}
