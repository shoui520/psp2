/*
 * Header-defined dep-layer helpers: lightweight-mutex and event primitives over
 * the kernel lw mutex/cond objects. Each source file that uses one gets its own
 * static copy.
 */

#ifndef SW_DEP_INLINE_H
#define SW_DEP_INLINE_H

#include <stdint.h>
#include <scetypes.h>
#include <rtc.h>
#include <kernel/threadmgr.h>
#include "sw_dep_internal.h"

static int swDepMutexCreateRaw(SceKernelLwMutexWork *mutex)
{
	int status;

	status = sceKernelCreateLwMutex(mutex, "sce_sws_mutex", 0x2000u, 0, NULL);
	if (status >= 0)
		return 0;
	return status;
}

static int swDepMutexDeleteRaw(SceKernelLwMutexWork *mutex)
{
	return sceKernelDeleteLwMutex(mutex);
}

static int swDepMutexLockRaw(SceKernelLwMutexWork *mutex)
{
	return sceKernelLockLwMutex(mutex, 1, NULL);
}

static int swDepMutexUnlockRaw(SceKernelLwMutexWork *mutex)
{
	return sceKernelUnlockLwMutex(mutex, 1);
}

/* initialize a lightweight condition-variable event */
static int swDepEventInit(struct SwDepEvent *event)
{
	event->signaled = 0;
	if (sceKernelCreateLwMutex(&event->mutex, "sce_sws_event_mutex", 0x2000u, 0, NULL) < 0)
		return 11;
	if (sceKernelCreateLwCond(&event->cond, "sce_sws_event_cond", 0x2000u,
				  &event->mutex, NULL) >= 0)
		return 0;
	sceKernelDeleteLwMutex(&event->mutex);
	return 11;
}

/* destroy a lightweight condition-variable event */
static int swDepEventFini(struct SwDepEvent *event)
{
	sceKernelDeleteLwCond(&event->cond);
	sceKernelDeleteLwMutex(&event->mutex);
	return 0;
}

/* signal a lightweight event */
static int swDepEventSignal(struct SwDepEvent *event)
{
	sceKernelLockLwMutex(&event->mutex, 1, NULL);
	event->signaled = 1;
	sceKernelSignalLwCond(&event->cond);
	sceKernelUnlockLwMutex(&event->mutex, 1);
	return 0;
}

/* wait until a lightweight event is signaled */
static int swDepEventWait(struct SwDepEvent *event)
{
	if (sceKernelLockLwMutex(&event->mutex, 1, NULL) < 0)
		return 22;
	while (event->signaled == 0) {
		if (sceKernelWaitLwCond(&event->cond, NULL) < 0) {
			sceKernelUnlockLwMutex(&event->mutex, 1);
			return 22;
		}
	}
	event->signaled = 0;
	if (sceKernelUnlockLwMutex(&event->mutex, 1) != 0)
		return 22;
	return 0;
}

/* current RTC tick in milliseconds */
static unsigned int swDepGetTickMs(void)
{
	SceRtcTick tick;

	sceRtcGetCurrentTick(&tick);
	return (unsigned int)(tick.tick / 1000ULL);
}

/* elapsed milliseconds between two tick readings, across a wrap */
static unsigned int swDepTickDelta(unsigned int end, unsigned int start)
{
	if (start > end)
		return end - start - 1;
	return end - start;
}

/* timed wait on an event; a negative timeout waits without a deadline */
static int swDepEventWaitTimeout(struct SwDepEvent *event, int timeoutMs)
{
	int result = 0;
	uint32_t tStart;
	uint32_t tEnd;
	SceUInt32 waitUsec;

	if (timeoutMs < 0)
		return swDepEventWait(event);
	if (timeoutMs == 0) {
		result = sceKernelLockLwMutex(&event->mutex, 1, NULL);
		if (event->signaled != 0) {
			event->signaled = 0;
			sceKernelUnlockLwMutex(&event->mutex, 1);
			return 0;
		}
		sceKernelUnlockLwMutex(&event->mutex, 1);
		return 116;
	}
	sceKernelLockLwMutex(&event->mutex, 1, NULL);
	while (event->signaled == 0) {
		tStart = swDepGetTickMs();
		waitUsec = (SceUInt32)(1000 * timeoutMs);
		result = sceKernelWaitLwCond(&event->cond, &waitUsec);
		tEnd = swDepGetTickMs();
		switch (result) {
		case 0:
			break;
		case (int)0x80028005:	/* wait timed out */
			result = 116;
			/* fall through */
		default:
			sceKernelUnlockLwMutex(&event->mutex, 1);
			return result;
		}
		if (event->signaled == 0) {
			timeoutMs -= (int)swDepTickDelta(tEnd, tStart);
			if (timeoutMs <= 0) {
				sceKernelUnlockLwMutex(&event->mutex, 1);
				return result;
			}
		}
	}
	event->signaled = 0;
	sceKernelUnlockLwMutex(&event->mutex, 1);
	return result;
}

#endif /* SW_DEP_INLINE_H */
