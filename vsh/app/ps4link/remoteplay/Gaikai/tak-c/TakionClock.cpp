#include "TakionClock.h"
#include <kernel/processmgr.h>

TakionClock::TakionClock()
{
	m_impl = new TakionClockImpl;
	m_impl->current = sceKernelGetProcessTimeWide();
	m_impl->previous = sceKernelGetProcessTimeWide();
}

TakionClock::TakionClock(const TakionClock &other)
{
	m_impl = new TakionClockImpl;
	*m_impl = *other.m_impl;
}

TakionClock::~TakionClock()
{
	delete m_impl;
}

uint64_t TakionClock::now()
{
	uint64_t t = sceKernelGetProcessTimeWide();
	m_impl->current = t;
	return t;
}

uint64_t TakionClock::delta()
{
	uint64_t t = sceKernelGetProcessTimeWide();
	uint64_t prev = m_impl->previous;
	m_impl->current = t;
	m_impl->previous = t;
	return t - prev;
}
