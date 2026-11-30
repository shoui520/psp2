/*
 * PlayStation 1 System ROM (PAL Shell 0x80039020..0x80039100)
 * PS-X SDK libspu SpuIsTransferCompleted() and transfer-state helpers.
 */

#include "psx_shell.h"

extern int g_spuInTransfer;
extern u_long g_spuDmaEvent;

/* 0x80039020 */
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

/* 0x800390C0 */
void
_spu_set_in_transfer(int flag)
{
	if (flag == 1)
		g_spuInTransfer = 0;
	else
		g_spuInTransfer = 1;
}

/* 0x800390E8 */
int
_spu_is_in_transfer(void)
{
	if (g_spuInTransfer == 0)
		return 1;
	return 0;
}
