/*
 * target_update.c - the target's update images: the minor of an image's target ID
 * (update.c; its major is the CP's, UPDATE_TARGET_MAJOR) is Grover's, 3
 */
#include <sys/types.h>

#include "nbl_mach.h"

#define	TARGET_ID_MINOR	3

/* 0 when an update image of target minor `minor' is this target's, else -1 */
int
target_check_update(minor)
	int minor;
{

	if (minor == TARGET_ID_MINOR)
		return (0);
	return (-1);
}
