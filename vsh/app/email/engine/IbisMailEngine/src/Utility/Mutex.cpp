#include "Mutex.h"
#include <stddef.h>

IbisMutex::IbisMutex(const char *name)
{
	sceKernelCreateLwMutex(&m_work, name,
			       SCE_KERNEL_LW_MUTEX_ATTR_TH_PRIO | SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE,
			       0, NULL);
}

IbisMutex::~IbisMutex()
{
	sceKernelDeleteLwMutex(&m_work);
}

int IbisMutex::Lock()
{
	return sceKernelLockLwMutex(&m_work, 1, NULL);
}

int IbisMutex::Unlock()
{
	return sceKernelUnlockLwMutex(&m_work, 1);
}
