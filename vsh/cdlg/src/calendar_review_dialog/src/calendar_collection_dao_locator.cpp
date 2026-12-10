/*
 * Sony CalendarCore CollectionDaoSqlLocator (0x810baffe..0x810bb7ac).
 */
#include "calendar_collection_google_types.h"
#include "cal_core_const.h"

CollectionDaoSqlLocator *CollectionDaoSqlLocator::s_instance = NULL;

/* 0x810baffe */
CollectionDaoSqlLocator *CollectionDaoSqlLocator::Instance()
{
	if (s_instance == NULL)
		s_instance = new CollectionDaoSqlLocator();
	return s_instance;
}

/* 0x810bb036 */
bool CollectionDaoSqlLocator::DestroyInstance()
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

/* 0x810bb07c */
ICalendarCollectionDao *CollectionDaoSqlLocator::GetDao()
{
	if (m_dao == NULL)
		m_dao = new CalendarCollectionDaoImpl();
	return m_dao;
}

/* 0x810bb09e / 0x810bb0ac */
CollectionDaoSqlLocator::~CollectionDaoSqlLocator()
{
}
