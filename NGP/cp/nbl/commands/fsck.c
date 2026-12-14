/*
 * fsck.c - fsck: check a file system (-r: and repair it)
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *fsck_examples[] = {
	"fsck ata(0,0,1):uvfat:/",
	NULL
};

int
shell_fsck(int argc, char **argv)
{
	char *path;
	int repair;

	if (argc < 2 || argc > 3) {
		printf("usage: fsck [-r] <path>\n");
		return (-1);
	}
	if (argc == 3 && strcmp(argv[1], "-r") == 0) {
		path = argv[2];
		repair = 1;
	} else {
		path = argv[1];
		repair = 0;
	}
	return (fsck(path, repair));
}
