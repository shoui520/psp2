/*
 * Sony CalendarCore event log sender singleton locator (0x81056120..0x810561f0).
 */
#include "calendar_nsx_types.h"

CalendarLogSenderLocator *CalendarLogSenderLocator::s_instance = NULL;

CalendarLogSenderLocator::~CalendarLogSenderLocator()
{
	if (m_sender != NULL) {
		delete m_sender;
		m_sender = NULL;
	}
}

CalendarLogSenderLocator *CalendarLogSenderLocator::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarLogSenderLocator();
	return s_instance;
}

void CalendarLogSenderLocator::DestroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

ICalendarLogSender *CalendarLogSenderLocator::GetSender()
{
	if (m_sender == NULL)
		m_sender = new CalendarLogSenderProxy();
	return m_sender;
}
