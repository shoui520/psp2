#ifndef GAIKAI_UTILS_GAIKAI_TIMER_H
#define GAIKAI_UTILS_GAIKAI_TIMER_H

#include <stdint.h>
#include <string>

class GaikaiTimer {
public:
	enum Unit {
		UNIT_SECONDS = 0,
		UNIT_MILLISECONDS = 1,
		UNIT_MICROSECONDS = 2
	};

	GaikaiTimer(int unit, double offset);

	void reset();
	double elapsed();
	double lap();
	double elapsedSinceLast() const;
	bool isExpired() const;
	static uint64_t getSystemTimeUs();
	static double convertTicks(uint64_t ticks, int unit);
	static std::string toString();

	uint64_t m_startTime;
	uint64_t m_lastTime;
	double m_offset;
	double m_divisor;
};

class GaikaiStopwatch {
public:
	explicit GaikaiStopwatch(int unit, double offset = 0.0) : m_timer(unit, offset) {}
	virtual ~GaikaiStopwatch();

	double elapsed() { return m_timer.elapsed(); }
	void reset() { m_timer.reset(); }
	static uint64_t getSystemTimeUs() { return GaikaiTimer::getSystemTimeUs(); }

	GaikaiTimer m_timer;
};

#endif
