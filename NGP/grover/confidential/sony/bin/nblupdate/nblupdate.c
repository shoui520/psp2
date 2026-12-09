/*
 * nblupdate - write an NBL update image (nbl.nui) into the boot loader's flash
 *
 * The image is mapped, checked and asked about by NBL's own update.c (update()); each of its
 * regions goes to the SDM driver through /dev/nblupdate (update_ioctl()).
 *
 * Exits with 0, 1 for a wrong command line, or 2 for a failed update.
 */
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "nblupdate/nblupdate.h"
#include "nbl_user.h"
#include "update.h"

#define NBLUPDATE_DEVICE	"/dev/nblupdate"

#define NBLUPDATE_EXIT_USAGE	1
#define NBLUPDATE_EXIT_FAILED	2

static const char usage[] =
	"usage : nblupdate [OPTION] <FILE>\n"
	"  -d <dev>        : update the specified device\n"
	"  -r              : update the recovery device (device 1)\n"
	"  -n              : ask no questions\n"
	"  --ignore-target : skip target check";

/*
 * One region of the image written by the SDM driver: its result, or the device's error.
 */
int
update_ioctl(int dev, u_int type, u_long spare, const void *buf, int len)
{
	struct nblupdate_arg arg;
	int fd, ret, error;

	arg.devnum = dev;
	arg.type = type;
	arg.reserved = spare;
	arg.buf = buf;
	arg.len = len;

	fd = open(NBLUPDATE_DEVICE, O_RDWR);
#line 74
	if (fd < 0) {
		NBL_ERR("failed to open %s : %s\n", NBLUPDATE_DEVICE, strerror(errno));
		return fd;
	}

	ret = ioctl(fd, NBLUPDATE_IOC_UPDATE, &arg);

	error = close(fd);
#line 84
	if (error < 0) {
		NBL_ERR("failed to close() : %s\n", strerror(errno));
		ret = error;
	}
	return ret;
}

int
main(int argc, char **argv)
{
	struct stat st;
	const char *file, *arg;
	void *image;
	u_int dev;
	int dev_given, recovery, force, ignore_target;
	int i, fd, ret;

	if (argc < 2) {
		puts(usage);
		return 0;
	}

	file = NULL;
	dev = 0;
	dev_given = 0;
	force = 0;
	ignore_target = 0;
	recovery = 0;
	for (i = 1; i < argc; i++) {
		arg = argv[i];
		if (strcmp(arg, "-d") == 0) {
#line 134
			if (dev_given) {
				NBL_ERR("-d or -r is already specified\n");
				return NBLUPDATE_EXIT_USAGE;
			}
			i++;
			if (i >= argc) {
				NBL_ERR("device number is not specified for -d\n");
				return NBLUPDATE_EXIT_USAGE;
			}
			dev = strtoul(argv[i], NULL, 0);
			dev_given++;
		} else if (strcmp(arg, "-n") == 0) {
			force = 1;
		} else if (strcmp(arg, "-r") == 0) {
#line 153
			if (dev_given) {
				NBL_ERR("-d or -r is already specified\n");
				return NBLUPDATE_EXIT_USAGE;
			}
			/* the recovery loader is device 1, whatever the image's target */
			dev = 1;
			dev_given++;
			recovery = 1;
			ignore_target = 1;
		} else if (strcmp(arg, "--ignore-target") == 0) {
			ignore_target = 1;
		} else {
#line 169
			if (file != NULL) {
				NBL_ERR("file is already specified\n");
				return NBLUPDATE_EXIT_USAGE;
			}
			file = arg;
		}
	}

#line 179
	if (file == NULL) {
		NBL_ERR("file is not specified\n");
		return NBLUPDATE_EXIT_USAGE;
	}

	fd = open(file, O_RDONLY);
#line 187
	if (fd < 0) {
		NBL_ERR("failed to open %s : %s\n", file, strerror(errno));
		ret = NBLUPDATE_EXIT_FAILED;
	} else {
#line 193
		if (fstat(fd, &st) < 0) {
			NBL_ERR("failed to fstat() : %s\n", strerror(errno));
			ret = NBLUPDATE_EXIT_FAILED;
		} else {
			ret = 0;
			image = mmap(NULL, st.st_size, PROT_READ | PROT_WRITE, MAP_PRIVATE,
				     fd, 0);
#line 206
			if (image == MAP_FAILED) {
				NBL_ERR("failed to mmap() : %s\n", strerror(errno));
				ret = NBLUPDATE_EXIT_FAILED;
			} else {
#line 214
				if (update(dev, image, force, ignore_target, recovery, 0) < 0) {
					NBL_ERR("failed to update\n");
					ret = NBLUPDATE_EXIT_FAILED;
				}

#line 227
				if (munmap(image, st.st_size) < 0) {
					NBL_ERR("failed to munmap() : %s\n", strerror(errno));
					ret = NBLUPDATE_EXIT_FAILED;
				}
			}
		}

#line 234
		if (close(fd) < 0) {
			NBL_ERR("failed to close() : %s\n", strerror(errno));
			ret = NBLUPDATE_EXIT_FAILED;
		}
	}
	return ret;
}
