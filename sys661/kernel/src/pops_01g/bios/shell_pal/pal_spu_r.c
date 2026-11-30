/*
 * PlayStation 1 System ROM (PAL Shell 0x80038870..0x800388C0)
 * PS-X SDK libspu SpuSetReverb().
 */

#include "psx_shell.h"

extern int g_spuFd;
extern int g_spuRevOn;
extern int g_spuRevReserved;

/* 0x80038870 */
long
SpuSetReverb(long on_off)
{
	g_spuRevOn = on_off;
	g_spuRevReserved = on_off;
	_spu_ioctl(g_spuFd, 96, &on_off);
	return g_spuRevOn;
}
