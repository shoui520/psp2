/*
 * chmod.c - chmod: change a file's mode
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *chmod_examples[] = {
	"chmod 644 path",
	NULL
};

int
shell_chmod(int argc, char **argv)
{
	int ret;

	if (argc != 3) {
		printf("usage: chmod mode path\n");
		return (-1);
	}
	ret = chmod(argv[2], strtoul(argv[1], NULL, 8));
	if (ret < 0) {
#line 45
		NBL_ERR("chmod() failed: %d : errno = %d\n", ret, errno);
		return (-1);
	}
	return (0);
}
