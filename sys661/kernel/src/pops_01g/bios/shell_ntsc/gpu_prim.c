/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003D890..0x8003D920)
 * PS-X SDK libgpu primitive setters (SetShadeTex, GetClut, SetPolyF4, SetPolyF3).
 */

#include "psx_shell.h"

void
SetShadeTex(void *p, int tge)
{
	u_char *b = (u_char *)p;

	if (tge != 0)
		b[7] |= 1;
	else
		b[7] &= ~1;
}

#ifdef PAL_SHELL
__asm__(".text\n\t.balign 16");
#endif

u_short
GetClut(int x, int y)
{
	return (u_short)((y << 6) | ((x >> 4) & 0x3f));
}

#ifndef PAL_SHELL
void
SetPolyF4(POLY_F4 *p)
{
	((u_char *)p)[3] = 5;
	p->code = 0x28;
}

void
SetPolyF3(POLY_F3 *p)
{
	((u_char *)p)[3] = 4;
	p->code = 0x20;
}
#endif
