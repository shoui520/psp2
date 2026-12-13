/*
 * DTCPIP-SW dep receive ring: hand out the driver's rx buffers and mark them
 * written, waking the driver's completion path.
 */

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "sw_dep_internal.h"
#include "../wgn/sw_wgn_internal.h"

static int g_swLastFullPopIdx = -1;

int swDepGetRxBuff(struct SwRxChannel *chan, void **outBuf, unsigned int *outLen)
{
	int pp = chan->pp;
	struct SwDmaSgl *desc;
	int next;

	if (pp == chan->rp) {
		chan->full = 1;
		if (pp != g_swLastFullPopIdx && (g_swWgnLogMask & 0x10u) != 0) {
			g_swLastFullPopIdx = pp;
			swMwTrace("sw: get_rxbuff: full pp=%d\n", pp);
		}
		return 6;
	}
	desc = &chan->port->wsgl[pp];
	*outBuf = desc->vaddr;
	*outLen = desc->length;
	next = pp + 1;
	if (next == chan->port->nWsgl)
		next = 0;
	chan->pp = next;
	return 0;
}

int swDepRxOne(struct SwInfo *swInfo, unsigned char streamId, unsigned int writtenLen,
	       int flags, int contentLen)
{
	struct SwRxChannel *chan = &swInfo->stream[streamId].rx;
	int wp;
	struct SwDmaSgl *desc;
	uint32_t descFlags;
	int notify = 0;

	if ((g_swWgnLogMask & 0x10u) != 0)
		swMwTrace("sw: rx_one: p=%d w=%d r=%d\n", chan->pp, chan->wp, chan->rp);
	wp = chan->wp++;
	if (chan->wp == chan->port->nWsgl)
		chan->wp = 0;
	desc = &chan->port->wsgl[wp];
	desc->xferLen = writtenLen;
	descFlags = desc->flags & 0x10100000u;
	if ((descFlags & 0x10000000u) != 0)
		notify = 1;
	if ((flags & 0x20000000) != 0) {
		descFlags |= 0x20000000u;
		notify = 1;
	}
	if ((flags & 0x08000000) != 0) {
		if ((uint32_t)contentLen != chan->syncLen) {
			descFlags |= 0x08000000u;
			notify = 1;
		} else {
			notify = 1;
		}
	}
	desc->flags = descFlags;
	if (notify != 0)
		return swRxCompCallback(swInfo->wgnInfo, streamId, (uint32_t)contentLen);
	return notify;
}
