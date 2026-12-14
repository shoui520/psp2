/*
 * mv.c - mv: move (rename) a file
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

const char *mv_examples[] = {
	"mv from to",
	NULL
};

int
shell_mv(int argc, char **argv)
{
	int ret;

	if (argc != 3) {
		printf("usage: mv from to\n");
		return (-1);
	}
	ret = rename(argv[1], argv[2]);
	if (ret < 0) {
#line 45
		NBL_ERR("rename() failed: %d : errno = %d\n", ret, errno);
		return (-1);
	}
	return (0);
}
