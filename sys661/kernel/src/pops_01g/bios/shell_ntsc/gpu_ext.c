/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003D570..0x8003D6F0)
 * PS-X SDK libgpu environment defaults and primitive helpers.
 */

#include "psx_shell.h"

extern long GetVideoMode(void);

DRAWENV *
SetDefDrawEnv(DRAWENV *env, int x, int y, int w, int h)
{
	int mode = GetVideoMode();

	env->clip.x = x;
	env->clip.y = y;
	env->clip.w = w;
	env->clip.h = h;
	env->tw.x = 0;
	env->tw.y = 0;
	env->tw.w = 0;
	env->tw.h = 0;
#ifdef PAL_SHELL
	env->r0 = 0;
	env->g0 = 0;
	env->b0 = 0;
	env->dtd = 1;
	env->dfe = (mode != 0) ? (h <= 288) : (h <= 256);
	env->ofs[0] = x;
	env->ofs[1] = y;
	env->tpage = 0x0a;
	env->isbg = 0;
#else
	env->dtd = 1;
	env->r0 = 0;
	env->g0 = 0;
	env->b0 = 0;
	env->dfe = (mode != 0) ? (h <= 288) : (h <= 256);
	env->ofs[0] = x;
	env->ofs[1] = y;
	env->isbg = 0;
	env->tpage = 0x0a;
#endif
	return env;
}

#ifdef PAL_SHELL
__asm__(".text\n\t.balign 16");
#endif

DISPENV *
SetDefDispEnv(DISPENV *env, int x, int y, int w, int h)
{
	env->disp.x = x;
	env->disp.y = y;
	env->disp.w = w;
	env->disp.h = h;
	env->screen.x = 0;
	env->screen.y = 0;
	env->screen.w = 0;
	env->screen.h = 0;
	env->isrgb24 = 0;
	env->isinter = 0;
	env->pad1 = 0;
	env->pad0 = 0;
	return env;
}

#ifdef PAL_SHELL
__asm__(".text\n\t.balign 16");

void
AddPrim(void *ot, void *p)
{
	typedef struct {
		unsigned addr : 24;
		unsigned len : 8;
	} P_TAG;

	((P_TAG *)p)->addr = ((P_TAG *)ot)->addr;
	((P_TAG *)ot)->addr = (u_long)p;
}

__asm__(".text\n\t.balign 16");

void
SetPolyF4(POLY_F4 *p)
{
	((u_char *)p)[3] = 5;
	p->code = 0x28;
}

__asm__(".text\n\t.balign 16");

void
SetPolyF3(POLY_F3 *p)
{
	((u_char *)p)[3] = 4;
	p->code = 0x20;
}

__asm__(".text\n\t.balign 16");

u_short
GetTPage(int tp, int abr, int x, int y)
{
	return ((tp & 3) << 7) | ((abr & 3) << 5) | ((y & 0x100) >> 4) |
	       ((x & 0x3ff) >> 6) | ((y & 0x200) << 2);
}
#else
u_short
GetTPage(int tp, int abr, int x, int y)
{
	return ((tp & 3) << 7) | ((abr & 3) << 5) | ((y & 0x100) >> 4) |
	       ((x & 0x3ff) >> 6) | ((y & 0x200) << 2);
}

void
AddPrim(void *ot, void *p)
{
	typedef struct {
		unsigned addr : 24;
		unsigned len : 8;
	} P_TAG;

	((P_TAG *)p)->addr = ((P_TAG *)ot)->addr;
	((P_TAG *)ot)->addr = (u_long)p;
}
#endif
