#ifndef GAIKAI_UTILS_CRITICAL_SECTION_H
#define GAIKAI_UTILS_CRITICAL_SECTION_H

#include <kernel.h>

struct CriticalSectionImpl {
	SceUID mutexId;
};

class CriticalSection {
public:
	CriticalSection();
	virtual ~CriticalSection();

	void lock();
	void unlock();
	int trylock();

	CriticalSectionImpl *m_impl;
};

class AutoLock {
public:
	explicit AutoLock(CriticalSection *cs);
	~AutoLock();

private:
	CriticalSection *m_cs;
};

#endif
