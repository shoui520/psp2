/*
 * Timer: a timer counts down by the time each tick of its slot gives; a one-shot
 * timer leaves its slot when it runs out, a periodic one starts its next period.
 */

#include "System.h"
#include "Timer.h"

bool TimerSlotHandler::Register()
{
	return AddTimer(this);
}

bool TimerSlotHandler::Unregister()
{
	return RemoveTimer(this);
}

void Timer::Start(s32 ticks, Callback<void ()>::Func func, void *arg)
{
	func_.Set(func, arg);
	remaining_ = ticks;
	Register();
#if MOTION_IMAGE == 2
	running_ = true;
#endif
}

#if MOTION_IMAGE != 0
/* as Start: false when every slot is taken */
bool Timer::StartChecked(s32 ticks, Callback<void ()>::Func func, void *arg)
{
	func_.Set(func, arg);
	remaining_ = ticks;
#if MOTION_IMAGE == 2
	bool registered = Register();

	if (registered)
		running_ = true;
	return registered;
#else
	return Register();
#endif
}
#endif

void Timer::Stop()
{
#if MOTION_IMAGE == 2
	if (running_)
		Unregister();
	running_ = false;
#else
	Unregister();
#endif
}

void Timer::Tick(s32 elapsed)
{
	remaining_ -= elapsed;
	if (remaining_ < 1) {
		Unregister();
#if MOTION_IMAGE == 2
		running_ = false;
#endif
		func_();
	}
}

void PeriodicTimer::Start(s32 ticks, Callback<void ()>::Func func, void *arg)
{
	func_.Set(func, arg);
	period_ = ticks;
	remaining_ = ticks;
	Register();
#if MOTION_IMAGE == 2
	running_ = true;
#endif
}

void PeriodicTimer::Stop()
{
#if MOTION_IMAGE == 2
	if (running_)
		Unregister();
	running_ = false;
#else
	Unregister();
#endif
}

void PeriodicTimer::Tick(s32 elapsed)
{
	remaining_ -= elapsed;
	if (remaining_ < 1) {
		remaining_ += period_;
		func_();
	}
}
