/*
 * SwCondition: a condition object over a dep-layer event, used together with
 * the SwMutex that created it.
 */

#include "sw_osal_cpp.h"
#include "../dep/sw_dep_inline.h"

SwCondition::SwCondition(SceKernelLwMutexWork *extMutex)
	: m_extMutex(extMutex)
{
	swDepEventInit(&m_event);
	m_destroyed = 0;
}

SwCondition::~SwCondition()
{
	if (!m_destroyed) {
		while (destroy() == 8 && swDepEventSignal(&m_event) == 0)
			swYield();
	}
}

int SwCondition::destroy()
{
	int result;
	int status;

	if (m_destroyed == 1)
		return 1;
	status = swDepEventFini(&m_event);
	if (status != 0) {
		if (status == 16)
			return 8;
		return 1;
	}
	result = 0;
	m_destroyed = 1;
	return result;
}

int SwCondition::signal()
{
	if (m_destroyed == 1)
		return 8;
	if (swDepEventSignal(&m_event) != 0)
		return 8;
	return 0;
}

int SwCondition::wait(int timeoutMs)
{
	int status;

	if (m_destroyed == 1)
		return 8;
	swDepMutexUnlockRaw(m_extMutex);
	status = swDepEventWaitTimeout(&m_event, timeoutMs);
	swDepMutexLockRaw(m_extMutex);
	if (status == 0)
		return 0;
	if (status == 116)
		return 9;
	return 8;
}
