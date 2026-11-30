/*
 * PlayStation 1 System ROM (PAL Shell 0x80037060..0x80037140)
 * PS-X SDK libspu SpuInit().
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

static int g_spuInited = 0;

int g_spuTransType;
int g_spuRevReserved;
int g_spuInTransfer;
u_long g_spuDmaEvent;
int g_spuRevOn;
int g_spuFd;

/* 0x80037060 */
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
