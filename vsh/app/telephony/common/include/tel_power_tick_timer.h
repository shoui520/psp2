/*
 * tel_power_tick_timer.h: keeps the system awake while it lives; a timer ticks
 * the power every ten seconds until it is destroyed.
 */
#ifndef TEL_POWER_TICK_TIMER_H
#define TEL_POWER_TICK_TIMER_H

#include "tel_common.h"

namespace telephony {
namespace gui {
namespace common {

class TelPowerTickTimer : public TelObserver {
public:
	TelPowerTickTimer();
	virtual ~TelPowerTickTimer();
	/* the timer fired: ticks the power and starts the next one */
	virtual void OnNotify(const TelEventInfo &event);

private:
	SceUID m_timerId;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_POWER_TICK_TIMER_H */
