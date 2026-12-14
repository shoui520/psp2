/*
 * reset.c - reset: reset the hardware
 */
#include <sys/types.h>

#include "stand.h"
#include "cmd.h"
#include "nbl.h"

int
shell_reset(int argc, char **argv)
{
	nbl_reset();
	return (0);
}
