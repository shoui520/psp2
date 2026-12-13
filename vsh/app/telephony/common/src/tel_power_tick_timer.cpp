/*
 * tel_power_tick_timer.cpp: TelPowerTickTimer (SceTelReg 3.650.011-CEX: 0x81038900..0x81038A47).
 */
#include <stddef.h>
#include <kernel.h>
#include "tel_power_tick_timer.h"

namespace telephony {
namespace gui {
namespace common {

namespace {

/* how often the power is ticked (ms) */
const SceUInt32 kPowerTickInterval = 10000;

} /* namespace */

/* 0x81038900 */
TelPowerTickTimer::TelPowerTickTimer() : m_timerId(0)
{
	TelTimerManager::GetInstance()->StartTimer(kPowerTickInterval, this, &m_timerId);
}

/* 0x81038954 */
TelPowerTickTimer::~TelPowerTickTimer()
{
	TelTimerManager::GetInstance()->CancelTimer(m_timerId);
}

/* 0x81038A00 */
void TelPowerTickTimer::OnNotify(const TelEventInfo &event)
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	TelTimerManager::GetInstance()->StartTimer(kPowerTickInterval, this, &m_timerId);
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
