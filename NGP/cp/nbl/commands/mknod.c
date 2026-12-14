/*
 * mknod.c - mknod: make a device (b, c), FIFO (p) or socket (s) node
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *mknod_examples[] = {
	"mknod b 3 1",
	"mknod s",
	NULL
};

int
shell_mknod(int argc, char **argv)
{
	int type, mode, ret;
	dev_t dev;

	type = argv[2][0];
	if (argc == 5 && type == 'b') {
		mode = S_IFBLK;
		dev = makedev(strtoul(argv[3], NULL, 0), strtoul(argv[4], NULL, 0));
	} else if (argc == 5 && type == 'c') {
		mode = S_IFCHR;
		dev = makedev(strtoul(argv[3], NULL, 0), strtoul(argv[4], NULL, 0));
	} else if (argc == 3 && type == 'p') {
		mode = S_IFIFO;
		dev = 0;
	} else if (argc == 3 && type == 's') {
		mode = S_IFSOCK;
		dev = 0;
	} else {
		printf("usage: mknod path [[b | c] major minor | [p | s]]\n");
		return (-1);
	}
	ret = mknod(argv[1], mode, dev);
	if (ret < 0) {
#line 66
		NBL_ERR("mknod() failed: %d : errno = %d\n", ret, errno);
		return (-1);
	}
	return (0);
}
