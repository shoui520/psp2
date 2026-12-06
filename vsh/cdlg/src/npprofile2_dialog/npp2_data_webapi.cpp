/*
 * npp2_data_webapi.cpp: /database/friends.db mount & cache compat,
 * history/session lists, SceFriendProfileAppLaunch URI launchers,
 * SceFriendProfileWebApi / ProfileWebApiJob / SceFriendProfileJobQueue
 * (0x8100ab20..0x81011990), SceNpFLBLWebApiWrapper JSON/WebAPI wrapper,
 * SceNpJgaReqSysLwMutex (0x810213dc..0x81023250), and SceFriendLib
 * JID/URI helpers (0x810568da..0x81056ad4) for SceNpProfile2DialogPlugin.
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
#include <framework.h>
#include <graphics/surface/surface.h>
#include <image/image.h>
#include <job/job.h>
#include <memory/heap_allocator.h>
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
SceInt32 sceNpWebApiUtilityParseNpId(const char *str, SceNpId *npId);
int sceRtcGetCurrentRetainedNetworkTick(SceRtcTick *tick);
}

namespace npp2 {

namespace {

enum {
	kFriendsAppDataId            = 101,
	kWebApiSysmoduleId           = 0x53u,
	kWebApiPoolSize              = 0x4000u,
	kWebApiReadBufSize           = 0x4000u,
	kWebApiSessionImageMaxSize   = 0x28000u,
	kWebApiJsonParserCtxSize     = 1856u,
	kWebApiFriendPageLimit       = 20,
	kLaunchFlagsNormal           = 0x20000,
	kJgaTimeoutSeconds           = 30,
	kJgaResponsePacketSize       = 132
};

/* /database/friends.db mount state (0x8100ab20..0x8100ac70) */
static bool s_friendsDbMounted = false;
static char s_friendsDbMountPoint[16];

/* WebAPI & NpCommonPs4 state (0x8101109a..0x81011990) */
static paf::memory::HeapAllocator *s_profileHeap = NULL;
static bool s_webApiModuleLoaded = false;
static bool s_webApiAuthRetried = false;
static void *s_webApiPoolA = NULL;
static void *s_webApiReadBuf = NULL;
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

/* 0x810878f0: 21-entry npLanguage lookup table indexed by paf::Framework language */
static const char *const kNpLanguageTable[21] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"zh-TW", "zh-CN", "fi", "sv", "da", "no", "pl", "pt-BR",
	"en-GB", "tr", "es-MX"
};

/* Static key filter list for app info filtering (0x81010ea8) */
static const char *const kInternalAppInfoKeys[] = {
	"#LIBLOCATION",
	"#_ctime",
	"#_livearea_path",
	"#_lltime",
	"#_promote_attr",
	"#_up_status",
	"#appconf"
};

/* 0x8101109a / 0x810110c8: ProfileWebApi heap context wrappers */
static __attribute__((noinline)) void *ProfileAlloc(SceSize size)
{
	if (s_profileHeap != NULL)
		return s_profileHeap->sce_paf_malloc(size);
	return sce_paf_malloc(size);
}

static __attribute__((noinline)) void ProfileFree(void *ptr)
{
	if (ptr == NULL)
		return;
	if (s_profileHeap != NULL)
		s_profileHeap->sce_paf_free(ptr);
	else
		sce_paf_free(ptr);
}

/* 0x810112bc: Resolve current NP language code from paf::Framework */
static __attribute__((noinline)) const char *GetNpLanguageString()
{
	paf::Framework *fw = paf::Framework::Instance();
	if (fw == NULL)
		return "en";
	int lang = static_cast<int>(fw->GetLocale());
	if (lang < 0 || lang >= 21)
		return "en";
	return kNpLanguageTable[lang];
}

/* ---------------- Authentic SceNpCommonPs4 JSON Schemas ---------------- */

struct NpJsonSchemaEntry {
	SceInt32 nodeType;
	const char *keyName;
	SceInt32 hasChildren;
};

struct NpJsonSchemaRoot {
	const NpJsonSchemaEntry *const *levels;
	SceUInt32 levelCount;
};

struct NpJsonTokenValue {
	SceInt32 valueType;
	char payload[1];
};

/* 0x81086ce8: User profile & requestMessage & friendCount schema */
static const NpJsonSchemaEntry kProfileL0[] = {
	{ 1, NULL, 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kProfileL1[] = {
	{ 1, "npId", 0 },
	{ 1, "avatarUrl", 0 },
	{ 1, "panelBgc", 0 },
	{ 1, "panelUrl", 0 },
	{ 1, "aboutMe", 0 },
	{ 1, "languagesUsed", 1 },
	{ 1, "plus", 0 },
	{ 1, "trophySummary", 1 },
	{ 1, "relation", 0 },
	{ 1, "presence", 1 },
	{ 1, "requestMessageFlag", 0 },
	{ 1, "requestMessage", 0 },
	{ 1, "totalResults", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kProfileL2[] = {
	{ 1, "level", 0 },
	{ 1, "progress", 0 },
	{ 1, "earnedTrophies", 1 },
	{ 1, "primaryInfo", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kProfileL3[] = {
	{ 1, "platinum", 0 },
	{ 1, "gold", 0 },
	{ 1, "silver", 0 },
	{ 1, "bronze", 0 },
	{ 1, "onlineStatus", 0 },
	{ 1, "platform", 0 },
	{ 1, "gameTitleInfo", 1 },
	{ 1, "gameStatus", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kProfileL4[] = {
	{ 1, "titleName", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kProfileLevels[5] = {
	kProfileL0, kProfileL1, kProfileL2, kProfileL3, kProfileL4
};
static const NpJsonSchemaRoot kProfileSchema = { kProfileLevels, 5u };

/* 0x81086de0: /v1/users/%s/sessions schema */
static const NpJsonSchemaEntry kSessionsL1[] = {
	{ 1, "sessions", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kSessionsL2[] = {
	{ 2, NULL, 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kSessionsL3[] = {
	{ 1, "platform", 0 },
	{ 1, "npTitleType", 0 },
	{ 1, "sessionId", 0 },
	{ 1, "availablePlatforms", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kSessionsL4[] = {
	{ 2, NULL, 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kSessionsLevels[5] = {
	kProfileL0, kSessionsL1, kSessionsL2, kSessionsL3, kSessionsL4
};
static const NpJsonSchemaRoot kSessionsSchema = { kSessionsLevels, 5u };

/* 0x81086fe8: /v1/sessions/%s detail & members schema */
static const NpJsonSchemaEntry kSessionDetailL1[] = {
	{ 1, "sessionMaxUser", 0 },
	{ 1, "sessionName", 0 },
	{ 1, "sessionCreateTimestamp", 0 },
	{ 1, "availablePlatforms", 1 },
	{ 1, "members", 1 },
	{ 1, "npTitleDetail", 1 },
	{ 1, "sessionLockFlag", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kSessionDetailL3[] = {
	{ 1, "onlineId", 0 },
	{ 1, "platform", 0 },
	{ 1, "npTitleId", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kSessionDetailLevels[4] = {
	kProfileL0, kSessionDetailL1, kSessionsL2, kSessionDetailL3
};
static const NpJsonSchemaRoot kSessionDetailSchema = { kSessionDetailLevels, 4u };

/* 0x810870c4: /v1/profiles batch schema */
static const NpJsonSchemaEntry kBatchProfilesL1[] = {
	{ 1, "profiles", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kBatchProfilesL3[] = {
	{ 1, "npId", 0 },
	{ 1, "avatarUrl", 0 },
	{ 1, "panelBgc", 0 },
	{ 1, "panelUrl", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kBatchProfilesLevels[4] = {
	kProfileL0, kBatchProfilesL1, kSessionsL2, kBatchProfilesL3
};
static const NpJsonSchemaRoot kBatchProfilesSchema = { kBatchProfilesLevels, 4u };

/* 0x810869d4: /v1/profiles with plus & relation schema */
static const NpJsonSchemaEntry kHistoryProfilesL3[] = {
	{ 1, "npId", 0 },
	{ 1, "avatarUrl", 0 },
	{ 1, "panelBgc", 0 },
	{ 1, "panelUrl", 0 },
	{ 1, "plus", 0 },
	{ 1, "relation", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kHistoryProfilesLevels[4] = {
	kProfileL0, kBatchProfilesL1, kSessionsL2, kHistoryProfilesL3
};
static const NpJsonSchemaRoot kHistoryProfilesSchema = { kHistoryProfilesLevels, 4u };

static bool ParseNpJsonInt(const NpJsonTokenValue *val, int *out)
{
	if (val == NULL || out == NULL)
		return false;
	if (val->valueType == 3 || val->valueType == 4) {
		*out = static_cast<int>(sce_paf_strtol(val->payload, NULL, 10));
		return true;
	}
	return false;
}

static bool ParseNpJsonBool(const NpJsonTokenValue *val, bool *out)
{
	if (val == NULL || out == NULL)
		return false;
	if (val->valueType == 1) {
		*out = true;
		return true;
	}
	if (val->valueType == 2) {
		*out = false;
		return true;
	}
	return false;
}

static bool ParseNpJsonString(const NpJsonTokenValue *val, paf::string *out)
{
	if (val == NULL || out == NULL || val->valueType != 5)
		return false;
	*out = val->payload;
	return true;
}

/* 0x8100c30a: Profile JSON stream callback */
static int ProfileJsonCallback(int parserHandle, int eventType, int depth, SceUInt32 fieldIndex,
			       int arrayIndex, void *valuePtr, int extra, void *userData)
{
	(void)parserHandle;
	(void)arrayIndex;
	(void)extra;
	ProfileData *prof = static_cast<ProfileData *>(userData);
	const NpJsonTokenValue *val = static_cast<const NpJsonTokenValue *>(valuePtr);
	if (prof == NULL || eventType != 3 || val == NULL)
		return 0;

	if (depth == 1) {
		paf::string str;
		int iVal = 0;
		bool bVal = false;
		switch (fieldIndex) {
		case 0: /* npId */
			if (ParseNpJsonString(val, &str))
				sceNpWebApiUtilityParseNpId(str.c_str(), &prof->npId);
			break;
		case 1: /* avatarUrl */
			ParseNpJsonString(val, &prof->avatarUrl);
			break;
		case 2: /* panelBgc */
			if (ParseNpJsonString(val, &str) && !str.empty()) {
				SceUInt32 rgb = static_cast<SceUInt32>(
					sce_paf_strtol(str.c_str(), NULL, 16));
				prof->panelBgColor = 0xFF000000u | (rgb & 0x00FFFFFFu);
			}
			break;
		case 3: /* panelUrl */
			ParseNpJsonString(val, &prof->panelUrl);
			break;
		case 4: /* aboutMe */
			ParseNpJsonString(val, &prof->aboutMe);
			break;
		case 5: /* languagesUsed */
			if (ParseNpJsonString(val, &str)) {
				if (str == "fr-CA")
					prof->languagesUsed = str;
				else if (prof->languagesUsed.empty())
					prof->languagesUsed = str;
			}
			break;
		case 6: /* plus */
			if (ParseNpJsonInt(val, &iVal))
				prof->isPlus = (iVal != 0);
			else if (ParseNpJsonBool(val, &bVal))
				prof->isPlus = bVal;
			break;
		case 8: /* relation */
			if (ParseNpJsonString(val, &str)) {
				if (str == "blocked")
					prof->relation = kRelationBlocked;
				else if (str == "friend")
					prof->relation = kRelationFriend;
				else if (str == "requesting")
					prof->relation = kRelationRequestSent;
				else if (str == "requested")
					prof->relation = kRelationRequestReceived;
			}
			break;
		case 10: /* requestMessageFlag */
			if (ParseNpJsonBool(val, &bVal))
				prof->hasRequestMessage = bVal;
			else if (ParseNpJsonInt(val, &iVal))
				prof->hasRequestMessage = (iVal != 0);
			break;
		case 11: /* requestMessage */
			ParseNpJsonString(val, &prof->requestMessage);
			break;
		case 12: /* totalResults */
			if (ParseNpJsonInt(val, &iVal))
				prof->friendCount = iVal;
			break;
		default:
			break;
		}
	} else if (depth == 2) {
		int iVal = 0;
		if (fieldIndex == 0 && ParseNpJsonInt(val, &iVal))
			prof->trophyLevel = iVal;
		else if (fieldIndex == 1 && ParseNpJsonInt(val, &iVal))
			prof->trophyProgress = iVal;
	} else if (depth == 3) {
		int iVal = 0;
		paf::string str;
		switch (fieldIndex) {
		case 0:
			if (ParseNpJsonInt(val, &iVal))
				prof->trophyPlatinum = iVal;
			break;
		case 1:
			if (ParseNpJsonInt(val, &iVal))
				prof->trophyGold = iVal;
			break;
		case 2:
			if (ParseNpJsonInt(val, &iVal))
				prof->trophySilver = iVal;
			break;
		case 3:
			if (ParseNpJsonInt(val, &iVal))
				prof->trophyBronze = iVal;
			break;
		case 4:
			if (ParseNpJsonString(val, &str)) {
				prof->presenceStatus = str;
				if (str == "online")
					prof->isOnline = true;
				else if (str == "standby")
					prof->isStandby = true;
			}
			break;
		case 5:
			ParseNpJsonString(val, &prof->presencePlatform);
			break;
		default:
			break;
		}
	} else if (depth == 4 && fieldIndex == 0) {
		ParseNpJsonString(val, &prof->presenceTitle);
	}
	return 0;
}

/* 0x8100c50a: Sessions list JSON stream callback */
static int SessionsJsonCallback(int parserHandle, int eventType, int depth, SceUInt32 fieldIndex,
				int arrayIndex, void *valuePtr, int extra, void *userData)
{
	(void)parserHandle;
	(void)arrayIndex;
	(void)extra;
	ProfileData *prof = static_cast<ProfileData *>(userData);
	const NpJsonTokenValue *val = static_cast<const NpJsonTokenValue *>(valuePtr);
	if (prof == NULL || eventType != 3 || val == NULL)
		return 0;

	paf::string str;
	if (depth == 3 && ParseNpJsonString(val, &str)) {
		if (fieldIndex == 0)
			prof->sessionPlatform = str;
		else if (fieldIndex == 1) {
			prof->sessionNpTitleType = str;
			if (str == "game" || str == "party")
				prof->sessionAvailablePlatforms.push_back(str);
		} else if (fieldIndex == 2)
			prof->sessionId = str;
	} else if (depth == 4 && ParseNpJsonString(val, &str)) {
		prof->sessionAvailablePlatforms.push_back(str);
	}
	return 0;
}

/* 0x8100d1a8: Session detail & members JSON stream callback */
static int SessionDetailJsonCallback(int parserHandle, int eventType, int depth,
				     SceUInt32 fieldIndex, int arrayIndex, void *valuePtr,
				     int extra, void *userData)
{
	(void)parserHandle;
	(void)arrayIndex;
	(void)extra;
	ProfileData *prof = static_cast<ProfileData *>(userData);
	const NpJsonTokenValue *val = static_cast<const NpJsonTokenValue *>(valuePtr);
	if (prof == NULL || eventType != 3 || val == NULL)
		return 0;

	paf::string str;
	int iVal = 0;
	bool bVal = false;
	if (depth == 1) {
		if (fieldIndex == 0 && ParseNpJsonInt(val, &iVal))
			prof->sessionMaxUser = iVal;
		else if (fieldIndex == 1 && ParseNpJsonString(val, &str))
			prof->sessionName = str;
		else if (fieldIndex == 2 && ParseNpJsonInt(val, &iVal))
			prof->sessionCreateTimestamp = static_cast<SceUInt64>(iVal);
		else if (fieldIndex == 6 && ParseNpJsonBool(val, &bVal))
			prof->sessionLockFlag = bVal;
	} else if (depth == 3 && ParseNpJsonString(val, &str)) {
		if (fieldIndex == 0)
			prof->sessionMembers.push_back(str);
		else if (fieldIndex == 2)
			prof->sessionTitleId = str;
	}
	return 0;
}

/* 0x8100d81a / 0x8100b95a: Batch profiles JSON stream callback */
static int BatchProfilesJsonCallback(int parserHandle, int eventType, int depth,
				     SceUInt32 fieldIndex, int arrayIndex, void *valuePtr,
				     int extra, void *userData)
{
	(void)parserHandle;
	(void)arrayIndex;
	(void)extra;
	paf::vector<SessionMemberEntry> *entries =
		static_cast<paf::vector<SessionMemberEntry> *>(userData);
	const NpJsonTokenValue *val = static_cast<const NpJsonTokenValue *>(valuePtr);
	if (entries == NULL)
		return 0;

	if (depth == 2 && eventType == 1) {
		entries->push_back(SessionMemberEntry());
		return 0;
	}
	if (eventType != 3 || val == NULL || entries->empty())
		return 0;

	SessionMemberEntry &cur = (*entries)[entries->size() - 1];
	paf::string str;
	int iVal = 0;
	if (depth == 3) {
		switch (fieldIndex) {
		case 0:
			if (ParseNpJsonString(val, &str)) {
				cur.onlineId = str;
				sceNpWebApiUtilityParseNpId(str.c_str(), &cur.npId);
			}
			break;
		case 1:
			ParseNpJsonString(val, &cur.avatarUrl);
			break;
		case 2:
			if (ParseNpJsonString(val, &str) && !str.empty()) {
				SceUInt32 rgb = static_cast<SceUInt32>(
					sce_paf_strtol(str.c_str(), NULL, 16));
				cur.panelBgColor = 0xFF000000u | (rgb & 0x00FFFFFFu);
			}
			break;
		case 3:
			ParseNpJsonString(val, &cur.panelUrl);
			break;
		case 4:
			if (ParseNpJsonInt(val, &iVal))
				cur.isPlus = (iVal != 0);
			break;
		case 5:
			if (ParseNpJsonString(val, &str)) {
				if (str == "friend")
					cur.relation = kRelationFriend;
				else if (str == "blocked")
					cur.relation = kRelationBlocked;
			}
			break;
		default:
			break;
		}
	}
	return 0;
}

/* 0x8100cac2 / 0x8100cae0 / 0x8100d396 / 0x8100d840 / 0x8100b980 */
static SceInt32 InitProfileJsonParser(ProfileData *prof, void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &kProfileSchema,
				       reinterpret_cast<void *>(ProfileJsonCallback), prof);
}

static SceInt32 InitSessionsJsonParser(ProfileData *prof, void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &kSessionsSchema,
				       reinterpret_cast<void *>(SessionsJsonCallback), prof);
}

static SceInt32 InitSessionDetailJsonParser(ProfileData *prof, void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(parserCtx, &kSessionDetailSchema,
				       reinterpret_cast<void *>(SessionDetailJsonCallback), prof);
}

static SceInt32 InitBatchProfilesJsonParser(paf::vector<SessionMemberEntry> *entries,
					    bool includeRelation, void *parserCtx)
{
	const NpJsonSchemaRoot *schema = includeRelation
		? &kHistoryProfilesSchema
		: &kBatchProfilesSchema;
	return SceNpCommonPs4_EB1B7375(parserCtx, schema,
				       reinterpret_cast<void *>(BatchProfilesJsonCallback),
				       entries);
}

/* ---------------- ProfileJsonReceiver Hierarchy (0x81010e20..0x81010ea8) ---------------- */

class ProfileJsonReceiver {
public:
	virtual ~ProfileJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx) = 0;
};

class UserProfileJsonReceiver : public ProfileJsonReceiver {
public:
	explicit UserProfileJsonReceiver(ProfileData *prof) : m_prof(prof) {}
	virtual ~UserProfileJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return InitProfileJsonParser(m_prof, parserCtx);
	}

private:
	ProfileData *m_prof;
};

class RequestMessageJsonReceiver : public ProfileJsonReceiver {
public:
	explicit RequestMessageJsonReceiver(ProfileData *prof) : m_prof(prof) {}
	virtual ~RequestMessageJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return InitProfileJsonParser(m_prof, parserCtx);
	}

private:
	ProfileData *m_prof;
};

class FriendCountJsonReceiver : public ProfileJsonReceiver {
public:
	explicit FriendCountJsonReceiver(ProfileData *prof) : m_prof(prof) {}
	virtual ~FriendCountJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return InitProfileJsonParser(m_prof, parserCtx);
	}

private:
	ProfileData *m_prof;
};

class UserSessionsJsonReceiver : public ProfileJsonReceiver {
public:
	explicit UserSessionsJsonReceiver(ProfileData *prof) : m_prof(prof) {}
	virtual ~UserSessionsJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return InitSessionsJsonParser(m_prof, parserCtx);
	}

private:
	ProfileData *m_prof;
};

class ProfilePanelJsonReceiver : public ProfileJsonReceiver {
public:
	explicit ProfilePanelJsonReceiver(ProfileData *prof) : m_prof(prof) {}
	virtual ~ProfilePanelJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return InitProfileJsonParser(m_prof, parserCtx);
	}

private:
	ProfileData *m_prof;
};

/* 0x81010e6a: Delegates to FriendListPageCache::InitJsonParser (revives friend_lib_list.cpp!) */
class FriendListJsonReceiver : public ProfileJsonReceiver {
public:
	explicit FriendListJsonReceiver(FriendListCache *cache) : m_cache(cache) {}
	virtual ~FriendListJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		if (m_cache == NULL || m_cache->m_fetchingPage == NULL)
			return kErrLibInvalid;
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx, kWebApiFriendPageLimit);
	}

private:
	FriendListCache *m_cache;
};

class SessionDetailJsonReceiver : public ProfileJsonReceiver {
public:
	explicit SessionDetailJsonReceiver(ProfileData *prof) : m_prof(prof) {}
	virtual ~SessionDetailJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return InitSessionDetailJsonParser(m_prof, parserCtx);
	}

private:
	ProfileData *m_prof;
};

class BatchProfilesJsonReceiver : public ProfileJsonReceiver {
public:
	BatchProfilesJsonReceiver(paf::vector<SessionMemberEntry> *entries, bool includeRelation)
		: m_entries(entries), m_includeRelation(includeRelation)
	{
	}
	virtual ~BatchProfilesJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return InitBatchProfilesJsonParser(m_entries, m_includeRelation, parserCtx);
	}

private:
	paf::vector<SessionMemberEntry> *m_entries;
	bool m_includeRelation;
};

/* ---------------- ProfileWebApiJob Base & Concrete Subclasses (0x81010258..0x81011990) ---------------- */

/* 0x810112d2: Surface::Load cancel callback */
static bool ProfileWebApiSurfaceCancel(void *userdata)
{
	const paf::job::JobItem *item = static_cast<const paf::job::JobItem *>(userdata);
	return (item != NULL) ? item->IsCanceled() : false;
}

/* 0x810112dc: Surface::Load surface allocator with image cache eviction retry */
static paf::intrusive_ptr<paf::graph::Surface> ProfileWebApiAllocSurface(
	paf::graph::SurfacePool *pool,
	const paf::common::SharedPtr<paf::image::Image> &image,
	int32_t numPage, int32_t numLevel, void *userdata)
{
	(void)numPage;
	(void)userdata;
	paf::image::ImageExtent ext = image->GetExtent();
	ImageMode mode = image->GetMode();
	ImageOrder order = image->GetOrder();
	paf::image::ImagePoint arr = image->GetArraySize();

	paf::intrusive_ptr<paf::graph::Surface> surf(
		new paf::graph::Surface(pool, ext.w, ext.h, mode, order,
					static_cast<int32_t>(arr.y), numLevel, false));
	if (surf.get() != NULL && surf->GetMemory() != NULL)
		return surf;

	GetFriendsImageCache()->ClearMemoryCache();
	paf::intrusive_ptr<paf::graph::Surface> retry(
		new paf::graph::Surface(pool, ext.w, ext.h, mode, order,
					static_cast<int32_t>(arr.y), numLevel, false));
	return retry;
}

/* 0x81011462..0x81011990: ProfileWebApiJob */
class ProfileWebApiJob : public FriendLibQueuedTask {
public:
	explicit ProfileWebApiJob(Callback1<int32_t> *callback)
		: FriendLibQueuedTask(s_profileJobQueue, callback, "SceFriendProfileWebApi"),
		  m_requestId(-1)
	{
	}

	virtual ~ProfileWebApiJob()
	{
	}

	/* 0x810114cc */
	virtual void Cancel()
	{
		paf::job::JobItem::Cancel();
		if (m_requestId >= 0)
			sceNpWebApiAbortRequest(m_requestId);
	}

protected:
	/* 0x810114f4: Streaming JSON GET request via SceNpWebApi + SceNpCommonPs4 */
	__attribute__((noinline))
	SceInt32 ExecuteGetRequest(const char *apiGroup, const char *path,
				   ProfileJsonReceiver *receiver)
	{
		if (receiver == NULL)
			return 0;

		SceInt32 ret = SceNpWebApi_0D910413(s_webApiCtxId, apiGroup, path, 0,
						    NULL, NULL, &m_requestId);
		if (ret >= 0) {
			if (IsCanceled()) {
				ret = -1;
			} else {
				ret = sceNpWebApiSendRequest(m_requestId, NULL, 0);
				if (ret >= 0) {
					if (IsCanceled()) {
						ret = -1;
					} else {
						int statusCode = 0;
						ret = sceNpWebApiGetHttpStatusCode(
							m_requestId, &statusCode);
						if (ret >= 0) {
							if (statusCode == 200) {
								SceUInt8 *parserCtx =
									new SceUInt8[kWebApiJsonParserCtxSize];
								if (parserCtx == NULL) {
									ret = kErrLibNoMem;
								} else {
									ret = receiver->InitParser(
										parserCtx);
									if (ret >= 0) {
										while (!IsCanceled()) {
											SceInt32 n = sceNpWebApiReadData(
												m_requestId,
												s_webApiReadBuf,
												kWebApiReadBufSize);
											if (n <= 0) {
												ret = n;
												break;
											}
											ret = SceNpCommonPs4_F5EE219F(
												parserCtx,
												s_webApiReadBuf,
												static_cast<SceSize>(n));
											if (ret < 0)
												break;
										}
										if (IsCanceled() && ret >= 0)
											ret = -1;
									}
									delete[] parserCtx;
								}
							} else {
								SceInt32 n = sceNpWebApiReadData(
									m_requestId,
									s_webApiReadBuf,
									kWebApiReadBufSize);
								ret = n;
								if (n >= 0) {
									if (n > 0) {
										ret = sceNpWebApiGetErrorCode(
											statusCode,
											s_webApiReadBuf,
											static_cast<SceSize>(n));
										if (ret == kErrWebApiTokenExpired &&
										    !s_webApiAuthRetried) {
											s_webApiAuthRetried = true;
											ret = -4;
										}
									} else {
										ret = kErrWebApiHttpStatus;
									}
								}
							}
						}
					}
				} else if ((ret == kErrWebApiAuthBadRequest ||
					    ret == kErrWebApiAuthUnauthorized) &&
					   !s_webApiAuthRetried) {
					s_webApiAuthRetried = true;
					ret = -4;
				}
			}
		}

		if (m_requestId >= 0) {
			sceNpWebApiDeleteRequest(m_requestId);
			m_requestId = -1;
		}
		delete receiver;
		return ret;
	}

	/* 0x810116e6: Binary session image GET request decoded into paf::graph::Surface */
	__attribute__((noinline))
	SceInt32 ExecuteGetSurface(const char *apiGroup, const char *path,
				   paf::intrusive_ptr<paf::graph::Surface> *outSurf,
				   int targetWidth, int targetHeight)
	{
		SceInt32 ret = SceNpWebApi_0D910413(s_webApiCtxId, apiGroup, path, 0,
						    NULL, NULL, &m_requestId);
		if (ret >= 0) {
			if (IsCanceled()) {
				ret = -1;
			} else {
				ret = sceNpWebApiSendRequest(m_requestId, NULL, 0);
				if (ret >= 0) {
					if (IsCanceled()) {
						ret = -1;
					} else {
						int statusCode = 0;
						ret = sceNpWebApiGetHttpStatusCode(
							m_requestId, &statusCode);
						if (ret >= 0) {
							if (statusCode == 200) {
								SceUInt64 contentLen = 0;
								ret = SceNpWebApi_CB51F139(
									m_requestId, &contentLen);
								SceSize allocLen = 0;
								bool sizeOk = false;
								if (ret >= 0) {
									if (contentLen > kWebApiSessionImageMaxSize) {
										ret = kErrLibNoMem;
									} else {
										allocLen = static_cast<SceSize>(contentLen);
										sizeOk = true;
									}
								} else if (ret == kErrHttpRedirect ||
									   ret == kErrHttpForbidden) {
									allocLen = kWebApiSessionImageMaxSize;
									sizeOk = true;
								}
								if (sizeOk) {
									void *imgBuf = ProfileAlloc(allocLen);
									if (imgBuf == NULL) {
										ret = kErrLibNoMem;
									} else {
										ret = sceNpWebApiReadData(
											m_requestId, imgBuf, allocLen);
										if (ret >= 0) {
											if (IsCanceled()) {
												ret = -1;
											} else {
												paf::graph::Surface::LoadOption opt;
												opt.scale.w = targetWidth;
												opt.scale.h = targetHeight;
												opt.cancel = ProfileWebApiSurfaceCancel;
												opt.cancel_userdata =
													static_cast<paf::job::JobItem *>(this);
												opt.alloc_surface =
													ProfileWebApiAllocSurface;
												paf::intrusive_ptr<paf::graph::Surface> loaded =
													paf::graph::Surface::Load(
														FriendLibGetSurfacePool(),
														imgBuf,
														static_cast<int64_t>(ret),
														&opt);
												if (outSurf != NULL)
													*outSurf = loaded;
												ret = (loaded.get() != NULL) ? SCE_OK : opt.error;
											}
										}
										ProfileFree(imgBuf);
									}
								}
							} else {
								SceInt32 n = sceNpWebApiReadData(
									m_requestId,
									s_webApiReadBuf,
									kWebApiReadBufSize);
								ret = n;
								if (n >= 0) {
									if (n > 0)
										ret = sceNpWebApiGetErrorCode(
											statusCode,
											s_webApiReadBuf,
											static_cast<SceSize>(n));
									else
										ret = kErrWebApiHttpStatus;
								}
							}
						}
					}
				}
			}
		}

		if (m_requestId >= 0) {
			sceNpWebApiDeleteRequest(m_requestId);
			m_requestId = -1;
		}
		return ret;
	}

	SceInt64 m_requestId;
};

/* 0x81010258: Fetch full user profile + requestMessage + friendCount + sessions */
class FetchProfileWebApiJob : public ProfileWebApiJob {
public:
	FetchProfileWebApiJob(const char *onlineId, ProfileData *outProfile,
			      Callback1<int32_t> *callback)
		: ProfileWebApiJob(callback), m_onlineId(onlineId), m_profile(outProfile)
	{
	}
	virtual ~FetchProfileWebApiJob() {}

	__attribute__((noinline))
	SceInt32 FetchFriendCountInternal()
	{
		char path[256];
		sce_paf_snprintf(path, sizeof(path),
				 "/v1/users/%s/friendList?friendStatus=friend&limit=0",
				 m_onlineId);
		SceInt32 ret = ExecuteGetRequest("userProfile", path,
						 new FriendCountJsonReceiver(m_profile));
		if (ret == kErrWebApiFriendListPrivate)
			ret = SCE_OK;
		return ret;
	}

	virtual int32_t Run()
	{
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/profile?fields=npId,avatarUrl,panelBgc,panelUrl,aboutMe,"
			"languagesUsed,plus,trophySummary,relation,requestMessageFlag,presence"
			"&avatarSize=n&languagesUsedLanguageSet=set3",
			m_onlineId);
		SceInt32 ret = ExecuteGetRequest("userProfile", path,
						 new UserProfileJsonReceiver(m_profile));
		if (ret < 0)
			return ret;

		if (m_profile->relation == kRelationRequestReceived &&
		    m_profile->hasRequestMessage) {
			sce_paf_snprintf(path, sizeof(path),
					 "/v1/users/%s/friendList/%s/requestMessage",
					 g_selfNpId.handle.data,
					 m_onlineId);
			ret = ExecuteGetRequest("userProfile", path,
						new RequestMessageJsonReceiver(m_profile));
			if (ret < 0)
				return ret;
		}

		ret = FetchFriendCountInternal();
		if (ret < 0)
			return ret;

		if (IsCanceled())
			return -1;

		if (m_profile->relation == kRelationSelf ||
		    m_profile->relation == kRelationFriend) {
			sce_paf_snprintf(path, sizeof(path),
					 "/v1/users/%s/sessions?fields=@default,availablePlatforms",
					 m_onlineId);
			ret = ExecuteGetRequest("sessionInvitation", path,
						new UserSessionsJsonReceiver(m_profile));
			if (ret >= 0 && !m_profile->sessionId.empty()) {
				sce_paf_snprintf(path, sizeof(path),
						 "/v1/sessions/%s?fields=@default,members",
						 m_profile->sessionId.c_str());
				ExecuteGetRequest("sessionInvitation", path,
						  new SessionDetailJsonReceiver(m_profile));

				sce_paf_snprintf(
					path, sizeof(path),
					"/v1/sessions/%s?fields=@default,npTitleDetail,"
					"npTitleDetail.platform&titleIconSize=s&npLanguage=%s",
					m_profile->sessionId.c_str(),
					GetNpLanguageString());
				ExecuteGetRequest("sessionInvitation", path,
						  new SessionDetailJsonReceiver(m_profile));
			}
			ResetWebApiContext();
		}
		return IsCanceled() ? -1 : ret;
	}

private:
	const char *m_onlineId;
	ProfileData *m_profile;
};

/* 0x810104c4: Fetch profile panelBgc & panelUrl */
class FetchProfilePanelWebApiJob : public ProfileWebApiJob {
public:
	FetchProfilePanelWebApiJob(const char *onlineId, ProfileData *outProfile,
				   Callback1<int32_t> *callback)
		: ProfileWebApiJob(callback), m_onlineId(onlineId), m_profile(outProfile)
	{
	}
	virtual ~FetchProfilePanelWebApiJob() {}

	virtual int32_t Run()
	{
		char path[256];
		sce_paf_snprintf(path, sizeof(path),
				 "/v1/users/%s/profile?fields=panelBgc,panelUrl",
				 m_onlineId);
		return ExecuteGetRequest("userProfile", path,
					 new ProfilePanelJsonReceiver(m_profile));
	}

private:
	const char *m_onlineId;
	ProfileData *m_profile;
};

/* 0x810105a0: Fetch friendList page into FriendListCache via FriendListPageCache */
class FetchFriendListWebApiJob : public ProfileWebApiJob {
public:
	FetchFriendListWebApiJob(const char *onlineId, FriendListCache *cache,
				 int offset, int limit, Callback1<int32_t> *callback)
		: ProfileWebApiJob(callback), m_onlineId(onlineId), m_cache(cache),
		  m_offset(offset), m_limit(limit)
	{
	}
	virtual ~FetchFriendListWebApiJob() {}

	virtual int32_t Run()
	{
		if (m_cache == NULL)
			return kErrLibInvalid;
		SceInt32 beginRet = m_cache->BeginFetch();
		if (beginRet < 0)
			return beginRet;

		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/users/%s/friendList?friendStatus=friend&fields=npId,avatarUrls,"
			"panelBgc,panelUrl,plus,trophySummary,relation&offset=%d&limit=%d"
			"&sort=onlineId&avatarSizes=n&presenceType=primary",
			m_onlineId, m_offset, m_limit);
		SceInt32 ret = ExecuteGetRequest("userProfile", path,
						 new FriendListJsonReceiver(m_cache));
		m_cache->EndFetch(ret);
		return ret;
	}

private:
	const char *m_onlineId;
	FriendListCache *m_cache;
	int m_offset;
	int m_limit;
};

/* 0x8101065c: Verify session membership via /v1/sessions/%s?fields=@default,members */
class FetchSessionMembersWebApiJob : public ProfileWebApiJob {
public:
	FetchSessionMembersWebApiJob(const char *sessionId, ProfileData *outProfile,
				     Callback1<int32_t> *callback)
		: ProfileWebApiJob(callback), m_sessionId(sessionId), m_profile(outProfile)
	{
	}
	virtual ~FetchSessionMembersWebApiJob() {}

	virtual int32_t Run()
	{
		char path[256];
		sce_paf_snprintf(path, sizeof(path),
				 "/v1/sessions/%s?fields=@default,members", m_sessionId);
		SceInt32 ret = ExecuteGetRequest("sessionInvitation", path,
						 new SessionDetailJsonReceiver(m_profile));
		if (ret >= 0) {
			bool found = false;
			for (size_t i = 0; i < m_profile->sessionMembers.size(); ++i) {
				if (sce_paf_strcmp(m_profile->sessionMembers[i].c_str(),
						   m_profile->onlineId) == 0) {
					found = true;
					break;
				}
			}
			if (!found)
				ret = kErrWebApiSessionMemberMiss;
		}
		ResetWebApiContext();
		return ret;
	}

private:
	const char *m_sessionId;
	ProfileData *m_profile;
};

/* 0x810107a8: Fetch session detail, verify membership, and load 296x167 sessionImage */
class FetchSessionDetailImageWebApiJob : public ProfileWebApiJob {
public:
	FetchSessionDetailImageWebApiJob(const char *sessionId, const char *npLang,
					 ProfileData *outProfile, Callback1<int32_t> *callback)
		: ProfileWebApiJob(callback), m_sessionId(sessionId), m_npLang(npLang),
		  m_profile(outProfile)
	{
	}
	virtual ~FetchSessionDetailImageWebApiJob() {}

	virtual int32_t Run()
	{
		char path[256];
		const char *lang = (m_npLang != NULL && m_npLang[0] != '\0')
			? m_npLang
			: GetNpLanguageString();
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/sessions/%s?fields=@default,members,npTitleDetail,"
			"npTitleDetail.platform&psVitaTitleIcon=circled&titleIconSize=s&npLanguage=%s",
			m_sessionId, lang);
		SceInt32 ret = ExecuteGetRequest("sessionInvitation", path,
						 new SessionDetailJsonReceiver(m_profile));
		if (ret >= 0) {
			if (IsCanceled()) {
				ret = -1;
			} else {
				bool found = false;
				for (size_t i = 0; i < m_profile->sessionMembers.size(); ++i) {
					if (sce_paf_strcmp(m_profile->sessionMembers[i].c_str(),
							   m_profile->onlineId) == 0) {
						found = true;
						break;
					}
				}
				if (!found) {
					ret = kErrWebApiSessionMemberMiss;
				} else {
					sce_paf_snprintf(path, sizeof(path),
							 "/v1/sessions/%s/sessionImage",
							 m_sessionId);
					paf::intrusive_ptr<paf::graph::Surface> surf;
					ret = ExecuteGetSurface("sessionInvitation", path,
								&surf, 296, 167);
					if (ret == kErrLibNoMem || ret == kErrSessionImageInvalid) {
						ret = SCE_OK;
					} else if (ret >= 0) {
						m_profile->sessionImage = surf;
					}
				}
			}
		}
		ResetWebApiContext();
		return ret;
	}

private:
	const char *m_sessionId;
	const char *m_npLang;
	ProfileData *m_profile;
};

/* 0x810109f8: Fetch batch profiles for session member list */
class FetchProfilesBatchWebApiJob : public ProfileWebApiJob {
public:
	FetchProfilesBatchWebApiJob(const paf::vector<paf::string> &onlineIds,
				    bool includeRelation,
				    paf::vector<SessionMemberEntry> *outEntries,
				    Callback1<int32_t> *callback)
		: ProfileWebApiJob(callback), m_onlineIds(onlineIds),
		  m_includeRelation(includeRelation), m_outEntries(outEntries)
	{
	}
	virtual ~FetchProfilesBatchWebApiJob() {}

	virtual int32_t Run()
	{
		if (m_outEntries == NULL)
			return kErrLibInvalid;

		paf::string path = m_includeRelation
			? "/v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl,plus,relation&avatarSize=n&onlineId="
			: "/v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl&avatarSize=n&onlineId=";

		for (size_t i = 0; i < m_onlineIds.size(); ++i) {
			char seg[20];
			sce_paf_snprintf(seg, sizeof(seg), (i == 0) ? "%s" : ",%s",
					 m_onlineIds[i].c_str());
			path += seg;
		}
		return ExecuteGetRequest("userProfile", path.c_str(),
					 new BatchProfilesJsonReceiver(m_outEntries,
								       m_includeRelation));
	}

private:
	const paf::vector<paf::string> &m_onlineIds;
	bool m_includeRelation;
	paf::vector<SessionMemberEntry> *m_outEntries;
};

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
	return ProfileAlloc(size);
}

static void SessionInvFree(void *ptr, void *arg)
{
	(void)arg;
	ProfileFree(ptr);
}

static void *SessionInvRealloc(void *ptr, SceSize size, void *arg)
{
	(void)arg;
	void *next = ProfileAlloc(size);
	if (next != NULL && ptr != NULL)
		sce_paf_memcpy(next, ptr, size);
	if (ptr != NULL)
		ProfileFree(ptr);
	return next;
}

/* 0x81010cc4 / 0x81010d54 / 0x81010d96: Check session lock flag & fetch invitation games */
class FetchSessionInvGamesWebApiJob : public ProfileWebApiJob {
public:
	FetchSessionInvGamesWebApiJob(ProfileData *profile,
				      paf::vector<paf::string> *outAltTitleIds,
				      Callback1<int32_t> *callback)
		: ProfileWebApiJob(callback), m_profile(profile),
		  m_outAltTitleIds(outAltTitleIds), m_ps4Handle(-1)
	{
	}
	virtual ~FetchSessionInvGamesWebApiJob() {}

	/* 0x81010d96 */
	virtual void Cancel()
	{
		ProfileWebApiJob::Cancel();
		if (m_ps4Handle >= 0)
			SceNpCommonPs4_602C6A9A(m_ps4Handle);
	}

	/* 0x81010cc4 */
	__attribute__((noinline))
	SceInt32 CheckSessionLock()
	{
		char path[256];
		sce_paf_snprintf(
			path, sizeof(path),
			"/v1/sessions/%s?fields=npTitleDetail,sessionLockFlag"
			"&titleIconSize=s&npLanguage=%s",
			m_profile->sessionId.c_str(),
			GetNpLanguageString());
		SceInt32 ret = ExecuteGetRequest("sessionInvitation", path,
						 new SessionDetailJsonReceiver(m_profile));
		ResetWebApiContext();
		return ret;
	}

	/* 0x81010d54 */
	virtual int32_t Run()
	{
		if (m_profile == NULL || m_outAltTitleIds == NULL)
			return kErrLibNoMem;

		SceInt32 ret = CheckSessionLock();
		if (ret < 0)
			return ret;
		if (IsCanceled())
			return -1;
		if (m_profile->sessionLockFlag)
			return kErrSessionLocked;

		char tidBuf[16];
		sce_paf_memset(tidBuf, 0, sizeof(tidBuf));
		sce_paf_strncpy(tidBuf, m_profile->sessionTitleId.c_str(), 12);

		SessionInvAllocCallbacks cbs;
		cbs.allocFn = SessionInvAlloc;
		cbs.freeFn = SessionInvFree;
		cbs.reallocFn = SessionInvRealloc;
		cbs.userArg = NULL;

		m_ps4Handle = SceNpCommonPs4_A525742F(&cbs);
		if (m_ps4Handle < 0)
			return m_ps4Handle;

		int count = 0;
		ret = SceNpCommonPs4_337328A1(m_ps4Handle, "sessionInvitation", tidBuf, &count);
		if (ret >= 0 && count > 0) {
			char *items = new char[16 * count];
			if (items != NULL) {
				ret = SceNpCommonPs4_CA8A4A5E(m_ps4Handle, items, count);
				if (ret >= 0) {
					for (int i = 0; i < count; ++i)
						m_outAltTitleIds->push_back(
							paf::string(items + (16 * i)));
				}
				delete[] items;
			} else {
				ret = kErrLibNoMem;
			}
		}

		SceNpCommonPs4_09C98408(m_ps4Handle);
		m_ps4Handle = -1;
		return ret;
	}

private:
	ProfileData *m_profile;
	paf::vector<paf::string> *m_outAltTitleIds;
	int m_ps4Handle;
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

/* ---------------- SceFriendLib JID & URI Escape Helpers (0x810568da..0x81056ad4) ---------------- */

/* 0x810568da: Convert JID string to SceNpId via SceNpCommon */
__attribute__((noinline))
SceInt32 FriendLibJidToNpId(SceNpId *outNpId, const paf::string &jidStr, bool includeResource)
{
	if (outNpId == NULL)
		return kErrLibInvalid;

	SceSize required = 0;
	NpJid jid;
	sce_paf_memset(&jid, 0, sizeof(jid));
	SceInt32 ret = SceNpCommon_D2B9BCA8(&jid, jidStr.c_str(), NULL, 0, &required);
	if (ret >= 0) {
		char *buf = new char[required];
		if (buf != NULL) {
			ret = SceNpCommon_D2B9BCA8(&jid, jidStr.c_str(), buf, required, NULL);
			if (ret >= 0) {
				if (!includeResource)
					jid.resource = NULL;
				ret = SceNpCommon_9B7CAA67(outNpId, &jid);
			}
			delete[] buf;
		} else {
			ret = kErrLibNoMem;
		}
	}
	if (ret < 0)
		sce_paf_memset(outNpId, 0, sizeof(*outNpId));
	return ret;
}

/* 0x81056976: Convert SceNpId to JID string via SceNpCommon */
__attribute__((noinline))
SceInt32 FriendLibNpIdToJid(paf::string &outJid, const SceNpId *npId, bool includeResource)
{
	SceSize required = 0;
	NpJid jid;
	sce_paf_memset(&jid, 0, sizeof(jid));
	SceInt32 ret = SceNpCommon_40CC4D15(NULL, npId, NULL, 0, &required);
	if (ret >= 0) {
		char *workBuf = new char[required];
		if (workBuf != NULL) {
			ret = SceNpCommon_40CC4D15(&jid, npId, workBuf, required, NULL);
			if (ret >= 0) {
				if (!includeResource)
					jid.resource = NULL;
				ret = SceNpCommon_85699AE2(&jid, NULL, 0, &required);
				if (ret >= 0) {
					char *strBuf = new char[required];
					if (strBuf != NULL) {
						ret = SceNpCommon_85699AE2(&jid, strBuf, required, NULL);
						if (ret >= 0)
							outJid.assign(strBuf, sce_paf_strlen(strBuf));
						delete[] strBuf;
					} else {
						ret = kErrLibNoMem;
					}
				}
			}
			delete[] workBuf;
		} else {
			ret = kErrLibNoMem;
		}
	}
	if (ret < 0)
		outJid.assign(NULL, 0);
	return ret;
}

/* 0x81056a54: URI-escape text via SceHttp::sceHttpUriEscape */
__attribute__((noinline))
SceInt32 FriendLibUriEscape(paf::string &outEscaped, const char *rawText)
{
	SceSize require = 0;
	SceInt32 ret = sceHttpUriEscape(NULL, &require, 0, rawText);
	if (ret < 0)
		return ret;
	if (require == 0)
		return SCE_OK;

	char *buf = new char[require];
	if (buf == NULL)
		return kErrLibNoMem;
	sce_paf_memset(buf, 0, require);
	if (sceHttpUriEscape(buf, NULL, require, rawText) >= 0)
		outEscaped.assign(buf, sce_paf_strlen(buf));
	delete[] buf;
	return SCE_OK;
}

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

/* ---------------- WebAPI & NpCommonPs4 initialization (0x810111ca / 0x81011954) ---------------- */

__attribute__((noinline))
int ResetWebApiContext()
{
	return SceNpWebApi_07913970(s_webApiCtxId);
}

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
	s_webApiAuthRetried = false;

	s_webApiPoolA = ProfileAlloc(kWebApiPoolSize);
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

	int regRet = SceNpWebApi_C42F1E67(s_webApiCtxId);
	if (regRet < 0) {
		WebApiSystemTerm();
		return regRet;
	}

	SceNpCommonPs4_32D6023F();
	s_webApiReadBuf = ProfileAlloc(kWebApiReadBufSize);
	if (s_webApiReadBuf == NULL) {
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
	if (s_webApiReadBuf != NULL) {
		ProfileFree(s_webApiReadBuf);
		s_webApiReadBuf = NULL;
	}
	SceNpCommonPs4_05C0A191();
	if (s_webApiCtxId >= 0) {
		SceNpWebApi_66CEC1A6(s_webApiCtxId);
		s_webApiCtxId = -1;
	}
	if (s_webApiPoolA != NULL) {
		ProfileFree(s_webApiPoolA);
		s_webApiPoolA = NULL;
	}
	if (s_webApiModuleLoaded) {
		sceSysmoduleUnloadModuleInternal(kWebApiSysmoduleId);
		s_webApiModuleLoaded = false;
	}
}

/* ---------------- PSN WebAPI endpoints (0x8100f3d8..0x81010daa) ---------------- */

int WebApiFetchProfile(const char *onlineId, ProfileData *outProfile)
{
	if (onlineId == NULL || outProfile == NULL)
		return kErrLibInvalid;

	FetchProfileWebApiJob job(onlineId, outProfile, NULL);
	SceInt32 ret = job.Run();
	if (ret < 0)
		return ret;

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

	if (outProfile->panelUrl.empty()) {
		FetchProfilePanelWebApiJob panelJob(onlineId, outProfile, NULL);
		panelJob.Run();
	}

	return SCE_OK;
}

int WebApiFetchSessionDetail(const char *sessionId, const char *npLang, int mode,
			     ProfileData *outProfile)
{
	if (sessionId == NULL || outProfile == NULL)
		return kErrLibInvalid;
	if (mode == 3) {
		FetchSessionMembersWebApiJob job(sessionId, outProfile, NULL);
		return job.Run();
	}
	FetchSessionDetailImageWebApiJob job(sessionId, npLang, outProfile, NULL);
	return job.Run();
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

	if (!profile->sessionTitleId.empty()) {
		ProfileData invProf = *profile;
		paf::vector<paf::string> altIds;
		FetchSessionInvGamesWebApiJob invJob(&invProf, &altIds, NULL);
		invJob.Run();
	}

	paf::thread::RMutex lock("SceFriendProfileSessionMemberList", 0);
	lock.Lock();
	SceInt32 ret = SCE_OK;
	if (!profile->sessionMembers.empty()) {
		FetchProfilesBatchWebApiJob batchJob(profile->sessionMembers, true, outMembers,
						     NULL);
		ret = batchJob.Run();
	} else {
		FetchFriendListWebApiJob listJob(profile->onlineId, &s_friendListCache, 0,
						 kWebApiFriendPageLimit, NULL);
		ret = listJob.Run();
	}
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

	case kAppLaunchTrophyCompare: {
		uri = "pstc://browse?mode=online";
		if (profile->relation != kRelationSelf) {
			paf::string jid;
			if (FriendLibNpIdToJid(jid, &profile->npId, false) >= 0) {
				SceNpId roundTrip;
				FriendLibJidToNpId(&roundTrip, jid, false);
				paf::string enc;
				FriendLibUriEscape(enc, jid.c_str());
				uri += "&jid=";
				uri.append(enc.c_str(), enc.size());
			}
		}
		break;
	}

	case kAppLaunchParty: {
		paf::string jid;
		FriendLibNpIdToJid(jid, &profile->npId, false);
		paf::string enc;
		FriendLibUriEscape(enc, jid.c_str());
		uri = "pspy:presence?jid=";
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
		paf::string jidRaw;
		FriendLibNpIdToJid(jidRaw, &profile->npId, true);
		paf::string jid;
		FriendLibUriEscape(jid, jidRaw.c_str());
		if (sce_paf_strlen(profile->onlineId) < 5)
			jid += "%2Fpsp2";
		paf::string encTitle;
		FriendLibUriEscape(encTitle, profile->presenceTitle.c_str());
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
			paf::string enc;
			FriendLibUriEscape(enc, profile->sessionTitleName.c_str());
			uri += "&titlename=";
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
		sceNpWebApiAbortRequest(s_flblActiveReqId);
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

	outJson = "{\"";
	outJson += "requestMessage";
	outJson += "\":";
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
				   (bodyLen > 0) ? &contentParam : NULL, NULL, &reqId);
	if (ret >= 0) {
		s_flblActiveReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, bodyPtr, bodyLen);
		if (ret >= 0) {
			int status = 0;
			ret = sceNpWebApiGetHttpStatusCode(reqId, &status);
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
	ret = SceNpWebApi_0D910413(s_flblWebApiCtx, "userProfile", path, method, NULL, NULL, &reqId);
	if (ret >= 0) {
		s_flblActiveReqId = reqId;
		ret = sceNpWebApiSendRequest(reqId, NULL, 0);
		if (ret >= 0) {
			int status = 0;
			ret = sceNpWebApiGetHttpStatusCode(reqId, &status);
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

/* 0x810560e4: SceFriendLib RTC network tick fallback helper */
int32_t FriendLibGetCurrentNetworkTick(SceRtcTick *outTick)
{
	SceRtcTick tick;
	int32_t ret = sceRtcGetCurrentRetainedNetworkTick(&tick);

	if (ret < 0)
		sceRtcGetCurrentTick(&tick);
	outTick->tick = tick.tick;
	return ret;
}
