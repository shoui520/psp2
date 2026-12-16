#ifndef GAIKAI_UTILS_GAIKAI_TIME_SYNC_H
#define GAIKAI_UTILS_GAIKAI_TIME_SYNC_H

#include "GaikaiLog.h"
#include "GaikaiTimer.h"
#include "CriticalSection.h"

#include <stdint.h>
#include <string>

class GaikaiTimeSync {
public:
	static GaikaiTimeSync *getInstance();
	static void destroyInstance();

	void syncServerTime(const std::string &timeStr);
	double getServerTime();
	std::string getStartTimeString() const;

private:
	GaikaiTimeSync();
	~GaikaiTimeSync() {}

	GaikaiLog *m_log;
	GaikaiStopwatch m_stopwatch;
	double m_offsetSeconds;
	uint64_t m_startUs;

	static CriticalSection s_lock;
	static GaikaiTimeSync *s_instance;
};

#endif
