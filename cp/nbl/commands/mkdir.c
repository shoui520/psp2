/*
 * mkdir.c - mkdir: make a directory (-p: and the missing directories above it)
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *mkdir_examples[] = {
	"mkdir path",
	NULL
};

int
shell_mkdir(int argc, char **argv)
{
	char *path, *name, *slash, *next;
	int pflag, ret, dirfd;

	pflag = 0;
	if (argc == 3 && strcmp(argv[1], "-p") == 0) {
		pflag = 1;
		path = argv[2];
	} else if (argc == 2)
		path = argv[1];
	else {
		printf("usage: mkdir [-p] <path>\n");
		return (-1);
	}
	if (pflag == 0 || (slash = strchr(path, '/')) == NULL) {
		ret = mkdir(path, 0755);
		if (ret < 0) {
#line 73
			NBL_ERR("mkdir() failed: %d : errno = %d\n", ret, errno);
			return (-1);
		}
		return (0);
	}

	/* each directory from the first below the root on, up to the last */
	name = slash + 1;
	do {
		slash = strchr(name, '/');
		next = NULL;
		if (slash != NULL) {
			for (next = slash + 1; *next == '/'; next++)
				;
			if (*next == '\0')
				next = NULL;
			*slash = '\0';
		}
		dirfd = opendir(path);
		if (dirfd != -1)
			closedir(dirfd);
		else {
			/* the last one, written with its trailing slashes */
			if (slash != NULL && next == NULL)
				*slash = '/';
			ret = mkdir(path, 0755);
			if (ret < 0) {
#line 110
				NBL_ERR("mkdir() failed: %d : errno = %d\n", ret, errno);
				return (-1);
			}
		}
		if (slash == NULL)
			break;
		*slash = '/';
		name = next;
	} while (name != NULL);
	return (0);
}
