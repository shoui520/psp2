/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003E580..0x8003E7D0)
 * PS-X SDK libetc VSync().
 */

#include "psx_shell.h"

extern void ChangeClearPAD(int flag);
extern void ChangeClearRCnt(int t, int flag);
extern void puts(const char *s);
extern volatile int g_vsyncCount;

static volatile u_long *g_gpuStat = (volatile u_long *)0x1f801814;
static volatile u_long *g_rcnt1Val = (volatile u_long *)0x1f801110;
static volatile u_long g_lastRCnt = 0;
static int g_lastVSync = 0;

#ifdef PAL_SHELL
static void v_wait(int target, int timeout);
#else
static void
v_wait(int target, int timeout)
{
	volatile int cnt = timeout;

	while (g_vsyncCount < target) {
		if (--cnt == -1) {
			puts("VSync: timeout\n");
			ChangeClearPAD(0);
			ChangeClearRCnt(3, 0);
			return;
		}
	}
}
#endif

int
VSync(int mode)
{
	int elapsed;
	u_long stat;
	volatile u_long t;

	stat = *g_gpuStat;
	do {
		t = *g_rcnt1Val;
	} while (t != *g_rcnt1Val);
	elapsed = (t - g_lastRCnt) & 0xffff;
	if (mode < 0)
		return g_vsyncCount;
	if (mode == 1)
		return elapsed;

	{
#ifdef PAL_SHELL
		int tmp;
		v_wait((mode > 0) ? ((tmp = g_lastVSync - 1), tmp + mode) : g_lastVSync,
		       (mode > 0) ? (mode - 1) : 0);
#else
		int target = (mode > 0) ? (g_lastVSync + mode - 1) : g_lastVSync;
		int t = (mode > 0) ? (mode - 1) : 0;
		v_wait(target, t << 15);
#endif
	}

	stat = *g_gpuStat;
#ifdef PAL_SHELL
	v_wait(g_vsyncCount + 1, 1);
#else
	v_wait(g_vsyncCount + 1, 0x8000);
#endif

	if (stat & 0x400000) {
		while (((stat ^ *g_gpuStat) & 0x80000000) == 0)
			;
	}

	g_lastVSync = g_vsyncCount;
	do {
		g_lastRCnt = *g_rcnt1Val;
	} while (g_lastRCnt != *g_rcnt1Val);

	return elapsed;
}

#ifdef PAL_SHELL
static void
v_wait(int target, int timeout)
{
	volatile int cnt = timeout << 15;

	while (g_vsyncCount < target) {
		if (--cnt == -1) {
			puts("VSync: timeout\n");
			ChangeClearPAD(0);
			ChangeClearRCnt(3, 0);
			return;
		}
	}
}
#endif
