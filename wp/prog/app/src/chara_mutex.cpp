#include <stdint.h>

extern "C" {
int SceLibKernel_A7819967(void *work, int count, unsigned int *timeout);
int SceLibKernel_499EA781(void *work, int count);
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
