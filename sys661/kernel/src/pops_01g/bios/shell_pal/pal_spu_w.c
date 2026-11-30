/*
 * PlayStation 1 System ROM (PAL Shell 0x80038ED0..0x80038F20)
 * PS-X SDK libspu SpuWrite().
 */

#include "psx_shell.h"

extern int g_spuInTransfer;

/* 0x80038ED0 */
u_long
SpuWrite(u_char *addr, u_long size)
{
	if (size > 0x7f000)
		size = 0x7f000;
	_spu_write(addr, size);
	g_spuInTransfer = 0;
	return size;
}
