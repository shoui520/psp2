/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003E7D0..0x8003E7F0)
 * PS-X SDK libetc SetVideoMode / GetVideoMode.
 */

#include "psx_shell.h"

static long g_videoMode = 0;

long
SetVideoMode(long mode)
{
	long old = g_videoMode;

	g_videoMode = mode;
	return old;
}

long
GetVideoMode(void)
{
	return g_videoMode;
}
