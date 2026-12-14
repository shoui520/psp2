/*
 * clearenv.c - clearenv: delete every environment variable
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"

int
shell_clearenv(int argc, char **argv)
{
	int ret;

	ret = clearenv();
	if (ret < 0 && errno != 0)
		return (errno);
	return (ret);
}
