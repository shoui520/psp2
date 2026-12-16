#include "GaikaiTimer.h"

#include <iostream>
#include <kernel.h>
#include <sstream>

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

void GaikaiTimer::reset()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	m_startTime = now;
	m_lastTime = now;
}

double GaikaiTimer::elapsed()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	return (double)(now - m_startTime) / m_divisor;
}

double GaikaiTimer::lap()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	double diff = (double)(now - m_lastTime) / m_divisor;
	m_lastTime = now;
	return diff;
}

double GaikaiTimer::elapsedSinceLast() const
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	return (double)(now - m_lastTime) / m_divisor;
}

uint64_t GaikaiTimer::getSystemTimeUs()
{
	return sceKernelGetProcessTimeWide();
}

double GaikaiTimer::convertTicks(uint64_t ticks, int unit)
{
	double divisor = 1.0;
	if (unit == UNIT_SECONDS) {
		divisor = 1000000.0;
	} else if (unit == UNIT_MILLISECONDS) {
		divisor = 1000.0;
	} else if (unit == UNIT_MICROSECONDS) {
		divisor = 1.0;
	}
	return (double)ticks / divisor;
}

GaikaiStopwatch::~GaikaiStopwatch()
{
}

bool GaikaiTimer::isExpired() const
{
	uint64_t diff = sceKernelGetProcessTimeWide() - m_startTime;
	return (double)diff / m_divisor >= m_offset;
}

std::string GaikaiTimer::toString()
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	std::stringstream ss;
	ss << "[s:" << (long long)(now / 1000000ULL) << ",u:" << (long long)(now % 1000000ULL) << "]" << std::endl;
	return ss.str();
}
