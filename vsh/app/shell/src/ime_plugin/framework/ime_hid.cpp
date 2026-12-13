#include "ime_hid.h"
#include <kernel.h>

ImeHid::ImeHid()
{
}

ImeHid::~ImeHid()
{
}

int ImeHid::SetCallback(EventCallback cb, void *cbArg, ImeConfigInterface *config, ImeUnit *unit)
{
	(void)config;
	m_keyboard.SetCallback(cb, cbArg, unit);
	return 0;
}

int ImeHid::Stop()
{
	m_keyboard.Stop();
	return 0;
}

int ImeHid::ResetKeymap()
{
	m_keyboard.ResetKeymap();
	return 0;
}

bool ImeHid::SetKeymapEnabled(bool enabled)
{
	return m_keyboard.SetKeymapEnabled(enabled);
}

bool ImeHid::IsKeymapEnabled() const
{
	return m_keyboard.IsKeymapEnabled();
}

bool ImeHid::IsRecentEvent() const
{
	if (m_keyboard.m_numKeyboards == 0)
		return false;
	return (sceKernelGetProcessTimeWide() - m_keyboard.m_lastKeyTimestamp) < 300000ULL;
}
