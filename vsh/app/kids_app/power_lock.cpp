/*
 * PowerLock (power_lock.h).
 */
#include <kernel/processmgr.h>
#include "power_lock.h"

PowerLock::PowerLock(const char *name) : m_name(name)
{
}

PowerLock::~PowerLock()
{
}

void PowerLock::Lock()
{
	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

void PowerLock::Unlock()
{
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}
