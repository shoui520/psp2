/*
 * The stream library's system plugins over BECore's OS layer: aligned memory, threads named
 * SceBe<name>, mutexes and semaphores.
 */
#include <kernel/threadmgr.h>
#include "be_mem.h"
#include "be_os.h"
#include "ls_plugin.h"

#define LS_THREAD_PRIORITY_HIGHEST	64
#define LS_THREAD_PRIORITY_LOWEST	191

#define LS_OS_OBJECT_NAME_SIZE	32

int lsOsMemAlloc(SceSize alignment, SceSize size, void **memory)
{
	if (size == 0)
		return -2;
	if (memory == 0)
		return -3;
	*memory = beMemalign(alignment, size);
	if (*memory == 0)
		return -4;
	return 0;
}

int lsOsMemFree(void *memory)
{
	if (memory == 0)
		return -3;
	beFree(memory);
	return 0;
}

int lsOsThreadExit(void)
{
	sceKernelExitThread(0);
	return 0;
}

int lsOsThreadDestroy(LsThread **thread, SceUInt32 timeout)
{
	LsThread *current;

	(void)timeout;
	if (thread == 0)
		return -5;
	current = *thread;
	if (current == 0)
		return -6;
	while (!current->started)
		beOsSleepUs(1000);
	if (current->id != 0)
		beOsThreadJoin(current->id);
	beFree(*thread);
	*thread = 0;
	return 0;
}

int lsOsSemaDestroy(SceUID *sema)
{
	if (sema == 0)
		return -3;
	if (*sema == 0)
		return -4;
	sceKernelDeleteSema(*sema);
	*sema = 0;
	return 0;
}

static int lsOsThreadEntry(SceSize argSize, void *argBlock)
{
	LsThread *thread = *(LsThread **)argBlock;

	thread->started = true;
	thread->func(thread->arg);
	return sceKernelExitThread(0);
}

int lsOsThreadCreate(LsThreadFunc func, void *arg, int priority, SceSize stackSize, const char *name,
	LsThread **thread)
{
	LsThread *created;
	char threadName[LS_OS_OBJECT_NAME_SIZE];

	if (func == 0)
		return -2;
	if (stackSize < LS_THREAD_STACK_SIZE_MIN)
		return -4;
	if (name == 0)
		return -7;
	if (thread == 0)
		return -5;
	created = (LsThread *)beMemalign(4, sizeof(LsThread));
	if (created == 0)
		return -1;
	created->func = func;
	created->arg = arg;
	created->started = false;
	switch (priority) {
	case LS_THREAD_PRIORITY_HIGHER:
		priority = sceKernelGetThreadCurrentPriority();
		if (priority > LS_THREAD_PRIORITY_HIGHEST)
			priority--;
		break;
	case LS_THREAD_PRIORITY_LOWER:
		priority = sceKernelGetThreadCurrentPriority();
		if (priority < LS_THREAD_PRIORITY_LOWEST)
			priority++;
		break;
	case LS_THREAD_PRIORITY_SAME:
		priority = sceKernelGetThreadCurrentPriority();
		break;
	}
	g_beOsClib.snprintf(threadName, sizeof(threadName), "SceBe%s", name);
	created->id = beOsThreadCreate(threadName, lsOsThreadEntry, created, stackSize);
	if (created->id < 0) {
		beFree(created);
		return -1;
	}
	beOsSetThreadPriority(created->id, priority);
	*thread = created;
	return 0;
}

int lsOsThreadJoin(LsThread *thread, SceUInt32 timeout)
{
	(void)timeout;
	if (thread == 0)
		return -6;
	if (beOsThreadJoin(thread->id) == 0)
		return -11;
	thread->id = 0;
	return 0;
}

int lsOsThreadIsCurrent(LsThread *thread, char *isCurrent)
{
	if (thread == 0)
		return -6;
	if (isCurrent == 0)
		return -12;
	*isCurrent = thread->id == beOsGetThreadId();
	return 0;
}

int lsOsThreadSleep(SceUInt32 us)
{
	if (us == 0)
		return -10;
	beOsSleepUs(us);
	return 0;
}

int lsOsMutexCreate(const char *name, LsMutex **mutex)
{
	LsMutex *created;

	if (name == 0)
		return -2;
	if (mutex == 0)
		return -3;
	created = (LsMutex *)beMemalign(4, sizeof(LsMutex));
	if (created == 0)
		return -1;
	created->mutex = beOsMutexCreate();
	*mutex = created;
	return 0;
}

int lsOsMutexLock(LsMutex *mutex, int timeoutMs)
{
	if (mutex == 0)
		return -4;
	if (timeoutMs == LS_MUTEX_TRY_LOCK) {
		if (beOsMutexTryLock(mutex->mutex) == 0)
			return -6;
		return 0;
	}
	if (timeoutMs == 0) {
		beOsMutexLock(mutex->mutex);
		return 0;
	}
	if (beOsMutexTimedLock(mutex->mutex, timeoutMs) == 0)
		return 0;
	return -7;
}

int lsOsMutexUnlock(LsMutex *mutex)
{
	if (mutex == 0)
		return -4;
	beOsMutexUnlock(mutex->mutex);
	return 0;
}

int lsOsMutexDestroy(LsMutex **mutex)
{
	LsMutex *current;

	if (mutex == 0)
		return -3;
	current = *mutex;
	if (current == 0)
		return -4;
	beOsMutexDelete(current->mutex);
	beFree(current);
	*mutex = 0;
	return 0;
}

int lsOsSemaCreate(int maxCount, const char *name, SceUID *sema)
{
	SceUID created;
	char semaName[LS_OS_OBJECT_NAME_SIZE];

	if (name == 0)
		return -2;
	if (sema == 0)
		return -3;
	g_beOsClib.snprintf(semaName, sizeof(semaName), "SceBe%s", name);
	created = sceKernelCreateSema(semaName, 0, 0, maxCount, 0);
	if (created <= 0)
		return -1;
	*sema = created;
	return 0;
}

int lsOsSemaWait(SceUID sema, SceUInt32 timeoutMs)
{
	SceUInt32 timeout;

	if (sema == 0)
		return -4;
	if (timeoutMs != 0) {
		timeout = timeoutMs * 1000;
		if (sceKernelWaitSema(sema, 1, &timeout) < 0)
			return -6;
	} else {
		sceKernelWaitSema(sema, 1, 0);
	}
	return 0;
}

int lsOsSemaSignal(SceUID sema)
{
	if (sema == 0)
		return -4;
	sceKernelSignalSema(sema, 1);
	return 0;
}

LsMemPlugin g_lsOsMemPlugin = {
	lsOsMemAlloc,
	lsOsMemFree,
};

LsThreadPlugin g_lsOsThreadPlugin = {
	lsOsThreadCreate,
	lsOsThreadJoin,
	lsOsThreadIsCurrent,
	lsOsThreadSleep,
	lsOsThreadExit,
	lsOsThreadDestroy,
};

LsMutexPlugin g_lsOsMutexPlugin = {
	lsOsMutexCreate,
	lsOsMutexLock,
	lsOsMutexUnlock,
	lsOsMutexDestroy,
};

LsSemaPlugin g_lsOsSemaPlugin = {
	lsOsSemaCreate,
	lsOsSemaWait,
	lsOsSemaSignal,
	lsOsSemaDestroy,
};
