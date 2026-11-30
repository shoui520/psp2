/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003D6F0..0x8003D890)
 * PS-X SDK libgpu TIM image parser (OpenTIM / ReadTIM).
 */

#include "psx_shell.h"

extern int GetGraphDebug(void);
extern int printf(const char *fmt, ...);

static u_long *g_timPtr;

static int set_tim_info(u_long *addr, TIM_IMAGE *tim);

int
OpenTIM(u_long *addr)
{
	g_timPtr = addr;
	return 0;
}

TIM_IMAGE *
ReadTIM(TIM_IMAGE *tim)
{
	int words;

	words = set_tim_info(g_timPtr, tim);
	if (words == -1)
		return 0;
	g_timPtr += words;
	return tim;
}

static int
set_tim_info(u_long *addr, TIM_IMAGE *tim)
{
	u_long id;
#ifndef PAL_SHELL
	u_long *p;
#endif
	int clen;
	int plen;

#ifdef PAL_SHELL
	id = *addr++;
	if (id != 0x10)
		return -1;

	tim->mode = *addr++;
	if (GetGraphDebug() == 2)
		printf("id  =%08x\n", id);
	if (GetGraphDebug() == 2)
		printf("mode=%08x\n", tim->mode);
	if (GetGraphDebug() == 2)
		printf("timaddr=%08x\n", addr);

	if ((tim->mode & 8) != 0) {
		clen = *addr >> 2;
		tim->crect = (RECT *)(addr + 1);
		tim->caddr = addr + 3;
		addr += clen;
	} else {
		tim->crect = 0;
		tim->caddr = 0;
		clen = 0;
	}

	plen = (*addr >> 2) + 2;
	tim->prect = (RECT *)(addr + 1);
	tim->paddr = addr + 3;
	return clen + plen;
#else
	p = addr;
	id = *p++;
	if (id != 0x10)
		return -1;

	tim->mode = *p++;
	if (GetGraphDebug() == 2)
		printf("id  =%08x\n", id);
	if (GetGraphDebug() == 2)
		printf("mode=%08x\n", tim->mode);
	if (GetGraphDebug() == 2)
		printf("timaddr=%08x\n", p);

	if ((tim->mode & 8) != 0) {
		clen = *p >> 2;
		tim->crect = (RECT *)(p + 1);
		tim->caddr = p + 3;
		p += clen;
	} else {
		tim->crect = 0;
		tim->caddr = 0;
		clen = 0;
	}

	plen = *p >> 2;
	tim->prect = (RECT *)(p + 1);
	tim->paddr = p + 3;
	return clen + plen + 2;
#endif
}
