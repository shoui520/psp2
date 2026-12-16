#ifndef MANX_TIMER_MANAGER_H
#define MANX_TIMER_MANAGER_H

#include <stdint.h>
#include <vector>

namespace Manx {

class TimerManager {
public:
	class Timer {
	public:
		Timer();

		double m_fireInterval;
		double m_repeatInterval;
		uint64_t m_startTime;
	};

	~TimerManager();

	void insert(uint64_t now, Timer *timer);
	bool isActive(Timer *timer);
	void stopTimer(Timer *timer);
	void startOneShot(uint64_t now, Timer *timer, double interval);
	void startRepeating(uint64_t now, Timer *timer, double interval);
	double nextFireDelay(uint64_t now);
	Timer *firedTimer(uint64_t now);

private:
	std::vector<Timer *> m_timers;
};

} // namespace Manx

#endif /* MANX_TIMER_MANAGER_H */
