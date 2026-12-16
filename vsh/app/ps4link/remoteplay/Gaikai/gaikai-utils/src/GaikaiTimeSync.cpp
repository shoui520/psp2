#include "GaikaiTimeSync.h"

#include <sstream>

CriticalSection GaikaiTimeSync::s_lock;
GaikaiTimeSync *GaikaiTimeSync::s_instance = 0;

GaikaiTimeSync::GaikaiTimeSync()
	: m_log(GaikaiLog::getLogger(16))
	, m_stopwatch(GaikaiTimer::UNIT_SECONDS)
	, m_offsetSeconds(0.0)
	, m_startUs(GaikaiTimer::getSystemTimeUs())
{
}

GaikaiTimeSync *GaikaiTimeSync::getInstance()
{
	AutoLock lock(&s_lock);
	if (!s_instance) {
		s_instance = new GaikaiTimeSync();
	}
	return s_instance;
}

void GaikaiTimeSync::destroyInstance()
{
	AutoLock lock(&s_lock);
	if (s_instance) {
		delete s_instance;
		s_instance = 0;
	}
}

void GaikaiTimeSync::syncServerTime(const std::string &timeStr)
{
	AutoLock lock(&s_lock);
	std::istringstream iss(timeStr);
	int64_t serverUs;
	iss >> serverUs;
	if (iss.fail()) {
		m_log->error("Failed to convert string to int64: %s", timeStr.c_str());
	} else {
		uint64_t now = GaikaiTimer::getSystemTimeUs();
		m_offsetSeconds = GaikaiTimer::convertTicks(now - (uint64_t)serverUs, GaikaiTimer::UNIT_SECONDS);
		m_stopwatch.m_timer.reset();
	}
}

double GaikaiTimeSync::getServerTime()
{
	return m_offsetSeconds + m_stopwatch.elapsed();
}

std::string GaikaiTimeSync::getStartTimeString() const
{
	std::stringstream ss;
	ss << m_startUs;
	return ss.str();
}
