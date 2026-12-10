/*
 * Sony CalendarCore CalendarCoreManager singleton (0x81030c98..0x81030e44).
 */
#include "calendar_storage_types.h"
#include "cal_tz_const.h"

CalendarCoreManager *CalendarCoreManager::s_instance = NULL;

CalendarCoreManager::CalendarCoreManager()
	: m_core(NULL)
	, m_coreImpl(NULL)
{
}

CalendarCoreManager::~CalendarCoreManager()
{
}

/* 0x81030c98 */
CalendarCore *CalendarCoreManager::GetCore()
{
	if (s_instance == NULL)
		s_instance = new CalendarCoreManager();
	if (s_instance->m_core == NULL)
		s_instance->m_core = new CalendarCoreProxy();
	return s_instance->m_core;
}

/* 0x81030cf6 */
ICalendarCoreImpl *CalendarCoreManager::GetCoreImpl()
{
	if (s_instance == NULL)
		s_instance = new CalendarCoreManager();
	if (s_instance->m_coreImpl == NULL)
		s_instance->m_coreImpl = new CalendarCoreImpl();
	return s_instance->m_coreImpl;
}

/* 0x81030d54 */
int CalendarCoreManager::Destroy()
{
	if (s_instance != NULL) {
		if (s_instance->m_coreImpl != NULL) {
			delete s_instance->m_coreImpl;
			s_instance->m_coreImpl = NULL;
		}
		if (s_instance->m_core != NULL) {
			delete s_instance->m_core;
			s_instance->m_core = NULL;
		}
		delete s_instance;
		s_instance = NULL;
	}
	return 1;
}
