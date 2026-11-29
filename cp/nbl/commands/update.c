/*
 * update.c - update: update NBL from an update image in memory or in a file
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "nbl_mach.h"
#include "update.h"

#define	READ_FILE_BUFSIZE	512	/* the bytes read at a time */

/* read the file `path' to `buf' */
static int
read_file(const char *path, char *buf)
{
	int fd, n;

	fd = open(path, 0);
	if (fd < 0) {
#line 35
		NBL_ERR("cannot open %s\n", path);
		return (-1);
	}
	for (;;) {
		n = read(fd, buf, READ_FILE_BUFSIZE);
		buf += n;
		if (n == 0)
			break;
		if (n < 0) {
#line 44
			NBL_ERR("cannot load %s\n", path);
			close(fd);
			return (-1);
		}
	}
	close(fd);
	return (0);
}

int
shell_update(int argc, char **argv)
{
	struct update_header *hdr;
	char *buf;
	int dev, recovery, force, ignore_target, specified, i;

	hdr = NULL;
	ignore_target = 0;
	specified = 0;
	dev = 0;
	recovery = 0;
	force = 0;
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-b") == 0) {
			if (++i >= argc) {
#line 92
				NBL_ERR("invalid argument -b\n");
				return (-1);
			}
			hdr = (struct update_header *)strtoul(argv[i], NULL, 0);
			specified = 1;
		} else if (strcmp(argv[i], "-f") == 0) {
			if (++i >= argc) {
#line 108
				NBL_ERR("invalid argument -f\n");
				return (-1);
			}
			buf = (char *)nbl_mach.ram_start;
			if (read_file(argv[i], buf) < 0)
				return (-1);
			hdr = (struct update_header *)buf;
			specified = 1;
		} else if (strcmp(argv[i], "-r") == 0) {
			ignore_target = 1;
			dev = 1;
			recovery = 1;
		} else if (strcmp(argv[i], "-n") == 0) {
			force = 1;
		} else if (strcmp(argv[i], "--ignore-target") == 0) {
			ignore_target = 1;
		} else if (strcmp(argv[i], "-d") == 0) {
			if (i + 1 < argc)
				dev = strtoul(argv[++i], NULL, 0);
		}
	}
	if (!specified) {
#line 132
		NBL_ERR("file or memory address is not specified\n");
		return (-1);
	}
	return (update(dev, hdr, force, ignore_target, recovery, 0));
}
