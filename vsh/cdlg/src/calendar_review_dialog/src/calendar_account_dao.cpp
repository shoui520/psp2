/*
 * Sony CalendarCore AccountDaoLocator (0x810b60ba..0x810b617e).
 */
#include "calendar_db_types.h"

AccountDaoLocator *AccountDaoLocator::s_instance = NULL;

AccountDaoLocator::~AccountDaoLocator()
{
}

AccountDaoLocator *AccountDaoLocator::Instance()
{
	if (s_instance == NULL)
		s_instance = new AccountDaoLocator();
	return s_instance;
}

bool AccountDaoLocator::DestroyInstance()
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

IAccountDao *AccountDaoLocator::GetDao()
{
	if (m_dao == NULL)
		m_dao = new AccountDaoImpl();
	return m_dao;
}
