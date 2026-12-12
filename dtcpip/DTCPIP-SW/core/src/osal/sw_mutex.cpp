/*
 * SwMutex: a lightweight kernel mutex; a failed create, lock or unlock latches
 * the error flag and later calls fail.
 */

#include "sw_osal_cpp.h"
#include "../dep/sw_dep_inline.h"

SwMutex::SwMutex()
	: m_error(0)
{
	if (swDepMutexCreateRaw(&m_work) != 0)
		m_error = 1;
}

SwMutex::~SwMutex()
{
	swDepMutexDeleteRaw(&m_work);
}

bool SwMutex::lock()
{
	bool result;

	if (m_error)
		return false;
	result = false;
	if (swDepMutexLockRaw(&m_work) != 0)
		m_error = 1;
	else
		return true;
	return result;
}

bool SwMutex::unlock()
{
	bool result;

	if (m_error)
		return false;
	result = false;
	if (swDepMutexUnlockRaw(&m_work) != 0)
		m_error = 1;
	else
		return true;
	return result;
}
