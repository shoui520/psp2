/*
 * Sony CalendarCore CalendarAccountManager, CalendarAccount, and auth
 * classes (0x810399b8..0x8103a2e8).
 */
#include "calendar_db_types.h"
#include "calendar_account_auth_types.h"

CalendarAccountManager *CalendarAccountManager::s_instance = NULL;

CalendarAccountManager::~CalendarAccountManager()
{
	if (m_service != NULL) {
		delete m_service;
		m_service = NULL;
	}
}

CalendarAccountManager *CalendarAccountManager::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarAccountManager();
	return s_instance;
}

void CalendarAccountManager::DestroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

ICalendarAccountService *CalendarAccountManager::GetAccountService()
{
	if (m_service == NULL)
		m_service = new CalendarAccountServiceProxy();
	return m_service;
}

CalendarAccount::CalendarAccount()
	: m_accountId(0)
	, m_user("")
	, m_domain("")
	, m_path("")
	, m_providerType(0)
	, m_auth()
{
}

CalendarAccount::CalendarAccount(const ICalendarAccountInit *init)
	: m_accountId(0)
	, m_user(init->GetUser())
	, m_domain(init->GetDomain())
	, m_path(init->GetPath())
	, m_providerType(init->GetProviderType())
	, m_auth()
{
	if (m_providerType == 1 && init != NULL) {
		const CalendarBasicAccountInit *basicInit =
			static_cast<const CalendarBasicAccountInit *>(init);
		paf::common::SharedPtr<ICalendarAuth> basic(
			new CalendarBasicAuth(basicInit->m_password));
		m_auth = basic;
	}
}

CalendarAccount::CalendarAccount(const int64_t &accountId, const int32_t &providerType,
				 const paf::string &user, const paf::string &domain,
				 const paf::string &path, const paf::string &token)
	: m_accountId(accountId)
	, m_user(user)
	, m_domain(domain)
	, m_path(path)
	, m_providerType(providerType)
	, m_auth()
{
	if (m_providerType == 1) {
		paf::common::SharedPtr<ICalendarAuth> basic(new CalendarBasicAuth(token));
		m_auth = basic;
	} else if (m_providerType == 3) {
		paf::common::SharedPtr<ICalendarAuth> oauth(new CalendarOAuth2Auth(token));
		m_auth = oauth;
	}
}

CalendarAccount::~CalendarAccount()
{
	m_auth.reset();
}

CalendarBasicAuth::CalendarBasicAuth(const paf::string &password)
	: m_password(password)
{
}

CalendarOAuth2Auth::CalendarOAuth2Auth(CalendarAccessToken *accessToken,
				       CalendarRefreshToken *refreshToken)
	: m_accessToken(accessToken)
	, m_refreshToken(refreshToken)
	, m_clientId()
	, m_clientSecret()
{
}

CalendarRefreshToken::CalendarRefreshToken(const paf::string &value)
	: m_value(value)
{
}

CalendarOAuth2Auth::CalendarOAuth2Auth(const paf::string &refreshToken)
	: m_accessToken(NULL)
	, m_refreshToken(NULL)
	, m_clientId()
	, m_clientSecret()
{
	m_refreshToken = new CalendarRefreshToken(refreshToken);
}

void CalendarOAuth2Auth::ClearTokens()
{
	if (m_accessToken != NULL) {
		delete m_accessToken;
		m_accessToken = NULL;
	}
	if (m_refreshToken != NULL) {
		delete m_refreshToken;
		m_refreshToken = NULL;
	}
}

CalendarOAuth2Auth::~CalendarOAuth2Auth()
{
	ClearTokens();
}

bool CalendarOAuth2Auth::HasRefreshToken() const
{
	return m_refreshToken != NULL;
}

int CalendarOAuth2Auth::GetAuthType() const
{
	return 2;
}

void CalendarOAuth2Auth::SetAccessToken(CalendarAccessToken *accessToken)
{
	if (m_accessToken != NULL)
		delete m_accessToken;
	m_accessToken = accessToken;
}

CalendarAccessToken *CalendarOAuth2Auth::GetAccessToken() const
{
	return m_accessToken;
}

CalendarRefreshToken *CalendarOAuth2Auth::GetRefreshToken() const
{
	return m_refreshToken;
}

const paf::string &CalendarOAuth2Auth::GetClientId() const
{
	return m_clientId;
}

paf::string CalendarOAuth2Auth::GetClientSecret() const
{
	return m_clientSecret;
}

void CalendarOAuth2Auth::SetClientId(const paf::string &clientId)
{
	m_clientId = clientId;
}

void CalendarOAuth2Auth::SetClientSecret(const paf::string &clientSecret)
{
	m_clientSecret = clientSecret;
}

CalendarAuthCode::CalendarAuthCode(const paf::string &value)
	: m_value(value)
{
}

CalendarAuthCode::~CalendarAuthCode()
{
}

const paf::string &CalendarAuthCode::GetString() const
{
	return m_value;
}

CalendarAccessToken::CalendarAccessToken(const paf::string &value)
	: m_value(value)
{
}

const paf::string &CalendarAccessToken::GetString() const
{
	return m_value;
}

const paf::string &CalendarRefreshToken::GetString() const
{
	return m_value;
}
