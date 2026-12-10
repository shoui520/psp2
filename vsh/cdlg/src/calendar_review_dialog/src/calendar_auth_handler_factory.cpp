/*
 * Sony CalendarCore CalendarAccountList, AuthCallbackAdapter, and
 * AuthHandlerFactory (0x8106554a..0x81065804).
 */
#include "calendar_account_auth_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

AuthHandlerFactory *AuthHandlerFactory::s_instance = NULL;

/* 0x8106554a */
bool CalendarAccountList::Add(CalendarAccount *account)
{
	if (account == NULL)
		return false;
	m_items.push_back(account);
	return true;
}

/* 0x81065590 */
__attribute__((noinline)) AuthCallbackAdapter::AuthCallbackAdapter(CalendarAccountAuthImpl *owner)
	: m_owner(owner)
{
}

/* 0x810655a4 */
void AuthCallbackAdapter::OnAuthResult(int status, paf::common::SharedPtr<ICalendarAuth> auth)
{
	if (m_owner != NULL)
		m_owner->OnAuthComplete(status, auth);
}

/* 0x8106564a */
AuthHandlerFactory *AuthHandlerFactory::Instance()
{
	if (s_instance == NULL)
		s_instance = new AuthHandlerFactory();
	return s_instance;
}

/* 0x8106568a */
IAuthStarter *AuthHandlerFactory::GetAuthStartHandler(int authType)
{
	if (authType == 0 || authType == 1) {
		if (m_basicStarter == NULL)
			m_basicStarter = new AuthStarterBase();
		return m_basicStarter;
	}
	if (authType == 2) {
		if (m_oauthStarter == NULL)
			m_oauthStarter = new OAuth2AuthStarter();
		return m_oauthStarter;
	}
	return NULL;
}

/* 0x81065700 */
IAuthExecutor *AuthHandlerFactory::GetAuthExecHandler(int authType)
{
	if (authType == 0) {
		if (m_nullExec == NULL)
			m_nullExec = new AuthExecutorBase();
		return m_nullExec;
	}
	if (authType == 1) {
		if (m_basicExec == NULL)
			m_basicExec = new BasicAuthExecutor();
		return m_basicExec;
	}
	if (authType == 2) {
		if (m_oauthExec == NULL)
			m_oauthExec = new OAuth2AuthExecutor();
		return m_oauthExec;
	}
	return NULL;
}

/* 0x81065778 / 0x81065786 */
AuthHandlerFactory::~AuthHandlerFactory()
{
}
