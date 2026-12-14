/*
 * version.c - version: show NBL's version
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"
#include "nbl.h"

int
shell_version(int argc, char **argv)
{
	show_version();
	return (0);
}
