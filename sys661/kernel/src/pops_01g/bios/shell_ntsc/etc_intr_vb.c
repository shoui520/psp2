/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003E7F0..0x8003E8F0)
 * PS-X SDK libetc VBlank interrupt sub-dispatcher (intr_vb.c).
 */

#include "psx_shell.h"

typedef void (*vb_fn)(void);
extern vb_fn InterruptCallback(int irq, vb_fn fn);

static vb_fn g_vbCallbacks[8] = { 0 };
#ifdef PAL_SHELL
int g_vsyncCount = 0;
#else
volatile int g_vsyncCount = 0;
#endif
static volatile u_long *g_rcnt1Mode = (volatile u_long *)0x1f801114;

static void trapIntrVSync(void);
static vb_fn setVSyncCallback(int ch, vb_fn fn);
#ifdef PAL_SHELL
static void clear_table(vb_fn *p, int n);
#endif

void *
startIntrVSync(void)
{
#ifdef PAL_SHELL
	*g_rcnt1Mode = 0x100;
	g_vsyncCount = 0;
	clear_table(g_vbCallbacks, 8);
#else
	vb_fn *p;
	int i;

	*g_rcnt1Mode = 0x100;
	g_vsyncCount = 0;
	p = g_vbCallbacks;
	i = 8;
	while (i--)
		*p++ = 0;
#endif
	InterruptCallback(0, trapIntrVSync);
	return (void *)setVSyncCallback;
}

static void
trapIntrVSync(void)
{
	int i;

	g_vsyncCount++;
	for (i = 0; i < 8; i++) {
		if (g_vbCallbacks[i] != 0)
			g_vbCallbacks[i]();
	}
}

static vb_fn
setVSyncCallback(int ch, vb_fn fn)
{
	vb_fn old = g_vbCallbacks[ch];

	if (fn != old)
		g_vbCallbacks[ch] = fn;
	return old;
}

#ifdef PAL_SHELL
static void
clear_table(vb_fn *p, int n)
{
	while (n--)
		*p++ = 0;
}
#endif
