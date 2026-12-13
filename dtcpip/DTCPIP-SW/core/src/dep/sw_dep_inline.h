/*
 * Header-defined dep-layer OSAL helpers: lightweight mutexes, events and threads over
 * the kernel lw mutex/cond and thread objects. Each source file that uses one gets
 * its own static copy, emitted before its first caller.
 *
 * The four mutex wrappers are the exception: sw_dep_vita.c defines
 * SW_DEP_MUTEX_EXTERN and so provides the extern swDepMutexCreate/Delete/Lock/Unlock
 * the dep core calls; every other includer gets static copies of those too.
 */

#ifndef SW_DEP_INLINE_H
#define SW_DEP_INLINE_H

#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <rtc.h>
#include <kernel/threadmgr.h>
#include "sw_dep_osal.h"

#ifdef SW_DEP_MUTEX_EXTERN
#define SW_DEP_MUTEX_API
#else
#define SW_DEP_MUTEX_API static
#endif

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

SW_DEP_MUTEX_API int swDepMutexCreate(SceKernelLwMutexWork *mutex)
{
	return swDepMutexCreateRaw(mutex);
}

SW_DEP_MUTEX_API int swDepMutexDelete(SceKernelLwMutexWork *mutex)
{
	return swDepMutexDeleteRaw(mutex);
}

SW_DEP_MUTEX_API int swDepMutexLock(SceKernelLwMutexWork *mutex)
{
	return swDepMutexLockRaw(mutex);
}

SW_DEP_MUTEX_API int swDepMutexUnlock(SceKernelLwMutexWork *mutex)
{
	return swDepMutexUnlockRaw(mutex);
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

/* create and start a Vita thread for an SWS thread type */
static int swDepThreadCreateRaw(struct SwDepThread *thread, int (*entry)(void *), void *user,
				int threadType)
{
	SceUID thid = -1;
	int ret = 0;
	int initPriority;
	int cpuAffinityMask;
	SceSize stackSize;

	thread->entry = entry;
	thread->user = user;
	stackSize = 0x4000;
	char name[32] = "SWS_THREAD_NO_NAME";
	initPriority = (SwsGetToolMode() == 0) ? 268435712 : 111;
	cpuAffinityMask = 0;

	switch (threadType) {
	case 0:
		strncpy(name, "SWS_THREAD_TYPE_ANONYMOUS", 31);
		break;
	case 1:
		strncpy(name, "SWS_THREAD_TYPE_AKE_CMD_TIMER", 31);
		break;
	case 2:
		strncpy(name, "SWS_THREAD_TYPE_KX_EXP", 31);
		break;
	case 3:
		strncpy(name, "SWS_THREAD_TYPE_SINK_AUTH", 31);
		stackSize = 0x8000;
		break;
	case 4:
		strncpy(name, "SWS_THREAD_TYPE_SINK_AKE_TIMER", 31);
		break;
	case 5:
		strncpy(name, "SWS_THREAD_TYPE_SINK_CKC", 31);
		break;
	case 6:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AUTH", 31);
		stackSize = 0x8000;
		break;
	case 7:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AUTH_SERVER", 31);
		stackSize = 0x8000;
		break;
	case 8:
		strncpy(name, "SWS_THREAD_TYPE_SRC_AKE_TIMER", 31);
		stackSize = 0x8000;
		break;
	case 9:
		strncpy(name, "SWS_THREAD_TYPE_RTT_REG", 31);
		stackSize = 0x8000;
		break;
	case 10:
		strncpy(name, "SWS_THREAD_TYPE_TTL_CHECK", 31);
		break;
	case 11:
		strncpy(name, "SWS_THREAD_TYPE_MEDIA_DISCONNECT", 31);
		break;
	case 16:
		strncpy(name, "SWS_THREAD_TYPE_SW_TIMER", 31);
		break;
	case 17:
		strncpy(name, "SWS_THREAD_TYPE_SW_DEP", 31);
		cpuAffinityMask = SwsGetAffinity();
		if (cpuAffinityMask != 0) {
			cpuAffinityMask |= 0x80000;
			if (cpuAffinityMask != 0x80000)
				initPriority = 192;
		}
		break;
	case 18:
		stackSize = 0x20000;
		strncpy(name, "SWS_THREAD_TYPE_TOOL", 31);
		break;
	case 19:
		strncpy(name, "SWS_THREAD_TYPE_ANONYMOUS", 31);
		cpuAffinityMask = SwsGetAffinity();
		if (cpuAffinityMask != 0) {
			cpuAffinityMask |= 0x80000;
			if (cpuAffinityMask != 0x80000)
				initPriority = 192;
		}
		break;
	default:
		break;
	}
	name[31] = '\0';

	thid = sceKernelCreateThread(name, (SceKernelThreadEntry)SwMwThreadTrampoline,
				     initPriority, stackSize, 0, cpuAffinityMask, NULL);
	if (thid < 0) {
		ret = thid;
	} else {
		thread->threadId = thid;
		ret = sceKernelStartThread(thid, sizeof(*thread), thread);
	}
	return ret;
}

/* create a thread with logging on failure */
static int swDepThreadCreate(struct SwDepThread *thread, int (*entry)(void *), void *user,
			     const char *label, int threadType)
{
	int status;

	(void)label;
	status = swDepThreadCreateRaw(thread, entry, user, threadType);
	if (status == 0)
		return 0;
	swMwTrace("sw: ERROR, pthread_create(id=%d) %d\n", threadType, status);
	return -1;
}

/* wait for a thread to end and delete its handle */
static int swDepThreadJoinRaw(struct SwDepThread *thread)
{
	int status;

	status = sceKernelWaitThreadEnd(thread->threadId, NULL, NULL);
	sceKernelDeleteThread(thread->threadId);
	return status;
}

/* join a thread with logging on failure */
static int swDepThreadJoin(struct SwDepThread *thread)
{
	int status;

	status = swDepThreadJoinRaw(thread);
	if (status == 0)
		return 0;
	swMwTrace("sw: ERROR, pthread_join %d\n", status);
	return -1;
}

#endif /* SW_DEP_INLINE_H */
