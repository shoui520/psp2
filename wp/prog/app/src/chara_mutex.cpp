#include <kernel.h>
#include <stdint.h>

extern "C" {
int SceLibKernel_A7819967(void *work, int count, unsigned int *timeout);
int SceLibKernel_499EA781(void *work, int count);
int sceKernelCreateSema_16XX(const char *name, SceUInt attr, int initVal, int maxVal,
			     const SceKernelSemaOptParam *option);
}

int wpCharaCreateLwMutex(const char *name, SceKernelLwMutexWork *work)
{
	if (work == 0)
		return 1;
	unsigned char *bytes = reinterpret_cast<unsigned char *>(work);
	for (unsigned int i = 0; i < 0x20; i++)
		bytes[i] = 0;
	const char *mutexName = name;
	if (mutexName == 0)
		mutexName = "JfConcurrent::LwMutex";
	if (sceKernelCreateLwMutex(work, mutexName, 0x2000, 0, 0) < 0)
		return 2;
	return 0;
}

int wpCharaDeleteLwMutex(SceKernelLwMutexWork *work)
{
	if (work == 0)
		return 1;
	if (sceKernelDeleteLwMutex(work) != 0)
		return 3;
	return 0;
}

int wpCharaLockMutexObject(unsigned int *mutex)
{
	if (mutex == 0)
		return 1;
	int result;
	if (SceLibKernel_A7819967(mutex, 1, 0) != 0)
		result = 4;
	else
		result = 0;
	return result;
}

int wpCharaUnlockMutexObject(unsigned int *mutex)
{
	if (mutex == 0)
		return 1;
	int result;
	if (SceLibKernel_499EA781(mutex, 1) < 0)
		result = 6;
	else
		result = 0;
	return result;
}

int wpCharaTextureAllocLock(unsigned int *lock)
{
	return wpCharaLockMutexObject(lock);
}

int wpCharaTextureAllocUnlock(unsigned int *lock)
{
	return wpCharaUnlockMutexObject(lock);
}

int wpCharaCreateSemaphore(SceUID *sema, const char *name, int initVal, int maxVal)
{
	if (sema == 0)
		return 1;
	const char *semaName = name ? name : "JfConcurrent::Semaphore";
	*sema = sceKernelCreateSema_16XX(semaName, 0x2000, initVal, maxVal, 0);
	if (*sema < 0)
		return 2;
	return 0;
}

int wpCharaDeleteSemaphore(SceUID *sema)
{
	if (sema == 0)
		return 1;
	int result = sceKernelDeleteSema(*sema);
	if (result != 0)
		return 3;
	return 0;
}

int wpCharaWaitSemaphore(SceUID *sema)
{
	if (sema == 0)
		return 1;
	int result = sceKernelWaitSema(*sema, 1, 0);
	if (result != 0)
		return 4;
	return 0;
}

int wpCharaSignalSemaphore(SceUID *sema, int signal)
{
	if (sema == 0)
		return 1;
	int result = sceKernelSignalSema(*sema, signal);
	if (result != 0)
		return 4;
	return 0;
}
