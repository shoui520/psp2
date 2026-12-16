#include <manx/TimerManager.h>

namespace Manx {

TimerManager::~TimerManager()
{
}

void TimerManager::insert(uint64_t now, Timer *timer)
{
	double remaining = timer->m_fireInterval - (double)(now - timer->m_startTime) / 1000000.0;
	std::vector<Timer *>::iterator it = m_timers.begin();
	for (; it != m_timers.end(); ++it) {
		if (remaining < (*it)->m_fireInterval - (double)(now - (*it)->m_startTime) / 1000000.0)
			break;
	}
	m_timers.insert(it, timer);
}

bool TimerManager::isActive(Timer *timer)
{
	return timer->m_fireInterval >= 0.0;
}

void TimerManager::stopTimer(Timer *timer)
{
	if (timer->m_fireInterval >= 0.0) {
		for (std::vector<Timer *>::iterator it = m_timers.begin(); it != m_timers.end(); ++it) {
			if (*it == timer) {
				m_timers.erase(it);
				break;
			}
		}
	}
	timer->m_fireInterval = -1.0;
	timer->m_repeatInterval = -1.0;
}

void TimerManager::startOneShot(uint64_t now, Timer *timer, double interval)
{
	stopTimer(timer);
	timer->m_fireInterval = interval;
	timer->m_startTime = now;
	timer->m_repeatInterval = -1.0;
	insert(now, timer);
}

void TimerManager::startRepeating(uint64_t now, Timer *timer, double interval)
{
	stopTimer(timer);
	timer->m_fireInterval = interval;
	timer->m_repeatInterval = interval;
	timer->m_startTime = now;
	insert(now, timer);
}

double TimerManager::nextFireDelay(uint64_t now)
{
	if (m_timers.empty())
		return -1.0;
	Timer *timer = m_timers.front();
	double delay = timer->m_fireInterval - (double)(now - timer->m_startTime) / 1000000.0;
	return delay < 0.0 ? 0.0 : delay;
}

TimerManager::Timer *TimerManager::firedTimer(uint64_t now)
{
	if (m_timers.empty())
		return 0;
	Timer *timer = m_timers.front();
	if (timer->m_fireInterval > (double)(now - timer->m_startTime) / 1000000.0)
		return 0;
	double repeatInterval = timer->m_repeatInterval;
	if (repeatInterval >= 0.0)
		startRepeating(now, timer, repeatInterval);
	else
		stopTimer(timer);
	return timer;
}

TimerManager::Timer::Timer()
	: m_repeatInterval(-1.0)
	, m_fireInterval(-1.0)
{
}

} // namespace Manx
