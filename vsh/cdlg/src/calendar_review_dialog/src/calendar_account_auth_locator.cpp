/*
 * Sony CalendarCore CalendarAccountAuthLocator and account init copy helper
 * (0x81063c22..0x81063de8).
 */
#include "calendar_account_auth_types.h"

static const paf::string kGoogleCalDavBaseUrlLocator(
	"https://apidata.googleusercontent.com/caldav/v2/");

CalendarAccountAuthLocator *CalendarAccountAuthLocator::s_instance = NULL;

/* 0x81063c22 */
CalendarAccountAuthLocator *CalendarAccountAuthLocator::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarAccountAuthLocator();
	return s_instance;
}

/* 0x81063c5a */
bool CalendarAccountAuthLocator::DestroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
	return true;
}

/* 0x81063c82 */
void CalInitAccountFromInit(CalendarAccount *outAccount, const ICalendarAccountInit *init)
{
	CalendarAccount constructed(init);
	*outAccount = constructed;

	int32_t providerType = init->GetProviderType();
	if ((providerType == 1 || providerType == 3) && init != NULL) {
		outAccount->m_path = init->GetPath();
		outAccount->m_user = init->GetUser();
		outAccount->m_domain = init->GetDomain();
	}
}

/* 0x81063d24 */
ICalendarAccountAuth *CalendarAccountAuthLocator::GetAuth()
{
	if (m_auth == NULL)
		m_auth = new CalendarAccountAuthProxy();
	return m_auth;
}

/* 0x81063d46 / 0x81063d6c */
CalendarAccountAuthLocator::~CalendarAccountAuthLocator()
{
	if (m_auth != NULL) {
		delete m_auth;
		m_auth = NULL;
	}
}
