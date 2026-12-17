#include "Mutex.h"
#include "EngineEnvironment.h"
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

ReceiveProtocolMutex::ReceiveProtocolMutex()
	: IbisMutex("SceEmailEngineReceiveProtocol")
	, m_lockDepth(0)
{
}

ReceiveProtocolMutex::~ReceiveProtocolMutex()
{
}

int ReceiveProtocolMutex::Lock()
{
	++m_lockDepth;
	g_env.m_receiveLocked = true;
	return sceKernelLockLwMutex(&m_work, 1, NULL);
}

int ReceiveProtocolMutex::Unlock()
{
	sceKernelUnlockLwMutex(&m_work, 1);
	if (--m_lockDepth <= 0)
		g_env.m_receiveLocked = false;
	return 0;
}
