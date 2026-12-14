/*
 * chown.c - chown: change a file's owner and group
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *chown_examples[] = {
	"chown 1 path",
	"chown 1 0 path",
	NULL
};

int
shell_chown(int argc, char **argv)
{
	char *path;
	int group, ret;

	if (argc < 3 || argc > 4) {
		printf("usage: chown owner [group] path\n");
		return (-1);
	}
	if (argc != 3) {
		group = strtoul(argv[2], NULL, 0);
		path = argv[3];
	} else {
		group = 0;
		path = argv[2];
	}
	ret = chown(path, strtoul(argv[1], NULL, 0), group);
	if (ret < 0) {
#line 56
		NBL_ERR("chown() failed: %d : errno = %d\n", ret, errno);
		return (-1);
	}
	return (0);
}
