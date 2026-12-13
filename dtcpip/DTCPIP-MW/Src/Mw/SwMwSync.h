/*
 * The middleware's synchronisation primitives: a signal (a flag with its condition
 * variable and mutex) and the gate the stream objects serialise their commands on
 * (any number of stream commands share it, the periodic connect owns it alone).
 *
 * The helpers are file statics: every middleware file that uses one carries its own
 * copy, and the gate's members are inline.
 */

#pragma once

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>

/* what a failed signal wait reports (22: the object's own error status) */
#define SWMW_SIGNAL_ERROR	22

/* one signal: the flag a waiter waits for, with its condition variable and mutex */
struct SwMwSignal {
	SceKernelLwCondWork cond;	/* 0x00 */
	SceKernelLwMutexWork mutex;	/* 0x10 */
	int signalled;			/* 0x30 */
	int reserved;			/* 0x34 */
};

/* create a lwmutex, "sce_sws_mutex" */
static int SwMwMutexCreate(SceKernelLwMutexWork *mutex)
{
	int result;

	result = sceKernelCreateLwMutex(mutex, "sce_sws_mutex", 0x2000, 0, NULL);
	if (result >= 0)
		return 0;
	return result;
}

static int SwMwMutexDelete(SceKernelLwMutexWork *mutex)
{
	return sceKernelDeleteLwMutex(mutex);
}

/* create a signal: its flag, the condition variable and its mutex */
static int SwMwEventCreate(struct SwMwSignal *signal)
{
	signal->signalled = 0;
	if (sceKernelCreateLwMutex(&signal->mutex, "sce_sws_event_mutex", 0x2000, 0, NULL) < 0)
		return 11;
	if (sceKernelCreateLwCond(&signal->cond, "sce_sws_event_cond", 0x2000, &signal->mutex,
				  NULL) >= 0)
		return 0;
	sceKernelDeleteLwMutex(&signal->mutex);
	return 11;
}

/* delete a signal's condition variable and mutex */
static int SwMwEventDelete(struct SwMwSignal *signal)
{
	sceKernelDeleteLwCond(&signal->cond);
	sceKernelDeleteLwMutex(&signal->mutex);
	return 0;
}

static int SwMwMutexLock(SceKernelLwMutexWork *mutex)
{
	return sceKernelLockLwMutex(mutex, 1, NULL);
}

static int SwMwMutexUnlock(SceKernelLwMutexWork *mutex)
{
	return sceKernelUnlockLwMutex(mutex, 1);
}

/* wait for the signal's flag and clear it */
static int SwMwSignalWait(struct SwMwSignal *signal)
{
	if (sceKernelLockLwMutex(&signal->mutex, 1, NULL) < 0)
		return SWMW_SIGNAL_ERROR;
	while (signal->signalled == 0) {
		if (sceKernelWaitLwCond(&signal->cond, NULL) < 0) {
			sceKernelUnlockLwMutex(&signal->mutex, 1);
			return SWMW_SIGNAL_ERROR;
		}
	}
	signal->signalled = 0;
	if (sceKernelUnlockLwMutex(&signal->mutex, 1) != 0)
		return SWMW_SIGNAL_ERROR;
	return 0;
}

/* set the signal's flag and wake its waiter */
static int SwMwSignalSet(struct SwMwSignal *signal)
{
	sceKernelLockLwMutex(&signal->mutex, 1, NULL);
	signal->signalled = 1;
	sceKernelSignalLwCond(&signal->cond);
	sceKernelUnlockLwMutex(&signal->mutex, 1);
	return 0;
}

/* the gate: its counters, and one signal for each side's waiters */
class SwMwGate {
public:
	/* set up the counters and the two sides' signals */
	SwMwGate()
	{
		sharedCount = 0;
		sharedWaiters = 0;
		exclusiveCount = 0;
		exclusiveWaiters = 0;
		SwMwMutexCreate(&mutex);
		SwMwEventCreate(&sharedSignal);
		SwMwEventCreate(&exclusiveSignal);
	}

	~SwMwGate()
	{
		SwMwEventDelete(&exclusiveSignal);
		SwMwEventDelete(&sharedSignal);
		SwMwMutexDelete(&mutex);
	}

	/* take the shared side: it waits while the exclusive side holds the gate */
	int sharedLock()
	{
		SwMwMutexLock(&mutex);
		while (exclusiveCount != 0) {
			sharedWaiters++;
			SwMwMutexUnlock(&mutex);
			SwMwSignalWait(&sharedSignal);
			SwMwMutexLock(&mutex);
			sharedWaiters--;
		}
		sharedCount++;
		return SwMwMutexUnlock(&mutex);
	}

	/* release the shared side and wake the exclusive side when the last leaves */
	int sharedUnlock()
	{
		int waiter;

		SwMwMutexLock(&mutex);
		sharedCount -= 1;
		if (sharedCount == 0) {
			for (waiter = exclusiveWaiters; waiter != 0; --waiter)
				SwMwSignalSet(&exclusiveSignal);
		}
		return SwMwMutexUnlock(&mutex);
	}

	/* take the exclusive side: it waits while any shared holder has it */
	int exclusiveLock()
	{
		SwMwMutexLock(&mutex);
		while (sharedCount != 0) {
			exclusiveWaiters++;
			SwMwMutexUnlock(&mutex);
			SwMwSignalWait(&exclusiveSignal);
			SwMwMutexLock(&mutex);
			exclusiveWaiters--;
		}
		exclusiveCount++;
		return SwMwMutexUnlock(&mutex);
	}

	/* release the exclusive side and wake the shared side when it leaves */
	int exclusiveUnlock()
	{
		int waiter;

		SwMwMutexLock(&mutex);
		exclusiveCount -= 1;
		if (exclusiveCount == 0) {
			for (waiter = sharedWaiters; waiter != 0; --waiter)
				SwMwSignalSet(&sharedSignal);
		}
		return SwMwMutexUnlock(&mutex);
	}

	SceKernelLwMutexWork mutex;		/* 0x00 */
	struct SwMwSignal sharedSignal;		/* 0x20: the shared side's wait */
	struct SwMwSignal exclusiveSignal;	/* 0x58: the exclusive side's wait */
	int sharedCount;			/* 0x90 */
	int sharedWaiters;			/* 0x94 */
	int exclusiveCount;			/* 0x98 */
	int exclusiveWaiters;			/* 0x9C */
};
