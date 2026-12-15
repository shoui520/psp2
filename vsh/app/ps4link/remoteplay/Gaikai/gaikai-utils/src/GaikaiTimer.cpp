#include "GaikaiTimer.h"

#include <kernel.h>

GaikaiTimer::GaikaiTimer(int unit, double offset)
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	m_startTime = now;
	m_lastTime = now;
	if (unit > 0) {
		if (unit <= 1) {
			m_divisor = 1000.0;
		} else if (unit <= 2) {
			m_divisor = 1.0;
		}
	} else if (unit >= 0) {
		m_divisor = 1000000.0;
	}
	m_offset = offset;
}

double GaikaiTimer::elapsed()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	return (double)(now - m_startTime) / m_divisor;
}

GaikaiStopwatch::~GaikaiStopwatch()
{
}
