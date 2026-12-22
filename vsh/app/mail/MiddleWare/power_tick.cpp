#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "directory_util.h"
#include "power_tick.h"

namespace msgmw {

enum {
	TICK_INTERVAL	= 5000,		/* milliseconds */
	TICK_LIMIT	= 300000
};

PowerTick::PowerTick() : m_count(0), m_elapsed(0), m_next(0), m_disabled(0)
{
	m_mutex.Create("SceMsgMwPowerTick");
}

PowerTick::~PowerTick()
{
}

void PowerTick::Tick()
{
	if (m_disabled != 0)
		return;

	SceKernelSysClock clock;

	sceKernelGetSystemTime(&clock);

	SceUInt64 now = (SceUInt64)(((double)clock.u.hi * 4294967296.0 + (double)clock.u.low) / (double)GetTickResolution() * 1000.0);

	if (now < m_next)
		return;
	{
		ScopedLock lock(&m_mutex);

		if (m_count == 0)
			return;
		m_elapsed += TICK_INTERVAL;
		if (m_elapsed > TICK_LIMIT)
			return;
		m_next = now + TICK_INTERVAL;
	}
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}

void PowerTick::Acquire()
{
	ScopedLock lock(&m_mutex);

	++m_count;
}

void PowerTick::Release()
{
	ScopedLock lock(&m_mutex);

	if (m_count > 0)
		--m_count;
}

void PowerTick::SetDisabled(int disabled)
{
	m_disabled = disabled;
	if (disabled != 0) {
		ScopedLock lock(&m_mutex);

		m_elapsed = 0;
	}
}

void PowerTick::Reset()
{
	ScopedLock lock(&m_mutex);

	m_elapsed = 0;
}

}
