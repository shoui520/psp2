/*
 * setenv.c - setenv: set an environment variable, or print the environment
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

int
shell_setenv(int argc, char **argv)
{
	int ret;

	if (argc == 1)
		ret = printenv(NULL);
	else if (argc == 2)
		ret = setenv(argv[1], NULL, 0);
	else
		ret = setenv(argv[1], argv[2], strlen(argv[2]) + 1);
	if (ret < 0 && errno != 0)
		ret = errno;
	return (ret);
}
