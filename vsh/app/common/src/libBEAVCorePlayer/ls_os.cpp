/*
 * The stream library's calls into its system plugins: each one does nothing when the plugin
 * table is missing, and the constructors answer 0 for an object they could not make.
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"

#define LS_OS_MUTEX_TIMEOUT	(-6)
#define LS_OS_MUTEX_BUSY	(-9)
#define LS_OS_SEMA_TIMEOUT	(-6)
#define LS_OS_THREAD_JOIN_LATER	(-8)	/* the thread has not ended: wait once more */

LsThread *lsThreadCreate(LsThreadFunc func, void *arg, int priority, SceSize stackSize, const char *name)
{
	LsThread *thread = 0;

	if (g_lsGlobals.threadPlugin != 0) {
		if (g_lsGlobals.threadPlugin->create(func, arg, priority, stackSize, name, &thread) != 0)
			return 0;
		if (thread == 0)
			return 0;
	}
	return thread;
}

void lsThreadSleep(SceUInt32 us)
{
	if (g_lsGlobals.threadPlugin != 0)
		g_lsGlobals.threadPlugin->sleep(us);
}

void lsThreadJoin(LsThread *thread)
{
	if (g_lsGlobals.threadPlugin != 0) {
		if (g_lsGlobals.threadPlugin->join(thread, g_lsGlobals.threadJoinTimeout) == LS_OS_THREAD_JOIN_LATER)
			lsThreadSleep(g_lsGlobals.threadJoinTimeout);
	}
}

char lsThreadIsCurrent(LsThread *thread)
{
	char isCurrent = 0;

	if (g_lsGlobals.threadPlugin != 0) {
		if (g_lsGlobals.threadPlugin->isCurrent(thread, &isCurrent) != 0)
			return 0;
	}
	return isCurrent;
}

void lsThreadExit(int status)
{
	if (g_lsGlobals.threadPlugin != 0)
		g_lsGlobals.threadPlugin->exit();
}

void lsThreadDestroy(LsThread **thread)
{
	if (g_lsGlobals.threadPlugin != 0)
		g_lsGlobals.threadPlugin->destroy(thread, g_lsGlobals.threadDestroyTimeout);
}

LsMutex *lsMutexCreate(const char *name)
{
	LsMutex *mutex = 0;

	if (g_lsGlobals.mutexPlugin != 0) {
		if (g_lsGlobals.mutexPlugin->create(name, &mutex) != 0)
			return 0;
		if (mutex == 0)
			return 0;
	}
	return mutex;
}

void lsMutexDestroy(LsMutex **mutex)
{
	if (g_lsGlobals.mutexPlugin != 0)
		g_lsGlobals.mutexPlugin->destroy(mutex);
}

int lsMutexLock(LsMutex *mutex, int timeoutMs)
{
	int result;

	if (g_lsGlobals.mutexPlugin == 0)
		return 0;
	result = g_lsGlobals.mutexPlugin->lock(mutex, timeoutMs);
	if (result == LS_OS_MUTEX_TIMEOUT || result == LS_OS_MUTEX_BUSY)
		return result;
	if (result != 0)
		return result;
	return 0;
}

int lsMutexUnlock(LsMutex *mutex)
{
	int result;

	if (g_lsGlobals.mutexPlugin == 0)
		return 0;
	result = g_lsGlobals.mutexPlugin->unlock(mutex);
	if (result != 0)
		return result;
	return 0;
}

SceUID lsSemaCreate(int maxCount, const char *name)
{
	SceUID sema = 0;

	if (g_lsGlobals.semaPlugin != 0) {
		if (g_lsGlobals.semaPlugin->create(maxCount, name, &sema) != 0)
			return 0;
		if (sema == 0)
			return 0;
	}
	return sema;
}

int lsSemaWait(SceUID sema, SceUInt32 timeoutMs)
{
	int result;

	if (g_lsGlobals.semaPlugin == 0)
		return 0;
	result = g_lsGlobals.semaPlugin->wait(sema, timeoutMs);
	if (result == LS_OS_SEMA_TIMEOUT)
		return result;
	if (result != 0)
		return result;
	return 0;
}

int lsSemaSignal(SceUID sema)
{
	int result;

	if (g_lsGlobals.semaPlugin == 0)
		return 0;
	result = g_lsGlobals.semaPlugin->signal(sema);
	if (result != 0)
		return result;
	return 0;
}

void lsSemaDestroy(SceUID *sema)
{
	if (g_lsGlobals.semaPlugin != 0)
		g_lsGlobals.semaPlugin->destroy(sema);
}

/* A plugin table is usable when none of its slots is empty. */
int lsTableCheck(const void *table, SceSize size)
{
	const void *const *slot = (const void *const *)table;
	SceSize count;

	count = size / sizeof(*slot);
	while (count-- != 0) {
		if (*slot == 0)
			return LS_ERROR_INVALID_PLUGIN;
		slot++;
	}
	return 0;
}
