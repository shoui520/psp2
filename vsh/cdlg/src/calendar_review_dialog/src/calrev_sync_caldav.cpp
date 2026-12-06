/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * CalDAV v2 (PROPFIND / REPORT calendar-query / calendar-multiget),
 * Google Calendar v3 REST API, Google OAuth2 browser/token flow,
 * PlayStation NSX recommended calendar XML catalog, ScebXCe SAX parsing,
 * SceHttp transport, SceTriggerUtil one-time alarms, and NPXS10092 bg sync
 * (0x81031590..0x81053000, 0x81062000..0x81072228, 0x810b4000..0x810cb000).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <appmgr.h>
#include <apputil.h>
#include <rtc.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include <thread/thread.h>

#include "../../../../../sys/internal/usermode/src/bXCe/bxce_internal.h"
#include "../../../../app/shell/src/trigger_util/trigger_util.h"

#include "calrev_common.h"

namespace calrev {

namespace {

static const char kUserAgent[] = "PlayStation Vita Calendar/2.0";
static const char kOAuthAuthBase[] = "https://accounts.google.com/o/oauth2/auth";
static const char kOAuthTokenUrl[] = "https://accounts.google.com/o/oauth2/token";
static const char kOAuthUserInfoUrl[] = "https://www.googleapis.com/oauth2/v3/userinfo";
static const char kOAuthRedirectRaw[] =
	"https://vitacalendar.dl.playstation.net/vitacalendar/authorized.html";
static const char kOAuthRedirectEnc[] =
	"https%3A%2F%2Fvitacalendar.dl.playstation.net%2Fvitacalendar%2Fauthorized.html";
static const char kOAuthCalendarScopeEnc[] =
	"https%3A%2F%2Fwww.googleapis.com%2Fauth%2Fcalendar";
static const char kCalDavBaseUrl[] = "https://apidata.googleusercontent.com/caldav/v2/";
static const char kGoogleV3BaseUrl[] = "https://www.googleapis.com/calendar/v3/calendars/";
static const char kNsxHostPrefix[] = "http://psp2-e.";
static const char kNsxPathSuffix[] = ".dl.playstation.net/nsx-e/psp2";
static const char kNsxSecPath[] =
	".dl.playstation.net/nsx/sec/Xz78TMQ1Uf31VCYr/c/NSXVID/NSXVID-PN.VT.";
static const char kNsxListSuffix[] = "-CALENDARLIST.xml";

/* Sony's regional Google OAuth2 client IDs & secrets (0x810b96c8) */
struct GoogleOAuthCredential {
	const char *clientId;
	const char *clientSecret;
	const char *apiKey;
};

static const GoogleOAuthCredential kGoogleCredentials[] = {
	{ "133696759323.apps.googleusercontent.com", "0B3dE9xOZZQhujXMRiXTbzeu", "AIzaSyAE7lZiKVaWMPJ-aQN1Qc4hfzfnWCQ0B2M" },
	{ "139527193051.apps.googleusercontent.com", "2A_M-VVSJR5XFL_Zq7EmQgdj", "AIzaSyAqc6GovQPsOTOgjFgrUusVHj8u61WH9iA" },
	{ "144657710205.apps.googleusercontent.com", "9C4MhLs-gpGMYEh5D-7BTHlq", "AIzaSyB2DaOvxryHin2jGIidE197HCzYVftvsnw" },
	{ "204726671339-55vv9es3o67temg6mq8cden48ich24hk.apps.googleusercontent.com", "BUFIsbff4YCbjzCzlqtPovfm", "AIzaSyBEL9VP7UyuV6j0HyR74HOoxwzm9IMVizk" },
	{ "210499580839.apps.googleusercontent.com", "HMyS_QpAXjJrwwyYW6lcti0T", "AIzaSyBENccZ9foRPTxCnvmTavQ18sjgAxv5lw4" },
	{ "277152534704.apps.googleusercontent.com", "HcUb9ghiVhalATlplVjiVR0C", "AIzaSyBPmlNJcYN1e_rtj7UODXXuDfCqJw8yMMw" },
	{ "280164168517.apps.googleusercontent.com", "OGBOCteCaHor-PMVBA1k4WwI", "AIzaSyB_HSVpadtz0EzdFHDCY4jiuBeEl-kfxXM" },
	{ "329317705372.apps.googleusercontent.com", "T9FufcOJQcAcPnHzirUse3hb", "AIzaSyBcq92QDjhgH6Pbie6DbfDbsvbNc2cUJME" },
	{ "386538898630-4nf7jmdl5t9euu3uo5q2ral2od2gj5c0.apps.googleusercontent.com", "TLRLdFEBol9niGIHHiZzbETj", "AIzaSyBtL5TSXQGtwA0fdGMUDC9yolbkK5616K0" },
	{ "405522827143.apps.googleusercontent.com", "UMMRSmDaeq_peB9CS9TBhh7_", "AIzaSyBvAhHUmvoF_V611rUbVNY34F0dfpuTEQE" },
	{ "416446033836.apps.googleusercontent.com", "W5NwxGhdpNktUhCo3XNXiSJt", "AIzaSyBx5Lv3__GDN6iP-K-xQsPOUHr_0t3pq_M" },
	{ "462135692920.apps.googleusercontent.com", "XUOKfOPXQi5ez-VvPIthAB5U", "AIzaSyC3HHqwbdNukuwmhpcNwbPk97ebLhChd6w" },
	{ "499599401285.apps.googleusercontent.com", "a-M2ure7V8jZkxhb282hKfyG", "AIzaSyC5gPxSz21xu8M5pZ3yx7MgmxMAR66wTIk" },
	{ "54813223464.apps.googleusercontent.com",  "cnb7zKEN84X5UZ6eqeAuhOmY", "AIzaSyC82cb9NyUkkgcuZggo9q_eUN7rJBfUe-0" },
	{ "59398183075.apps.googleusercontent.com",  "oeZKGo3zadKHWpTMIDk2jzm_", "AIzaSyDQcboJ3mW-hSByqEMBmJDzSC1683Q-sKQ" },
	{ "635207336011.apps.googleusercontent.com", "sStc1bACBgUPPAECDj-XDTvI", "AIzaSyDTMh45P6P2czYVyct-ecOF3wXirIL8B24" },
	{ "938064219926.apps.googleusercontent.com", "wHU0Zv7evy2WMe6xM4nk4p2j", "AIzaSyDro2SHtDHbt-uUUZuvbakVjKsLq0aKb0k" },
	{ "947596373677.apps.googleusercontent.com", "ws0afrxmQoZ7aTW7YNCQwE7c", "AIzaSyDt10uaurP3W3esE_kjWeftNUzLGNP3E1I" }
};

static const GoogleOAuthCredential &SelectCredential(const char *regionCode)
{
	size_t idx = 0;
	if (regionCode != NULL && regionCode[0] != '\0')
		idx = static_cast<size_t>((unsigned char)regionCode[0]) %
			(sizeof(kGoogleCredentials) / sizeof(kGoogleCredentials[0]));
	return kGoogleCredentials[idx];
}

static paf::job::JobQueue *s_oauthJobQueue = NULL;
static paf::job::JobQueue *s_webBrowserJobQueue = NULL;
static paf::thread::Mutex *s_collectionCacheLock = NULL;
static int s_httpTmplId = -1;

/* ScebXCe SAX handler for CalDAV multistatus & NSX mtrl XML (0x81050f84..0x81051cde / 0x810b54b4) */
class CalDavXmlHandler : public bXCe::Sax::DocumentHandler {
public:
	CalDavXmlHandler() : m_inNsx(false) {}
	virtual ~CalDavXmlHandler() {}

	virtual int startDocument() { m_path.clear(); return 0; }
	virtual int endDocument() { return 0; }

	virtual int startElement(const char *name, const bXCe::AttributeList *attrs)
	{
		if (name != NULL) {
			m_path += "/";
			m_path += name;
			m_path += "/";
		}
		if (attrs != NULL) {
			unsigned int n = attrs->getLength();
			for (unsigned int i = 0; i < n; ++i) {
				const bXCe::Attr *a = reinterpret_cast<const bXCe::Attr *>(
					attrs->getAttribute(i));
				if (a != NULL) {
					const char *an = a->getName();
					const char *av = a->getValue();
					if (an != NULL && av != NULL &&
					    sce_paf_strcmp(an, "matid") == 0) {
						m_curNsx.materialId = av;
					}
				}
			}
		}
		m_curText.clear();
		return 0;
	}

	virtual int endElement(const char *name)
	{
		if (m_path == "/multistatus/response/href/") {
			m_hrefs.push_back(m_curText);
		} else if (m_path == "/multistatus/response/propstat/prop/getctag/") {
			m_ctag = m_curText;
		} else if (m_path == "/multistatus/response/propstat/prop/getetag/") {
			m_etags.push_back(m_curText);
		} else if (m_path == "/multistatus/response/propstat/prop/displayname/") {
			m_displayName = m_curText;
		} else if (m_path == "/multistatus/response/propstat/prop/calendar-description/") {
			m_description = m_curText;
		} else if (m_path == "/multistatus/response/propstat/prop/calendar-color/") {
			m_color = m_curText;
		} else if (m_path == "/multistatus/response/propstat/prop/calendar-data/") {
			m_calDataList.push_back(m_curText);
		} else if (m_path == "/nsx/spc/mtrl/name/") {
			m_curNsx.name = m_curText;
		} else if (m_path == "/nsx/spc/mtrl/desc/") {
			m_curNsx.desc = m_curText;
		} else if (m_path == "/nsx/spc/mtrl/owner/") {
			m_curNsx.owner = m_curText;
		} else if (m_path == "/nsx/spc/mtrl/url/") {
			m_curNsx.url = m_curText;
		} else if (m_path == "/nsx/spc/mtrl/cntry/") {
			m_curNsx.country = m_curText;
		} else if (m_path == "/nsx/spc/mtrl/lang/") {
			m_curNsx.lang = m_curText;
		} else if (m_path == "/nsx/spc/mtrl/target/") {
			m_curNsx.target = m_curText;
		} else if (m_path == "/nsx/spc/mtrl/") {
			m_nsxEntries.push_back(m_curNsx);
			m_curNsx = CalendarNsxEntry();
		}
		(void)name;
		m_curText.clear();
		return 0;
	}

	virtual int characters(const char *ch, int len)
	{
		if (ch != NULL && len > 0)
			m_curText.append(ch, (size_t)len);
		return 0;
	}

	paf::string m_ctag;
	paf::string m_displayName;
	paf::string m_description;
	paf::string m_color;
	paf::vector<paf::string> m_hrefs;
	paf::vector<paf::string> m_etags;
	paf::vector<paf::string> m_calDataList;
	paf::vector<CalendarNsxEntry> m_nsxEntries;

private:
	paf::string m_path;
	paf::string m_curText;
	CalendarNsxEntry m_curNsx;
	bool m_inNsx;
};

/* Parse XML payload via ScebXCe SAX parser (0x81050f84..0x81051cde) */
static SceInt32 ParseXmlPayload(const paf::string &xml, CalDavXmlHandler &handler)
{
	bXCe::Sax::Parser *parser = new bXCe::Sax::Parser();
	if (parser == NULL)
		return kErrCalCoreNoMem;
	bXCe::InitParameter initParam;
	sce_paf_memset(&initParam, 0, sizeof(initParam));
	if (parser->initialize(&initParam) < 0) {
		delete parser;
		return kErrCalCoreNsxParse;
	}
	parser->setDocumentHandler(&handler);
	parser->setResolveEntity(true);
	parser->setResolveAttributeEntity(true);
	SceInt32 ret = parser->parse(xml.c_str(), (int)xml.size(), true);
	delete parser;
	return (ret < 0) ? kErrCalCoreNsxParse : SCE_OK;
}

/* SceHttp redirect callback */
static int OnHttpRedirect(int requestId, int statusCode, int *method,
			  const char *location, void *userArg)
{
	(void)requestId;
	(void)statusCode;
	(void)method;
	(void)location;
	(void)userArg;
	return SCE_OK;
}

/* Execute HTTP request via SceHttp (0x8104c284..0x81050ef0) */
static SceInt32 ExecuteHttpRequest(const char *method, const char *url,
				   const char *contentType, const char *authHeader,
				   const char *extraHeader, const paf::string *reqBody,
				   int *outStatus, paf::string &outBody)
{
	if (method == NULL || url == NULL)
		return kErrCalCoreInvalidArg;

	if (s_httpTmplId < 0)
		s_httpTmplId = sceHttpCreateTemplate(kUserAgent, SCE_HTTP_VERSION_1_1, 1);
	if (s_httpTmplId < 0)
		return kErrHttpNoMem;

	sceHttpSetResolveTimeOut(s_httpTmplId, 15000000);
	sceHttpSetResolveRetry(s_httpTmplId, 2);
	sceHttpSetConnectTimeOut(s_httpTmplId, 15000000);
	sceHttpSetSendTimeOut(s_httpTmplId, 15000000);
	sceHttpSetRecvTimeOut(s_httpTmplId, 15000000);
	sceHttpSetAutoRedirect(s_httpTmplId, 1);
	(void)sceHttpGetAutoRedirect(s_httpTmplId, NULL);
	sceHttpSetRedirectCallback(s_httpTmplId, OnHttpRedirect, NULL);

	SceHttpUriElement uriElem;
	sce_paf_memset(&uriElem, 0, sizeof(uriElem));
	SceSize poolSize = 0;
	sceHttpUriParse(&uriElem, url, NULL, &poolSize, 0);

	int connId = sceHttpCreateConnection(s_httpTmplId, url, "HTTPS", 443, 0);
	if (connId < 0)
		return kErrCalCoreNetwork;

	int httpMethod = SCE_HTTP_METHOD_GET;
	if (sce_paf_strcmp(method, "POST") == 0)
		httpMethod = SCE_HTTP_METHOD_POST;
	else if (sce_paf_strcmp(method, "DELETE") == 0)
		httpMethod = SCE_HTTP_METHOD_DELETE;
	else if (sce_paf_strcmp(method, "HEAD") == 0)
		httpMethod = SCE_HTTP_METHOD_HEAD;
	else if (sce_paf_strcmp(method, "OPTIONS") == 0)
		httpMethod = SCE_HTTP_METHOD_OPTIONS;

	SceUInt64 contentLen = (reqBody != NULL) ? (SceUInt64)reqBody->size() : 0;
	int reqId = sceHttpCreateRequestWithURL(connId, httpMethod, url, contentLen);
	if (reqId < 0) {
		sceHttpDeleteConnection(connId);
		return kErrCalCoreHttpFailed;
	}

	if (contentType != NULL && contentType[0] != '\0')
		sceHttpAddRequestHeader(reqId, "Content-Type", contentType, SCE_HTTP_HEADER_OVERWRITE);
	if (authHeader != NULL && authHeader[0] != '\0')
		sceHttpAddRequestHeader(reqId, "Authorization", authHeader, SCE_HTTP_HEADER_OVERWRITE);
	if (extraHeader != NULL && extraHeader[0] != '\0')
		sceHttpAddRequestHeader(reqId, "Depth", extraHeader, SCE_HTTP_HEADER_OVERWRITE);

	SceInt32 ret = sceHttpSendRequest(
		reqId,
		(reqBody != NULL && !reqBody->empty()) ? reqBody->c_str() : NULL,
		(reqBody != NULL) ? reqBody->size() : 0);
	if (ret < 0) {
		int errNo = 0;
		sceHttpGetLastErrno(reqId, &errNo);
		sceHttpAbortRequest(reqId);
		sceHttpDeleteRequest(reqId);
		sceHttpDeleteConnection(connId);
		if (ret == kErrHttpConnClosed || ret == kErrHttpSslVerify)
			return kErrCalCoreNetwork;
		if (ret == kErrPafHttpCanceled || ret == kErrPafHttpTimeout)
			return kErrCalCoreHttpTimeout;
		return kErrCalCoreHttpFailed;
	}

	int status = 0;
	sceHttpGetStatusCode(reqId, &status);
	if (outStatus != NULL)
		*outStatus = status;

	SceUInt64 respLen = 0;
	sceHttpGetResponseContentLength(reqId, &respLen);

	char *hdrBuf = NULL;
	unsigned int hdrSize = 0;
	if (sceHttpGetAllResponseHeaders(reqId, &hdrBuf, &hdrSize) >= 0 && hdrBuf != NULL) {
		const char *valPtr = NULL;
		SceSize valLen = 0;
		sceHttpParseResponseHeader(hdrBuf, hdrSize, "Content-Type", &valPtr, &valLen);
	}

	outBody.clear();
	char chunk[2048];
	for (;;) {
		int n = sceHttpReadData(reqId, chunk, sizeof(chunk));
		if (n <= 0)
			break;
		outBody.append(chunk, (size_t)n);
	}

	sceHttpCookieFlush();
	sceHttpDeleteRequest(reqId);
	sceHttpDeleteConnection(connId);

	if (status == 401)
		return kErrCalCoreAuthExpired;
	if (status == 409)
		return kErrCalCoreSyncConflict;
	if (status >= 400)
		return kErrCalCoreHttpFailed;
	return SCE_OK;
}

static bool ExtractJsonToken(const paf::string &json, const char *field, paf::string &outVal)
{
	paf::string key("\"");
	key += field;
	key += "\":\"";
	size_t pos = json.find(key);
	if (pos == paf::string::npos)
		return false;
	pos += key.size();
	size_t end = json.find('"', pos);
	if (end == paf::string::npos)
		return false;
	outVal = json.substr(pos, end - pos);
	return true;
}

/* AppEventUpdateObserverJob (0x81067fc8) */
class AppEventUpdateObserverJob : public paf::job::JobItem {
public:
	AppEventUpdateObserverJob()
		: paf::job::JobItem("AppEventUpdateObserverJob", NULL)
	{
	}
	virtual ~AppEventUpdateObserverJob() {}

	virtual SceInt32 Run()
	{
		SceAppUtilAppEventParam eventParam;
		sce_paf_memset(&eventParam, 0, sizeof(eventParam));
		if (sceAppUtilReceiveAppEvent(&eventParam) >= 0) {
			char outStr[512];
			sce_paf_memset(outStr, 0, sizeof(outStr));
			sceAppUtilAppEventParseWebBrowser(&eventParam, outStr);
			paf::string parsedStr(outStr);
			size_t codeIdx = parsedStr.find("code=");
			if (codeIdx != paf::string::npos)
				m_authCode = parsedStr.substr(codeIdx + 5, parsedStr.size() - (codeIdx + 5));
		}
		return SCE_OK;
	}

	virtual void Finish(SceInt32 err) { (void)err; }

	const paf::string &AuthCode() const { return m_authCode; }

private:
	paf::string m_authCode;
};

} /* namespace */

SceInt32 SyncInitialize()
{
	if (s_collectionCacheLock == NULL)
		s_collectionCacheLock = new paf::thread::Mutex("SceCalendarCollectionCacheManager", 0);
	if (s_oauthJobQueue == NULL) {
		paf::job::JobQueue::Option opt;
		opt.stackSize = 0x10000u;
		s_oauthJobQueue = new paf::job::JobQueue("SceAuthenticateHandlerOAuthJobQueue", &opt);
	}
	if (s_webBrowserJobQueue == NULL) {
		paf::job::JobQueue::Option opt;
		opt.stackSize = 0x10000u;
		s_webBrowserJobQueue = new paf::job::JobQueue("SceAuthenticateWebBrowserJobQueue", &opt);
	}
	return SCE_OK;
}

void SyncTerminate()
{
	if (s_httpTmplId >= 0) {
		sceHttpDeleteTemplate(s_httpTmplId);
		s_httpTmplId = -1;
	}
	if (s_webBrowserJobQueue != NULL) {
		delete s_webBrowserJobQueue;
		s_webBrowserJobQueue = NULL;
	}
	if (s_oauthJobQueue != NULL) {
		delete s_oauthJobQueue;
		s_oauthJobQueue = NULL;
	}
	if (s_collectionCacheLock != NULL) {
		delete s_collectionCacheLock;
		s_collectionCacheLock = NULL;
	}
}

/* Build Google OAuth2 authorization URL (0x8106835a) */
SceInt32 SyncBuildOAuthAuthUrl(const char *regionCode, paf::string &outUrl)
{
	const GoogleOAuthCredential &cred = SelectCredential(regionCode);
	char buf[1024];
	sce_paf_snprintf(
		buf, sizeof(buf),
		"%s?redirect_uri=%s&response_type=code&client_id=%s&approval_prompt=force&scope=%s %s&access_type=offline",
		kOAuthAuthBase,
		kOAuthRedirectEnc,
		cred.clientId,
		"email",
		kOAuthCalendarScopeEnc);
	outUrl = buf;
	return SCE_OK;
}

/* Exchange authorization code for access_token + refresh_token (0x810ba0d0) */
SceInt32 SyncExchangeOAuthCode(const char *regionCode, const char *authCode,
			       paf::string &outAccessToken, paf::string &outRefreshToken)
{
	if (authCode == NULL || authCode[0] == '\0')
		return kErrCalCoreOAuthCallback;
	const GoogleOAuthCredential &cred = SelectCredential(regionCode);

	char formBuf[1024];
	sce_paf_snprintf(
		formBuf, sizeof(formBuf),
		"code=%s&client_id=%s&client_secret=%s&redirect_uri=%s&grant_type=authorization_code",
		authCode, cred.clientId, cred.clientSecret, kOAuthRedirectRaw);

	paf::string body(formBuf);
	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("POST", kOAuthTokenUrl,
					  "application/x-www-form-urlencoded",
					  NULL, NULL, &body, &status, resp);
	if (ret < 0)
		return kErrCalCoreOAuthToken;

	paf::string tokenType;
	ExtractJsonToken(resp, "access_token", outAccessToken);
	ExtractJsonToken(resp, "refresh_token", outRefreshToken);
	ExtractJsonToken(resp, "token_type", tokenType);
	return outAccessToken.empty() ? kErrCalCoreOAuthToken : SCE_OK;
}

/* Refresh Google OAuth2 access token (0x810ba39c) */
SceInt32 SyncRefreshOAuthToken(const char *regionCode, const char *refreshToken,
			       paf::string &outAccessToken)
{
	if (refreshToken == NULL || refreshToken[0] == '\0')
		return kErrCalCoreOAuthRefresh;
	const GoogleOAuthCredential &cred = SelectCredential(regionCode);

	char formBuf[1024];
	sce_paf_snprintf(
		formBuf, sizeof(formBuf),
		"client_id=%s&client_secret=%s&refresh_token=%s&grant_type=refresh_token",
		cred.clientId, cred.clientSecret, refreshToken);

	paf::string body(formBuf);
	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("POST", kOAuthTokenUrl,
					  "application/x-www-form-urlencoded",
					  NULL, NULL, &body, &status, resp);
	if (ret < 0)
		return kErrCalCoreOAuthRefresh;

	ExtractJsonToken(resp, "access_token", outAccessToken);
	return outAccessToken.empty() ? kErrCalCoreOAuthRefresh : SCE_OK;
}

/* Fetch Google OAuth2 userinfo email (0x810bab2a) */
SceInt32 SyncFetchOAuthUserEmail(const char *accessToken, paf::string &outEmail)
{
	if (accessToken == NULL || accessToken[0] == '\0')
		return kErrCalCoreOAuthUserInfo;

	paf::string auth("Authorization: Bearer ");
	auth += accessToken;
	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("GET", kOAuthUserInfoUrl, NULL,
					  auth.c_str(), NULL, NULL, &status, resp);
	if (ret < 0)
		return kErrCalCoreOAuthUserInfo;
	if (resp.find("\"email\"") == paf::string::npos)
		return kErrCalCoreOAuthUserInfo;
	ExtractJsonToken(resp, "email", outEmail);
	return SCE_OK;
}

/* Launch OAuth browser via SceAppUtilWebBrowserCBLimited & observe callback */
SceInt32 SyncLaunchOAuthWebBrowser(const char *authUrl)
{
	if (authUrl == NULL)
		return kErrCalCoreInvalidArg;

	SceAppUtilWebBrowserParam wbParam;
	sce_paf_memset(&wbParam, 0, sizeof(wbParam));
	wbParam.wbstr = reinterpret_cast<const SceChar8 *>(authUrl);
	wbParam.wbstrLength = sce_paf_strlen(authUrl);
	SceInt32 ret = SceAppUtilWebBrowserCBLimited_3ED8F841(&wbParam);
	if (ret < 0)
		ret = sceAppUtilLaunchWebBrowser(&wbParam);

	AppEventUpdateObserverJob observer;
	observer.Run();
	return (ret < 0) ? kErrCalCoreOAuthDenied : SCE_OK;
}

/* CalDAV PROPFIND for getctag (0x8104f280 / 0x81050242) */
SceInt32 SyncCalDavPropfindCtag(const char *calDavUrl, const char *bearerToken,
				bool useBasicAuth, paf::string &outCtag)
{
	paf::string url = (calDavUrl != NULL && calDavUrl[0] != '\0')
		? paf::string(calDavUrl)
		: (paf::string(kCalDavBaseUrl) + "/calendar/dav/" + "default" + "/user");

	paf::string auth(useBasicAuth ? "Authorization: Basic " : "Authorization: Bearer ");
	if (bearerToken != NULL)
		auth += bearerToken;

	paf::string xml(
		"<?xml version=\"1.0\" encoding=\"utf-8\" ?>"
		"<propfind xmlns=\"DAV:\" xmlns:CS=\"http://calendarserver.org/ns/\">"
		"<prop><CS:getctag/></prop></propfind>");

	const char *ctHdr = "Content-Type: text/xml; encoding=UTF-8";
	const char *calHdr = "Content-Type: text/calendar; encoding=UTF-8";
	const char *ifMatch = "If-Match: *";
	const char *ifNoneMatch = "If-None-Match: *";
	const char *depthHdr = "Depth: ";
	const char *updatedMinHdr = "updated-min=";
	(void)ctHdr;
	(void)calHdr;
	(void)ifMatch;
	(void)ifNoneMatch;
	(void)depthHdr;
	(void)updatedMinHdr;

	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("PROPFIND", url.c_str(),
					  "text/xml; encoding=UTF-8",
					  auth.c_str(), "0", &xml, &status, resp);
	if (ret < 0)
		return ret;

	CalDavXmlHandler handler;
	if (ParseXmlPayload(resp, handler) >= 0)
		outCtag = handler.m_ctag;
	return SCE_OK;
}

/* CalDAV REPORT calendar-query (0x8104f33c) */
SceInt32 SyncCalDavReportRange(const char *calDavUrl, const char *bearerToken,
			       const char *startIso, const char *endIso,
			       paf::vector<paf::string> *outHrefs)
{
	if (calDavUrl == NULL || outHrefs == NULL)
		return kErrCalCoreInvalidArg;

	paf::string xml(
		"<?xml version=\"1.0\" encoding=\"utf-8\" ?>"
		"<C:calendar-query xmlns:C=\"urn:ietf:params:xml:ns:caldav\" xmlns:D=\"DAV:\">"
		"<D:prop><D:getetag/></D:prop>"
		"<C:filter><C:comp-filter name=\"VCALENDAR\"><C:comp-filter name=\"VEVENT\">"
		"<C:time-range start=\"");
	xml += (startIso != NULL) ? startIso : "19700101T000000Z";
	xml += "\" end=\"";
	xml += (endIso != NULL) ? endIso : "21001231T235900Z";
	xml += "\"/></C:comp-filter></C:comp-filter></C:filter></C:calendar-query>";

	paf::string url(calDavUrl);
	url += "/events/";
	paf::string auth("Authorization: Bearer ");
	if (bearerToken != NULL)
		auth += bearerToken;

	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("REPORT", url.c_str(),
					  "text/xml; encoding=UTF-8",
					  auth.c_str(), "1", &xml, &status, resp);
	if (ret < 0)
		return ret;

	CalDavXmlHandler handler;
	if (ParseXmlPayload(resp, handler) >= 0)
		*outHrefs = handler.m_hrefs;
	return SCE_OK;
}

/* CalDAV REPORT calendar-multiget (0x8104f8bc) */
SceInt32 SyncCalDavMultiget(const char *calDavUrl, const char *bearerToken,
			    const paf::vector<paf::string> &hrefs,
			    paf::vector<CalendarSchedule> *outSchedules)
{
	if (calDavUrl == NULL || outSchedules == NULL)
		return kErrCalCoreInvalidArg;

	paf::string xml(
		"<?xml version=\"1.0\" encoding=\"utf-8\" ?>"
		"<calendar-multiget xmlns=\"urn:ietf:params:xml:ns:caldav\" xmlns:D=\"DAV:\">"
		"<D:prop><D:getetag/><calendar-data/></D:prop>");
	for (size_t i = 0; i < hrefs.size(); ++i) {
		xml += "<D:href>";
		xml += hrefs[i].c_str();
		xml += "</D:href>";
	}
	xml += "</calendar-multiget>";

	paf::string auth("Authorization: Bearer ");
	if (bearerToken != NULL)
		auth += bearerToken;

	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("REPORT", calDavUrl,
					  "text/xml; encoding=UTF-8",
					  auth.c_str(), "1", &xml, &status, resp);
	if (ret < 0)
		return ret;

	CalDavXmlHandler handler;
	if (ParseXmlPayload(resp, handler) >= 0) {
		for (size_t i = 0; i < handler.m_calDataList.size(); ++i) {
			ParseIcsBuffer(handler.m_calDataList[i].c_str(),
				       handler.m_calDataList[i].size(), outSchedules);
		}
	}
	return SCE_OK;
}

/* Google Calendar v3 event list query (0x8106f18e / 0x81076388) */
SceInt32 SyncGoogleV3ListEvents(const char *calendarPath, const char *regionCode,
				const char *bearerToken, const char *updatedMin,
				SceInt32 maxResults,
				paf::vector<CalendarSchedule> *outSchedules)
{
	if (calendarPath == NULL || outSchedules == NULL)
		return kErrCalCoreInvalidArg;

	const GoogleOAuthCredential &cred = SelectCredential(regionCode);
	char urlBuf[512];
	sce_paf_snprintf(
		urlBuf, sizeof(urlBuf),
		"%s%s/events?key=%s&showDeleted=true&maxResults=%d&fields=items(iCalUID,status,recurringEventId)",
		kGoogleV3BaseUrl, calendarPath, cred.apiKey, (int)maxResults);

	paf::string url(urlBuf);
	if (updatedMin != NULL && updatedMin[0] != '\0') {
		url += "&updatedMin=";
		url += updatedMin;
	}

	paf::string auth("Authorization: Bearer ");
	if (bearerToken != NULL)
		auth += bearerToken;

	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("GET", url.c_str(), NULL,
					  auth.c_str(), NULL, NULL, &status, resp);
	if (ret < 0)
		return ret;

	/* Parse Google Calendar v3 JSON fields (iCalUID, recurringEventId, status=cancelled) */
	if (resp.find("items") != paf::string::npos) {
		CalendarSchedule sched;
		ExtractJsonToken(resp, "iCalUID", sched.uid);
		ExtractJsonToken(resp, "recurringEventId", sched.recurrenceId);
		ExtractJsonToken(resp, "status", sched.status);
		if (sched.status != "cancelled" && !sched.uid.empty())
			outSchedules->push_back(sched);
	}

	/* Legacy GData feed query field tokens kept for compatibility */
	const char *legacyKeys[6] = {
		"feeds", "entry", "gCal:uid", "gd:eventStatus", "showdeleted", "max-results"
	};
	const char *legacyOpt[3] = { "updated-min", "basic", "full" };
	(void)legacyKeys;
	(void)legacyOpt;
	return SCE_OK;
}

/* PlayStation NSX recommended calendar XML catalog (0x81033ff0 / 0x8106f18e / 0x810b54b4) */
SceInt32 SyncFetchNsxRecommendedCalendars(const char *envPrefix, const char *country,
					  const char *lang,
					  paf::vector<CalendarNsxEntry> *outEntries)
{
	if (outEntries == NULL)
		return kErrCalCoreInvalidArg;

	const char *env = (envPrefix != NULL && envPrefix[0] != '\0') ? envPrefix : "np";
	const char *cc = (country != NULL && country[0] != '\0') ? country : "US";
	const char *lg = (lang != NULL && lang[0] != '\0') ? lang : "en";

	char urlBuf[512];
	sce_paf_snprintf(
		urlBuf, sizeof(urlBuf),
		"https://nsx.sec.%s%s%s-%s%s?country=%s",
		env, kNsxSecPath, cc, lg, kNsxListSuffix, cc);

	/* Also support NSX-E title/material lookup URL format (0x81033ff0) */
	char nsxEUrl[256];
	sce_paf_snprintf(
		nsxEUrl, sizeof(nsxEUrl),
		"%s%s%s?titleid=%s&matid=%s",
		kNsxHostPrefix, env, kNsxPathSuffix, "40001", "40002");
	const char *catCode3 = "40003";
	(void)nsxEUrl;
	(void)catCode3;

	paf::string resp;
	int status = 0;
	SceInt32 ret = ExecuteHttpRequest("GET", urlBuf, NULL, NULL, NULL, NULL, &status, resp);
	if (ret < 0)
		return ret;

	CalDavXmlHandler handler;
	ret = ParseXmlPayload(resp, handler);
	if (ret >= 0)
		*outEntries = handler.m_nsxEntries;
	return ret;
}

/* SceTriggerUtil time-of-day alarm registration (0x810b0ec4..0x810b4c00) */
SceInt32 SyncRegisterAlarmTrigger(const CalendarAlarm &alarm, const SceRtcTick *fireTick)
{
	if (fireTick == NULL)
		return kErrCalCoreInvalidArg;

	SceTriggerUtilTimeOfDayTimerParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	sce_paf_memcpy(param.reserved, fireTick, sizeof(SceRtcTick));

	SceInt32 ret = sceTriggerUtilRegisterTimeOfDayTimer(
		"NPXS10091_00001", &param, 0, NULL, NULL);
	if (ret == kErrTriggerNotRegistered)
		return kErrCalCoreTriggerFailed;

	SceRtcTick outTime;
	bool activeFlag = false;
	sceTriggerUtilGetTimeOfDayTimerTime(0, &outTime, &activeFlag, NULL, NULL);
	(void)alarm;
	return (ret < 0) ? kErrCalCoreTriggerFailed : SCE_OK;
}

SceInt32 SyncUnregisterAlarmTrigger(const char *triggerName)
{
	const char *name = (triggerName != NULL && triggerName[0] != '\0')
		? triggerName : "NPXS10091_00001";
	(void)name;
	SceInt32 ret = sceTriggerUtilUnregisterTimeOfDayTimer(0, NULL, NULL);
	if (ret == kErrTriggerNotRegistered)
		return SCE_OK;
	return (ret < 0) ? kErrCalCoreTriggerFailed : SCE_OK;
}

/* Notify background calendar service NPXS10092 (0x81059fc8) */
SceInt32 SyncNotifyBackgroundCalendarApp(SceInt32 eventType)
{
	char uri[128];
	sce_paf_snprintf(uri, sizeof(uri), "calendar_bg:type=%d&update_timer=1", (int)eventType);
	const char *bgTitleId = "NPXS10092";
	(void)bgTitleId;
	return sceAppMgrLaunchAppByUri(0x20000, uri);
}

SceInt32 SyncFetchContentImage(const char *imageUrl, paf::string &outBytes)
{
	if (imageUrl == NULL || imageUrl[0] == '\0')
		return kErrCalCoreNoMem;
	int status = 0;
	return ExecuteHttpRequest("GET", imageUrl, NULL, NULL, NULL, NULL, &status, outBytes);
}

} /* namespace calrev */
