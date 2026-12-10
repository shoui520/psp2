/*
 * Sony CalendarCore CalendarUtilityFactory singleton (0x810374e2..0x81038aca, -O2).
 */
#include "calendar_storage_types.h"
#include "cal_tz_const.h"
#include "cal_core_const.h"
#include "cal_ical_const.h"
#include "cal_ical_limits.h"

CalendarUtilityFactory *CalendarUtilityFactory::s_instance = NULL;

/* 0x810374e2 */
CalendarUtilityFactory *CalendarUtilityFactory::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarUtilityFactory();
	return s_instance;
}

/* 0x8103751e */
int CalendarUtilityFactory::DestroyInstance()
{
	if (s_instance != NULL) {
		if (s_instance->m_dateCalc != NULL) {
			delete s_instance->m_dateCalc;
			s_instance->m_dateCalc = NULL;
		}
		if (s_instance->m_storageProxy != NULL) {
			delete s_instance->m_storageProxy;
			s_instance->m_storageProxy = NULL;
		}
		if (s_instance->m_storageImpl != NULL) {
			delete s_instance->m_storageImpl;
			s_instance->m_storageImpl = NULL;
		}
		delete s_instance;
		s_instance = NULL;
	}
	return 1;
}

/* 0x8103759e */
CalendarDateCalc *CalendarUtilityFactory::GetDateCalc()
{
	if (m_dateCalc == NULL)
		m_dateCalc = new CalendarDateCalc();
	return m_dateCalc;
}

/* 0x810375be */
ICalendarStorage *CalendarUtilityFactory::GetStorageProxy()
{
	if (m_storageProxy == NULL)
		m_storageProxy = new CalendarStorageProxy();
	return m_storageProxy;
}

/* 0x810375de */
ICalendarStorageImpl *CalendarUtilityFactory::GetStorageImpl()
{
	if (m_storageImpl == NULL)
		m_storageImpl = new CalendarStorageImpl();
	return m_storageImpl;
}

/* 0x81037602 / 0x81037610 */
CalendarUtilityFactory::~CalendarUtilityFactory()
{
}
