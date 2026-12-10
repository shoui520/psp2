/*
 * Sony CalendarCore Wave 3A-2 account authentication, OAuth2/Basic auth,
 * web browser launcher, AppEvent observer, and sync policy definitions
 * reconstructed from vs0:sys/external/libcdlg_calendar_review.suprx
 * (0x810622d4..0x81062a40, 0x81063c22..0x8106579c, 0x8106629c..0x81066b0e,
 *  0x81067610..0x81069500, 0x810b9370..0x810baff8).
 */
#ifndef CALENDAR_REVIEW_CALENDAR_ACCOUNT_AUTH_TYPES_H
#define CALENDAR_REVIEW_CALENDAR_ACCOUNT_AUTH_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <apputil.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include <datetime/datetime.h>
#include <file/httpfile.h>
#include <job/job.h>
#include <timer/timer.h>
#include <timer/timerlistener.h>

#include "../../photoreview_dialog/src/event_dispatcher.h"
#include "calendar_core_types.h"
#include "calendar_db_types.h"
#include "calendar_schedule_dao.h"

#define CAL_ERR_INTERNAL	((int32_t)0x80108613)
#define CAL_ERR_NOT_FOUND	((int32_t)0x80108620)

/* ============================================================================
 * App Auth Info Checker (calendar_app_auth_checker.cpp: 0x810622d4..0x81062a40)
 * ============================================================================ */

class ICalendarAppAuthChecker {
public:
	virtual ~ICalendarAppAuthChecker() {}
	virtual int CheckAppAuthInfo() = 0;
};

class ICalendarAppAuthCheckerImpl : public ICalendarAppAuthChecker {
public:
	virtual __attribute__((noinline)) ~ICalendarAppAuthCheckerImpl() {}
	virtual int CheckAppAuthInfo() = 0;
	virtual int GetCurrentAppAuthInfo(CalendarAppAuthInfo *outInfo) = 0;
	virtual int GetStoredAppAuthInfo(CalendarAppAuthInfo *outInfo) = 0;
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info) = 0;
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info) = 0;
};

class CalendarAccountServiceImpl : public ICalendarAppAuthCheckerImpl {
public:
	CalendarAccountServiceImpl();
	virtual ~CalendarAccountServiceImpl();

	virtual int CheckAppAuthInfo();
	virtual int GetCurrentAppAuthInfo(CalendarAppAuthInfo *outInfo);
	virtual int GetStoredAppAuthInfo(CalendarAppAuthInfo *outInfo);
	virtual int InsertAppAuthInfo(const CalendarAppAuthInfo *info);
	virtual int UpdateAppAuthInfo(const CalendarAppAuthInfo *info);

private:
	int CompareOpenPsId(const CalendarAppAuthInfo *stored,
			    const CalendarAppAuthInfo *current);
	int CompareNpAccountId(const CalendarAppAuthInfo *stored,
			       const CalendarAppAuthInfo *current);
};

class CalendarAccountServiceProxy : public ICalendarAccountService {
public:
	CalendarAccountServiceProxy();
	virtual ~CalendarAccountServiceProxy();

	virtual int CheckAppAuthInfo();

	ICalendarAppAuthCheckerImpl *m_impl;		/* +0x04 (4B) */
};

/* ============================================================================
 * Account List, Auth Callbacks & Auth Requests (calendar_account_auth_mgr.cpp)
 * ============================================================================ */

class CalendarAccountList {
public:
	CalendarAccountList() : m_items() {}
	virtual ~CalendarAccountList() {}

	bool Add(CalendarAccount *account);

	paf::vector<CalendarAccount *> m_items;		/* +0x04 (16B) */
};

struct CalendarAccountAuthEvent {
	int32_t result;
	int32_t accountIdLow;
};

class IAuthCallback {
public:
	virtual void OnAuthResult(int status, paf::common::SharedPtr<ICalendarAuth> auth) = 0;
	virtual ~IAuthCallback() {}
};

class CalendarAccountAuthImpl;

class AuthCallbackAdapter : public IAuthCallback {
public:
	explicit AuthCallbackAdapter(CalendarAccountAuthImpl *owner);
	virtual void OnAuthResult(int status, paf::common::SharedPtr<ICalendarAuth> auth);
	virtual ~AuthCallbackAdapter() {}

	CalendarAccountAuthImpl *m_owner;		/* +0x04 (4B) */
};

class IAuthRequest {
public:
	virtual ~IAuthRequest() {}
	virtual int GetType() const = 0;
	virtual const paf::string &GetUrl() const = 0;
	virtual IAuthCallback *GetCallback() const = 0;
};

class AuthRequestBase : public IAuthRequest {
public:
	AuthRequestBase(const paf::string &url, IAuthCallback *callback)
		: m_url(url)
		, m_callback(callback)
	{
	}
	virtual ~AuthRequestBase()
	{
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
	}

	virtual int GetType() const { return 0; }
	virtual const paf::string &GetUrl() const { return m_url; }
	virtual IAuthCallback *GetCallback() const { return m_callback; }

	paf::string m_url;				/* +0x04 (12B) */
	IAuthCallback *m_callback;			/* +0x10 (4B) */
};

class BasicAuthRequest : public AuthRequestBase {
public:
	BasicAuthRequest(const paf::string &url, IAuthCallback *callback,
			 const paf::string &user, const paf::string &password)
		: AuthRequestBase(url, callback)
		, m_user(user)
		, m_password(password)
	{
	}
	virtual ~BasicAuthRequest() {}

	virtual int GetType() const { return 1; }

	paf::string m_user;				/* +0x14 (12B) */
	paf::string m_password;				/* +0x20 (12B) */
};

class OAuth2AuthRequest : public AuthRequestBase {
public:
	explicit OAuth2AuthRequest(IAuthCallback *callback)
		: AuthRequestBase(paf::string(""), callback)
	{
	}
	virtual ~OAuth2AuthRequest() {}

	virtual int GetType() const { return 2; }
};

/* ============================================================================
 * Account Auth Manager, Proxy, Impl, Locator & Handler Factory
 * ============================================================================ */

PAF_VECTOR_NOINLINE_RESERVE_TYPE(CalendarAccount, paf::allocator<CalendarAccount>)
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarAccount, paf::allocator<CalendarAccount>)

class ICalendarAccountAuth {
public:
	virtual ~ICalendarAccountAuth() {}
	virtual int Initialize() = 0;
	virtual int Terminate() = 0;
	virtual int LoadAccounts() = 0;
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer) = 0;
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount,
				   bool fromCache) = 0;
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts) = 0;
	virtual int GetAccountList(CalendarAccountList *outList) = 0;
	virtual int DeleteAccount(int64_t accountId) = 0;
	virtual int GetDefaultAccountId() = 0;
	virtual int GetRecommendedAccountId() = 0;
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password) = 0;
	virtual int RefreshAuth(CalendarAccount *account) = 0;
	virtual int InitDefaultAccounts() = 0;
};

class ICalendarAccountAuthImpl {
public:
	virtual ~ICalendarAccountAuthImpl() {}
	virtual int Initialize() = 0;
	virtual int Terminate() = 0;
	virtual int LoadAccounts() = 0;
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer) = 0;
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount,
				   bool fromCache) = 0;
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts) = 0;
	virtual int GetAccountList(CalendarAccountList *outList) = 0;
	virtual int DeleteAccount(int64_t accountId) = 0;
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password) = 0;
	virtual int RefreshAuth(CalendarAccount *account, const paf::string &password) = 0;
	virtual int GetDefaultAccountId() = 0;
	virtual int GetRecommendedAccountId() = 0;
	virtual int InitDefaultAccounts() = 0;
};

class CalendarAccountAuthImpl : public ICalendarAccountAuthImpl, public EventDispatcher {
public:
	CalendarAccountAuthImpl();
	virtual ~CalendarAccountAuthImpl();

	virtual int Initialize();
	virtual int Terminate();
	virtual int LoadAccounts();
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount,
				   bool fromCache);
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountList(CalendarAccountList *outList);
	virtual int DeleteAccount(int64_t accountId);
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password);
	virtual int RefreshAuth(CalendarAccount *account, const paf::string &password);
	virtual int GetDefaultAccountId() { return 1; }
	virtual int GetRecommendedAccountId() { return 2; }
	virtual int InitDefaultAccounts();
	virtual void OnAuthComplete(int status, paf::common::SharedPtr<ICalendarAuth> auth);

private:
	int StartAuthRequest(ICalendarAccountInit *init);
	int FindDuplicateAccount(ICalendarAccountInit *init, int64_t *outAccountId);
	int UpdateAccountAuth(int64_t accountId, const CalendarAccount *account);
	int BuildAccountFromInit(ICalendarAccountInit *init,
				 paf::common::SharedPtr<ICalendarAuth> auth,
				 CalendarAccount *outAccount);

	paf::vector<CalendarAccount> m_accounts;	/* +0x24 (16B) */
	IAccountDao *m_accountDao;			/* +0x34 (4B) */
	ICalendarAccountInit *m_pendingInit;		/* +0x38 (4B) */
	EventDispatcher *m_observer;			/* +0x3C (4B) */
	AuthRequestBase *m_authReq;			/* +0x40 (4B) */
};

class CalendarAccountAuthProxy : public ICalendarAccountAuth {
public:
	CalendarAccountAuthProxy();
	virtual ~CalendarAccountAuthProxy();

	virtual int Initialize();
	virtual int Terminate();
	virtual int LoadAccounts();
	virtual int AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer);
	virtual int GetAccountById(int64_t accountId, CalendarAccount *outAccount,
				   bool fromCache);
	virtual int CopyAccounts(paf::vector<CalendarAccount> *outAccounts);
	virtual int GetAccountList(CalendarAccountList *outList);
	virtual int DeleteAccount(int64_t accountId);
	virtual int GetDefaultAccountId();
	virtual int GetRecommendedAccountId();
	virtual int RefreshAccountById(int64_t accountId, const paf::string &password);
	virtual int RefreshAuth(CalendarAccount *account);
	virtual int InitDefaultAccounts();

	ICalendarAccountAuthImpl *m_impl;		/* +0x04 (4B) */
};

class CalendarAccountAuthLocator {
public:
	CalendarAccountAuthLocator() : m_auth(NULL) {}
	virtual ~CalendarAccountAuthLocator();

	static CalendarAccountAuthLocator *Instance();
	static bool DestroyInstance();

	ICalendarAccountAuth *GetAuth();

	ICalendarAccountAuth *m_auth;			/* +0x04 (4B) */

private:
	static CalendarAccountAuthLocator *s_instance;
};

/* ============================================================================
 * Auth Starters & Executors (calendar_basic_auth.cpp / calendar_oauth2_auth.cpp)
 * ============================================================================ */

class IAuthStarter {
public:
	virtual ~IAuthStarter() {}
	virtual int Start(AuthRequestBase *request) = 0;
};

class AuthStarterBase : public IAuthStarter {
public:
	AuthStarterBase();
	virtual ~AuthStarterBase();

	virtual int Start(AuthRequestBase *request);
};

class OAuth2AuthStarter : public AuthStarterBase {
public:
	OAuth2AuthStarter();
	virtual ~OAuth2AuthStarter();

	virtual int RefreshAccessToken(CalendarRefreshToken *refreshToken,
				       CalendarAccessToken **outAccessToken);
};

class IAuthExecutor {
public:
	virtual ~IAuthExecutor() {}
	virtual int Execute(AuthRequestBase *request) = 0;
};

class AuthExecutorBase : public IAuthExecutor {
public:
	AuthExecutorBase();
	virtual ~AuthExecutorBase();

	virtual int Execute(AuthRequestBase *request);
};

class BasicAuthExecutor : public AuthExecutorBase {
public:
	BasicAuthExecutor();
	virtual ~BasicAuthExecutor();

	virtual int Execute(AuthRequestBase *request);
	virtual paf::common::SharedPtr<ICalendarAuth> CreateBasicAuth(BasicAuthRequest *request);

	CalDavClient m_caldavClient;			/* +0x04 (4B) */
};

class AuthHandlerFactory {
public:
	AuthHandlerFactory()
		: m_basicStarter(NULL)
		, m_oauthStarter(NULL)
		, m_nullExec(NULL)
		, m_basicExec(NULL)
		, m_oauthExec(NULL)
	{
	}
	virtual ~AuthHandlerFactory();

	static AuthHandlerFactory *Instance();

	IAuthStarter *GetAuthStartHandler(int authType);
	IAuthExecutor *GetAuthExecHandler(int authType);

	IAuthStarter *m_basicStarter;			/* +0x04 (4B) */
	IAuthStarter *m_oauthStarter;			/* +0x08 (4B) */
	IAuthExecutor *m_nullExec;			/* +0x0C (4B) */
	IAuthExecutor *m_basicExec;			/* +0x10 (4B) */
	IAuthExecutor *m_oauthExec;			/* +0x14 (4B) */

private:
	static AuthHandlerFactory *s_instance;
};

/* ============================================================================
 * AppEvent Observer Registry & Google OAuth2 Client (calendar_google_oauth2.cpp)
 * ============================================================================ */

class IAppEventObserver {
public:
	virtual SceAppUtilAppEventType GetEventType() = 0;
	virtual void OnAppEvent(SceAppUtilAppEventParam *eventParam) = 0;
	virtual ~IAppEventObserver() {}
};

class AppEventObserverRegistry {
public:
	AppEventObserverRegistry() : m_observers() {}

	static AppEventObserverRegistry *Instance();

	void Register(IAppEventObserver *observer);
	void Unregister(IAppEventObserver *observer);
	int PollEvents();
	bool IsEmpty() const;

	paf::vector<IAppEventObserver *> m_observers;	/* +0x00 (16B) */

private:
	static AppEventObserverRegistry *s_instance;
};

struct OAuth2TokenJsonParam {
	const char *jsonText;				/* +0x00 (4B) */
	paf::string accessToken;			/* +0x04 (12B) */
	paf::string refreshToken;			/* +0x10 (12B) */
	paf::string tokenType;				/* +0x1C (12B) */
};

struct OAuth2TokenExchangeParam {
	paf::string authCode;				/* +0x00 (12B) */
	paf::string accessToken;			/* +0x0C (12B) */
	paf::string refreshToken;			/* +0x18 (12B) */
	paf::string tokenType;				/* +0x24 (12B) */
};

struct OAuth2TokenRefreshParam {
	paf::string refreshToken;			/* +0x00 (12B) */
	paf::string accessToken;			/* +0x0C (12B) */
	paf::datetime::DateTime expiresAt;		/* +0x18 (24B) */
	paf::string tokenType;				/* +0x30 (12B) */
};

class IOAuth2Client {
public:
	virtual ~IOAuth2Client() {}
};

class OAuth2ClientBase : public IOAuth2Client {
public:
	OAuth2ClientBase();
	virtual ~OAuth2ClientBase();

	virtual int ParseAuthCode(const paf::string &query, paf::string &outCode) = 0;
	virtual void GetClientCredentials(int32_t modelType, int32_t regionCode,
					  paf::string &outClientId,
					  paf::string &outClientSecret);

	int OpenTokenPost(paf::HttpFile *httpFile, const char *postBody);
	int ParseTokenJson(OAuth2TokenJsonParam *param, bool requireRefreshToken);
	int ExchangeAuthCode(OAuth2TokenExchangeParam *param);
	int RefreshAccessToken(OAuth2TokenRefreshParam *param);
	const char *ReadTrimmedLine(char *buf, SceSize dataLen, SceSize maxLen,
				    paf::string &outLine, int *outErr);
	int ParseUserInfoChunk(char *buf, SceSize dataLen, SceSize maxLen,
			       paf::string &outUser, paf::string &outDomain);
	int ParseUserInfoStream(paf::HttpFile *httpFile, paf::string &outUser,
				paf::string &outDomain);
	int FetchUserEmail(const paf::string &accessToken, paf::string &outUser,
			   paf::string &outDomain);

	int32_t m_reserved;				/* +0x04 (4B) */
	paf::string m_tokenEndpoint;			/* +0x08 (12B) */
	paf::string m_redirectUri;			/* +0x14 (12B) */
	paf::vector<paf::string> m_scopes;		/* +0x20 (16B) */
};

class GoogleOAuth2Client : public OAuth2ClientBase {
public:
	GoogleOAuth2Client();
	virtual ~GoogleOAuth2Client();

	virtual int ParseAuthCode(const paf::string &query, paf::string &outCode);
	virtual void GetClientCredentials(int32_t modelType, int32_t regionCode,
					  paf::string &outClientId,
					  paf::string &outClientSecret);
};

/* ============================================================================
 * WebBrowser Auth Launcher, Token Proxy & OAuth2 Executor (calendar_oauth2_auth.cpp)
 * ============================================================================ */

class IWebBrowserAuthCallback {
public:
	virtual void OnWebBrowserCallback(const char *callbackUrl, IAuthCallback *authCb) = 0;
	virtual ~IWebBrowserAuthCallback() {}
};

class IWebBrowserAuthLauncher {
public:
	virtual int Launch(IWebBrowserAuthCallback *browserCb, IAuthCallback *authCb,
			   const paf::string &clientId) = 0;
	virtual const char *BuildAuthUrl(const paf::string &clientId) = 0;
	virtual const char *GetRedirectUri() = 0;
	virtual ~IWebBrowserAuthLauncher() {}
};

class WebBrowserAuthLauncherBase;

class WebBrowserTimeoutListener : public paf::TimerListener {
public:
	explicit WebBrowserTimeoutListener(WebBrowserAuthLauncherBase *owner);
	virtual ~WebBrowserTimeoutListener();
	virtual void OnFinish(void *tick_context, void *user_context);

	bool m_registered;				/* +0x0C (1B) */
};

class AppEventUpdateObserverJob : public paf::common::SlotJobItem {
public:
	AppEventUpdateObserverJob()
		: paf::common::SlotJobItem("AppEventUpdateObserverJob", NULL)
	{
	}
	virtual ~AppEventUpdateObserverJob() {}
	virtual int Run();
	virtual void Finish(int /*result*/) {}
};

class WebBrowserAuthLauncherBase : public IWebBrowserAuthLauncher, public IAppEventObserver {
public:
	WebBrowserAuthLauncherBase();
	virtual ~WebBrowserAuthLauncherBase();

	virtual int Launch(IWebBrowserAuthCallback *browserCb, IAuthCallback *authCb,
			   const paf::string &clientId);
	virtual SceAppUtilAppEventType GetEventType();
	virtual void OnAppEvent(SceAppUtilAppEventParam *eventParam);

	void OnTimeout();

private:
	void StartObserverJob();

	IWebBrowserAuthCallback *m_browserCb;		/* +0x08 (4B) */
	IAuthCallback *m_authCb;			/* +0x0C (4B) */
	paf::common::JobSlots m_jobSlots;		/* +0x10 (24B) */
	WebBrowserTimeoutListener *m_timeoutListener;	/* +0x28 (4B) */
	paf::job::JobQueue *m_jobQueue;			/* +0x2C (4B) */
};

class GoogleWebBrowserLauncher : public WebBrowserAuthLauncherBase {
public:
	GoogleWebBrowserLauncher();
	virtual ~GoogleWebBrowserLauncher();

	virtual const char *BuildAuthUrl(const paf::string &clientId);
	virtual const char *GetRedirectUri();
};

class IOAuth2TokenClientProxy {
public:
	virtual ~IOAuth2TokenClientProxy() {}
	virtual void CreateClient() = 0;
};

class OAuth2TokenClientProxy : public IOAuth2TokenClientProxy {
public:
	OAuth2TokenClientProxy();
	virtual ~OAuth2TokenClientProxy();

	virtual void CreateClient();

	int ExchangeAuthCode(CalendarAuthCode *authCode,
			     paf::common::SharedPtr<ICalendarAuth> *outAuth);
	int ParseAuthCode(const paf::string &query, paf::string &outCode);
	int RefreshAccessToken(CalendarRefreshToken *refreshToken,
			       CalendarAccessToken **outAccessToken);
	int FetchUserEmail(const paf::string &accessToken, paf::string &outUser,
			   paf::string &outDomain);
	void GetClientCredentials(int32_t modelType, int32_t regionCode,
				  paf::string &outClientId, paf::string &outClientSecret);

	OAuth2ClientBase *m_client;			/* +0x04 (4B) */
};

class OAuth2AuthExecutor;

class OAuth2AuthJob : public paf::job::JobItem {
public:
	OAuth2AuthJob(IAuthCallback *authCb, OAuth2AuthExecutor *executor);
	virtual ~OAuth2AuthJob();

	virtual int Run();
	virtual void Finish(int result);

	IAuthCallback *m_slotCallback;			/* +0x1C (4B) */
	IAuthCallback *m_authCallback;			/* +0x20 (4B) */
	OAuth2AuthExecutor *m_executor;			/* +0x24 (4B) */
	int32_t m_status;				/* +0x28 (4B) */
	paf::common::SharedPtr<ICalendarAuth> m_auth;	/* +0x2C (8B) */
};

class OAuth2AuthExecutor : public AuthExecutorBase, public IWebBrowserAuthCallback {
public:
	OAuth2AuthExecutor();
	virtual ~OAuth2AuthExecutor();

	virtual int Execute(AuthRequestBase *request);
	virtual int RefreshAccessToken(CalendarRefreshToken *refreshToken,
				       CalendarAccessToken **outAccessToken);
	virtual void OnWebBrowserCallback(const char *callbackUrl, IAuthCallback *authCb);
	virtual CalendarAuthCode *ExtractAuthCode(const char *callbackUrl);
	virtual int ExchangeToken(paf::common::SharedPtr<ICalendarAuth> *outAuth);

	int ExchangeAndFetchEmail(paf::common::SharedPtr<ICalendarAuth> *outAuth);
	void NotifyResult(IAuthCallback *authCb, int status,
			  paf::common::SharedPtr<ICalendarAuth> auth);

private:
	void EnqueueExchangeJob(IAuthCallback *authCb);

	GoogleWebBrowserLauncher m_browser;		/* +0x08 (48B) */
	paf::common::JobSlots m_jobSlots;		/* +0x38 (24B) */
	OAuth2TokenClientProxy m_tokenProxy;		/* +0x50 (8B) */
	CalendarAuthCode *m_authCode;			/* +0x58 (4B) */
	paf::job::JobQueue *m_jobQueue;			/* +0x5C (4B) */
};

/* ============================================================================
 * Sync Policy / AppState Helper (calendar_url_sync_helper.cpp)
 * ============================================================================ */

class CalendarSyncPolicyHelper {
public:
	CalendarSyncPolicyHelper();
	virtual ~CalendarSyncPolicyHelper();

	virtual bool GetAppState(CalendarAppState *outState);
	virtual bool InsertAppState(const CalendarAppState *state);
	virtual int UpdateAppStateFlag(const CalendarAppState *state, int flagIndex);

	int InitDefaultFlags();
	bool GetIsOperatingRecommended(bool *outVal);
	bool GetIsNotifiedRecommended(bool *outVal);
	bool GetIsInitFinished(bool *outVal);
	bool GetExistUnseenRecommended(bool *outVal);
	int SetIsOperatingRecommended(bool val);
	int SetIsNotifiedRecommended(bool val);
	int SetIsInitFinished(bool val);
	int SetExistUnseenRecommended(bool val);
};

/* Layout verification checks against Sony's 3.650.011-CEX binary */
typedef char ICalendarAccountInitSizeCheck[sizeof(ICalendarAccountInit) == 44 ? 1 : -1];
typedef char CalendarBasicAccountInitSizeCheck[sizeof(CalendarBasicAccountInit) == 56 ? 1 : -1];
typedef char CalendarAccountServiceProxySizeCheck[sizeof(CalendarAccountServiceProxy) == 8 ? 1 : -1];
typedef char CalendarAccountAuthImplSizeCheck[sizeof(CalendarAccountAuthImpl) == 68 ? 1 : -1];
typedef char AuthRequestBaseSizeCheck[sizeof(AuthRequestBase) == 20 ? 1 : -1];
typedef char BasicAuthRequestSizeCheck[sizeof(BasicAuthRequest) == 44 ? 1 : -1];
typedef char AuthHandlerFactorySizeCheck[sizeof(AuthHandlerFactory) == 24 ? 1 : -1];
typedef char BasicAuthExecutorSizeCheck[sizeof(BasicAuthExecutor) == 8 ? 1 : -1];
typedef char WebBrowserTimeoutListenerSizeCheck[sizeof(WebBrowserTimeoutListener) == 16 ? 1 : -1];
typedef char AppEventUpdateObserverJobSizeCheck[sizeof(AppEventUpdateObserverJob) == 32 ? 1 : -1];
typedef char WebBrowserAuthLauncherBaseSizeCheck[sizeof(WebBrowserAuthLauncherBase) == 48 ? 1 : -1];
typedef char OAuth2TokenClientProxySizeCheck[sizeof(OAuth2TokenClientProxy) == 8 ? 1 : -1];
typedef char OAuth2AuthJobSizeCheck[sizeof(OAuth2AuthJob) == 52 ? 1 : -1];
typedef char OAuth2AuthExecutorSizeCheck[sizeof(OAuth2AuthExecutor) == 96 ? 1 : -1];
typedef char AppEventObserverRegistrySizeCheck[sizeof(AppEventObserverRegistry) == 16 ? 1 : -1];
typedef char OAuth2ClientBaseSizeCheck[sizeof(OAuth2ClientBase) == 48 ? 1 : -1];
typedef char GoogleOAuth2ClientSizeCheck[sizeof(GoogleOAuth2Client) == 48 ? 1 : -1];
typedef char CalDavRequestContextSizeCheck[sizeof(CalDavRequestContext) == 48 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_ACCOUNT_AUTH_TYPES_H */
