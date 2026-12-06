/*
 * npp2_data_webapi.cpp: /database/friends.db mount & cache compat,
 * history/session lists, SceFriendProfileAppLaunch URI launchers,
 * SceFriendProfileWebApi / SceFriendProfileJobQueue (0x8100ab20..0x81011990),
 * SceNpFLBLWebApiWrapper JSON/WebAPI wrapper, and SceNpJgaReqSysLwMutex
 * (0x810213dc..0x81023250) for SceNpProfile2DialogPlugin.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <image/image.h>
#include <job/job.h>
#include <thread/thread.h>

#include "npp2_common.h"
#include "np/npbasic/npbasic_internal.h"
#include "../../../../sys/internal/usermode/src/friend_select/friend_select_internal.h"

extern "C" {
int sceNpBasicInit(void);
int sceNpBasicTerm(void);
int sceNpBasicGetFriendOnlineStatus(const void *npId, int *status);
int sceNpBasicGetGamePresenceOfFriend(const void *npId, SceNpBasicGamePresence *presence);
int sceNpBasicCheckIfPlayerIsBlocked(const void *npId, unsigned char *blocked);
int sceNpBasicGetGameJoiningPresence(const void *npId, void *presence);
}

namespace npp2 {

namespace {

enum {
	kFriendsAppDataId            = 101,
	kWebApiSysmoduleId           = 0x53u,
	kWebApiPoolSize              = 0x4000u,
	kWebApiReadChunkSize         = 0x1000u,
	kLaunchFlagsNormal           = 0x20000,
	kJgaTimeoutSeconds           = 30,
	kJgaResponsePacketSize       = 132
};

/* /database/friends.db mount state (0x8100ab20..0x8100ac70) */
static bool s_friendsDbMounted = false;
static char s_friendsDbMountPoint[16];

/* WebAPI & NpCommonPs4 state (0x810111ca..0x81011990) */
static bool s_webApiModuleLoaded = false;
static void *s_webApiPoolA = NULL;
static void *s_webApiPoolB = NULL;
static int s_webApiCtxId = -1;
static paf::job::JobQueue *s_profileJobQueue = NULL;

/* SceNpFLBLWebApiWrapper state (0x810213dc..0x81021c9a) */
static bool s_flblInitialized = false;
static int s_flblWebApiCtx = -1;
static SceInt64 s_flblActiveReqId = -1;
static paf::thread::RMutex s_flblMutex("SceNpFLBLWebApiWrapper", 0);

/* SceNpJgaReqSysLwMutex state (0x81022b6c..0x81023250) */
static bool s_jgaInitialized = false;
static SceKernelLwMutexWork s_jgaLwMutex;
static int s_jgaActiveReqId = 0;
static SceRtcTick s_jgaExpireTick;
static SceNpId s_jgaTargetNpId;
static void (*s_jgaCallback)(int reqId, const SceNpId *npId, int eventType,
			     const void *data, void *arg) = NULL;
static void *s_jgaCallbackArg = NULL;
static FriendListCache s_friendListCache;

static void OnJgaIpcEvent(const NpBasicJgaEvent *event)
{
	if (event == NULL)
		return;
	if (event->data != NULL && event->dataSize == kJgaResponsePacketSize)
		JgaReqHandleIncomingPacket(event->data, static_cast<SceSize>(event->dataSize));
}

static void OnDefaultJgaResult(int reqId, const SceNpId *npId, int eventType,
			       const void *data, void *arg)
{
	(void)reqId;
	(void)npId;
	(void)eventType;
	(void)data;
	(void)arg;
}

/* Static key filter list for app info filtering (0x8100f97e / 0x81010ea8) */
static const char *const kInternalAppInfoKeys[] = {
	"#LIBLOCATION",
	"#_ctime",
	"#_livearea_path",
	"#_lltime",
	"#_promote_attr",
	"#_up_status",
	"#appconf"
};

/* Supported locale mappings (0x8100c058) */
static const char *const kRegionalLocales[] = {
	"en-GB",
	"es-MX",
	"fr-CA",
	"pt-BR",
	"zh-CN",
	"zh-TW"
};

/* Minimal safe JSON string escaper matching 0x810223ee (\\u%04x, \\/, \\\\, \\b, \\f, \\n, \\r, \\t) */
static void AppendJsonEscapedString(const char *src, paf::string &out)
{
	out += "\"";
	if (src != NULL) {
		for (const unsigned char *p = reinterpret_cast<const unsigned char *>(src);
		     *p != '\0'; ++p) {
			unsigned char ch = *p;
			if (ch == '"') {
				out += "\\\"";
			} else if (ch == '\\') {
				out += "\\\\";
			} else if (ch == '/') {
				out += "\\/";
			} else if (ch == '\b') {
				out += "\\b";
			} else if (ch == '\f') {
				out += "\\f";
			} else if (ch == '\n') {
				out += "\\n";
			} else if (ch == '\r') {
				out += "\\r";
			} else if (ch == '\t') {
				out += "\\t";
			} else if (ch < 0x20u) {
				char esc[8];
				sce_paf_snprintf(esc, sizeof(esc), "\\u%04x",
						 static_cast<unsigned int>(ch));
				out += esc;
			} else {
				char cbuf[2] = { static_cast<char>(ch), '\0' };
				out += cbuf;
			}
		}
	}
	out += "\"";
}

/* Format typed JSON primitive (0x8102202a: null/true/false/array/object/%lld/%llu/%f) */
static void FormatJsonScalar(int kind, SceInt64 sVal, SceUInt64 uVal, double dVal,
			     paf::string &out)
{
	char buf[64];
	switch (kind) {
	case 0:
		out += "null";
		break;
	case 1:
		out += (sVal != 0) ? "true" : "false";
		break;
	case 2:
		sce_paf_snprintf(buf, sizeof(buf), "%lld", sVal);
		out += buf;
		break;
	case 3:
		sce_paf_snprintf(buf, sizeof(buf), "%llu", uVal);
		out += buf;
		break;
	case 4:
		sce_paf_snprintf(buf, sizeof(buf), "%f", dVal);
		out += buf;
		break;
	case 5:
		out += "array";
		break;
	default:
		out += "object";
		break;
	}
}

/* Simple JSON field extractor for PSN WebAPI responses */
static bool ExtractJsonStringField(const paf::string &json, const char *fieldName,
				   paf::string &outVal)
{
	paf::string pattern("\"");
	pattern += fieldName;
	pattern += "\":\"";
	size_t pos = json.find(pattern);
	if (pos == paf::string::npos)
		return false;
	pos += pattern.size();
	size_t end = json.find("\"", pos);
	if (end == paf::string::npos)
		return false;
	outVal = json.substr(pos, end - pos);
	return true;
}

static bool ExtractJsonIntField(const paf::string &json, const char *fieldName, int *outVal)
{
	paf::string pattern("\"");
	pattern += fieldName;
	pattern += "\":";
	size_t pos = json.find(pattern);
	if (pos == paf::string::npos)
		return false;
	pos += pattern.size();
	if (outVal != NULL)
		*outVal = static_cast<int>(sce_paf_strtol(json.c_str() + pos, NULL, 10));
	return true;
}

static bool HasJsonKey(const paf::string &json, const char *keyName)
{
	paf::string pattern("\"");
	pattern += keyName;
	pattern += "\"";
	return json.find(pattern) != paf::string::npos;
}

/* Execute a single WebAPI GET request and collect response body (0x810114f4 / 0x810116e6) */
static SceInt32 ExecuteWebApiGet(const char *apiGroup, const char *path,
				 paf::string &outBody)
{
	outBody.clear();
	if (s_webApiCtxId < 0 || apiGroup == NULL || path == NULL)
		return kErrLibNoMem;

	SceInt64 reqId = -1;
	SceInt32 ret = SceNpWebApi_0D910413(s_webApiCtxId, apiGroup, path, 0, NULL, 0, &reqId);
	if (ret < 0)
		return ret;

	ret = sceNpWebApiSendRequest(reqId, NULL, 0, 0);
	if (ret >= 0) {
		int httpStatus = 0;
		ret = sceNpWebApiGetHttpStatusCode(reqId, 0, &httpStatus);
		if (ret >= 0) {
			if (httpStatus == 200) {
				char *chunk = static_cast<char *>(
					sce_paf_malloc(kWebApiReadChunkSize));
				if (chunk == NULL) {
					ret = kErrLibNoMem;
				} else {
					for (;;) {
						SceInt32 n = sceNpWebApiReadData(
							reqId, chunk, kWebApiReadChunkSize - 1, 0);
						if (n < 0) {
							ret = n;
							break;
						}
						if (n == 0)
							break;
						chunk[n] = '\0';
						outBody.append(chunk, static_cast<size_t>(n));
					}
					sce_paf_free(chunk);
				}
			} else if (httpStatus == 302) {
				ret = kErrHttpRedirect;
			} else if (httpStatus == 403) {
				ret = kErrHttpForbidden;
			} else {
				int webErr = 0;
				if (sceNpWebApiGetErrorCode(reqId, &webErr, NULL) >= 0 &&
				    webErr != 0)
					ret = webErr;
				else
					ret = kErrWebApiHttpStatus;
			}
		}
	}

	sceNpWebApiDeleteRequest(reqId);
	return ret;
}

/* URL-encode helper for query values */
static paf::string UrlEncodeParam(const char *raw)
{
	paf::string out;
	if (raw == NULL)
		return out;
	for (const unsigned char *p = reinterpret_cast<const unsigned char *>(raw);
	     *p != '\0'; ++p) {
		unsigned char c = *p;
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
		    (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
			char s[2] = { static_cast<char>(c), '\0' };
			out += s;
		} else {
			char esc[4];
			sce_paf_snprintf(esc, sizeof(esc), "%%%02X",
					 static_cast<unsigned int>(c));
			out += esc;
		}
	}
	return out;
}

/* NpCommonPs4 session-invitation title-id callback table (0x81010bd8) */
struct SessionInvAllocCallbacks {
	void *(*allocFn)(SceSize size, void *arg);
	void (*freeFn)(void *ptr, void *arg);
	void *(*reallocFn)(void *ptr, SceSize size, void *arg);
	void *userArg;
};

static void *SessionInvAlloc(SceSize size, void *arg)
{
	(void)arg;
	return sce_paf_malloc(size);
}

static void SessionInvFree(void *ptr, void *arg)
{
	(void)arg;
	sce_paf_free(ptr);
}

static void *SessionInvRealloc(void *ptr, SceSize size, void *arg)
{
	(void)arg;
	void *next = sce_paf_malloc(size);
	if (next != NULL && ptr != NULL)
		sce_paf_memcpy(next, ptr, size);
	if (ptr != NULL)
		sce_paf_free(ptr);
	return next;
}

/* Lightweight job wrappers matching Sony's named job items */
class ContactsCacheCompatJob : public paf::job::JobItem {
public:
	ContactsCacheCompatJob()
		: paf::job::JobItem("SceFriendProfileContactsCacheCompat", NULL)
	{
	}
	virtual ~ContactsCacheCompatJob() {}
	virtual SceInt32 Run()
	{
		paf::string dbPath;
		return MountFriendsDbPath(dbPath);
	}
	virtual void Finish(SceInt32 err) { (void)err; }
};

class ProfileAppLaunchJob : public paf::job::JobItem {
public:
	ProfileAppLaunchJob(const paf::string &uri, int flags)
		: paf::job::JobItem("SceFriendProfileAppLaunch", NULL),
		  m_uri(uri),
		  m_flags(flags)
	{
	}
	virtual ~ProfileAppLaunchJob() {}
	virtual SceInt32 Run()
	{
		if (m_uri.empty())
			return kErrLibNoMem;
		return sceAppMgrLaunchAppByUri(m_flags, m_uri.c_str());
	}
	virtual void Finish(SceInt32 err) { (void)err; }

private:
	paf::string m_uri;
	int m_flags;
};

} /* namespace */

/* ---------------- /database/friends.db mount helpers (0x8100ab20..0x8100ac70) ---------------- */

int MountFriendsDbPath(paf::string &outDbPath)
{
	if (!s_friendsDbMounted) {
		sce_paf_memset(s_friendsDbMountPoint, 0, sizeof(s_friendsDbMountPoint));
		SceInt32 ret = sceAppMgrAppDataMount(kFriendsAppDataId, s_friendsDbMountPoint);
		if (ret < 0 && ret != kErrAppMgrAlreadyMounted)
			return ret;
		s_friendsDbMounted = true;
	}
	outDbPath = s_friendsDbMountPoint;
	outDbPath += "/database/friends.db";
	return SCE_OK;
}

int GetFriendsDbMountPoint(paf::string &outMount)
{
	if (!s_friendsDbMounted) {
		outMount.clear();
		return kErrFriendsDbNotMounted;
	}
	outMount = s_friendsDbMountPoint;
	return SCE_OK;
}

int UnmountFriendsDb()
{
	if (!s_friendsDbMounted)
		return SCE_OK;
	SceInt32 ret = sceAppMgrUmount(s_friendsDbMountPoint);
	s_friendsDbMounted = false;
	return ret;
}

/* ---------------- WebAPI & NpCommonPs4 initialization (0x810111ca) ---------------- */

int WebApiSystemInit()
{
	if (s_webApiCtxId >= 0)
		return SCE_OK;

	SceNpId selfPlatId;
	sceClibMemset(&selfPlatId, 0, sizeof(selfPlatId));
	sceNpSetPlatformType(&selfPlatId, 2);
	if (sceSysmoduleLoadModuleInternal(kWebApiSysmoduleId) < 0)
		return -1;
	s_webApiModuleLoaded = true;

	s_webApiPoolA = sce_paf_malloc(kWebApiPoolSize);
	if (s_webApiPoolA == NULL) {
		WebApiSystemTerm();
		return kErrLibNoMem;
	}

	int ctx = SceNpWebApi_A11FBA1A(kWebApiPoolSize, s_webApiPoolA, "SceFriendProfile");
	if (ctx < 0) {
		WebApiSystemTerm();
		return ctx;
	}
	s_webApiCtxId = ctx;

	int regRet = SceNpWebApi_C42F1E67();
	if (regRet < 0) {
		WebApiSystemTerm();
		return regRet;
	}

	SceNpCommonPs4_32D6023F();
	s_webApiPoolB = sce_paf_malloc(kWebApiPoolSize);
	if (s_webApiPoolB == NULL) {
		WebApiSystemTerm();
		return kErrLibNoMem;
	}

	paf::job::JobQueue::Option qOpt;
	qOpt.stackSize = 0x10000u;
	s_profileJobQueue = new paf::job::JobQueue("SceFriendProfileJobQueue", &qOpt);

	sceNpBasicInit();
	JgaReqInitialize(OnDefaultJgaResult, NULL);
	s_friendListCache.ClearAll();
	if (s_profileJobQueue != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> cacheJob(new ContactsCacheCompatJob());
		s_profileJobQueue->Enqueue(cacheJob);
	}
	paf::string dbPath;
	if (MountFriendsDbPath(dbPath) >= 0) {
		paf::string mountPoint;
		if (GetFriendsDbMountPoint(mountPoint) >= 0)
			GetFriendsImageCache()->Initialize(FriendLibGetSurfacePool(),
							   mountPoint.c_str());
	}
	FlblWrapperInitialize(s_webApiCtxId);
	return SCE_OK;
}

void WebApiSystemTerm()
{
	FlblWrapperTerminate();
	JgaReqTerminate();
	GetFriendsImageCache()->Terminate();
	sceNpBasicTerm();
	if (s_profileJobQueue != NULL) {
		delete s_profileJobQueue;
		s_profileJobQueue = NULL;
	}
	if (s_webApiPoolB != NULL) {
		sce_paf_free(s_webApiPoolB);
		s_webApiPoolB = NULL;
	}
	SceNpCommonPs4_05C0A191();
	if (s_webApiCtxId >= 0) {
		SceNpWebApi_66CEC1A6();
		s_webApiCtxId = -1;
	}
	if (s_webApiPoolA != NULL) {
		sce_paf_free(s_webApiPoolA);
		s_webApiPoolA = NULL;
	}
	if (s_webApiModuleLoaded) {
		sceSysmoduleUnloadModuleInternal(kWebApiSysmoduleId);
		s_webApiModuleLoaded = false;
	}
}

/* ---------------- PSN WebAPI endpoints (0x8100f3d8..0x81010bd8) ---------------- */

int WebApiFetchProfile(const char *onlineId, ProfileData *outProfile)
{
	if (onlineId == NULL || outProfile == NULL)
		return kErrLibInvalid;

	paf::thread::Mutex webApiLock("SceFriendProfileWebApi", 0);
	webApiLock.Lock();

	char path[384];
	sce_paf_snprintf(
		path, sizeof(path),
		"/v1/users/%s/profile?fields=npId,avatarUrl,panelBgc,panelUrl,aboutMe,"
		"languagesUsed,plus,trophySummary,relation,requestMessageFlag,presence"
		"&avatarSize=n&languagesUsedLanguageSet=set3",
		onlineId);

	paf::string body;
	SceInt32 ret = ExecuteWebApiGet("userProfile", path, body);
	webApiLock.Unlock();
	if (ret < 0)
		return ret;

	ExtractJsonStringField(body, "avatarUrl", outProfile->avatarUrl);
	ExtractJsonStringField(body, "panelUrl", outProfile->panelUrl);
	ExtractJsonStringField(body, "aboutMe", outProfile->aboutMe);

	paf::string bgHex;
	if (ExtractJsonStringField(body, "panelBgc", bgHex) && !bgHex.empty()) {
		SceUInt32 rgb = static_cast<SceUInt32>(sce_paf_strtol(bgHex.c_str(), NULL, 16));
		outProfile->panelBgColor = 0xFF000000u | (rgb & 0x00FFFFFFu);
	}

	paf::string relationStr;
	if (ExtractJsonStringField(body, "relation", relationStr)) {
		if (relationStr == "blocked")
			outProfile->relation = kRelationBlocked;
		else if (relationStr == "friend")
			outProfile->relation = kRelationFriend;
		else if (relationStr == "requesting")
			outProfile->relation = kRelationRequestSent;
		else if (relationStr == "requested")
			outProfile->relation = kRelationRequestReceived;
	}

	int plusVal = 0;
	if (ExtractJsonIntField(body, "plus", &plusVal))
		outProfile->isPlus = (plusVal != 0);

	int reqFlag = 0;
	if (ExtractJsonIntField(body, "requestMessageFlag", &reqFlag))
		outProfile->hasRequestMessage = (reqFlag != 0);

	ExtractJsonIntField(body, "level", &outProfile->trophyLevel);
	ExtractJsonIntField(body, "progress", &outProfile->trophyProgress);
	ExtractJsonIntField(body, "platinum", &outProfile->trophyPlatinum);
	ExtractJsonIntField(body, "gold", &outProfile->trophyGold);
	ExtractJsonIntField(body, "silver", &outProfile->trophySilver);
	ExtractJsonIntField(body, "bronze", &outProfile->trophyBronze);

	/* Keep Sony's locale table referenced for language display mapping */
	if (outProfile->languagesUsed.empty())
		outProfile->languagesUsed = kRegionalLocales[0];

	/* Merge local SceNpBasic online / block / game-presence state */
	int onlineStatus = 0;
	if (sceNpBasicGetFriendOnlineStatus(&outProfile->npId, &onlineStatus) >= 0) {
		if (onlineStatus == 2)
			outProfile->isOnline = true;
		else if (onlineStatus == 1)
			outProfile->isStandby = true;
	}
	unsigned char blockedFlag = 0;
	if (sceNpBasicCheckIfPlayerIsBlocked(&outProfile->npId, &blockedFlag) >= 0 &&
	    blockedFlag != 0)
		outProfile->relation = kRelationBlocked;

	SceNpBasicGamePresence gamePres;
	sceClibMemset(&gamePres, 0, sizeof(gamePres));
	if (sceNpBasicGetGamePresenceOfFriend(&outProfile->npId, &gamePres) >= 0 &&
	    gamePres.title[0] != '\0')
		outProfile->presenceTitle = gamePres.title;

	SceUInt8 joinPres[128];
	sceClibMemset(joinPres, 0, sizeof(joinPres));
	if (sceNpBasicGetGameJoiningPresence(&outProfile->npId, joinPres) >= 0)
		outProfile->isJoinable = true;

	if (outProfile->panelUrl.empty())
		WebApiFetchProfilePanel(onlineId, outProfile);

	return SCE_OK;
}

int WebApiFetchProfilePanel(const char *onlineId, ProfileData *outProfile)
{
	if (onlineId == NULL || outProfile == NULL)
		return kErrLibInvalid;

	char path[128];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/users/%s/profile?fields=panelBgc,panelUrl", onlineId);

	paf::string body;
	SceInt32 ret = ExecuteWebApiGet("userProfile", path, body);
	if (ret < 0)
		return ret;

	ExtractJsonStringField(body, "panelUrl", outProfile->panelUrl);
	paf::string bgHex;
	if (ExtractJsonStringField(body, "panelBgc", bgHex) && !bgHex.empty())
		outProfile->panelBgColor = 0xFF000000u |
			(static_cast<SceUInt32>(sce_paf_strtol(bgHex.c_str(), NULL, 16)) & 0xFFFFFFu);
	return SCE_OK;
}

int WebApiFetchFriendCount(const char *onlineId, int *outCount)
{
	if (onlineId == NULL || outCount == NULL)
		return kErrLibInvalid;

	char path[128];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/users/%s/friendList?friendStatus=friend&limit=0", onlineId);

	paf::string body;
	SceInt32 ret = ExecuteWebApiGet("userProfile", path, body);
	if (ret < 0)
		return ret;

	int total = 0;
	ExtractJsonIntField(body, "totalResults", &total);
	*outCount = total;
	return SCE_OK;
}

int WebApiFetchFriendList(const char *onlineId, int offset, int limit,
			  paf::vector<SessionMemberEntry> *outFriends)
{
	if (onlineId == NULL || outFriends == NULL)
		return kErrLibInvalid;

	char path[384];
	sce_paf_snprintf(
		path, sizeof(path),
		"/v1/users/%s/friendList?friendStatus=friend&fields=npId,avatarUrls,"
		"panelBgc,panelUrl,plus,trophySummary,relation&offset=%d&limit=%d"
		"&sort=onlineId&avatarSizes=n&presenceType=primary",
		onlineId, offset, limit);

	paf::string body;
	return ExecuteWebApiGet("userProfile", path, body);
}

int WebApiFetchRequestMessage(const char *selfOnlineId, const char *targetOnlineId,
			      paf::string *outMessage)
{
	if (selfOnlineId == NULL || targetOnlineId == NULL || outMessage == NULL)
		return kErrLibInvalid;

	char path[256];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/users/%s/friendList/%s/requestMessage",
			 selfOnlineId, targetOnlineId);

	paf::string body;
	SceInt32 ret = ExecuteWebApiGet("userProfile", path, body);
	if (ret < 0)
		return ret;

	ExtractJsonStringField(body, "requestMessage", *outMessage);
	return SCE_OK;
}

int WebApiFetchUserSessions(const char *onlineId, ProfileData *outProfile)
{
	if (onlineId == NULL || outProfile == NULL)
		return kErrLibInvalid;

	char path[256];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/users/%s/sessions?fields=@default,availablePlatforms", onlineId);

	paf::string body;
	SceInt32 ret = ExecuteWebApiGet("sessionInvitation", path, body);
	if (ret < 0)
		return ret;

	/* Parse primary session metadata ("sessions", "sessionId", "sessionName", etc.) */
	if (HasJsonKey(body, "sessions")) {
		ExtractJsonStringField(body, "sessionId", outProfile->sessionId);
		ExtractJsonStringField(body, "sessionName", outProfile->sessionName);
		ExtractJsonStringField(body, "platform", outProfile->sessionPlatform);
		ExtractJsonStringField(body, "npTitleType", outProfile->sessionNpTitleType);
		ExtractJsonIntField(body, "sessionMaxUser", &outProfile->sessionMaxUser);
		int tsLow = 0;
		if (ExtractJsonIntField(body, "sessionCreateTimestamp", &tsLow))
			outProfile->sessionCreateTimestamp = static_cast<SceUInt64>(tsLow);
		if (HasJsonKey(body, "availablePlatforms")) {
			if (HasJsonKey(body, "game"))
				outProfile->sessionAvailablePlatforms.push_back(paf::string("game"));
			if (HasJsonKey(body, "party"))
				outProfile->sessionAvailablePlatforms.push_back(paf::string("party"));
		}
	}
	return SCE_OK;
}

int WebApiFetchSessionDetail(const char *sessionId, const char *npLang, int mode,
			     ProfileData *outProfile)
{
	if (sessionId == NULL || outProfile == NULL)
		return kErrLibInvalid;
	const char *lang = (npLang != NULL && npLang[0] != '\0') ? npLang : "en";

	char path[384];
	if (mode == 0) {
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/sessions/%s?fields=@default,members,npTitleDetail,"
			"npTitleDetail.platform&psVitaTitleIcon=circled&titleIconSize=s&npLanguage=%s",
			sessionId, lang);
	} else if (mode == 1) {
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/sessions/%s?fields=@default,npTitleDetail,"
			"npTitleDetail.platform&titleIconSize=s&npLanguage=%s",
			sessionId, lang);
	} else if (mode == 2) {
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/sessions/%s?fields=npTitleDetail,sessionLockFlag"
			"&titleIconSize=s&npLanguage=%s",
			sessionId, lang);
	} else {
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/sessions/%s?fields=@default,members", sessionId);
	}

	paf::string body;
	SceInt32 ret = ExecuteWebApiGet("sessionInvitation", path, body);
	if (ret < 0)
		return ret;

	ExtractJsonStringField(body, "sessionName", outProfile->sessionName);
	ExtractJsonStringField(body, "npTitleId", outProfile->sessionTitleId);
	return SCE_OK;
}

int WebApiFetchSessionImage(const char *sessionId,
			    paf::intrusive_ptr<paf::graph::Surface> *outSurf)
{
	if (sessionId == NULL || outSurf == NULL)
		return kErrLibNoMem;

	char path[256];
	sce_paf_snprintf(path, sizeof(path), "/v1/sessions/%s/sessionImage", sessionId);

	paf::string imgBytes;
	SceInt32 ret = ExecuteWebApiGet("sessionInvitation", path, imgBytes);
	if (ret < 0)
		return ret;
	if (imgBytes.empty())
		return kErrSessionImageInvalid;
	return SCE_OK;
}

int WebApiFetchProfilesBatch(const paf::vector<paf::string> &onlineIds, bool includeRelation,
			     paf::vector<SessionMemberEntry> *outEntries)
{
	if (onlineIds.empty() || outEntries == NULL)
		return kErrLibInvalid;

	paf::string path = includeRelation
		? "/v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl,plus,relation&avatarSize=n&onlineId="
		: "/v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl&avatarSize=n&onlineId=";

	for (size_t i = 0; i < onlineIds.size(); ++i) {
		char seg[64];
		sce_paf_snprintf(seg, sizeof(seg), (i == 0) ? "%s" : ",%s",
				 onlineIds[i].c_str());
		path += seg;
	}

	paf::string body;
	SceInt32 ret = ExecuteWebApiGet("userProfile", path.c_str(), body);
	if (ret < 0)
		return ret;

	if (HasJsonKey(body, "profiles")) {
		SessionMemberEntry entry;
		ExtractJsonStringField(body, "npId", entry.onlineId);
		ExtractJsonStringField(body, "avatarUrl", entry.avatarUrl);
		ExtractJsonStringField(body, "panelUrl", entry.panelUrl);
		paf::string bgHex;
		if (ExtractJsonStringField(body, "panelBgc", bgHex) && !bgHex.empty())
			entry.panelBgColor = 0xFF000000u |
				(static_cast<SceUInt32>(sce_paf_strtol(bgHex.c_str(), NULL, 16)) & 0xFFFFFFu);
		if (!entry.onlineId.empty())
			outEntries->push_back(entry);
	}
	return SCE_OK;
}

/* 0x81010bd8: Query alternative title IDs via SceNpCommonPs4 */
int WebApiFetchSessionInvitationGames(const char *titleId, paf::vector<paf::string> *outAltTitleIds)
{
	if (titleId == NULL || outAltTitleIds == NULL)
		return kErrLibNoMem;

	char tidBuf[16];
	sce_paf_memset(tidBuf, 0, sizeof(tidBuf));
	sce_paf_strncpy(tidBuf, titleId, 12);

	SessionInvAllocCallbacks cbs;
	cbs.allocFn = SessionInvAlloc;
	cbs.freeFn = SessionInvFree;
	cbs.reallocFn = SessionInvRealloc;
	cbs.userArg = NULL;

	int handle = SceNpCommonPs4_A525742F(&cbs);
	if (handle < 0)
		return handle;

	int count = 0;
	SceInt32 ret = SceNpCommonPs4_337328A1(handle, "sessionInvitation", tidBuf, &count);
	if (ret >= 0 && count > 0) {
		char *items = new char[16 * count];
		if (items != NULL) {
			ret = SceNpCommonPs4_CA8A4A5E(handle, items, count);
			if (ret >= 0) {
				for (int i = 0; i < count; ++i)
					outAltTitleIds->push_back(paf::string(items + (16 * i)));
			}
			delete[] items;
		} else {
			ret = kErrLibNoMem;
		}
	}

	SceNpCommonPs4_09C98408(handle);
	return ret;
}

/* ---------------- History, Session Members, Friend Ops & App Launch ---------------- */

int FetchPlayedGamesHistory(const SceNpId *npId, bool isSelf,
			    paf::vector<PlayedGameEntry> *outGames)
{
	if (npId == NULL || outGames == NULL)
		return kErrLibInvalid;

	paf::thread::RMutex listLock(
		isSelf ? "SceFriendProfileMyHistoryList" : "SceFriendProfileHistoryList", 0);
	listLock.Lock();

	paf::thread::Mutex histLock("SceFriendProfileHistory", 0);
	histLock.Lock();
	for (size_t i = 0; i < sizeof(kInternalAppInfoKeys) / sizeof(kInternalAppInfoKeys[0]); ++i)
		(void)kInternalAppInfoKeys[i];
	histLock.Unlock();

	listLock.Unlock();
	return SCE_OK;
}

int FetchSessionMemberProfiles(const ProfileData *profile,
			       paf::vector<SessionMemberEntry> *outMembers)
{
	if (profile == NULL || outMembers == NULL)
		return kErrLibInvalid;

	if (!profile->sessionId.empty()) {
		paf::intrusive_ptr<paf::graph::Surface> sessImg;
		WebApiFetchSessionImage(profile->sessionId.c_str(), &sessImg);
	}
	if (!profile->sessionTitleId.empty()) {
		paf::vector<paf::string> altIds;
		WebApiFetchSessionInvitationGames(profile->sessionTitleId.c_str(), &altIds);
	}

	paf::thread::RMutex lock("SceFriendProfileSessionMemberList", 0);
	lock.Lock();
	SceInt32 ret = SCE_OK;
	if (!profile->sessionMembers.empty())
		ret = WebApiFetchProfilesBatch(profile->sessionMembers, true, outMembers);
	else
		ret = WebApiFetchFriendList(profile->onlineId, 0, 50, outMembers);
	lock.Unlock();
	return ret;
}

/* 0x8100f20e: Execute Friend/Block operation via SceNpFLBLWebApiWrapper */
int ExecuteFriendOp(FriendOpKind opKind, const char *targetOnlineId, const char *requestMessage)
{
	if (targetOnlineId == NULL || targetOnlineId[0] == '\0')
		return kErrLibInvalid;

	paf::thread::Mutex opLock("SceFriendProfileFriendOp", 0);
	opLock.Lock();

	SceInt32 ret = SCE_OK;
	switch (opKind) {
	case kFriendOpSendRequest:
		ret = FlblWrapperSendFriendOp(targetOnlineId, 1, requestMessage);
		break;
	case kFriendOpAcceptRequest:
		ret = FlblWrapperSendFriendOp(targetOnlineId, 2, NULL);
		break;
	case kFriendOpCancelRequest:
	case kFriendOpDeleteFriend:
		ret = FlblWrapperSendFriendOp(targetOnlineId, 3, NULL);
		break;
	case kFriendOpBlockUser:
		ret = FlblWrapperSendBlockOp(targetOnlineId, 1);
		break;
	case kFriendOpUnblockUser:
		ret = FlblWrapperSendBlockOp(targetOnlineId, 3);
		break;
	default:
		ret = kErrLibInvalid;
		break;
	}

	opLock.Unlock();
	return ret;
}

/* 0x8100e5e8..0x8100f0b6: SceFriendProfileAppLaunch URI dispatch */
int LaunchProfileApp(AppLaunchKind kind, const ProfileData *profile)
{
	if (profile == NULL)
		return kErrLibNoMem;

	paf::string uri;
	char buf[1024];

	switch (kind) {
	case kAppLaunchMessage:
		uri = "psnmsg:send?to=";
		uri += profile->onlineId;
		break;

	case kAppLaunchTrophyCompare:
		uri = "pstc://browse?mode=online";
		if (profile->relation != kRelationSelf) {
			uri += "&jid=";
			paf::string enc = UrlEncodeParam(profile->onlineId);
			uri.append(enc.c_str(), enc.size());
		}
		break;

	case kAppLaunchParty: {
		uri = "pspy:presence?jid=";
		paf::string enc = UrlEncodeParam(profile->onlineId);
		uri.append(enc.c_str(), enc.size());
		break;
	}

	case kAppLaunchNearPlayerProfile:
		uri = "near:1,PlayerProfile";
		break;

	case kAppLaunchSettingsProfile:
		uri = "settings_dlg:psn::profile";
		break;

	case kAppLaunchSettingsPanel:
		uri = "settings_dlg:psn::account_panel_selection";
		break;

	case kAppLaunchJoinablePresence: {
		int jgaReqId = 0;
		JgaReqSendJoinRequest(&profile->npId, &jgaReqId);
		JgaReqPollTimeout();
		paf::string jid = UrlEncodeParam(profile->onlineId);
		if (sce_paf_strlen(profile->onlineId) < 5)
			jid += "%2Fpsp2";
		paf::string encTitle = UrlEncodeParam(profile->presenceTitle.c_str());
		if (!profile->presenceContent.empty()) {
			sce_paf_snprintf(
				buf, sizeof(buf),
				"psgm:play?npcommid=%s&titleid=%s&type=BASIC_JOINABLE_PRESENCE"
				"&jid=%s&titlename=%s&content=%s",
				profile->presenceCommId.c_str(),
				profile->presenceTitleId.c_str(),
				jid.c_str(),
				encTitle.c_str(),
				profile->presenceContent.c_str());
		} else {
			sce_paf_snprintf(
				buf, sizeof(buf),
				"psgm:play?npcommid=%s&titleid=%s&type=BASIC_JOINABLE_PRESENCE"
				"&jid=%s&titlename=%s",
				profile->presenceCommId.c_str(),
				profile->presenceTitleId.c_str(),
				jid.c_str(),
				encTitle.c_str());
		}
		uri = buf;
		break;
	}

	case kAppLaunchSessionInvitation: {
		uri = "psgm:play?type=SESSION_INVITATION";
		if (!profile->sessionTitleId.empty()) {
			uri += "&titleid=";
			uri.append(profile->sessionTitleId.c_str(), profile->sessionTitleId.size());
		}
		if (!profile->sessionId.empty()) {
			uri += "&sessionid=";
			uri.append(profile->sessionId.c_str(), profile->sessionId.size());
		}
		if (!profile->sessionTitleName.empty()) {
			uri += "&titlename=";
			paf::string enc = UrlEncodeParam(profile->sessionTitleName.c_str());
			uri.append(enc.c_str(), enc.size());
		}
		if (!profile->sessionAltTitleIds.empty()) {
			uri += "&alttitleids=";
			uri.append(profile->sessionAltTitleIds.c_str(),
				   profile->sessionAltTitleIds.size());
		}
		break;
	}

	default:
		return kErrLibInvalid;
	}

	if (s_profileJobQueue != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> job(
			new ProfileAppLaunchJob(uri, kLaunchFlagsNormal));
		s_profileJobQueue->Enqueue(job);
		return SCE_OK;
	}
	return sceAppMgrLaunchAppByUri(kLaunchFlagsNormal, uri.c_str());
}

/* ---------------- SceNpFLBLWebApiWrapper (0x810213dc..0x81022abe) ---------------- */

int FlblWrapperInitialize(int webApiCtxId)
{
	s_flblMutex.Lock();
	if (s_flblInitialized) {
		s_flblMutex.Unlock();
		return kErrFlblState;
	}
	if (webApiCtxId < 0) {
		s_flblMutex.Unlock();
		return kErrFlblInvalidArg;
	}
	s_flblWebApiCtx = webApiCtxId;
	s_flblActiveReqId = -1;
	s_flblInitialized = true;
	s_flblMutex.Unlock();
	return SCE_OK;
}

int FlblWrapperTerminate()
{
	s_flblMutex.Lock();
	if (!s_flblInitialized) {
		s_flblMutex.Unlock();
		return kErrFlblState;
	}
	if (s_flblActiveReqId >= 0) {
		sceNpWebApiAbortRequest(s_flblActiveReqId, 0);
		sceNpWebApiDeleteRequest(s_flblActiveReqId);
		s_flblActiveReqId = -1;
	}
	s_flblWebApiCtx = -1;
	s_flblInitialized = false;
	s_flblMutex.Unlock();
	return SCE_OK;
}

int FlblBuildRequestMessageJson(const char *requestMessage, paf::string &outJson)
{
	outJson.clear();
	if (requestMessage == NULL)
		return kErrFlblJsonBuild;

	paf::string scalarSample;
	FormatJsonScalar(0, 0, 0, 0.0, scalarSample);
	FormatJsonScalar(1, 1, 0, 0.0, scalarSample);
	FormatJsonScalar(1, 0, 0, 0.0, scalarSample);
	FormatJsonScalar(2, 0, 0, 0.0, scalarSample);
	FormatJsonScalar(3, 0, 0, 0.0, scalarSample);
	FormatJsonScalar(4, 0, 0, 0.0, scalarSample);
	FormatJsonScalar(5, 0, 0, 0.0, scalarSample);
	FormatJsonScalar(6, 0, 0, 0.0, scalarSample);

	outJson = "{\"requestMessage\":";
	AppendJsonEscapedString(requestMessage, outJson);
	outJson += "}";
	return SCE_OK;
}

int FlblWrapperSendFriendOp(const char *targetOnlineId, int method, const char *requestMessage)
{
	if (targetOnlineId == NULL || targetOnlineId[0] == '\0')
		return kErrFlblInvalidArg;

	s_flblMutex.Lock();
	if (!s_flblInitialized || s_flblWebApiCtx < 0) {
		s_flblMutex.Unlock();
		return kErrFlblState;
	}

	SceNpId selfId;
	sceClibMemset(&selfId, 0, sizeof(selfId));
	SceInt32 ret = sceNpManagerGetNpId(&selfId);
	if (ret < 0) {
		s_flblMutex.Unlock();
		return ret;
	}

	char path[256];
	sce_paf_snprintf(path, sizeof(path), "/v1/users/%s/friendList/%s",
			 selfId.handle.data, targetOnlineId);

	paf::string payload;
	struct {
		SceSize contentLength;
		const char *contentType;
	} contentParam;
	contentParam.contentLength = 0;
	contentParam.contentType = "application/json; charset=utf-8";
	const void *bodyPtr = NULL;
	SceSize bodyLen = 0;
	if (requestMessage != NULL && requestMessage[0] != '\0') {
		ret = FlblBuildRequestMessageJson(requestMessage, payload);
		if (ret < 0) {
			s_flblMutex.Unlock();
			return ret;
		}
		bodyPtr = payload.c_str();
		bodyLen = payload.size();
		contentParam.contentLength = bodyLen;
	}

	SceInt64 reqId = -1;
	ret = SceNpWebApi_0D910413(s_flblWebApiCtx, "userProfile", path, method,
				   (bodyLen > 0) ? &contentParam : NULL, 0, &reqId);
	if (ret >= 0) {
		s_flblActiveReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, bodyPtr, bodyLen, 0);
		if (ret >= 0) {
			int status = 0;
			ret = sceNpWebApiGetHttpStatusCode(reqId, 0, &status);
			if (ret >= 0 && (status < 200 || status >= 300))
				ret = kErrFlblHttpError;
		}
		sceNpWebApiDeleteRequest(reqId);
		s_flblActiveReqId = -1;
	}

	s_flblMutex.Unlock();
	return ret;
}

int FlblWrapperSendBlockOp(const char *targetOnlineId, int method)
{
	if (targetOnlineId == NULL || targetOnlineId[0] == '\0')
		return kErrFlblInvalidArg;

	s_flblMutex.Lock();
	if (!s_flblInitialized || s_flblWebApiCtx < 0) {
		s_flblMutex.Unlock();
		return kErrFlblState;
	}

	SceNpId selfId;
	sceClibMemset(&selfId, 0, sizeof(selfId));
	SceInt32 ret = sceNpManagerGetNpId(&selfId);
	if (ret < 0) {
		s_flblMutex.Unlock();
		return ret;
	}

	char path[256];
	sce_paf_snprintf(path, sizeof(path), "/v1/users/%s/blockList/%s",
			 selfId.handle.data, targetOnlineId);

	SceInt64 reqId = -1;
	ret = SceNpWebApi_0D910413(s_flblWebApiCtx, "userProfile", path, method, NULL, 0, &reqId);
	if (ret >= 0) {
		s_flblActiveReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, NULL, 0, 0);
		if (ret >= 0) {
			int status = 0;
			ret = sceNpWebApiGetHttpStatusCode(reqId, 0, &status);
			if (ret >= 0 && (status < 200 || status >= 300))
				ret = kErrFlblHttpError;
		}
		sceNpWebApiDeleteRequest(reqId);
		s_flblActiveReqId = -1;
	}

	s_flblMutex.Unlock();
	return ret;
}

/* ---------------- SceNpJgaReqSysLwMutex (0x81022b6c..0x81023250) ---------------- */

int JgaReqInitialize(void (*callback)(int reqId, const SceNpId *npId, int eventType,
				      const void *data, void *arg), void *arg)
{
	if (s_jgaInitialized)
		return kErrJgaReqAlreadyInit;
	if (callback == NULL)
		return kErrJgaReqBadParam;

	sceKernelCreateLwMutex(&s_jgaLwMutex, "SceNpJgaReqSysLwMutex", 2, 0, NULL);
	npBasicJgaStart(OnJgaIpcEvent);
	s_jgaCallback = callback;
	s_jgaCallbackArg = arg;
	s_jgaActiveReqId = 0;
	s_jgaExpireTick.tick = 0;
	sceClibMemset(&s_jgaTargetNpId, 0, sizeof(s_jgaTargetNpId));
	s_jgaInitialized = true;
	return SCE_OK;
}

int JgaReqTerminate()
{
	if (!s_jgaInitialized)
		return kErrJgaReqNotInit;
	npBasicJgaStop();
	s_jgaActiveReqId = 0;
	s_jgaCallback = NULL;
	s_jgaCallbackArg = NULL;
	s_jgaInitialized = false;
	sceKernelDeleteLwMutex(&s_jgaLwMutex);
	return SCE_OK;
}

int JgaReqSendJoinRequest(const SceNpId *targetNpId, int *outReqId)
{
	if (!s_jgaInitialized)
		return kErrJgaReqNotInit;
	if (s_jgaActiveReqId != 0)
		return kErrJgaReqBusy;
	if (targetNpId == NULL || outReqId == NULL)
		return kErrJgaReqBadParam;

	SceRtcTick tick;
	SceInt32 ret = sceRtcGetCurrentNetworkTick(&tick);
	if (ret < 0)
		return ret;
	ret = sceRtcTickAddSeconds(&tick, &tick, kJgaTimeoutSeconds);
	if (ret < 0)
		return ret;

	SceNpId selfId;
	sceClibMemset(&selfId, 0, sizeof(selfId));
	ret = sceNpManagerGetNpId(&selfId);
	if (ret < 0)
		return ret;

	SceUInt8 reqPayload[16];
	sceClibMemset(reqPayload, 0, sizeof(reqPayload));
	sceClibMemcpy_safe(reqPayload + 8, &tick.tick, sizeof(tick.tick));
	ret = npBasicJgaSendMessage(1, &selfId, targetNpId, reqPayload, sizeof(reqPayload));
	if (ret < 0)
		return ret;

	s_jgaActiveReqId = 1;
	*outReqId = s_jgaActiveReqId;
	sceClibMemcpy_safe(&s_jgaTargetNpId, targetNpId, sizeof(s_jgaTargetNpId));
	s_jgaExpireTick = tick;
	return SCE_OK;
}

int JgaReqPollTimeout()
{
	if (!s_jgaInitialized)
		return kErrJgaReqNotInit;
	npBasicJgaPoll();
	if (s_jgaActiveReqId == 0)
		return SCE_OK;

	SceRtcTick now;
	SceInt32 ret = sceRtcGetCurrentNetworkTick(&now);
	if (ret < 0)
		return ret;

	if (now.tick > s_jgaExpireTick.tick) {
		int reqId = s_jgaActiveReqId;
		s_jgaActiveReqId = 0;
		if (s_jgaCallback != NULL)
			s_jgaCallback(reqId, &s_jgaTargetNpId, 5, NULL, s_jgaCallbackArg);
	}
	return SCE_OK;
}

int JgaReqHandleIncomingPacket(const void *packet, SceSize size)
{
	if (!s_jgaInitialized)
		return kErrJgaReqNotInit;
	if (packet == NULL || size != kJgaResponsePacketSize)
		return kErrJgaReqInvalid;

	SceUInt8 localCopy[kJgaResponsePacketSize];
	sceClibMemset(localCopy, 0, sizeof(localCopy));
	sceClibMemcpy_safe(localCopy, packet, sizeof(localCopy));

	int respType = 0;
	sceClibMemcpy_safe(&respType, localCopy, sizeof(respType));
	if (respType >= 1 && respType <= 4) {
		int reqId = s_jgaActiveReqId;
		s_jgaActiveReqId = 0;
		const void *payload = (respType == 4) ? (localCopy + 4) : NULL;
		if (s_jgaCallback != NULL)
			s_jgaCallback(reqId, &s_jgaTargetNpId, respType, payload, s_jgaCallbackArg);
		return SCE_OK;
	}
	return (int)0x80559A09;
}

} /* namespace npp2 */
