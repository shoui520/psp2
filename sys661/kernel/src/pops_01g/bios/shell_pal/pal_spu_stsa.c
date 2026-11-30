/*
 * PlayStation 1 System ROM (PAL Shell 0x80038F90..0x80039020)
 * PS-X SDK libspu SpuSetTransferStartAddr().
 */

#include "psx_shell.h"

extern int g_spuFd;

/* 0x80038F90 */
u_long
SpuSetTransferStartAddr(u_long addr)
{
	if (addr > 0x7f000)
		return 0;
	if (addr < 0x1000)
		return 0;
	if ((addr & 7) != 0)
		addr = (addr + 8) & ~4UL;
	_spu_ioctl(g_spuFd, 43, &addr);
	return addr;
}
