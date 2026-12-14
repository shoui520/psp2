/*
 * aboot.c - aboot: boot Linux, the kernel the boot configuration selects (-s), the
 * recovery kernel (-r) or the normal one
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "cmd.h"
#include "nbl.h"

int
shell_aboot(int argc, char **argv)
{

	if (argc > 1) {
		if (strcmp(argv[1], "-s") == 0)
			return (boot_select(target_info(1) == 4));
		if (strcmp(argv[1], "-r") == 0)
			return (boot_recovery());
	}
	return (boot_normal());
}
