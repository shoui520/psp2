/*
 * printenv.c - printenv: print the environment, or one variable of it
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"

const char *printenv_examples[] = {
	"printenv",
	NULL
};

int
shell_printenv(int argc, char **argv)
{
	int ret;

	ret = printenv(argc > 1 ? argv[1] : NULL);
	if (ret < 0 && errno != 0)
		ret = errno;
	return (ret);
}
