/*
 * SceSulpha platform init, spinlock and timer.
 */

#include "sulpha_internal.h"

extern SceUInt64 sceKernelGetProcessTimeWide(void);

SceInt32 sulphaPlatformInit(void)
{
	return 0;
}

SceInt32 sulphaPlatformShutdown(void)
{
	return 0;
}

void sulphaSpinLockInit(SulphaSpinLock *lock, const char *name)
{
	(void)name;
	lock->lock = 0;
}

void sulphaSpinLockDestroy(SulphaSpinLock *lock)
{
	(void)lock;
}

void sulphaSpinLockAcquire(SulphaSpinLock *lock)
{
	do {
		while (sulphaAtomicLoad32(&lock->lock) != 0)
			;
	} while (sulphaAtomicStore32(1, &lock->lock) != 0);
}

void sulphaSpinLockRelease(SulphaSpinLock *lock)
{
	lock->lock = 0;
}

void sulphaTimerInit(SulphaTimer *timer)
{
	timer->startTime = 0;
	timer->prevTime = 0;
	timer->curTime = 0;
	timer->running = 0;
}

void sulphaTimerReset(SulphaTimer *timer)
{
	timer->running = 0;
}

SceInt32 sulphaTimerStart(SulphaTimer *timer)
{
	timer->startTime = sceKernelGetProcessTimeWide();
	timer->running = 1;
	return 0;
}

SceInt32 sulphaTimerStop(SulphaTimer *timer)
{
	timer->running = 0;
	return 0;
}

SceUInt64 sulphaTimerGetTimestamp(SulphaTimer *timer)
{
	timer->prevTime = timer->curTime;
	SceUInt64 now = sceKernelGetProcessTimeWide();
	timer->curTime = now;
	return 1000ULL * now;
}
