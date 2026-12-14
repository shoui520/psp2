/*
 * rm.c - rm: remove a directory entry
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

const char *rm_examples[] = {
	"rm path",
	NULL
};

int
shell_rm(int argc, char **argv)
{
	int ret;

	if (argc != 2) {
		printf("usage: unlink path\n");
		return (-1);
	}
	ret = unlink(argv[1]);
	if (ret < 0) {
#line 45
		NBL_ERR("unlink() failed: %d : errno = %d\n", ret, errno);
		return (-1);
	}
	return (0);
}
