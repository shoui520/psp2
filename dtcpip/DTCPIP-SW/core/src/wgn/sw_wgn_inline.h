/*
 * Header-defined Wagner driver helpers. Like the dep OSAL helpers they build on
 * (../dep/sw_dep_inline.h), each source file that calls one gets its own static copy.
 */
#ifndef DTCPIP_SW_WGN_INLINE_H
#define DTCPIP_SW_WGN_INLINE_H

#include <stdint.h>
#include "sw_wgn_internal.h"
#include "../dep/sw_dep_inline.h"

/* big-endian 32-bit field of a command block */
#define readBe32(p) ( \
	((uint32_t)(p)[0] << 24) | ((uint32_t)(p)[1] << 16) | \
	((uint32_t)(p)[2] << 8) | (p)[3])

/* the allocation counter, updated under the device's memory mutex */
static int swMutexCounterAdd(struct SwWgnInfo *info, int amount)
{
	swDepMutexLockRaw(&info->stats.memMutex);
	info->stats.allocBytes += amount;
	return swDepMutexUnlockRaw(&info->stats.memMutex);
}

static int swMutexCounterSub(struct SwWgnInfo *info, int amount)
{
	swDepMutexLockRaw(&info->stats.memMutex);
	info->stats.allocBytes -= amount;
	return swDepMutexUnlockRaw(&info->stats.memMutex);
}

/*
 * wait up to timeoutMs for an event unless it is already due: the full timeout when
 * already due or signalled, 0 on time-out, -1 on error
 */
static int swWaitEventCond(struct SwDepEvent *ev, int alreadyReady, int timeoutMs)
{
	int ret;

	if (alreadyReady != 0)
		return timeoutMs;
	ret = swDepEventWaitTimeout(ev, timeoutMs);
	if (ret == 0)
		return timeoutMs;
	if (ret == 116)
		return 0;
	return -1;
}

#endif /* DTCPIP_SW_WGN_INLINE_H */
