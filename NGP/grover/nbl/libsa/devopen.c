#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"

/*
 * A device's name, after the name devsw[] gives it, says which of its units, slices and
 * partitions to open. Each device's parse method reads it in one of these forms.
 */

/*
 * "(unit,part)", "(unit,slice,part)", "/unit/part" or "/unit/slice/part".
 */
int
devparse_args(name, unit, slice, part)
	const char *name;
	int *unit, *slice, *part;
{
	char buf[256];
	char *field[3];
	char *p;
	int n;

	strncpy(buf, name, sizeof(buf));
	if (buf[0] != '/' && buf[0] != '(')
		return (-1);

	field[0] = &buf[1];
	n = 1;
	for (p = &buf[1]; *p != '\0' && *p != ')' && n < 3; p++) {
		if (*p == ',' || *p == '/') {
			*p++ = '\0';
			field[n++] = p;
		}
	}
	if (n != 2 && n != 3)
		return (-1);

	for (p = field[n - 1]; *p != '\0' && *p != ')'; p++)
		;
	if (*p == ')')
		*p = '\0';

	*unit = atoi(field[0]);
	if (n == 2) {
		*slice = 0;
		*part = atoi(field[1]);
	} else {
		*slice = atoi(field[1]);
		*part = atoi(field[2]);
	}
	return (0);
}

/*
 * Nothing (unit 0), or as devparse_args() reads it.
 */
int
devparse_default(name, unit, slice, part)
	const char *name;
	int *unit, *slice, *part;
{
	if (*name == '\0') {
		*unit = *slice = *part = 0;
		return (0);
	}
	return (devparse_args(name, unit, slice, part));
}

/*
 * A disk: its letter, then its partition's number (none for 0), or as devparse_args() reads it.
 */
int
devparse_disk(name, unit, slice, part)
	const char *name;
	int *unit, *slice, *part;
{
	int disk, n;

	disk = *name - 'a';
	if (disk >= 0 && disk <= 'z' - 'a' && (name[1] == '\0' || isdigit(name[1]))) {
		*unit = disk;
		*slice = 0;
		n = strtoul(name + 1, NULL, 10);
		if (n >= 0) {
			*part = n;
			return (0);
		}
	}
	return (devparse_args(name, unit, slice, part));
}

/*
 * The devsw[] entry whose name `fname' begins with, or -1 (ENXIO) after listing the
 * configured devices.
 */
static int
devlookup(fname, len)
	const char *fname;
	int len;
{
	struct devsw *dp;
	int i;

	for (i = 0, dp = devsw; i < ndevs; i++, dp++) {
		if (dp->dv_name != NULL &&
		    strncmp(dp->dv_name, fname, strlen(dp->dv_name)) == 0)
			return (i);
	}

	for (i = 0; i < len; i++)
		printf("%c", fname[i]);
	printf(": no such device - Configured devices are:\n");
	for (i = 0, dp = devsw; i < ndevs; i++, dp++)
		if (dp->dv_name != NULL && (void *)dp->dv_open != (void *)nodev)
			printf(" %s", dp->dv_name);
	printf("\n");
	errno = ENXIO;
	return (-1);
}

/*
 * The device `fname' names, and its unit, slice and partition.
 */
int
devparse(fname, dev, unit, slice, part)
	const char *fname;
	int *dev, *unit, *slice, *part;
{
	struct devsw *dp;

	if ((*dev = devlookup(fname, strlen(fname))) >= 0) {
		dp = &devsw[*dev];
		if ((*dp->dv_parse)(fname + strlen(dp->dv_name), unit, slice, part) == 0)
			return (0);
	}
	printf("%s:%s: ENXIO (baddev)\n", __FILE__, __func__);
	return (ENXIO);
}

/*
 * Open the device `fname' names in `f'.
 */
int
devopen(f, fname)
	struct open_file *f;
	const char *fname;
{
	struct devsw *dp;
	int dev = 0, unit = 0, slice = 0, part = 0;
	int error;

	if ((error = devparse(fname, &dev, &unit, &slice, &part)) != 0)
		return (error);
	dp = &devsw[dev];
	if ((void *)dp->dv_open == (void *)nodev)
		return (ENXIO);
	f->f_dev = dp;
	f->f_devunit = unit;
	f->f_devslice = slice;
	f->f_devpart = part;
	return ((*dp->dv_open)(f, unit, slice, part));
}
