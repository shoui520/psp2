#include "quick_signup_app.h"
#include "quick_signup_model.h"

QuickSignupAccount *g_signupAccount;

QuickSignupAccount::QuickSignupAccount()
	: m_loginId(63, 6), m_password(30, 7), m_onlineId(16, 4), m_accountId(0)
{
	m_options[1].m_value = true;
	m_options[2].m_value = true;
}

void QuickSignupAccountCreate()
{
	if (g_signupAccount == NULL)
		g_signupAccount = new QuickSignupAccount();
}

void QuickSignupAccountDestroy()
{
	if (g_signupAccount != NULL) {
		delete g_signupAccount;
		g_signupAccount = NULL;
	}
}

void QuickSignupModelsInit()
{
}

void QuickSignupModelsTerm()
{
	QuickSignupAccountDestroy();
	QuickSignupCountryTableClear();
}

void QuickSignupAccount::UpdateYearRange()
{
	int32_t minAge, maxAge;
	if (m_country.IsCountry(COUNTRY_CODE('a', 'r'))) {
		minAge = 13;
		maxAge = 20;
	} else if (m_country.IsCountry(COUNTRY_CODE('d', 'k')) ||
	           m_country.IsCountry(COUNTRY_CODE('s', 'e'))) {
		minAge = 15;
		maxAge = 17;
	} else if (m_country.IsCountry(COUNTRY_CODE('n', 'l')) ||
	           m_country.IsCountry(COUNTRY_CODE('b', 'e')) ||
	           m_country.IsCountry(COUNTRY_CODE('n', 'o')) ||
	           m_country.IsCountry(COUNTRY_CODE('h', 'k'))) {
		minAge = 16;
		maxAge = 17;
	} else if (m_country.IsCountry(COUNTRY_CODE('i', 't')) ||
	           m_country.IsCountry(COUNTRY_CODE('l', 'u')) ||
	           m_country.IsCountry(COUNTRY_CODE('p', 't')) ||
	           m_country.IsCountry(COUNTRY_CODE('t', 'w'))) {
		m_birthDate.SetRange(0, 0, 0);
		return;
	} else if (m_country.IsCountry(COUNTRY_CODE('s', 'g'))) {
		minAge = 0;
		maxAge = 20;
	} else if (m_country.IsCountry(COUNTRY_CODE('m', 'y')) ||
	           m_country.IsCountry(COUNTRY_CODE('i', 'd'))) {
		minAge = 0;
		maxAge = 17;
	} else if (m_country.IsCountry(COUNTRY_CODE('t', 'h'))) {
		minAge = 0;
		maxAge = 19;
	} else if (m_country.IsCountry(COUNTRY_CODE('u', 's')) ||
	           m_country.IsCountry(COUNTRY_CODE('c', 'a')) ||
	           m_country.IsCountry(COUNTRY_CODE('m', 'x')) ||
	           m_country.IsCountry(COUNTRY_CODE('c', 'l')) ||
	           m_country.IsCountry(COUNTRY_CODE('p', 'e')) ||
	           m_country.IsCountry(COUNTRY_CODE('c', 'o')) ||
	           m_country.IsCountry(COUNTRY_CODE('b', 'r')) ||
	           m_country.IsCountry(COUNTRY_CODE('g', 'b')) ||
	           m_country.IsCountry(COUNTRY_CODE('f', 'r')) ||
	           m_country.IsCountry(COUNTRY_CODE('d', 'e')) ||
	           m_country.IsCountry(COUNTRY_CODE('a', 'u')) ||
	           m_country.IsCountry(COUNTRY_CODE('a', 't')) ||
	           m_country.IsCountry(COUNTRY_CODE('b', 'h')) ||
	           m_country.IsCountry(COUNTRY_CODE('b', 'g')) ||
	           m_country.IsCountry(COUNTRY_CODE('h', 'r')) ||
	           m_country.IsCountry(COUNTRY_CODE('c', 'y')) ||
	           m_country.IsCountry(COUNTRY_CODE('c', 'z')) ||
	           m_country.IsCountry(COUNTRY_CODE('f', 'i')) ||
	           m_country.IsCountry(COUNTRY_CODE('g', 'r')) ||
	           m_country.IsCountry(COUNTRY_CODE('h', 'u')) ||
	           m_country.IsCountry(COUNTRY_CODE('i', 's')) ||
	           m_country.IsCountry(COUNTRY_CODE('i', 'n')) ||
	           m_country.IsCountry(COUNTRY_CODE('i', 'e')) ||
	           m_country.IsCountry(COUNTRY_CODE('i', 'l')) ||
	           m_country.IsCountry(COUNTRY_CODE('k', 'w')) ||
	           m_country.IsCountry(COUNTRY_CODE('l', 'b')) ||
	           m_country.IsCountry(COUNTRY_CODE('m', 't')) ||
	           m_country.IsCountry(COUNTRY_CODE('n', 'z')) ||
	           m_country.IsCountry(COUNTRY_CODE('o', 'm')) ||
	           m_country.IsCountry(COUNTRY_CODE('p', 'l')) ||
	           m_country.IsCountry(COUNTRY_CODE('q', 'a')) ||
	           m_country.IsCountry(COUNTRY_CODE('r', 'o')) ||
	           m_country.IsCountry(COUNTRY_CODE('r', 'u')) ||
	           m_country.IsCountry(COUNTRY_CODE('s', 'a')) ||
	           m_country.IsCountry(COUNTRY_CODE('s', 'k')) ||
	           m_country.IsCountry(COUNTRY_CODE('s', 'i')) ||
	           m_country.IsCountry(COUNTRY_CODE('z', 'a')) ||
	           m_country.IsCountry(COUNTRY_CODE('e', 's')) ||
	           m_country.IsCountry(COUNTRY_CODE('c', 'h')) ||
	           m_country.IsCountry(COUNTRY_CODE('t', 'r')) ||
	           m_country.IsCountry(COUNTRY_CODE('a', 'e')) ||
	           m_country.IsCountry(COUNTRY_CODE('u', 'a')) ||
	           m_country.IsCountry(COUNTRY_CODE('j', 'p'))) {
		minAge = 13;
		maxAge = 17;
	} else if (m_country.IsCountry(COUNTRY_CODE('k', 'r'))) {
		minAge = 14;
		maxAge = 19;
	} else {
		minAge = 0;
		maxAge = 20;
	}
	int32_t year = QuickSignupCurrentYear();
	m_birthDate.SetRange(0, year - maxAge, year - minAge);
}

void QuickSignupAccount::SetCountry(const char *code)
{
	m_country.m_selectedIndex = m_country.FindByCode(code);
	m_language.BindCountry(&m_country);
	UpdateYearRange();
}

void QuickSignupAccount::SetLanguage(const char *code)
{
	m_language.m_selectedIndex = m_language.FindByCode(code);
}
