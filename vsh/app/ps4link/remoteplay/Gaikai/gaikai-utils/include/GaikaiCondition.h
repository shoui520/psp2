#ifndef GAIKAI_UTILS_GAIKAI_CONDITION_H
#define GAIKAI_UTILS_GAIKAI_CONDITION_H

#include <kernel.h>
#include "CriticalSection.h"

struct GaikaiConditionImpl {
	CriticalSection *cs;
	SceUID condId;
};

class GaikaiCondition {
public:
	explicit GaikaiCondition(CriticalSection *cs);
	~GaikaiCondition();

	void lock();
	void unlock();
	void wait();
	int timedWait(int timeoutMs);
	void signal();
	void broadcast();

	GaikaiConditionImpl *m_impl;
};

#endif
