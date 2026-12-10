/*
 * Sony CalendarCore ScheduleDaoSqlLocator singleton (0x81077d66..0x81078930).
 */
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

ScheduleDaoSqlLocator *ScheduleDaoSqlLocator::s_instance = NULL;

/* 0x81077d66 */
IScheduleDaoSql *ScheduleDaoSqlLocator::GetDao()
{
	if (s_instance == NULL)
		s_instance = new ScheduleDaoSqlLocator();
	if (s_instance->m_dao == NULL)
		s_instance->m_dao = new ScheduleDaoSql();
	return s_instance->m_dao;
}

/* 0x81077dc2 */
bool ScheduleDaoSqlLocator::DestroyInstance()
{
	if (s_instance != NULL) {
		if (s_instance->m_dao != NULL) {
			delete s_instance->m_dao;
			s_instance->m_dao = NULL;
		}
		if (s_instance != NULL)
			delete s_instance;
		s_instance = NULL;
	}
	return true;
}

/* 0x81077e0a / 0x81077e18 */
ScheduleDaoSqlLocator::~ScheduleDaoSqlLocator()
{
}
