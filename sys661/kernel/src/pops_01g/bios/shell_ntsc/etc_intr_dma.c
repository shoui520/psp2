/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003E8F0..0x8003EB50)
 * PS-X SDK libetc DMA interrupt sub-dispatcher (intr_dma.c).
 */

#include "psx_shell.h"

typedef void (*dma_fn)(void);
extern dma_fn InterruptCallback(int irq, dma_fn fn);
extern int printf(const char *fmt, ...);

static volatile u_long *g_dicr = (volatile u_long *)0x1f8010f4;
static dma_fn g_dmaCallbacks[8] = { 0 };
static volatile u_long *g_dmaMadr = (volatile u_long *)0x1f801080;

static void trapIntrDMA(void);
static dma_fn setDMACallback(int ch, dma_fn fn);
#ifdef PAL_SHELL
static void clear_table(dma_fn *p, int n);
#endif

void *
startIntrDMA(void)
{
#ifdef PAL_SHELL
	clear_table(g_dmaCallbacks, 8);
#else
	dma_fn *p;
	int i;

	p = g_dmaCallbacks;
	i = 8;
	while (i--)
		*p++ = 0;
#endif
	*g_dicr = 0;
	InterruptCallback(3, trapIntrDMA);
	return (void *)setDMACallback;
}

static void
trapIntrDMA(void)
{
	u_long pending;
	int i;

	while ((pending = (*g_dicr >> 24) & 0x7f) != 0) {
#ifdef PAL_SHELL
		for (i = 0; pending != 0 && i < 7; i++, pending >>= 1) {
#else
		for (i = 0; pending != 0 && i < 7; pending >>= 1, i++) {
#endif
			if (pending & 1) {
				*g_dicr &= 0xffffff | (1 << (i + 24));
				if (g_dmaCallbacks[i] != 0)
					g_dmaCallbacks[i]();
			}
		}
	}

	if ((*g_dicr & 0xff000000) == 0x80000000 || (*g_dicr & 0x8000) != 0) {
		printf("DMA bus error: code=%08x\n", *g_dicr);
		for (i = 0; i < 7; i++)
			printf("MADR[%d]=%08x\n", i, g_dmaMadr[i * 4]);
	}
}

static dma_fn
setDMACallback(int ch, dma_fn fn)
{
	dma_fn old = g_dmaCallbacks[ch];

#ifdef PAL_SHELL
	if (fn != old) {
		if (fn != 0) {
			u_long val, mask;
			g_dmaCallbacks[ch] = fn;
			val = *g_dicr & 0xffffff;
			mask = (1 << (ch + 16)) | 0x800000;
			*g_dicr = val | mask;
		} else {
			g_dmaCallbacks[ch] = 0;
			*g_dicr = ((*g_dicr & 0xffffff) | 0x800000) & ~(1 << (ch + 16));
		}
	}
	return old;
#else
	if (fn != old) {
		if (fn != 0) {
			g_dmaCallbacks[ch] = fn;
			*g_dicr = (*g_dicr & 0xffffff) | (1 << (ch + 16)) | 0x800000;
		} else {
			g_dmaCallbacks[ch] = 0;
			*g_dicr = ((*g_dicr & 0xffffff) | 0x800000) & ~(1 << (ch + 16));
		}
	}
	return old;
#endif
}

#ifdef PAL_SHELL
static void
clear_table(dma_fn *p, int n)
{
	while (n--)
		*p++ = 0;
}
#endif
