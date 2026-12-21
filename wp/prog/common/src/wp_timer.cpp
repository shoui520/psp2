#include "wp_timer.h"
#include "sh_heap.h"
#include "render_queue.h"
#include "menu.h"

#include <kernel/threadmgr.h>

WpTimer::WpTimer(uint64_t duration)
	: m_uid(-1), m_name(), m_duration(duration)
{
}

WpTimer::~WpTimer()
{
	if (!m_name.empty())
		destroy();
}

int WpTimer::create(const char *name)
{
	m_name = name;
	m_uid = sceKernelCreateTimer(name, 0, 0);
	m_name = name;
	return 1;
}

int WpTimer::destroy()
{
	if (m_uid < 0)
		return 0;
	sceKernelDeleteTimer(m_uid);
	m_name.erase(m_name.begin(), m_name.end());
	m_uid = -1;
	return 1;
}

int WpTimer::start()
{
	if (m_uid < 0)
		return 0;
	sceKernelStartTimer(m_uid);
	return 1;
}

int WpTimer::stop()
{
	if (m_uid < 0)
		return 0;
	sceKernelStopTimer(m_uid);
	return 1;
}

int WpTimer::reset()
{
	if (m_uid < 0)
		return 0;
	m_time.quad = 0;
	sceKernelSetTimerTime(m_uid, &m_time);
	return 1;
}

uint64_t WpTimer::getTime()
{
	sceKernelGetTimerTime(m_uid, &m_time);
	if (m_time.quad > m_duration)
		return m_duration;
	return m_time.quad;
}
