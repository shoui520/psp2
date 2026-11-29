/*
 * PlayStation 1 System ROM (NTSC Shell 0x80038420..0x800385D0)
 * PS-X SDK libspu initialization & transfer completion (SpuInit / SpuIsTransferCompleted).
 */

#include "psx_shell.h"

extern int _spu_init(void);
extern int _spu_open(const char *name, int flags);
extern void EnterCriticalSection(void);
extern void ExitCriticalSection(void);

struct spu_rev_attr {
	u_long mask;
	long mode;
	short depth_l;
	short depth_r;
	long delay;
	long feedback;
};

extern struct spu_rev_attr g_spuRevAttr;

/* .data (0x8004F790) */
static int g_spuInited = 0;

/* globals shared with spu_trans / spu_reverb / spu_malloc */
int g_spuTransType;
int g_spuRevReserved;
int g_spuInTransfer;
u_long g_spuDmaEvent;
int g_spuRevOn;
int g_spuFd;

/* 0x80038420 */
void
SpuInit(void)
{
	int mode;

	_spu_init();
	g_spuFd = _spu_open("spu0", 3);
	g_spuRevAttr.mode = 0;
	g_spuRevAttr.depth_l = 0;
	g_spuRevAttr.depth_r = 0;
	g_spuRevAttr.delay = 0;
	g_spuRevAttr.feedback = 0;
	g_spuRevOn = 0;
	g_spuTransType = 0;
	mode = 1;
	_spu_ioctl(g_spuFd, 33, &mode);
	g_spuInTransfer = 1;
	if (g_spuInited == 0) {
		g_spuInited = 1;
		EnterCriticalSection();
		g_spuDmaEvent = OpenEvent(0xf0000009UL, 0x20, 0x2000, 0);
		EnableEvent(g_spuDmaEvent);
		ExitCriticalSection();
	}
}

/* 0x800384F0 */
long
SpuIsTransferCompleted(long flag)
{
	int done;

	if (g_spuInTransfer == 1)
		return 1;

	done = TestEvent(g_spuDmaEvent);
	if (flag == 1) {
		if (done == 0) {
			do {
				done = TestEvent(g_spuDmaEvent);
			} while (done == 0);
		}
		g_spuInTransfer = 1;
		return done;
	}
	if (done == 1)
		g_spuInTransfer = 1;
	return done;
}

/* 0x8003859C */
void
_spu_set_in_transfer(int flag)
{
	if (flag == 1)
		g_spuInTransfer = 0;
	else
		g_spuInTransfer = 1;
}

/* 0x800385BC */
int
_spu_is_in_transfer(void)
{
	return (g_spuInTransfer == 0);
}
