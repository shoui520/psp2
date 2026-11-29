/*
 * rmdir.c - rmdir: remove a directory
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

const char *rmdir_examples[] = {
	"rmdir path",
	NULL
};

int
shell_rmdir(int argc, char **argv)
{
	int ret;

	if (argc != 2) {
		printf("usage: rmdir path\n");
		return (-1);
	}
	ret = rmdir(argv[1]);
	if (ret < 0) {
#line 44
		NBL_ERR("rmdir() failed: %d : errno = %d\n", ret, errno);
		return (-1);
	}
	return (0);
}
