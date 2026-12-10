/*
 * SceNpMatching2: the lightweight mutex the context manager, contexts and adapter lock with.
 */

#include "np_matching2_internal.h"

Mutex::Mutex(void)
{
	m_created = false;
}

Mutex::~Mutex()
{
	if (m_created == true)
		sceKernelDeleteLwMutex(&m_work);
}

int Mutex::create(const char *name, SceUInt32 attr)
{
	int ret;

	ret = sceKernelCreateLwMutex(&m_work, name, attr, 0, NULL);
	if (ret < 0)
		return ret;
	m_created = true;
	return 0;
}

int Mutex::destroy(void)
{
	int ret;

	if (!m_created)
		return 0;
	ret = sceKernelDeleteLwMutex(&m_work);
	m_created = false;
	return ret;
}

int Mutex::lock(void)
{
	return sceKernelLockLwMutex(&m_work, 1, NULL);
}

int Mutex::unlock(void)
{
	return sceKernelUnlockLwMutex(&m_work, 1);
}

SpinLock::SpinLock(void)
{
	m_locked = 0;
}

SpinLock::~SpinLock()
{
}

void SpinLock::lock(void)
{
	int spin = 0;

	do {
		while (m_locked != 0) {
			if (++spin > 10000) {
				spin = 0;
				sceKernelDelayThread(50000);
			}
		}
	} while (sceAtomicCompareAndSwap32AcqRel(&m_locked, 0, 1) != 0);
}

void SpinLock::unlock(void)
{
	sceAtomicExchange32AcqRel(&m_locked, 0);
}
