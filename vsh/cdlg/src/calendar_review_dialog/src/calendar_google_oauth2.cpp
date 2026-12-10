/*
 * Sony CalendarCore AppEventObserverRegistry, GoogleOAuth2Client, and
 * OAuth2ClientBase reconstructed from vs0:sys/external/libcdlg_calendar_review.suprx
 * (0x810b9370..0x810baff8).
 */

/*
 * Standard PAF containers (string, vector, list) in this TU use operator
 * new/delete, while LxVariant's paf::map<LxString, LxVariant> uses LxMalloc/
 * LxFree (scePafFreeWithContext). Include allocator/string/vector/list first
 * with default operator new/delete, then enable TW_LX_USE_HEAP_ALLOC before
 * tw_lx_json.h so <std/map> / <std/xtree> uses LxMalloc/LxFree.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <appmgr.h>
#include <apputil.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/allocator>
#include <std/string>
#include <std/vector>
#include <std/list>

#undef PAF_NODE_ALLOC
#undef PAF_NODE_FREE
#undef PAF_NODE_REPORT_FAILURE
#define TW_LX_USE_HEAP_ALLOC
#include "../../twitter_dialog/tw_lx_json.h"

#include <common/string_util.h>
#include <system/system.h>
#include "calendar_account_auth_types.h"

extern "C" SceInt32 _sceAppMgrGetAppState(SceAppMgrAppState *appState,
					  SceSize len, SceUInt32 version);

AppEventObserverRegistry *AppEventObserverRegistry::s_instance = NULL;

void AppEventObserverRegistry::Register(IAppEventObserver *observer)
{
	if (observer == NULL)
		return;
	for (paf::vector<IAppEventObserver *>::iterator it = m_observers.begin();
	     it != m_observers.end(); ++it) {
		if (*it == observer)
			return;
	}
	m_observers.push_back(observer);
}

void AppEventObserverRegistry::Unregister(IAppEventObserver *observer)
{
	if (observer == NULL)
		return;
	for (paf::vector<IAppEventObserver *>::iterator it = m_observers.begin();
	     it != m_observers.end(); ++it) {
		if (*it == observer) {
			m_observers.erase(it);
			break;
		}
	}
}

AppEventObserverRegistry *AppEventObserverRegistry::Instance()
{
	if (s_instance == NULL)
		s_instance = new AppEventObserverRegistry();
	return s_instance;
}

int AppEventObserverRegistry::PollEvents()
{
	SceAppMgrAppState appState;

	sce_paf_memset(&appState, 0, sizeof(appState));
	if (_sceAppMgrGetAppState(&appState, sizeof(appState), 0x3650000U) != 0 ||
	    appState.appEventNum == 0) {
		return -1;
	}

	SceAppUtilAppEventParam eventParam;

	sce_paf_memset(&eventParam, 0, sizeof(eventParam));
	if (sceAppUtilReceiveAppEvent(&eventParam) != 0 || eventParam.type == 0)
		return -1;

	for (paf::vector<IAppEventObserver *>::iterator it = m_observers.begin();
	     it != m_observers.end(); ++it) {
		if (eventParam.type == (*it)->GetEventType())
			(*it)->OnAppEvent(&eventParam);
	}
	return 0;
}

bool AppEventObserverRegistry::IsEmpty() const
{
	return m_observers.size() == 0;
}

/* ============================================================================
 * GoogleOAuth2Client (0x810b952c..0x810b9ab2)
 * ============================================================================ */

GoogleOAuth2Client::GoogleOAuth2Client()
	: OAuth2ClientBase()
{
}

GoogleOAuth2Client::~GoogleOAuth2Client()
{
}

int GoogleOAuth2Client::ParseAuthCode(const paf::string &query, paf::string &outCode)
{
	size_t codePos = query.find("code=", 0);

	if (codePos == paf::string::npos)
		return 2;

	size_t ampPos = query.find("&", codePos);

	if (query.length() >= codePos + sce_paf_strlen("code=") + ampPos)
		outCode = query.substr(codePos + sce_paf_strlen("code="), ampPos);

	return 0;
}

void GoogleOAuth2Client::GetClientCredentials(int32_t modelType, int32_t regionCode,
					      paf::string &outClientId,
					      paf::string &outClientSecret)
{
	switch (modelType) {
	case 0:
		switch (regionCode) {
		case 1:
			outClientId = "329317705372.apps.googleusercontent.com";
			outClientSecret = "TLRLdFEBol9niGIHHiZzbETj";
			break;
		case 2:
			outClientId = "139527193051.apps.googleusercontent.com";
			outClientSecret = "W5NwxGhdpNktUhCo3XNXiSJt";
			break;
		case 3:
			outClientId = "59398183075.apps.googleusercontent.com";
			outClientSecret = "XUOKfOPXQi5ez-VvPIthAB5U";
			break;
		case 4:
			outClientId = "277152534704.apps.googleusercontent.com";
			outClientSecret = "a-M2ure7V8jZkxhb282hKfyG";
			break;
		case 5:
			outClientId = "635207336011.apps.googleusercontent.com";
			outClientSecret = "wHU0Zv7evy2WMe6xM4nk4p2j";
			break;
		case 6:
			outClientId = "416446033836.apps.googleusercontent.com";
			outClientSecret = "2A_M-VVSJR5XFL_Zq7EmQgdj";
			break;
		case 7:
			outClientId = "144657710205.apps.googleusercontent.com";
			outClientSecret = "ws0afrxmQoZ7aTW7YNCQwE7c";
			break;
		case 8:
			outClientId = "462135692920.apps.googleusercontent.com";
			outClientSecret = "cnb7zKEN84X5UZ6eqeAuhOmY";
			break;
		case 9:
			outClientId = "938064219926.apps.googleusercontent.com";
			outClientSecret = "T9FufcOJQcAcPnHzirUse3hb";
			break;
		case 10:
			outClientId = "133696759323.apps.googleusercontent.com";
			outClientSecret = "OGBOCteCaHor-PMVBA1k4WwI";
			break;
		case 13:
			outClientId = "204726671339-55vv9es3o67temg6mq8cden48ich24hk.apps.googleusercontent.com";
			outClientSecret = "BUFIsbff4YCbjzCzlqtPovfm";
			break;
		default:
			outClientId = "405522827143.apps.googleusercontent.com";
			outClientSecret = "UMMRSmDaeq_peB9CS9TBhh7_";
			break;
		}
		break;
	case 1:
		switch (regionCode) {
		case 1:
			outClientId = "280164168517.apps.googleusercontent.com";
			outClientSecret = "0B3dE9xOZZQhujXMRiXTbzeu";
			break;
		case 6:
			outClientId = "499599401285.apps.googleusercontent.com";
			outClientSecret = "HcUb9ghiVhalATlplVjiVR0C";
			break;
		case 7:
			outClientId = "54813223464.apps.googleusercontent.com";
			outClientSecret = "HMyS_QpAXjJrwwyYW6lcti0T";
			break;
		case 8:
			outClientId = "947596373677.apps.googleusercontent.com";
			outClientSecret = "sStc1bACBgUPPAECDj-XDTvI";
			break;
		case 13:
			outClientId = "386538898630-4nf7jmdl5t9euu3uo5q2ral2od2gj5c0.apps.googleusercontent.com";
			outClientSecret = "9C4MhLs-gpGMYEh5D-7BTHlq";
			break;
		default:
			outClientId = "210499580839.apps.googleusercontent.com";
			outClientSecret = "oeZKGo3zadKHWpTMIDk2jzm_";
			break;
		}
		break;
	default:
		break;
	}
}

/* ============================================================================
 * OAuth2ClientBase (0x810b9ab6..0x810baff8)
 * ============================================================================ */

OAuth2ClientBase::OAuth2ClientBase()
	: m_tokenEndpoint()
	, m_redirectUri()
	, m_scopes()
{
}

__attribute__((noinline)) OAuth2ClientBase::~OAuth2ClientBase()
{
}

int OAuth2ClientBase::OpenTokenPost(paf::HttpFile *httpFile, const char *postBody)
{
	paf::HttpFile::OpenArg openArg;

	openArg.ParseUrl("https://accounts.google.com/o/oauth2/token");
	openArg.method = "POST";
	openArg.user_agent = "PlayStation Vita Calendar/2.0";
	openArg.AddRequestHeader("Content-Type", "application/x-www-form-urlencoded");
	openArg.msg_body = postBody;
	openArg.msg_body_len = sce_paf_strlen(postBody);

	if (httpFile->Open(&openArg) != 0)
		return 2;
	return 0;
}

int OAuth2ClientBase::ParseTokenJson(OAuth2TokenJsonParam *param, bool requireRefreshToken)
{
	LxVariant root;

	if (LxJsonParseBuffer(root, param->jsonText, sce_paf_strlen(param->jsonText), NULL) != 0 ||
	    root.m_type != LxVariant::TYPE_MAP) {
		return 6;
	}

	paf::map<LxString, LxVariant> objMap(*root.m_value.mapVal);

	paf::map<LxString, LxVariant>::iterator it = objMap.find(LxString("access_token"));

	if (it == objMap.end() || it->second.m_type != LxVariant::TYPE_STRING)
		return 6;
	param->accessToken = paf::string(it->second.m_value.strVal->CStr());

	if (requireRefreshToken) {
		paf::map<LxString, LxVariant>::iterator rit =
			objMap.find(LxString("refresh_token"));

		if (rit == objMap.end() || rit->second.m_type != LxVariant::TYPE_STRING)
			return 6;
		param->refreshToken = paf::string(rit->second.m_value.strVal->CStr());
	}

	paf::map<LxString, LxVariant>::iterator tit = objMap.find(LxString("token_type"));

	if (tit == objMap.end() || tit->second.m_type != LxVariant::TYPE_STRING)
		return 6;
	param->tokenType = paf::string(tit->second.m_value.strVal->CStr());

	return 0;
}

int OAuth2ClientBase::ExchangeAuthCode(OAuth2TokenExchangeParam *param)
{
	paf::string clientId("");
	paf::string clientSecret("");
	int32_t modelType = paf::system::Model::GetType();
	CalendarSystemInfo *sysInfo = CalendarSystemInfo::Instance();

	GetClientCredentials(modelType, sysInfo->m_region, clientId, clientSecret);

	char postBody[2048];

	sce_paf_memset(postBody, 0, sizeof(postBody));
	sce_paf_snprintf(postBody, sizeof(postBody),
			 "code=%s&client_id=%s&client_secret=%s&redirect_uri=%s&grant_type=authorization_code",
			 param->authCode.c_str(), clientId.c_str(), clientSecret.c_str(),
			 "https://vitacalendar.dl.playstation.net/vitacalendar/authorized.html");

	paf::HttpFile httpFile;
	int ret = OpenTokenPost(&httpFile, postBody);

	if (ret != 0)
		return ret;

	char respBuf[2048];

	sce_paf_memset(respBuf, 0, sizeof(respBuf));
	int readErr = 0;

	paf::File *filePtr = &httpFile;
	if (filePtr->Read(respBuf, sizeof(respBuf)) <= 0)
		readErr = 6;
	httpFile.Close();
	if (readErr != 0)
		return readErr;

	OAuth2TokenJsonParam jsonParam;

	jsonParam.jsonText = respBuf;
	int parseErr = ParseTokenJson(&jsonParam, true);

	if (parseErr != 0)
		return parseErr;

	param->accessToken = jsonParam.accessToken;
	param->refreshToken = jsonParam.refreshToken;
	param->tokenType = jsonParam.tokenType;
	return 0;
}

int OAuth2ClientBase::RefreshAccessToken(OAuth2TokenRefreshParam *param)
{
	paf::string clientId("");
	paf::string clientSecret("");
	int32_t modelType = paf::system::Model::GetType();
	CalendarSystemInfo *sysInfo = CalendarSystemInfo::Instance();

	GetClientCredentials(modelType, sysInfo->m_region, clientId, clientSecret);

	char postBody[2048];

	sce_paf_snprintf(postBody, sizeof(postBody),
			 "client_id=%s&client_secret=%s&refresh_token=%s&grant_type=refresh_token",
			 clientId.c_str(), clientSecret.c_str(), param->refreshToken.c_str());

	paf::HttpFile httpFile;
	int ret = OpenTokenPost(&httpFile, postBody);

	if (ret != 0)
		return ret;

	char respBuf[2048];

	sce_paf_memset(respBuf, 0, sizeof(respBuf));
	int readErr = 0;

	paf::File *filePtr = &httpFile;
	if (filePtr->Read(respBuf, sizeof(respBuf)) <= 0)
		readErr = 6;
	httpFile.Close();
	if (readErr != 0)
		return readErr;

	OAuth2TokenJsonParam jsonParam;

	jsonParam.jsonText = respBuf;
	int parseErr = ParseTokenJson(&jsonParam, false);

	if (parseErr != 0)
		return parseErr;

	param->accessToken = jsonParam.accessToken;
	param->tokenType = jsonParam.tokenType;
	return 0;
}

const char *OAuth2ClientBase::ReadTrimmedLine(char *buf, SceSize dataLen, SceSize maxLen,
					      paf::string &outLine, int *outErr)
{
	int err;

	if (maxLen >= dataLen) {
		char lineBuf[maxLen];

		sce_paf_memset(lineBuf, 0, maxLen);
		sce_paf_memcpy(lineBuf, buf, dataLen);

		char *p = lineBuf;

		while (*p != '\0') {
			if (*p == '\r' || *p == '\n' || sce_paf_strcmp(p, "\r\n") == 0) {
				++p;
				break;
			}
			++p;
		}
		*p = '\0';

		const char *trimmed = lineBuf;

		while (*trimmed == ' ')
			++trimmed;

		outLine = paf::string(trimmed);
		buf += (p - lineBuf);
		err = 0;
	} else {
		err = -1;
	}
	*outErr = err;
	return buf;
}

int OAuth2ClientBase::ParseUserInfoChunk(char *buf, SceSize dataLen, SceSize maxLen,
					 paf::string &outUser, paf::string &outDomain)
{
	if (maxLen < dataLen)
		return 5;

	paf::string emailKey("\"email\"");
	char *end = buf + dataLen - 1;

	while (buf < end) {
		paf::string line;
		int err = 0;

		buf = (char *)ReadTrimmedLine(buf, dataLen, maxLen, line, &err);
		if (err != 0)
			return 5;

		if (sce_paf_strcmp(line.substr(0, emailKey.length()).c_str(),
				   emailKey.c_str()) == 0) {
			paf::list<paf::string> tokens;

			paf::common::string_util::tokenize(tokens, line, 0, '"');
			for (paf::list<paf::string>::iterator it = tokens.begin();
			     it != tokens.end(); ++it) {
				size_t atPos = it->find("@", 0);

				if (atPos != paf::string::npos) {
					outUser = it->substr(0, atPos);
					outDomain = it->substr(atPos + 1,
							       it->length() - atPos - 1);
					return 0;
				}
			}
			return 5;
		}
	}
	return 5;
}

int OAuth2ClientBase::ParseUserInfoStream(paf::HttpFile *httpFile,
					  paf::string &outUser, paf::string &outDomain)
{
	char buf[1024];
	bool isEnd;
	int err;

	do {
		sce_paf_memset(buf, 0, sizeof(buf));
		SceSize bytesRead = (SceSize)httpFile->Read(buf, sizeof(buf));

		isEnd = (bytesRead < sizeof(buf));
		err = ParseUserInfoChunk(buf, bytesRead, sizeof(buf), outUser, outDomain);
	} while (err == 0 && !isEnd);

	return err;
}

int OAuth2ClientBase::FetchUserEmail(const paf::string &accessToken,
				     paf::string &outUser, paf::string &outDomain)
{
	paf::string method("GET");
	paf::string url("https://www.googleapis.com/oauth2/v3/userinfo");
	paf::string authPrefix("Authorization: Bearer ");

	paf::HttpFile::OpenArg openArg;

	openArg.method = method;
	openArg.ParseUrl(url.c_str());

	paf::string authHeader = authPrefix + accessToken;

	openArg.header.push_back(authHeader);

	paf::HttpFile httpFile;

	if (httpFile.Open(&openArg) != 0) {
		httpFile.Close();
		return 5;
	}

	int ret = ParseUserInfoStream(&httpFile, outUser, outDomain);

	httpFile.Close();
	if (ret != 0)
		return ret;
	return 0;
}

void OAuth2ClientBase::GetClientCredentials(int32_t /*modelType*/, int32_t /*regionCode*/,
					    paf::string &/*outClientId*/,
					    paf::string &/*outClientSecret*/)
{
}
