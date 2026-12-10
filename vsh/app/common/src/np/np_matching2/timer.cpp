/*
 * SceNpMatching2: a deadline on the process clock.
 */

#include "np_matching2_internal.h"

void Timer::restart(void)
{
	m_deadline = sceKernelGetProcessTimeWide() + m_interval;
}

void Timer::start(SceUInt64 interval)
{
	m_interval = interval;
	m_deadline = sceKernelGetProcessTimeWide() + m_interval;
}

void Timer::startSeconds(SceUInt32 seconds)
{
	m_interval = (SceUInt64)seconds * 1000000;
	m_deadline = sceKernelGetProcessTimeWide() + m_interval;
}

bool Timer::isExpired(void)
{
	if (m_interval == 0)
		return false;
	if (m_deadline == 0)
		return true;
	if (sceKernelGetProcessTimeWide() >= m_deadline) {
		m_deadline = 0;
		return true;
	}
	return false;
}
