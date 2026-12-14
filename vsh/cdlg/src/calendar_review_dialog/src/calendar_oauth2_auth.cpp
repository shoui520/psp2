/*
 * Sony CalendarCore OAuth2AuthStarter, OAuth2AuthExecutor, OAuth2AuthJob,
 * WebBrowserAuthLauncherBase, GoogleWebBrowserLauncher, WebBrowserTimeoutListener,
 * AppEventUpdateObserverJob, and OAuth2TokenClientProxy (0x81067610..0x810687b4).
 */
#include <std/stdio.h>
#include <std/string.h>
#include <apputil.h>
#include <vsh/app/common/include/apputil/apputil_internal.h>
#include <system/system.h>
#include <thread/thread.h>
#include <timer/timerlistenerlist.h>
#include <url/url.h>

#include "calendar_account_auth_types.h"

/* Google OAuth2 authorization URL static cache (0x8115ac00 / 0x81170868) */
static bool s_googleAuthUrlNeedsInit = true;
static char s_googleAuthUrlBuf[0x800];

/* ============================================================================
 * OAuth2AuthStarter (0x81067610..0x81067680)
 * ============================================================================ */

/* 0x81067610 */
OAuth2AuthStarter::OAuth2AuthStarter()
{
}

/* 0x81067628 / 0x81067644 */
OAuth2AuthStarter::~OAuth2AuthStarter()
{
}

/* 0x81067664 */
int OAuth2AuthStarter::RefreshAccessToken(CalendarRefreshToken *refreshToken,
					  CalendarAccessToken **outAccessToken)
{
	AuthHandlerFactory *factory = AuthHandlerFactory::Instance();
	OAuth2AuthExecutor *executor =
		static_cast<OAuth2AuthExecutor *>(factory->GetAuthExecHandler(2));
	return executor->RefreshAccessToken(refreshToken, outAccessToken);
}

/* ============================================================================
 * OAuth2AuthExecutor & OAuth2AuthJob (0x81067680..0x81067e14)
 * ============================================================================ */

/* 0x81067680 */
OAuth2AuthExecutor::OAuth2AuthExecutor()
	: m_browser()
	, m_jobSlots()
	, m_tokenProxy()
	, m_authCode(NULL)
	, m_jobQueue(NULL)
{
	m_tokenProxy.CreateClient();
	if (m_jobQueue == NULL) {
		paf::job::JobQueue::Option opt;
		opt.priority = 0x10000100;
		opt.stackSize = 10000;
		m_jobQueue = new paf::job::JobQueue("SceAuthenticateHandlerOAuthJobQueue", &opt);
	}
}

/* 0x8106771c / 0x81067762 */
OAuth2AuthExecutor::~OAuth2AuthExecutor()
{
}

/* 0x810677ae */
int OAuth2AuthExecutor::Execute(AuthRequestBase *request)
{
	IAuthCallback *cb = request->GetCallback();
	if (cb == NULL)
		return 4;

	paf::string clientId("");
	paf::string clientSecret("");
	int32_t modelType = paf::system::Model::GetType();
	int32_t regionCode = CalendarSystemInfo::Instance()->m_region;
	m_tokenProxy.GetClientCredentials(modelType, regionCode, clientId, clientSecret);

	return m_browser.Launch(this, cb, clientId);
}

/* 0x8106787c */
int OAuth2AuthExecutor::RefreshAccessToken(CalendarRefreshToken *refreshToken,
					   CalendarAccessToken **outAccessToken)
{
	return m_tokenProxy.RefreshAccessToken(refreshToken, outAccessToken);
}

/* 0x81067886 */
__attribute__((noinline)) OAuth2AuthJob::OAuth2AuthJob(IAuthCallback *authCb, OAuth2AuthExecutor *executor)
	: paf::job::JobItem("AuthenticatingHandlerOAuth", NULL)
	, m_slotCallback(authCb)
	, m_authCallback(authCb)
	, m_executor(executor)
	, m_status(0)
	, m_auth()
{
}

/* 0x81067cae / 0x81067d1e */
OAuth2AuthJob::~OAuth2AuthJob()
{
	m_auth.reset();
}

/* 0x81067d2e */
int OAuth2AuthJob::Run()
{
	if (m_executor != NULL)
		m_status = m_executor->ExchangeAndFetchEmail(&m_auth);
	return 0;
}

/* 0x81067d44 */
void OAuth2AuthJob::Finish(int /*result*/)
{
	if (m_executor != NULL)
		m_executor->NotifyResult(m_authCallback, m_status, m_auth);
}

/* 0x810678bc */
void OAuth2AuthExecutor::EnqueueExchangeJob(IAuthCallback *authCb)
{
	paf::common::SharedPtr<paf::job::JobItem> item(new OAuth2AuthJob(authCb, this));
	m_jobSlots.Enqueue(0, m_jobQueue, item);
}

/* 0x8106798e */
void OAuth2AuthExecutor::OnWebBrowserCallback(const char *callbackUrl, IAuthCallback *authCb)
{
	m_authCode = ExtractAuthCode(callbackUrl);
	EnqueueExchangeJob(authCb);
}

/* 0x810679a8 */
CalendarAuthCode *OAuth2AuthExecutor::ExtractAuthCode(const char *callbackUrl)
{
	paf::string urlStr;
	if (callbackUrl != NULL)
		urlStr.assign(callbackUrl, sce_paf_strlen(callbackUrl));
	else
		urlStr.assign(NULL, 0);

	paf::Url parsedUrl(urlStr);
	paf::string query = parsedUrl.GetQueryString();
	paf::string code;
	if (m_tokenProxy.ParseAuthCode(query, code) != 0)
		return NULL;
	return new CalendarAuthCode(code);
}

/* 0x81067ace */
int OAuth2AuthExecutor::ExchangeAndFetchEmail(paf::common::SharedPtr<ICalendarAuth> *outAuth)
{
	int ret = ExchangeToken(outAuth);
	if (ret != 0) {
		outAuth->reset();
		return ret;
	}

	CalendarOAuth2Auth *oauth = static_cast<CalendarOAuth2Auth *>(outAuth->get());
	if (oauth != NULL) {
		paf::string user;
		paf::string domain;
		const paf::string &accessToken = oauth->GetAccessToken()->GetString();
		ret = m_tokenProxy.FetchUserEmail(accessToken, user, domain);
		if (ret == 0) {
			oauth->SetClientId(user);
			oauth->SetClientSecret(domain);
		}
	}
	return ret;
}

/* 0x81067bd4 */
int OAuth2AuthExecutor::ExchangeToken(paf::common::SharedPtr<ICalendarAuth> *outAuth)
{
	return m_tokenProxy.ExchangeAuthCode(m_authCode, outAuth);
}

/* 0x81067be6 */
void OAuth2AuthExecutor::NotifyResult(IAuthCallback *authCb, int status,
				      paf::common::SharedPtr<ICalendarAuth> auth)
{
	if (m_authCode != NULL) {
		delete m_authCode;
		m_authCode = NULL;
	}
	if (authCb != NULL)
		authCb->OnAuthResult(status, auth);
}

/* ============================================================================
 * WebBrowserAuthLauncherBase, TimeoutListener & GoogleWebBrowserLauncher
 * (0x81067e14..0x810683ec)
 * ============================================================================ */

/* 0x810f341c */
int AppEventUpdateObserverJob::Run()
{
	int ret = 0;
	while (true) {
		if (!AppEventObserverRegistry::Instance()->IsEmpty())
			ret = AppEventObserverRegistry::Instance()->PollEvents();
		if (ret == 0)
			break;
		paf::thread::Sleep(10);
	}
	return 0;
}

/* 0x81067e14 / 0x81067e9a */
__attribute__((noinline)) WebBrowserAuthLauncherBase::WebBrowserAuthLauncherBase()
	: m_browserCb(NULL)
	, m_authCb(NULL)
	, m_jobSlots()
	, m_timeoutListener(NULL)
	, m_jobQueue(NULL)
{
	AppEventObserverRegistry::Instance()->Register(this);

	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	opt.stackSize = 20000;
	m_jobQueue = new paf::job::JobQueue("SceAuthenticateWebBrowserJobQueue", &opt);
}

/* 0x81067ea4 / 0x81067f1e / 0x81067f2e */
__attribute__((noinline)) WebBrowserAuthLauncherBase::~WebBrowserAuthLauncherBase()
{
	AppEventObserverRegistry::Instance()->Unregister(this);

	if (m_timeoutListener != NULL) {
		if (m_timeoutListener->m_registered) {
			paf::TimerListenerList::s_default_list->Unregister(m_timeoutListener);
			m_timeoutListener->m_registered = false;
		}
		if (m_timeoutListener != NULL)
			delete m_timeoutListener;
		m_timeoutListener = NULL;
	}
	m_jobSlots.CancelAll();
}

/* 0x81067f38 */
WebBrowserTimeoutListener::WebBrowserTimeoutListener(WebBrowserAuthLauncherBase *owner)
	: paf::TimerListener(new paf::Timer(1500.0f, paf::Timer::FUNC_LINEAR,
					    paf::Timer::REPEAT_NONE, -1, NULL),
			     owner)
	, m_registered(false)
{
}

/* 0x81068254 / 0x81068270 */
WebBrowserTimeoutListener::~WebBrowserTimeoutListener()
{
}

/* 0x81068292 */
void WebBrowserTimeoutListener::OnFinish(void * /*tick_context*/, void * /*user_context*/)
{
	if (m_registered) {
		paf::TimerListenerList::s_default_list->Unregister(this);
		m_registered = false;
	}
	WebBrowserAuthLauncherBase *owner = static_cast<WebBrowserAuthLauncherBase *>(m_data);
	if (owner != NULL)
		owner->OnTimeout();
}

/* 0x81067fc8 */
void WebBrowserAuthLauncherBase::StartObserverJob()
{
	paf::common::SharedPtr<paf::job::JobItem> item(new AppEventUpdateObserverJob());
	m_jobSlots.Enqueue(0, m_jobQueue, item);
}

/* 0x810680ac */
int WebBrowserAuthLauncherBase::Launch(IWebBrowserAuthCallback *browserCb, IAuthCallback *authCb,
				       const paf::string &clientId)
{
	if (browserCb == NULL)
		return 4;

	m_browserCb = browserCb;
	m_authCb = authCb;

	const char *authUrl = BuildAuthUrl(clientId);
	const char *redirectUri = GetRedirectUri();

	SceAppUtilWebBrowserCBLimitedParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.wbstr = reinterpret_cast<const SceChar8 *>(authUrl);
	param.wbstrLength = sce_paf_strlen(authUrl);
	param.cbstr = reinterpret_cast<const SceChar8 *>(redirectUri);
	param.cbstrLength = sce_paf_strlen(redirectUri);
	param.launchMode = 1;

	if (SceAppUtilWebBrowserCBLimited_3ED8F841(&param) != 0) {
		sce_paf_printf_dummy();
		return 3;
	}

	StartObserverJob();
	if (m_timeoutListener == NULL) {
		m_timeoutListener = new WebBrowserTimeoutListener(this);
		if (!m_timeoutListener->m_registered) {
			paf::TimerListenerList::ListenerParam listenerParam(
				m_timeoutListener, true, NULL, NULL);
			paf::TimerListenerList::s_default_list->Register(listenerParam);
			m_timeoutListener->m_registered = true;
		}
	}
	return 0;
}

/* 0x81068182 */
SceAppUtilAppEventType WebBrowserAuthLauncherBase::GetEventType()
{
	return 15;
}

/* 0x81068186 */
void WebBrowserAuthLauncherBase::OnAppEvent(SceAppUtilAppEventParam *eventParam)
{
	SceAppUtilWebBrowserEventParam wbEvent;
	if (m_browserCb != NULL &&
	    sceAppUtilAppEventParseWebBrowser(eventParam, &wbEvent) == 0) {
		if (m_timeoutListener != NULL) {
			if (m_timeoutListener->m_registered) {
				paf::TimerListenerList::s_default_list->Unregister(
					m_timeoutListener);
				m_timeoutListener->m_registered = false;
			}
			if (m_timeoutListener != NULL)
				delete m_timeoutListener;
			m_timeoutListener = NULL;
		}
		m_jobSlots.CancelAll();
		m_browserCb->OnWebBrowserCallback(
			reinterpret_cast<const char *>(wbEvent.param), m_authCb);
		m_browserCb = NULL;
		m_authCb = NULL;
	}
}

/* 0x8106820c */
void WebBrowserAuthLauncherBase::OnTimeout()
{
	if (m_timeoutListener != NULL) {
		if (m_timeoutListener->m_registered) {
			paf::TimerListenerList::s_default_list->Unregister(m_timeoutListener);
			m_timeoutListener->m_registered = false;
		}
		if (m_timeoutListener != NULL)
			delete m_timeoutListener;
		m_timeoutListener = NULL;
	}
	if (m_browserCb != NULL) {
		m_browserCb->OnWebBrowserCallback(NULL, m_authCb);
		m_browserCb = NULL;
		m_authCb = NULL;
	}
}

/* 0x810682f0 */
__attribute__((noinline)) GoogleWebBrowserLauncher::GoogleWebBrowserLauncher()
{
}

/* 0x81068310 / 0x81068332 */
GoogleWebBrowserLauncher::~GoogleWebBrowserLauncher()
{
}

/* 0x8106835a */
const char *GoogleWebBrowserLauncher::BuildAuthUrl(const paf::string &clientId)
{
	if (s_googleAuthUrlNeedsInit) {
		sce_paf_snprintf(
			s_googleAuthUrlBuf, sizeof(s_googleAuthUrlBuf),
			"%s?redirect_uri=%s&response_type=code&client_id=%s"
			"&approval_prompt=force&scope=%s %s&access_type=offline",
			"https://accounts.google.com/o/oauth2/auth",
			"https%3A%2F%2Fvitacalendar.dl.playstation.net"
			"%2Fvitacalendar%2Fauthorized.html",
			clientId.c_str(),
			"email",
			"https%3A%2F%2Fwww.googleapis.com%2Fauth%2Fcalendar");
		s_googleAuthUrlNeedsInit = false;
	}
	return s_googleAuthUrlBuf;
}

/* 0x810683c4 */
const char *GoogleWebBrowserLauncher::GetRedirectUri()
{
	return "https://vitacalendar.dl.playstation.net/vitacalendar/authorized.html";
}

/* ============================================================================
 * OAuth2TokenClientProxy (0x810683ec..0x810687b4)
 * ============================================================================ */

/* 0x810683ec */
__attribute__((noinline)) OAuth2TokenClientProxy::OAuth2TokenClientProxy()
	: m_client(NULL)
{
}

/* 0x810683fc / 0x8106842e */
OAuth2TokenClientProxy::~OAuth2TokenClientProxy()
{
	if (m_client != NULL) {
		delete m_client;
		m_client = NULL;
	}
}

/* 0x81068466 */
void OAuth2TokenClientProxy::CreateClient()
{
	m_client = new GoogleOAuth2Client();
}

/* 0x81068480 */
int OAuth2TokenClientProxy::ExchangeAuthCode(CalendarAuthCode *authCode,
					     paf::common::SharedPtr<ICalendarAuth> *outAuth)
{
	if (authCode == NULL)
		return 2;

	OAuth2TokenExchangeParam param;
	param.authCode = authCode->GetString();

	int ret = m_client->ExchangeAuthCode(&param);
	if (ret == 0) {
		CalendarAccessToken *accessTok = new CalendarAccessToken(param.accessToken);
		CalendarRefreshToken *refreshTok = new CalendarRefreshToken(param.refreshToken);
		paf::common::SharedPtr<CalendarOAuth2Auth> oauth(
			new CalendarOAuth2Auth(accessTok, refreshTok));
		*outAuth = oauth;
	}
	return ret;
}

/* 0x810686a2 */
__attribute__((noinline)) int OAuth2TokenClientProxy::ParseAuthCode(const paf::string &query, paf::string &outCode)
{
	return m_client->ParseAuthCode(query, outCode);
}

/* 0x810686ae */
int OAuth2TokenClientProxy::RefreshAccessToken(CalendarRefreshToken *refreshToken,
					       CalendarAccessToken **outAccessToken)
{
	if (refreshToken == NULL)
		return 1;

	OAuth2TokenRefreshParam param;
	param.refreshToken = refreshToken->GetString();

	int ret = m_client->RefreshAccessToken(&param);
	if (ret == 0)
		*outAccessToken = new CalendarAccessToken(param.accessToken);
	return ret;
}

/* 0x81068794 */
__attribute__((noinline)) int OAuth2TokenClientProxy::FetchUserEmail(const paf::string &accessToken, paf::string &outUser,
					   paf::string &outDomain)
{
	return m_client->FetchUserEmail(accessToken, outUser, outDomain);
}

/* 0x8106879e */
__attribute__((noinline)) void OAuth2TokenClientProxy::GetClientCredentials(int32_t modelType, int32_t regionCode,
						  paf::string &outClientId,
						  paf::string &outClientSecret)
{
	m_client->GetClientCredentials(modelType, regionCode, outClientId, outClientSecret);
}
