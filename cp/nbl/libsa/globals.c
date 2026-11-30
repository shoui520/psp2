/*
 * globals.c - the marks of the image loaded (load()'s, and the initrd's and the root file
 * system's), none until something is loaded
 */
#include <sys/param.h>
#include <lib/libsa/loadfile.h>

#include "stand.h"
#include "cmd.h"

u_long marks[MARK_ROOTFS_SIZE + 1];

void
clear_marks()
{
	int i;

	for (i = 0; i < sizeof(marks) / sizeof(marks[0]); i++)
		marks[i] = -1;
}
