/*
 * PlayStation 1 System ROM (PAL Shell 0x80038F20..0x80038F90)
 * PS-X SDK libspu SpuSetTransferMode().
 */

#include "psx_shell.h"

extern int g_spuFd;
extern int g_spuTransType;

/* 0x80038F20 */
long
SpuSetTransferMode(long mode)
{
	int val;

	switch (mode) {
	case 0:
		val = 1;
		break;
	case 1:
		val = 0;
		break;
	default:
		val = 1;
		break;
	}
	g_spuTransType = mode;
	return _spu_ioctl(g_spuFd, 33, &val);
}
