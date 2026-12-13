/*
 * DTCPIP-SW dep <-> driver receive entry points: the driver's rx ring as the
 * dep core sees it, and the rx error callback into the Wagner driver.
 */

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "sw_dep_internal.h"
#include "../wgn/sw_wgn_internal.h"

int swDepGetRxBuffWrapper(void *driverCtx, unsigned char streamId, void **outBuf,
			  unsigned int *outLen)
{
	struct SwInfo *swInfo = (struct SwInfo *)driverCtx;
	struct SwRxChannel *chan = &swInfo->stream[streamId].rx;
	int ret;

	if (chan->port->wsgl == NULL && (g_swWgnLogMask & 1u) != 0)
		swMwTrace("sw: get_rxbuff: invalid call, stream#%d is already done\n", streamId);
	ret = swDepGetRxBuff(chan, outBuf, outLen);
	return ret;
}

int swDepRxOneWrapper(void *driverCtx, unsigned char streamId, void *buf,
		      unsigned int len, int flags, int contentLen)
{
	(void)buf;
	return swDepRxOne((struct SwInfo *)driverCtx, streamId, len, flags, contentLen);
}

int swRxErrCallbackEntry(struct SwInfo *swInfo, unsigned char streamId)
{
	return swRxErrCallback(swInfo->wgnInfo, streamId);
}
