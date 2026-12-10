/*
 * Sony CalendarCore CalendarAccountAuthProxy, CalendarAccountAuthImpl,
 * AuthCallbackAdapter, CalendarAccountList, and AuthHandlerFactory
 * (0x81063de8..0x8106579c).
 */
#include <std/string.h>

#include "calendar_account_auth_types.h"

/* Account auth error codes */
#define CAL_ERR_ACCOUNT_LIMIT		((int32_t)0x80108661)
#define CAL_ERR_AUTH_FAILED		((int32_t)0x80108670)
#define CAL_ERR_ACCOUNT_DUPLICATE	((int32_t)0x80108672)
#define CAL_ERR_AUTH_CANCELED		((int32_t)0x80108673)
#define CAL_ERR_AUTH_USERINFO		((int32_t)0x80108674)
#define CAL_ERR_AUTH_TOKEN		((int32_t)0x80108675)
#define CAL_ERR_AUTH_NETWORK		((int32_t)0x80108617)

/* Default recommended account display name (0x81121664: UTF-8) */
static const char kRecommendedAccountName[] =
	"PlayStation\xc2\xae\xe3\x81\xab\xe9\x96\xa2\xe9\x80\xa3\xe3\x81\x99"
	"\xe3\x82\x8b\xe3\x81\x8a\xe3\x81\x99\xe3\x81\x99\xe3\x82\x81";

static const paf::string kGoogleCalDavBaseUrl(
	"https://apidata.googleusercontent.com/caldav/v2/");

void CalInitAccountFromInit(CalendarAccount *outAccount, const ICalendarAccountInit *init);

/* ============================================================================
 * CalendarAccountAuthProxy (0x81063de8..0x81064004)
 * ============================================================================ */

/* 0x81063de8 */
CalendarAccountAuthProxy::CalendarAccountAuthProxy()
	: m_impl(new CalendarAccountAuthImpl())
{
}

/* 0x81063e14 / 0x81063e3e */
CalendarAccountAuthProxy::~CalendarAccountAuthProxy()
{
	if (m_impl != NULL)
		delete m_impl;
}

/* 0x81063e6e */
int CalendarAccountAuthProxy::Initialize()
{
	if (m_impl != NULL)
		return m_impl->Initialize();
	return CAL_ERR_INTERNAL;
}

/* 0x81063e88 */
int CalendarAccountAuthProxy::Terminate()
{
	if (m_impl != NULL)
		return m_impl->Terminate();
	return CAL_ERR_INTERNAL;
}

/* 0x81063ea2 */
int CalendarAccountAuthProxy::LoadAccounts()
{
	if (m_impl != NULL)
		return m_impl->LoadAccounts();
	return CAL_ERR_INTERNAL;
}

/* 0x81063ebc */
int CalendarAccountAuthProxy::AuthenticateAccount(ICalendarAccountInit *init,
						  EventDispatcher *observer)
{
	if (m_impl != NULL)
		return m_impl->AuthenticateAccount(init, observer);
	return CAL_ERR_INTERNAL;
}

/* 0x81063ed6 */
int CalendarAccountAuthProxy::GetAccountById(int64_t accountId, CalendarAccount *outAccount,
					     bool fromCache)
{
	if (m_impl != NULL)
		return m_impl->GetAccountById(accountId, outAccount, fromCache);
	return CAL_ERR_INTERNAL;
}

/* 0x81063f08 */
int CalendarAccountAuthProxy::CopyAccounts(paf::vector<CalendarAccount> *outAccounts)
{
	if (m_impl != NULL)
		return m_impl->CopyAccounts(outAccounts);
	return CAL_ERR_INTERNAL;
}

/* 0x81063f22 */
int CalendarAccountAuthProxy::GetAccountList(CalendarAccountList *outList)
{
	if (m_impl != NULL)
		return m_impl->GetAccountList(outList);
	return CAL_ERR_INTERNAL;
}

/* 0x81063f3c */
int CalendarAccountAuthProxy::DeleteAccount(int64_t accountId)
{
	if (m_impl != NULL)
		return m_impl->DeleteAccount(accountId);
	return CAL_ERR_INTERNAL;
}

/* 0x81063f56 */
int CalendarAccountAuthProxy::GetDefaultAccountId()
{
	return m_impl->GetDefaultAccountId();
}

/* 0x81063f62 */
int CalendarAccountAuthProxy::GetRecommendedAccountId()
{
	return m_impl->GetRecommendedAccountId();
}

/* 0x81063f6e */
int CalendarAccountAuthProxy::RefreshAccountById(int64_t accountId, const paf::string &password)
{
	return m_impl->RefreshAccountById(accountId, password);
}

/* 0x81063f82 */
int CalendarAccountAuthProxy::RefreshAuth(CalendarAccount *account)
{
	paf::string emptyPassword("");
	return m_impl->RefreshAuth(account, emptyPassword);
}

/* 0x81063ff8 */
int CalendarAccountAuthProxy::InitDefaultAccounts()
{
	return m_impl->InitDefaultAccounts();
}

/* ============================================================================
 * CalendarAccountAuthImpl (0x81064004..0x8106554a)
 * ============================================================================ */

/* 0x81064004 */
CalendarAccountAuthImpl::CalendarAccountAuthImpl()
	: m_accounts()
	, m_accountDao(NULL)
	, m_pendingInit(NULL)
	, m_observer(NULL)
	, m_authReq(NULL)
{
}

/* 0x81064042 / 0x810640ec */
CalendarAccountAuthImpl::~CalendarAccountAuthImpl()
{
	m_accounts.clear();
	m_pendingInit = NULL;
	m_observer = NULL;
	if (m_authReq != NULL) {
		delete m_authReq;
		m_authReq = NULL;
	}
	AccountDaoLocator::DestroyInstance();
}

/* 0x810640fc */
int CalendarAccountAuthImpl::Initialize()
{
	m_accountDao = AccountDaoLocator::Instance()->GetDao();
	return 0;
}

/* 0x8106410e */
int CalendarAccountAuthImpl::Terminate()
{
	return 0;
}

/* 0x81064112 */
int CalendarAccountAuthImpl::LoadAccounts()
{
	if (m_accountDao != NULL)
		return m_accountDao->GetAllAccounts(&m_accounts);
	return 0;
}

/* 0x8106412e */
int CalendarAccountAuthImpl::StartAuthRequest(ICalendarAccountInit *init)
{
	if (m_authReq != NULL) {
		delete m_authReq;
		m_authReq = NULL;
	}

	int32_t providerType = init->GetProviderType();
	if (providerType == 0 || providerType == 2) {
		m_authReq = new AuthRequestBase(init->GetPath(),
						new AuthCallbackAdapter(this));
	} else if (providerType == 1) {
		if (init != NULL) {
			CalendarBasicAccountInit *basicInit =
				static_cast<CalendarBasicAccountInit *>(init);
			m_authReq = new BasicAuthRequest(init->GetPath(),
							 new AuthCallbackAdapter(this),
							 init->GetUser(),
							 basicInit->m_password);
		}
	} else if (providerType == 3) {
		m_authReq = new OAuth2AuthRequest(new AuthCallbackAdapter(this));
	}

	AuthHandlerFactory *factory = AuthHandlerFactory::Instance();
	IAuthStarter *starter = factory->GetAuthStartHandler(m_authReq->GetType());
	if (starter->Start(m_authReq) != 0)
		return CAL_ERR_AUTH_FAILED;
	return 0;
}

/* 0x810643b6 */
int CalendarAccountAuthImpl::FindDuplicateAccount(ICalendarAccountInit *init, int64_t *outAccountId)
{
	for (paf::vector<CalendarAccount>::iterator it = m_accounts.begin();
	     it != m_accounts.end(); ++it) {
		if (init->GetProviderType() == it->m_providerType &&
		    sce_paf_strcmp(init->GetUser().c_str(), it->m_user.c_str()) == 0 &&
		    sce_paf_strcmp(init->GetDomain().c_str(), it->m_domain.c_str()) == 0) {
			*outAccountId = it->m_accountId;
			return CAL_ERR_ACCOUNT_DUPLICATE;
		}
	}
	return 0;
}

/* 0x81064436 */
int CalendarAccountAuthImpl::AuthenticateAccount(ICalendarAccountInit *init,
						 EventDispatcher *observer)
{
	m_pendingInit = init;
	m_observer = observer;

	unsigned int externalCount = 0;
	for (paf::vector<CalendarAccount>::iterator it = m_accounts.begin();
	     it != m_accounts.end(); ++it) {
		if (it->m_providerType == 1 || it->m_providerType == 3)
			++externalCount;
	}
	if (externalCount >= 10)
		return CAL_ERR_ACCOUNT_LIMIT;

	if (init->GetProviderType() != 3) {
		int64_t existingId = 0;
		int dupRet = FindDuplicateAccount(init, &existingId);
		if (dupRet != 0)
			return dupRet;
	}

	return StartAuthRequest(init);
}

/* 0x810644ca */
int CalendarAccountAuthImpl::GetAccountById(int64_t accountId, CalendarAccount *outAccount,
					    bool fromCache)
{
	if (!fromCache) {
		if (m_accountDao != NULL)
			return m_accountDao->GetAccountById(accountId, outAccount);
		return CAL_ERR_INTERNAL;
	}

	for (paf::vector<CalendarAccount>::iterator it = m_accounts.begin();
	     it != m_accounts.end(); ++it) {
		if (accountId == it->m_accountId) {
			*outAccount = *it;
			return 0;
		}
	}
	return CAL_ERR_INTERNAL;
}

/* 0x810645c8 */
int CalendarAccountAuthImpl::CopyAccounts(paf::vector<CalendarAccount> *outAccounts)
{
	paf::vector<CalendarAccount> copy(m_accounts);
	outAccounts->swap(copy);
	return 0;
}

/* 0x81064638 */
int CalendarAccountAuthImpl::GetAccountList(CalendarAccountList *outList)
{
	for (paf::vector<CalendarAccount>::iterator it = m_accounts.begin();
	     it != m_accounts.end(); ++it) {
		CalendarAccount *cloned = new CalendarAccount();
		*cloned = *it;
		outList->Add(cloned);
	}
	return 0;
}

/* 0x81064738 */
int CalendarAccountAuthImpl::DeleteAccount(int64_t accountId)
{
	for (paf::vector<CalendarAccount>::iterator it = m_accounts.begin();
	     it != m_accounts.end(); ++it) {
		if (accountId == it->m_accountId) {
			int ret = m_accountDao->DeleteAccount(accountId);
			if (ret == 0) {
				paf::vector<CalendarAccount>::iterator next = it;
				++next;
				m_accounts.erase(it, next);
			}
			return ret;
		}
	}
	return 0;
}

/* 0x810647c6 */
int CalendarAccountAuthImpl::RefreshAccountById(int64_t accountId, const paf::string &password)
{
	CalendarAccount account;
	int ret = GetAccountById(accountId, &account, true);
	if (ret == 0)
		ret = RefreshAuth(&account, password);
	return ret;
}

/* 0x81064830 */
int CalendarAccountAuthImpl::UpdateAccountAuth(int64_t accountId, const CalendarAccount *account)
{
	for (size_t i = 0; i < m_accounts.size(); ++i) {
		if (accountId == m_accounts[i].m_accountId) {
			int ret = m_accountDao->UpdateAccountToken(accountId, account);
			m_accounts[i].SetAuth(account->GetAuth());
			return ret;
		}
	}
	return CAL_ERR_INTERNAL;
}

/* 0x8106498e */
int CalendarAccountAuthImpl::RefreshAuth(CalendarAccount *account, const paf::string &password)
{
	paf::common::SharedPtr<ICalendarAuth> auth = account->GetAuth();
	if (auth.get() == NULL)
		return CAL_ERR_INTERNAL;

	int authType = auth->GetAuthType();
	if (authType == 1) {
		m_pendingInit = new CalendarBasicAccountInit(
			account->m_user, account->m_domain, 1, account->m_path, password);
		return StartAuthRequest(m_pendingInit);
	}

	if (authType == 2) {
		CalendarOAuth2Auth *oauth = static_cast<CalendarOAuth2Auth *>(auth.get());
		AuthHandlerFactory *factory = AuthHandlerFactory::Instance();
		IAuthStarter *starter = factory->GetAuthStartHandler(oauth->GetAuthType());
		if (starter == NULL)
			return CAL_ERR_INTERNAL;

		OAuth2AuthStarter *oauthStarter = static_cast<OAuth2AuthStarter *>(starter);
		CalendarAccessToken *newAccessToken = NULL;
		int ret = oauthStarter->RefreshAccessToken(oauth->GetRefreshToken(),
							   &newAccessToken);
		if (ret == 0) {
			oauth->SetAccessToken(newAccessToken);
			account->SetAuth(auth);
			ret = UpdateAccountAuth(account->m_accountId, account);
		}
		return ret;
	}

	return 0;
}

/* 0x81064c42 */
int CalendarAccountAuthImpl::BuildAccountFromInit(ICalendarAccountInit *init,
						  paf::common::SharedPtr<ICalendarAuth> auth,
						  CalendarAccount *outAccount)
{
	if (init == NULL)
		return CAL_ERR_INTERNAL;

	CalendarAccount built;
	CalInitAccountFromInit(&built, init);
	*outAccount = built;

	if (auth.get() != NULL) {
		if (auth->GetAuthType() == 1) {
			if (auth.get() == NULL)
				return CAL_ERR_INTERNAL;
			outAccount->SetAuth(auth);
		} else if (auth->GetAuthType() == 2) {
			if (auth.get() == NULL)
				return CAL_ERR_INTERNAL;
			outAccount->SetAuth(auth);
			CalendarOAuth2Auth *oauth =
				static_cast<CalendarOAuth2Auth *>(auth.get());
			outAccount->m_user = oauth->GetClientId();
			outAccount->m_domain = oauth->GetClientSecret();
			init->m_user = oauth->GetClientId();
			init->m_domain = oauth->GetClientSecret();
		}
	}
	return 0;
}

/* 0x81065018 */
int CalendarAccountAuthImpl::InitDefaultAccounts()
{
	if (m_accounts.size() != 0)
		return 0;

	paf::string emptyPath("");
	paf::string defaultUser("VITA DEFAULT");
	paf::string emptyDomain("");
	ICalendarAccountInit *defaultInit =
		new ICalendarAccountInit(defaultUser, emptyDomain, 0, emptyPath);

	CalendarAccount defaultAccount;
	paf::common::SharedPtr<ICalendarAuth> noAuth;
	int ret = BuildAccountFromInit(defaultInit, noAuth, &defaultAccount);
	if (ret == 0)
		m_accountDao->InsertAccount(&defaultAccount);
	if (defaultInit != NULL)
		delete defaultInit;

	paf::string recPath("");
	paf::string recUser(kRecommendedAccountName);
	paf::string recDomain("");
	ICalendarAccountInit *recInit =
		new ICalendarAccountInit(recUser, recDomain, 2, recPath);

	CalendarAccount recAccount;
	paf::common::SharedPtr<ICalendarAuth> noAuth2;
	ret = BuildAccountFromInit(recInit, noAuth2, &recAccount);
	if (ret == 0)
		ret = m_accountDao->InsertAccount(&recAccount);
	if (recInit != NULL)
		delete recInit;

	return ret;
}

/* 0x8106535e */
void CalendarAccountAuthImpl::OnAuthComplete(int status,
					     paf::common::SharedPtr<ICalendarAuth> auth)
{
	int32_t errCode = CAL_ERR_INTERNAL;

	switch (status) {
	case 0: {
		CalendarAccount account;
		int ret = BuildAccountFromInit(m_pendingInit, auth, &account);
		if (ret == 0) {
			int64_t existingId = 0;
			if (FindDuplicateAccount(m_pendingInit, &existingId) ==
			    CAL_ERR_ACCOUNT_DUPLICATE) {
				ret = UpdateAccountAuth(existingId, &account);
				account.m_accountId = existingId;
			} else {
				ret = m_accountDao->InsertAccount(&account);
				if (ret == 0)
					m_accounts.push_back(account);
			}
		}
		if (m_observer != NULL) {
			CalendarAccountAuthEvent evt;
			evt.result = ret;
			evt.accountIdLow = static_cast<int32_t>(account.m_accountId);
			m_observer->Notify(0, &evt);
			m_observer = NULL;
		}
		return;
	}
	case 1:
		errCode = CAL_ERR_AUTH_FAILED;
		break;
	case 2:
		errCode = CAL_ERR_AUTH_CANCELED;
		break;
	case 3:
		errCode = CAL_ERR_AUTH_NETWORK;
		break;
	case 5:
		errCode = CAL_ERR_AUTH_USERINFO;
		break;
	case 6:
		errCode = CAL_ERR_AUTH_TOKEN;
		break;
	default:
		break;
	}

	if (m_observer != NULL) {
		CalendarAccountAuthEvent evt;
		evt.result = errCode;
		evt.accountIdLow = 0;
		m_observer->Notify(0, &evt);
		m_observer = NULL;
	}
}
