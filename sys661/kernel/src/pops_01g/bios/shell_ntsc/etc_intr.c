/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003DE60..0x8003E580)
 * PS-X SDK libetc interrupt dispatcher ($Id: intr.c,v 1.75 1997/02/07 09:00:36 makoto Exp $).
 */

#include "psx_shell.h"

extern int EnterCriticalSection(void);
extern void ExitCriticalSection(void);
extern void ReturnFromException(void);
extern int HookEntryInt(void *jmpbuf);
extern void ResetEntryInt(void);
extern void _96_remove(void *arg);
extern void ChangeClearRCnt(int t, int flag);
extern void ChangeClearPAD(int flag);
extern int printf(const char *fmt, ...);
extern int setjmp(void *jmpbuf);

extern void *startIntrVSync(void);
extern void *startIntrDMA(void);

typedef void (*intr_fn)(void);

struct intr_env {
	u_short active;
	u_short in_intr;
	intr_fn cb[11];
	u_short mask;
	u_short saved_mask;
	u_long saved_dpcr;
	u_long jmpbuf[12];
	u_long stack[1024];
};

struct cb_vtable {
	const char *version;
	int (*dma_cb)(int ch, intr_fn fn);
	intr_fn (*intr_cb)(int irq, intr_fn fn);
	void *(*start_intr)(void);
	void *(*stop_intr)(void);
	intr_fn (*vsync_cb)(int ch, intr_fn fn);
	void *(*restart_intr)(void);
	struct intr_env *env;
};

static void *startIntr(void);
static void trapIntr(void);
static intr_fn setIntrCallback(int irq, intr_fn fn);
static void memclr(u_long *p, int n);
static void *stopIntr(void);
static void *restartIntr(void);

static struct intr_env g_intrEnv = { 0 };

static struct cb_vtable g_cbVtable = {
	"$Id: intr.c,v 1.75 1997/02/07 09:00:36 makoto Exp $",
	0,
	setIntrCallback,
	startIntr,
	stopIntr,
	0,
	restartIntr,
	&g_intrEnv
};

static struct cb_vtable *g_cbPtr = &g_cbVtable;
static volatile u_short *g_iStat = (volatile u_short *)0x1f801070;
static volatile u_short *g_iMask = (volatile u_short *)0x1f801074;
static volatile u_long *g_dpcr = (volatile u_long *)0x1f8010f0;
static int g_intrTimeout = 0;

#ifdef PAL_SHELL
int
ResetCallback(void)
{
	return (int)g_cbPtr->start_intr();
}

intr_fn
InterruptCallback(int irq, intr_fn fn)
{
	return g_cbPtr->intr_cb(irq, fn);
}

int
DMACallback(int ch, intr_fn fn)
{
	return g_cbPtr->dma_cb(ch, fn);
}

intr_fn
VSyncCallback(intr_fn fn)
{
	return g_cbPtr->vsync_cb(4, fn);
}

intr_fn
VSyncCallbacks(int ch, intr_fn fn)
{
	return g_cbPtr->vsync_cb(ch, fn);
}

int
StopCallback(void)
{
	return (int)g_cbPtr->stop_intr();
}

int
RestartCallback(void)
{
	return (int)g_cbPtr->restart_intr();
}

int
CheckCallback(void)
{
	return g_intrEnv.in_intr;
}

u_long
GetIntrMask(void)
{
	return *g_iMask;
}

u_long
SetIntrMask(u_long mask)
{
	u_long old = *g_iMask;

	*g_iMask = mask;
	return old;
}
#endif

static void *
startIntr(void)
{
	if (g_intrEnv.active != 0)
		return 0;

#ifdef PAL_SHELL
	*g_iStat = *g_iMask = 0;
#else
	*g_iMask = 0;
	*g_iStat = *g_iMask;
#endif
	*g_dpcr = 0x33333333;
	memclr((u_long *)&g_intrEnv, sizeof(g_intrEnv) / 4);

	if (setjmp(g_intrEnv.jmpbuf))
		trapIntr();

	g_intrEnv.jmpbuf[1] = (u_long)&g_intrEnv.stack[1004];
	HookEntryInt(g_intrEnv.jmpbuf);
	g_intrEnv.active = 1;
	g_cbPtr->vsync_cb = (intr_fn (*)(int, intr_fn))startIntrVSync();
	g_cbPtr->dma_cb = (int (*)(int, intr_fn))startIntrDMA();
	_96_remove(g_cbPtr);
	ExitCriticalSection();
	return &g_intrEnv;
}

static void
trapIntr(void)
{
	u_short pending;
	int i;

	if (g_intrEnv.active == 0) {
		printf("unexpected interrupt(%04x)\n", *g_iStat);
		ReturnFromException();
	}

	g_intrEnv.in_intr = 1;
	while ((pending = g_intrEnv.mask & *g_iStat & *g_iMask) != 0) {
#ifdef PAL_SHELL
		for (i = 0; pending != 0 && i < 11; i++, pending >>= 1) {
#else
		for (i = 0; pending != 0 && i < 11; pending >>= 1, i++) {
#endif
			if (pending & 1) {
				*g_iStat = ~(1 << i);
				if (g_intrEnv.cb[i] != 0)
					g_intrEnv.cb[i]();
			}
		}
	}

	if (*g_iStat & *g_iMask) {
		if (g_intrTimeout++ > 2048) {
			printf("intr timeout(%04x:%04x)\n", *g_iStat, *g_iMask);
			g_intrTimeout = 0;
			*g_iStat = 0;
		}
	} else {
		g_intrTimeout = 0;
	}

	g_intrEnv.in_intr = 0;
	ReturnFromException();
}

static intr_fn
setIntrCallback(int irq, intr_fn fn)
{
	intr_fn old;
	u_long mask;

	old = g_intrEnv.cb[irq];
#ifdef PAL_SHELL
	if (fn != old && g_intrEnv.active != 0) {
		mask = *g_iMask;
		*g_iMask = 0;
		if (fn != 0) {
			g_intrEnv.cb[irq] = fn;
			mask |= 1 << irq;
			g_intrEnv.mask |= 1 << irq;
		} else {
			g_intrEnv.cb[irq] = 0;
			mask &= ~(1 << irq);
			g_intrEnv.mask &= ~(1 << irq);
		}
		if (irq == 0) {
			ChangeClearPAD(fn == 0);
			ChangeClearRCnt(3, fn == 0);
		}
		if (irq == 4)
			ChangeClearRCnt(0, fn == 0);
		if (irq == 5)
			ChangeClearRCnt(1, fn == 0);
		if (irq == 6)
			ChangeClearRCnt(2, fn == 0);
		*g_iMask = mask;
	}
	return old;
#else
	if (fn == old || g_intrEnv.active == 0)
		return old;

	mask = *g_iMask;
	*g_iMask = 0;
	if (fn != 0) {
		g_intrEnv.cb[irq] = fn;
		g_intrEnv.mask |= 1 << irq;
		mask |= 1 << irq;
	} else {
		g_intrEnv.cb[irq] = 0;
		g_intrEnv.mask &= ~(1 << irq);
		mask &= ~(1 << irq);
	}
	if (irq == 0) {
		ChangeClearPAD(fn == 0);
		ChangeClearRCnt(3, fn == 0);
	}
	if (irq == 4)
		ChangeClearRCnt(0, fn == 0);
	if (irq == 5)
		ChangeClearRCnt(1, fn == 0);
	if (irq == 6)
		ChangeClearRCnt(2, fn == 0);
	*g_iMask = mask;
	return old;
#endif
}

#ifndef PAL_SHELL
static void
memclr(u_long *p, int n)
{
	while (n--)
		*p++ = 0;
}

int
ResetCallback(void)
{
	return (int)g_cbPtr->start_intr();
}

intr_fn
InterruptCallback(int irq, intr_fn fn)
{
	return g_cbPtr->intr_cb(irq, fn);
}

int
DMACallback(int ch, intr_fn fn)
{
	return g_cbPtr->dma_cb(ch, fn);
}

intr_fn
VSyncCallback(intr_fn fn)
{
	return g_cbPtr->vsync_cb(4, fn);
}

intr_fn
VSyncCallbacks(int ch, intr_fn fn)
{
	return g_cbPtr->vsync_cb(ch, fn);
}

int
StopCallback(void)
{
	return (int)g_cbPtr->stop_intr();
}

int
RestartCallback(void)
{
	return (int)g_cbPtr->restart_intr();
}

int
CheckCallback(void)
{
	return g_intrEnv.in_intr;
}

u_long
GetIntrMask(void)
{
	return *g_iMask;
}

u_long
SetIntrMask(u_long mask)
{
	u_long old = *g_iMask;

	*g_iMask = mask;
	return old;
}
#endif

static void *
stopIntr(void)
{
	if (g_intrEnv.active == 0)
		return 0;

	EnterCriticalSection();
	g_intrEnv.saved_mask = *g_iMask;
	g_intrEnv.saved_dpcr = *g_dpcr;
#ifdef PAL_SHELL
	*g_iStat = *g_iMask = 0;
#else
	*g_iMask = 0;
	*g_iStat = *g_iMask;
#endif
	*g_dpcr &= 0x77777777;
	ResetEntryInt();
	g_intrEnv.active = 0;
	return &g_intrEnv;
}

static void *
restartIntr(void)
{
	if (g_intrEnv.active != 0)
		return 0;

	HookEntryInt(g_intrEnv.jmpbuf);
	g_intrEnv.active = 1;
	*g_iMask = g_intrEnv.saved_mask;
	*g_dpcr = g_intrEnv.saved_dpcr;
	ExitCriticalSection();
	return &g_intrEnv;
}

#ifdef PAL_SHELL
static void
memclr(u_long *p, int n)
{
	while (n--)
		*p++ = 0;
}
#endif
