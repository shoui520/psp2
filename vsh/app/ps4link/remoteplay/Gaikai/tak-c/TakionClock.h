#ifndef GAIKAI_TAKC_TAKION_CLOCK_H
#define GAIKAI_TAKC_TAKION_CLOCK_H

#include <stdint.h>

struct TakionClockImpl {
	uint64_t current;
	uint64_t previous;
};

class TakionClock {
public:
	TakionClock();
	TakionClock(const TakionClock &other);
	virtual ~TakionClock();

	uint64_t now();
	uint64_t delta();

protected:
	TakionClockImpl *m_impl;
};

#endif
