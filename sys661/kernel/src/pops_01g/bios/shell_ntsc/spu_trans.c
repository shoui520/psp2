/*
 * PlayStation 1 System ROM (NTSC Shell 0x800392C0..0x80039430)
 * PS-X SDK libspu transfer mode, address, write, and reverb enable wrappers.
 */

#include "psx_shell.h"

extern int g_spuFd;
extern int g_spuTransType;
extern int g_spuInTransfer;
extern int g_spuRevOn;
extern int g_spuRevReserved;

/* 0x800392C0 */
long
SpuSetTransferMode(long mode)
{
	int val = (mode != 1);

	g_spuTransType = mode;
	return _spu_ioctl(g_spuFd, 33, &val);
}

/* 0x80039320 */
u_long
SpuSetTransferStartAddr(u_long addr)
{
	u_long a = addr;

	if (addr > 0x7f000 || addr < 0x1000)
		return 0;
	if ((addr & 7) != 0)
		a = (addr + 8) & ~4UL;
	_spu_ioctl(g_spuFd, 43, &a);
	return a;
}

/* 0x80039390 */
u_long
SpuWrite(u_char *addr, u_long size)
{
	if (size > 0x7f000)
		size = 0x7f000;
	_spu_write(addr, size);
	g_spuInTransfer = 0;
	return size;
}

/* 0x800393E0 */
long
SpuSetReverb(long on_off)
{
	long v = on_off;

	g_spuRevOn = on_off;
	g_spuRevReserved = on_off;
	_spu_ioctl(g_spuFd, 96, &v);
	return g_spuRevOn;
}
