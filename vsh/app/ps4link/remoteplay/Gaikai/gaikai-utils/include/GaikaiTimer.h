#ifndef GAIKAI_UTILS_GAIKAI_TIMER_H
#define GAIKAI_UTILS_GAIKAI_TIMER_H

#include <stdint.h>

class GaikaiTimer {
public:
	enum Unit {
		UNIT_SECONDS = 0,
		UNIT_MILLISECONDS = 1,
		UNIT_MICROSECONDS = 2
	};

	GaikaiTimer(int unit, double offset);

	double elapsed();

	uint64_t m_startTime;
	uint64_t m_lastTime;
	double m_offset;
	double m_divisor;
};

class GaikaiStopwatch {
public:
	__attribute__((always_inline)) explicit GaikaiStopwatch(int unit) : m_timer(unit, 0.0) {}
	virtual ~GaikaiStopwatch();

	__attribute__((always_inline)) double elapsed() { return m_timer.elapsed(); }

	GaikaiTimer m_timer;
};

#endif
