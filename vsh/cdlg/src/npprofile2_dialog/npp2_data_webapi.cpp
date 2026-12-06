/*
 * npp2_data_webapi.cpp: /database/friends.db mount, ProfileSessionBase /
 * ProfileSessionInfo / ProfileTargetInfo / ProfileTargetStack, History /
 * MyHistory / SessionMember LRU list caches, SceFriendProfileAppLaunch URI &
 * grief-report jobs, FriendOp / History / JoinGameAck tasks, ProfileWebApiJob
 * & all 7 concrete WebAPI jobs (0x8100ab20..0x81011990), SceNpFLBLWebApiWrapper,
 * SceNpJgaReqSysLwMutex (0x81021368..0x81023250), and SceFriendLib JSON/JID/URI
 * helpers (0x81056092..0x81056ad4) for SceNpProfile2DialogPlugin.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/algorithm>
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
#include "livespace_db/appinfo_sclient_g.h"
#include "np/npbasic/npbasic.h"
#include "../../../../sys/internal/usermode/src/friend_select/friend_select_internal.h"

extern "C" {
int SceNpBasic_B93ADCDA(const void *npId, NpBasicFriendInfo *outInfo);
int SceNpBasic_375EABF2(int *outState, NpBasicFriendInfo *outInfo, NpBasicPresenceTail *outTail);
int sceNpBasicGetPlaySessionLogSize(SceNpBasicPlaySessionLogType type, SceSize *size);
int sceNpBasicGetPlaySessionLog(SceNpBasicPlaySessionLogType type, unsigned int index,
				SceNpBasicPlaySessionLog *log);
int SceNpBasic_1CAAF066(const void *npId, int *outCount);
int SceNpBasic_748925A4(const void *npId, int index, void *outLog712);
int SceNpBasic_A6BFBBFF(void);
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
	kWebApiPageLimit             = 20,
	kLaunchFlagsNormal           = 0x20000,
	kLaunchFlagsSettings         = 0x60000,
	kJgaTimeoutSeconds           = 30,
	kJgaResponsePacketSize       = 132,
	kGriefReportPayloadSize      = 4408
};

struct PlaySessionLogWithTitleId {
	SceNpBasicPlaySessionLog log;
	char titleId[16];
};
typedef char PlaySessionLogWithTitleIdSize[sizeof(PlaySessionLogWithTitleId) == 712 ? 1 : -1];

struct GriefReportProfilePayload {
	uint8_t header[2308];
	SceNpId npId;
	char requestMessage[2064];
};
typedef char GriefReportProfilePayloadSize[sizeof(GriefReportProfilePayload) == 4408 ? 1 : -1];

/* /database/friends.db mount state (0x8100ab20..0x8100ac70) */
static bool s_friendsDbMounted = false;
static char s_friendsDbMountPoint[16];

/* AppLaunchJobQueue state (0x8100e348..0x8100e5da) */
static paf::job::JobQueue *s_appLaunchQueue = NULL;
static Callback0 *s_appLaunchPendingDoneCb = NULL;

/* WebAPI & NpCommonPs4 state (0x8101109a..0x81011990) */
static bool s_webApiModuleLoaded = false;
static bool s_webApiAuthRetried = false;
static void *s_webApiPoolA = NULL;
static void *s_webApiReadBuf = NULL;
static int s_webApiCtxId = -1;

/* SceNpFLBLWebApiWrapper state (0x81021368..0x81021c9a) */
static bool s_flblInitialized = false;
static int s_flblWebApiCtx = -1;
static SceInt64 s_flblActiveReqId = -1;
static paf::thread::RMutex s_flblMutex("SceNpFLBLWebApiWrapper", 0);

/* SceNpJgaReqSysLwMutex state (0x81022b6c..0x81023250) */
typedef void (*JgaEventCallback)(int reqId, SceNpId npId, int eventType,
				 const char *denyReason, void *arg);

static bool s_jgaInitialized = false;
static SceKernelLwMutexWork s_jgaLwMutex;
static int s_jgaActiveReqId = 0;
static SceRtcTick s_jgaExpireTick;
static SceNpId s_jgaTargetNpId;
static JgaEventCallback s_jgaCallback = NULL;
static void *s_jgaCallbackArg = NULL;

/* Empty fallback items returned by LRU list caches */
static HistoryListItem s_emptyHistoryItem;
static MyHistoryListItem s_emptyMyHistoryItem;
static SessionMemberListItem s_emptySessionMemberItem(3);

/* 0x81086e60: 23-entry languagesUsed code table (default index 1 = "en") */
static const char *const kLanguageUsedTable[23] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"zh-TW", "zh-CN", "fi", "sv", "da", "no", "pl", "pt-BR",
	"en-GB", "tr", "es-MX", "ar", "fr-CA"
};

/* 0x810878f0: 21-entry npLanguage lookup table indexed by paf::Framework locale */
static const char *const kNpLanguageTable[21] = {
	"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
	"zh-TW", "zh-CN", "fi", "sv", "da", "no", "pl", "pt-BR",
	"en-GB", "tr", "es-MX"
};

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

static const NpJsonSchemaEntry kRootObjectL0[] = {
	{ 1, NULL, 1 },
	{ 0, "", 0 }
};

static const NpJsonSchemaEntry kArrayItemL2[] = {
	{ 2, NULL, 1 },
	{ 0, "", 0 }
};

/* 0x81086ce8: User profile & requestMessage & friendCount schema */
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
	kRootObjectL0, kProfileL1, kProfileL2, kProfileL3, kProfileL4
};
static const NpJsonSchemaRoot kProfileSchema = { kProfileLevels, 5u };

/* 0x81086de0: /v1/users/%s/sessions schema */
static const NpJsonSchemaEntry kSessionsL1[] = {
	{ 1, "sessions", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kSessionsL3[] = {
	{ 1, "platform", 0 },
	{ 1, "npTitleType", 0 },
	{ 1, "sessionId", 0 },
	{ 1, "availablePlatforms", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kSessionsLevels[5] = {
	kRootObjectL0, kSessionsL1, kArrayItemL2, kSessionsL3, kArrayItemL2
};
static const NpJsonSchemaRoot kSessionsSchema = { kSessionsLevels, 5u };

/* 0x81086fe8: ProfileSessionBase /v1/sessions/%s?fields=@default,members schema */
static const NpJsonSchemaEntry kSessionBaseL1[] = {
	{ 1, "sessionMaxUser", 0 },
	{ 1, "sessionName", 0 },
	{ 1, "sessionCreateTimestamp", 0 },
	{ 1, "availablePlatforms", 1 },
	{ 1, "members", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kSessionMembersL3[] = {
	{ 1, "onlineId", 0 },
	{ 1, "platform", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kSessionBaseLevels[4] = {
	kRootObjectL0, kSessionBaseL1, kArrayItemL2, kSessionMembersL3
};
static const NpJsonSchemaRoot kSessionBaseSchema = { kSessionBaseLevels, 4u };

/* 0x81087b74: ProfileSessionInfo /v1/sessions/%s?fields=@default,npTitleDetail,... schema */
static const NpJsonSchemaEntry kSessionInfoL1[] = {
	{ 1, "sessionMaxUser", 0 },
	{ 1, "sessionName", 0 },
	{ 1, "sessionStatus", 0 },
	{ 1, "sessionCreateTimestamp", 0 },
	{ 1, "sessionLockFlag", 0 },
	{ 1, "availablePlatforms", 1 },
	{ 1, "npTitleDetail", 1 },
	{ 1, "members", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kSessionInfoL2[] = {
	{ 1, "npTitleId", 0 },
	{ 1, "npTitleName", 0 },
	{ 1, "npTitleIconUrl", 0 },
	{ 1, "platform", 0 },
	{ 2, NULL, 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kSessionInfoLevels[4] = {
	kRootObjectL0, kSessionInfoL1, kSessionInfoL2, kSessionMembersL3
};
static const NpJsonSchemaRoot kSessionInfoSchema = { kSessionInfoLevels, 4u };

/* 0x810869d4: MyHistoryListPage /v1/profiles?fields=npId,...,plus,relation schema */
static const NpJsonSchemaEntry kProfilesL1[] = {
	{ 1, "profiles", 1 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry kMyHistoryProfilesL3[] = {
	{ 1, "npId", 0 },
	{ 1, "avatarUrl", 0 },
	{ 1, "panelBgc", 0 },
	{ 1, "panelUrl", 0 },
	{ 1, "plus", 0 },
	{ 1, "relation", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kMyHistoryProfilesLevels[4] = {
	kRootObjectL0, kProfilesL1, kArrayItemL2, kMyHistoryProfilesL3
};
static const NpJsonSchemaRoot kMyHistoryProfilesSchema = { kMyHistoryProfilesLevels, 4u };

/* 0x810870c4: SessionMemberListPage /v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl schema */
static const NpJsonSchemaEntry kSessionMemberProfilesL3[] = {
	{ 1, "npId", 0 },
	{ 1, "avatarUrl", 0 },
	{ 1, "panelBgc", 0 },
	{ 1, "panelUrl", 0 },
	{ 0, "", 0 }
};
static const NpJsonSchemaEntry *const kSessionMemberProfilesLevels[4] = {
	kRootObjectL0, kProfilesL1, kArrayItemL2, kSessionMemberProfilesL3
};
static const NpJsonSchemaRoot kSessionMemberProfilesSchema = { kSessionMemberProfilesLevels, 4u };

/* JSON callback trampolines matching Sony's exact SceNpCommonPs4 ABI */
static SceInt32 ProfileTargetProfileJsonTrampoline(
	int parserHandle, int eventType, int depth, uint32_t fieldIndex,
	int arrayFlag, const JsonTokenValue *value, int arrayIndex, void *userData)
{
	return static_cast<ProfileTargetInfo *>(userData)->HandleProfileJson(
		parserHandle, eventType, depth, fieldIndex, arrayFlag, value, arrayIndex);
}

static SceInt32 ProfileTargetSessionsJsonTrampoline(
	int parserHandle, int eventType, int depth, uint32_t fieldIndex,
	int arrayFlag, const JsonTokenValue *value, int arrayIndex, void *userData)
{
	return static_cast<ProfileTargetInfo *>(userData)->HandleSessionsJson(
		parserHandle, eventType, depth, fieldIndex, arrayFlag, value, arrayIndex);
}

static SceInt32 ProfileSessionJsonTrampoline(
	int parserHandle, int eventType, uint32_t depth, uint32_t fieldIndex,
	int arrayFlag, const JsonTokenValue *value, int arrayIndex, void *userData)
{
	return static_cast<ProfileSessionBase *>(userData)->HandleJsonEvent(
		parserHandle, eventType, depth, fieldIndex, arrayFlag, value, arrayIndex);
}

static SceInt32 MyHistoryPageJsonTrampoline(
	int parserHandle, int eventType, uint32_t depth, int fieldIndex,
	int arrayFlag, const JsonTokenValue *value, int arrayIndex, void *userData)
{
	(void)arrayIndex;
	return static_cast<MyHistoryListPage *>(userData)->HandleJsonEvent(
		parserHandle, eventType, depth, fieldIndex, arrayFlag, value);
}

static SceInt32 SessionMemberPageJsonTrampoline(
	int parserHandle, int eventType, uint32_t depth, uint32_t fieldIndex,
	int arrayFlag, const JsonTokenValue *value, int arrayIndex, void *userData)
{
	(void)arrayIndex;
	return static_cast<SessionMemberListPage *>(userData)->HandleJsonEvent(
		parserHandle, eventType, depth, fieldIndex, arrayFlag, value);
}

/* ---------------- 12 Concrete ProfileJsonReceiver Subclasses (0x8100f972, 0x81010e20..0x81010ea8) ---------------- */

/* 0x8100f972 */
class MyHistoryJsonReceiver : public ProfileJsonReceiver {
public:
	explicit MyHistoryJsonReceiver(MyHistoryListCache *cache) : m_cache(cache) {}
	virtual ~MyHistoryJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx);
	}

private:
	MyHistoryListCache *m_cache;
};

/* 0x81010e20 */
class UserProfileJsonReceiver : public ProfileJsonReceiver {
public:
	explicit UserProfileJsonReceiver(ProfileTargetInfo *target) : m_target(target) {}
	virtual ~UserProfileJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_target->InitProfileJsonParser(parserCtx);
	}

private:
	ProfileTargetInfo *m_target;
};

/* 0x81010e2a */
class RequestMessageJsonReceiver : public ProfileJsonReceiver {
public:
	explicit RequestMessageJsonReceiver(ProfileTargetInfo *target) : m_target(target) {}
	virtual ~RequestMessageJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_target->InitProfileJsonParser(parserCtx);
	}

private:
	ProfileTargetInfo *m_target;
};

/* 0x81010e34 */
class FriendCountJsonReceiver : public ProfileJsonReceiver {
public:
	explicit FriendCountJsonReceiver(ProfileTargetInfo *target) : m_target(target) {}
	virtual ~FriendCountJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_target->InitProfileJsonParser(parserCtx);
	}

private:
	ProfileTargetInfo *m_target;
};

/* 0x81010e3e */
class UserSessionsJsonReceiver : public ProfileJsonReceiver {
public:
	explicit UserSessionsJsonReceiver(ProfileTargetInfo *target) : m_target(target) {}
	virtual ~UserSessionsJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_target->InitSessionsJsonParser(parserCtx);
	}

private:
	ProfileTargetInfo *m_target;
};

/* 0x81010e48 */
class PrimarySessionJsonReceiver : public ProfileJsonReceiver {
public:
	explicit PrimarySessionJsonReceiver(ProfileSessionBase *session) : m_session(session) {}
	virtual ~PrimarySessionJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_session->InitJsonParser(parserCtx);
	}

private:
	ProfileSessionBase *m_session;
};

/* 0x81010e54 */
class JoinableSessionJsonReceiver : public ProfileJsonReceiver {
public:
	explicit JoinableSessionJsonReceiver(ProfileSessionInfo *session) : m_session(session) {}
	virtual ~JoinableSessionJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_session->InitJsonParser(parserCtx);
	}

private:
	ProfileSessionInfo *m_session;
};

/* 0x81010e60 */
class ProfilePanelJsonReceiver : public ProfileJsonReceiver {
public:
	explicit ProfilePanelJsonReceiver(ProfileTargetInfo *target) : m_target(target) {}
	virtual ~ProfilePanelJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_target->InitProfileJsonParser(parserCtx);
	}

private:
	ProfileTargetInfo *m_target;
};

/* 0x81010e6a: Delegates to FriendListPageCache::InitJsonParser */
class FriendListJsonReceiver : public ProfileJsonReceiver {
public:
	explicit FriendListJsonReceiver(FriendListCache *cache) : m_cache(cache) {}
	virtual ~FriendListJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx, kWebApiPageLimit);
	}

private:
	FriendListCache *m_cache;
};

/* 0x81010e78 */
class SessionMembersOnlyJsonReceiver : public ProfileJsonReceiver {
public:
	explicit SessionMembersOnlyJsonReceiver(ProfileSessionBase *session) : m_session(session) {}
	virtual ~SessionMembersOnlyJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_session->InitJsonParser(parserCtx);
	}

private:
	ProfileSessionBase *m_session;
};

/* 0x81010e84 */
class SessionDetailImageJsonReceiver : public ProfileJsonReceiver {
public:
	explicit SessionDetailImageJsonReceiver(ProfileSessionInfo *session) : m_session(session) {}
	virtual ~SessionDetailImageJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_session->InitJsonParser(parserCtx);
	}

private:
	ProfileSessionInfo *m_session;
};

/* 0x81010e90 */
class SessionMemberProfilesJsonReceiver : public ProfileJsonReceiver {
public:
	explicit SessionMemberProfilesJsonReceiver(SessionMemberListCache *cache)
		: m_cache(cache)
	{
	}
	virtual ~SessionMemberProfilesJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_cache->m_fetchingPage->InitJsonParser(parserCtx);
	}

private:
	SessionMemberListCache *m_cache;
};

/* 0x81010e9c */
class SessionLockCheckJsonReceiver : public ProfileJsonReceiver {
public:
	explicit SessionLockCheckJsonReceiver(ProfileSessionInfo *session) : m_session(session) {}
	virtual ~SessionLockCheckJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx)
	{
		return m_session->InitJsonParser(parserCtx);
	}

private:
	ProfileSessionInfo *m_session;
};

/* ---------------- NpCommonPs4 session-invitation callbacks (0x81010b94..0x81010bac) ---------------- */

struct SessionInvAllocCallbacks {
	void *(*allocFn)(SceSize size, void *arg);
	void *(*reallocFn)(void *ptr, SceSize size, void *arg);
	void (*freeFn)(void *ptr, void *arg);
	void *userArg;
};

static void *SessionInvAlloc(SceSize size, void *arg)
{
	(void)arg;
	return ProfileAlloc(size);
}

static void *SessionInvRealloc(void *ptr, SceSize size, void *arg)
{
	(void)arg;
	return ProfileRealloc(ptr, size);
}

static void SessionInvFree(void *ptr, void *arg)
{
	(void)arg;
	ProfileFree(ptr);
}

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

	paf::cache::CacheManager *cacheMgr = FriendsImageCacheManager::GetCacheManager();
	if (cacheMgr != NULL) {
		paf::string emptyPath;
		cacheMgr->ClearCache(emptyPath);
	}
	paf::intrusive_ptr<paf::graph::Surface> retry(
		new paf::graph::Surface(pool, ext.w, ext.h, mode, order,
					static_cast<int32_t>(arr.y), numLevel, false));
	return retry;
}

/* ---------------- FLBL & JGA Internal Bridges (0x81021368..0x81023250) ---------------- */

static int FlblCreateHandle(int webApiCtxId, int32_t *outHandle)
{
	if (outHandle == NULL)
		return kErrFlblInvalidArg;
	int ret = FlblWrapperInitialize(webApiCtxId);
	if (ret == kErrFlblState)
		ret = SCE_OK;
	*outHandle = (ret >= 0) ? 0 : -1;
	return ret;
}

static int FlblDestroyHandle(int32_t handle)
{
	(void)handle;
	return FlblWrapperTerminate();
}

static int FlblAbortHandle(int32_t handle)
{
	(void)handle;
	s_flblMutex.Lock();
	if (s_flblActiveReqId >= 0)
		sceNpWebApiAbortRequest(s_flblActiveReqId);
	s_flblMutex.Unlock();
	return SCE_OK;
}

static int FlblSendFriendRequest(int32_t handle, const SceNpId *target, const char *msg)
{
	(void)handle;
	return FlblWrapperSendFriendOp(target->handle.data, 1, msg);
}

static int FlblAcceptFriendRequest(int32_t handle, const SceNpId *target)
{
	(void)handle;
	return FlblWrapperSendFriendOp(target->handle.data, 2, NULL);
}

static int FlblDeleteFriend(int32_t handle, const SceNpId *target)
{
	(void)handle;
	return FlblWrapperSendFriendOp(target->handle.data, 3, NULL);
}

static int FlblBlockUser(int32_t handle, const SceNpId *target)
{
	(void)handle;
	return FlblWrapperSendBlockOp(target->handle.data, 1);
}

static int FlblUnblockUser(int32_t handle, const SceNpId *target)
{
	(void)handle;
	return FlblWrapperSendBlockOp(target->handle.data, 3);
}

static int JgaHandleIncomingPacket(const void *packet, SceSize size)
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
		const char *payload = (respType == 4)
			? reinterpret_cast<const char *>(localCopy + 4)
			: NULL;
		if (s_jgaCallback != NULL)
			s_jgaCallback(reqId, s_jgaTargetNpId, respType, payload, s_jgaCallbackArg);
		return SCE_OK;
	}
	return (int)0x80559A09;
}

static void OnJgaIpcEvent(const NpBasicJgaEvent *event)
{
	if (event == NULL)
		return;
	if (event->data != NULL && event->dataSize == kJgaResponsePacketSize)
		JgaHandleIncomingPacket(event->data, static_cast<SceSize>(event->dataSize));
}

static int JgaSysInit(JgaEventCallback callback, void *arg)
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

static int JgaSysTerm()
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

static int JgaSysSendRequest(int32_t *outReqId, SceNpId targetNpId)
{
	if (!s_jgaInitialized)
		return kErrJgaReqNotInit;
	if (s_jgaActiveReqId != 0)
		return kErrJgaReqBusy;
	if (outReqId == NULL)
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
	ret = npBasicJgaSendMessage(1, &selfId, &targetNpId, reqPayload, sizeof(reqPayload));
	if (ret < 0)
		return ret;

	s_jgaActiveReqId = 1;
	*outReqId = s_jgaActiveReqId;
	sceClibMemcpy_safe(&s_jgaTargetNpId, &targetNpId, sizeof(s_jgaTargetNpId));
	s_jgaExpireTick = tick;
	return SCE_OK;
}

static int JgaSysAbortRequest(int32_t reqId)
{
	if (!s_jgaInitialized)
		return kErrJgaReqNotInit;
	if (s_jgaActiveReqId != 0 && s_jgaActiveReqId == reqId)
		s_jgaActiveReqId = 0;
	return SCE_OK;
}

static int JgaSysPoll()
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
			s_jgaCallback(reqId, s_jgaTargetNpId, 5, NULL, s_jgaCallbackArg);
	}
	return SCE_OK;
}

/* 0x8100fa18: MainThreadCallList poll trampoline for JoinGameAckTask */
static void OnJgaPollTimer(void *userData)
{
	(void)userData;
	JgaSysPoll();
}

/* 0x8100fa9e: JGA callback trampoline forwarding to JoinGameAckTask::HandleJgaEvent */
static void OnJgaCallbackStatic(int reqId, SceNpId npId, int eventType,
				const char *denyReason, void *userData)
{
	(void)reqId;
	(void)npId;
	static_cast<JoinGameAckTask *>(userData)->HandleJgaEvent(eventType, denyReason);
}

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

} /* namespace */

/* ---------------- SceFriendLib Timestamp, JID & URI Helpers (0x81056092, 0x810567ba..0x81056ad4) ---------------- */

/* 0x81056092: Parse Unix milliseconds JSON number into Vita RTC microseconds */
__attribute__((noinline))
uint64_t ParseJsonTimestamp(const JsonTokenValue *val, uint64_t *out)
{
	if (val->valueType == 3) {
		int64_t ms = sce_paf_strtoll(val->payload, NULL, 10);
		uint64_t rtcUs = static_cast<uint64_t>(ms) * 1000ULL + 62135596800000000ULL;
		*out = rtcUs;
		return rtcUs;
	}
	*out = 0;
	return 0;
}

/* 0x810567ba: Escape '@' -> "%40" and '/' -> "%2f" in-place on JID string */
void FriendLibEscapeJid(paf::string &jidStr)
{
	size_t pos = 0;
	for (;;) {
		pos = jidStr.find("@", pos);
		if (pos == paf::string::npos)
			break;
		jidStr.replace(pos, 1, "%40", 0, 3);
	}
	pos = 0;
	for (;;) {
		pos = jidStr.find("/", pos);
		if (pos == paf::string::npos)
			break;
		jidStr.replace(pos, 1, "%2f", 0, 3);
	}
}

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

/* ---------------- ProfileSessionBase & ProfileSessionInfo (0x8100d1a8..0x8100d50a, 0x81019f34..0x8101a404) ---------------- */

/* 0x8100d1d0 / 0x8100d208 */
ProfileSessionBase::ProfileSessionBase()
	: m_sessionId(),
	  m_sessionName(),
	  m_createTimestamp(0),
	  m_availablePlatforms(),
	  m_maxUser(0),
	  m_members()
{
}

/* 0x8100d240 / 0x8100d2f0 / 0x8100d300 */
ProfileSessionBase::~ProfileSessionBase()
{
}

/* 0x8100d308 */
void ProfileSessionBase::Reset()
{
	m_sessionName.assign(NULL, 0);
	m_availablePlatforms.clear();
	m_createTimestamp = 0;
	m_maxUser = 0;
	m_members.clear();
}

/* 0x8100d396 */
SceInt32 ProfileSessionBase::InitJsonParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(
		parserCtx, &kSessionBaseSchema,
		reinterpret_cast<void *>(ProfileSessionJsonTrampoline), this);
}

/* 0x8100d3b4 */
SceInt32 ProfileSessionBase::HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
					     uint32_t fieldIndex, int arrayFlag,
					     const JsonTokenValue *value, int arrayIndex)
{
	(void)parserHandle;
	(void)arrayFlag;
	if (eventType == 6) {
		if (value != NULL) {
			if (arrayIndex >= 0)
				--depth;
			if (depth == 1u) {
				switch (fieldIndex) {
				case 0u:
					ParseJsonInt(value, &m_maxUser);
					if (static_cast<int32_t>(m_members.capacity()) < m_maxUser)
						m_members.reserve(static_cast<size_t>(m_maxUser));
					break;
				case 1u:
					ParseJsonString(value, &m_sessionName);
					break;
				case 2u:
					ParseJsonTimestamp(value, &m_createTimestamp);
					break;
				case 3u: {
					int32_t plat = 3;
					ParseJsonPlatform(value, &plat);
					m_availablePlatforms.push_back(plat);
					break;
				}
				default:
					break;
				}
			} else if (depth == 3u) {
				if (fieldIndex == 0u)
					ParseJsonString(value, &m_members.back().m_onlineId);
				else if (fieldIndex == 1u)
					ParseJsonPlatform(value, &m_members.back().m_platform);
			}
		}
	} else if (eventType == 4) {
		if (depth == 1u && fieldIndex == 3u)
			paf::sort(m_availablePlatforms.begin(), m_availablePlatforms.end());
	} else if (eventType == 1 && depth == 2u) {
		m_members.push_back(ProfileSessionMemberBasic());
	}
	return 0;
}

/* 0x81019f34 */
ProfileSessionInfo::ProfileSessionInfo()
	: ProfileSessionBase(),
	  m_sessionStatus(),
	  m_titleName(),
	  m_titleIconUrl(),
	  m_titlePlatform(3),
	  m_titleId(),
	  m_sessionImage(),
	  m_altTitleIds(),
	  m_lockFlag(false)
{
}

/* 0x81019f90 / 0x8101a050 */
ProfileSessionInfo::~ProfileSessionInfo()
{
}

/* 0x8101a236 */
void ProfileSessionInfo::Reset()
{
	m_sessionStatus.assign(NULL, 0);
	m_titleName.assign(NULL, 0);
	m_titleIconUrl.assign(NULL, 0);
	m_titlePlatform = 3;
	m_titleId.assign(NULL, 0);
	m_sessionImage.clear();
	m_altTitleIds.clear();
	m_lockFlag = false;
	ProfileSessionBase::Reset();
}

/* 0x8101a060 */
SceInt32 ProfileSessionInfo::InitJsonParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(
		parserCtx, &kSessionInfoSchema,
		reinterpret_cast<void *>(ProfileSessionJsonTrampoline), this);
}

/* 0x8101a07e */
SceInt32 ProfileSessionInfo::HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
					     uint32_t fieldIndex, int arrayFlag,
					     const JsonTokenValue *value, int arrayIndex)
{
	(void)parserHandle;
	(void)arrayFlag;
	if (eventType == 6) {
		if (value != NULL) {
			if (arrayIndex >= 0)
				--depth;
			if (depth == 1u) {
				switch (fieldIndex) {
				case 0u:
					ParseJsonInt(value, &m_maxUser);
					if (static_cast<int32_t>(m_members.capacity()) < m_maxUser)
						m_members.reserve(static_cast<size_t>(m_maxUser));
					break;
				case 1u:
					ParseJsonString(value, &m_sessionName);
					break;
				case 2u:
					ParseJsonString(value, &m_sessionStatus);
					break;
				case 3u:
					ParseJsonTimestamp(value, &m_createTimestamp);
					break;
				case 4u:
					ParseJsonBool(value, &m_lockFlag);
					break;
				case 5u: {
					int32_t plat = 3;
					ParseJsonPlatform(value, &plat);
					m_availablePlatforms.push_back(plat);
					break;
				}
				default:
					break;
				}
			} else if (depth == 2u) {
				switch (fieldIndex) {
				case 0u:
					ParseJsonString(value, &m_titleId);
					break;
				case 1u:
					ParseJsonString(value, &m_titleName);
					break;
				case 2u:
					ParseJsonString(value, &m_titleIconUrl);
					break;
				case 3u:
					ParseJsonPlatform(value, &m_titlePlatform);
					break;
				default:
					break;
				}
			} else if (depth == 3u) {
				if (fieldIndex == 0u)
					ParseJsonString(value, &m_members.back().m_onlineId);
				else if (fieldIndex == 1u)
					ParseJsonPlatform(value, &m_members.back().m_platform);
			}
		}
	} else if (eventType == 4) {
		if (depth == 1u && fieldIndex == 5u)
			paf::sort(m_availablePlatforms.begin(), m_availablePlatforms.end());
	} else if (eventType == 1 && depth == 2u) {
		m_members.push_back(ProfileSessionMemberBasic());
	}
	return 0;
}

/* 0x8101a2d4 */
__attribute__((noinline))
void ProfileSessionInfo::ClearAltTitleIds()
{
	m_altTitleIds.clear();
	m_lockFlag = false;
}

/* 0x8101a324 */
void ProfileSessionInfo::SetAltTitleIds(const char *items, uint32_t count)
{
	for (uint32_t i = 0; i < count; ++i) {
		const char *entry = items + (i * 16);
		if (m_titleId != paf::string(entry))
			m_altTitleIds.push_back(paf::string(entry));
	}
}

/* ---------------- ProfileTargetInfo & ProfileTargetStack (0x8100c058..0x8100d1a8) ---------------- */

/* 0x8100c530 */
ProfileTargetInfo::ProfileTargetInfo()
	: FriendUserProfile(),
	  m_aboutMe(),
	  m_languagesUsed(),
	  m_trophyProgress(-1),
	  m_trophyPlatinum(-1),
	  m_trophyGold(-1),
	  m_trophySilver(-1),
	  m_trophyBronze(-1),
	  m_friendCount(-1),
	  m_gameStatus(),
	  m_requestMessage(),
	  m_nearResult(-1),
	  m_nearMeetCount(-1),
	  m_nearGameCount(-1),
	  m_joinableState(0),
	  m_basicTitle(),
	  m_basicStatus(),
	  m_basicIconPath(),
	  m_basicCommId(),
	  m_basicTitleId(),
	  m_basicContent(),
	  m_basicJoinAckReason(),
	  m_presenceItems(),
	  m_primarySession(),
	  m_joinableSession(),
	  m_lastPlayedTimestamp(0),
	  m_activityPrivacy(1),
	  m_lastActivityTimestamp(0)
{
}

/* 0x8100c630 / 0x8100c79c */
ProfileTargetInfo::~ProfileTargetInfo()
{
}

/* 0x8100c7ac */
void ProfileTargetInfo::Reset()
{
	FriendUserProfile::Reset();
	m_aboutMe.assign(NULL, 0);
	m_languagesUsed.clear();
	m_trophyProgress = -1;
	m_trophyPlatinum = -1;
	m_trophyGold = -1;
	m_trophySilver = -1;
	m_trophyBronze = -1;
	m_friendCount = -1;
	m_gameStatus.assign(NULL, 0);
	m_requestMessage.assign(NULL, 0);
	m_nearResult = -1;
	m_nearMeetCount = -1;
	m_nearGameCount = -1;
	m_joinableState = 0;
	m_basicTitle.assign(NULL, 0);
	m_basicStatus.assign(NULL, 0);
	m_basicIconPath.assign(NULL, 0);
	m_basicCommId.assign(NULL, 0);
	m_basicTitleId.assign(NULL, 0);
	m_basicContent.assign(NULL, 0);
	m_basicJoinAckReason.assign(NULL, 0);
	m_presenceItems.clear();
	m_primarySession.Reset();
	m_joinableSession.Reset();
	m_lastPlayedTimestamp = 0;
	m_activityPrivacy = 1;
	m_lastActivityTimestamp = 0;
}

/* 0x8100c8ec */
void ProfileTargetInfo::SetNpId(const SceNpId *npId)
{
	Reset();
	sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
}

/* 0x8100c908 */
void ProfileTargetInfo::AssignFromFriendProfile(const FriendUserProfile *user)
{
	m_relation = user->m_relation;
	m_npId = user->m_npId;
	m_avatarUrl = user->m_avatarUrl;
	m_panelBgColor = user->m_panelBgColor;
	m_panelUrl = user->m_panelUrl;
	m_onlineStatus = user->m_onlineStatus;
	m_platform = user->m_platform;
	m_gameTitleName = user->m_gameTitleName;
	m_trophyLevel = user->m_trophyLevel;
	m_isPlus = user->m_isPlus;
	m_hasRequestMessage = user->m_hasRequestMessage;
	m_relation = 0;
	m_aboutMe.assign(NULL, 0);
	m_languagesUsed.clear();
	m_trophyProgress = -1;
	m_trophyPlatinum = -1;
	m_trophyGold = -1;
	m_trophySilver = -1;
	m_trophyBronze = -1;
	m_friendCount = -1;
	m_gameStatus.assign(NULL, 0);
	m_requestMessage.assign(NULL, 0);
	m_nearResult = -1;
	m_nearMeetCount = -1;
	m_nearGameCount = -1;
	m_joinableState = 0;
	m_basicTitle.assign(NULL, 0);
	m_basicStatus.assign(NULL, 0);
	m_basicIconPath.assign(NULL, 0);
	m_basicCommId.assign(NULL, 0);
	m_basicTitleId.assign(NULL, 0);
	m_basicContent.assign(NULL, 0);
	m_basicJoinAckReason.assign(NULL, 0);
	m_presenceItems.clear();
	m_primarySession.Reset();
	m_joinableSession.Reset();
	m_lastPlayedTimestamp = 0;
	m_activityPrivacy = 1;
	m_lastActivityTimestamp = 0;
}

/* 0x8100c058 */
void ProfileTargetInfo::AddLanguageUsed(const paf::string &lang)
{
	int32_t code = 1;
	for (int32_t i = 0; i < 23; ++i) {
		if (lang == paf::string(kLanguageUsedTable[i])) {
			code = i;
			break;
		}
	}
	for (paf::list<int32_t>::iterator it = m_languagesUsed.begin();
	     it != m_languagesUsed.end(); ++it) {
		if (*it == code)
			return;
	}
	m_languagesUsed.push_back(code);
}

/* 0x8100c12c */
SceInt32 ProfileTargetInfo::HandleProfileJson(int parserHandle, int eventType, int depth,
					      uint32_t fieldIndex, int arrayFlag,
					      const JsonTokenValue *value, int arrayIndex)
{
	(void)parserHandle;
	(void)arrayFlag;
	if (eventType == 6 && value != NULL) {
		if (arrayIndex >= 0)
			--depth;
		switch (depth) {
		case 1:
			switch (fieldIndex) {
			case 0u:
				ParseJsonNpId(value, &m_npId);
				break;
			case 1u:
				ParseJsonString(value, &m_avatarUrl);
				break;
			case 2u:
				ParseJsonHexColor(value, &m_panelBgColor);
				break;
			case 3u:
				ParseJsonString(value, &m_panelUrl);
				break;
			case 4u:
				ParseJsonString(value, &m_aboutMe);
				break;
			case 5u: {
				paf::string langStr;
				ParseJsonString(value, &langStr);
				AddLanguageUsed(langStr);
				break;
			}
			case 6u: {
				int32_t plusVal = 0;
				ParseJsonInt(value, &plusVal);
				m_isPlus = (plusVal == 1);
				break;
			}
			case 8u: {
				paf::string relStr;
				ParseJsonString(value, &relStr);
				SetRelationFromString(relStr);
				break;
			}
			case 10u:
				ParseJsonBool(value, &m_hasRequestMessage);
				break;
			case 11u:
				ParseJsonString(value, &m_requestMessage);
				break;
			case 12u:
				ParseJsonInt(value, &m_friendCount);
				break;
			default:
				break;
			}
			break;
		case 2:
			if (fieldIndex == 0u) {
				int32_t level = 0;
				ParseJsonInt(value, &level);
				SetTrophyLevel(level);
			} else if (fieldIndex == 1u) {
				ParseJsonInt(value, &m_trophyProgress);
			}
			break;
		case 3:
			switch (fieldIndex) {
			case 0u:
				ParseJsonInt(value, &m_trophyPlatinum);
				break;
			case 1u:
				ParseJsonInt(value, &m_trophyGold);
				break;
			case 2u:
				ParseJsonInt(value, &m_trophySilver);
				break;
			case 3u:
				ParseJsonInt(value, &m_trophyBronze);
				break;
			case 4u: {
				paf::string statusStr;
				ParseJsonString(value, &statusStr);
				SetOnlineStatusFromString(statusStr);
				break;
			}
			case 5u:
				ParseJsonPlatform(value, &m_platform);
				break;
			case 7u:
				ParseJsonString(value, &m_gameStatus);
				break;
			default:
				break;
			}
			break;
		case 4:
			if (fieldIndex == 0u)
				ParseJsonString(value, &m_gameTitleName);
			break;
		default:
			break;
		}
	}
	return 0;
}

/* 0x8100cac2 */
__attribute__((noinline))
SceInt32 ProfileTargetInfo::InitProfileJsonParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(
		parserCtx, &kProfileSchema,
		reinterpret_cast<void *>(ProfileTargetProfileJsonTrampoline), this);
}

/* 0x8100c330 */
SceInt32 ProfileTargetInfo::HandleSessionsJson(int parserHandle, int eventType, int depth,
					       uint32_t fieldIndex, int arrayFlag,
					       const JsonTokenValue *value, int arrayIndex)
{
	(void)parserHandle;
	(void)arrayFlag;
	(void)arrayIndex;
	if (eventType == 6) {
		if (value != NULL) {
			if (depth == 3) {
				if (fieldIndex == 0u) {
					ParseJsonPlatform(value, &m_presenceItems.back().m_platform);
				} else if (fieldIndex == 1u) {
					paf::string titleType;
					ParseJsonString(value, &titleType);
					if (titleType == paf::string("game")) {
						m_presenceItems.back().m_defaultAvailable = false;
						m_presenceItems.back().m_type = 1;
					} else if (titleType == paf::string("party")) {
						m_presenceItems.back().m_type = 2;
					} else {
						m_presenceItems.back().m_type = 0;
					}
				} else if (fieldIndex == 2u) {
					ParseJsonString(value, &m_presenceItems.back().m_sessionId);
				}
			} else if (depth == 4 && fieldIndex == 0u) {
				int32_t plat = 3;
				ParseJsonPlatform(value, &plat);
				if (plat == FRIEND_PLATFORM_PSVITA)
					m_presenceItems.back().m_availableOnVita = true;
				m_presenceItems.back().m_defaultAvailable = false;
			}
		}
	} else if (eventType == 1) {
		if (depth == 2)
			m_presenceItems.push_back(ProfilePresenceItem());
	} else if (eventType == 2 && depth == 2) {
		if (m_presenceItems.back().m_defaultAvailable)
			m_presenceItems.back().m_availableOnVita = true;
	}
	return 0;
}

/* 0x8100cae0 */
__attribute__((noinline))
SceInt32 ProfileTargetInfo::InitSessionsJsonParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(
		parserCtx, &kSessionsSchema,
		reinterpret_cast<void *>(ProfileTargetSessionsJsonTrampoline), this);
}

/* 0x8100cafe */
__attribute__((noinline))
void ProfileTargetInfo::SetBasicPresenceTitle(const char *title, const char *status)
{
	if (m_platform == FRIEND_PLATFORM_PSVITA) {
		m_gameTitleName.assign(title, (title != NULL) ? sce_paf_strlen(title) : 0);
		m_gameStatus.assign(status, (status != NULL) ? sce_paf_strlen(status) : 0);
	}
}

/* 0x8100cb40 */
__attribute__((noinline))
void ProfileTargetInfo::SetNearStats(int32_t nearResult, int32_t meetCount, int32_t gameCount)
{
	m_nearResult = nearResult;
	m_nearMeetCount = meetCount;
	m_nearGameCount = gameCount;
}

/* 0x8100cb4e */
__attribute__((noinline))
void ProfileTargetInfo::SetJoinableState(int32_t state)
{
	m_joinableState = state;
}

/* 0x8100cb54 */
__attribute__((noinline))
void ProfileTargetInfo::SetBasicJoinableInfo(const char *title, const char *status,
					     const char *titleId, const char *content)
{
	m_basicTitle.assign(title, (title != NULL) ? sce_paf_strlen(title) : 0);
	m_basicStatus.assign(status, (status != NULL) ? sce_paf_strlen(status) : 0);
	m_basicTitleId.assign(titleId, (titleId != NULL) ? sce_paf_strlen(titleId) : 0);
	m_basicContent.assign(content, (content != NULL) ? sce_paf_strlen(content) : 0);
}

/* 0x8100cbcc */
__attribute__((noinline))
void ProfileTargetInfo::SetBasicCommId(const char *commId)
{
	m_basicCommId.assign(commId, (commId != NULL) ? sce_paf_strlen(commId) : 0);
}

/* 0x8100cbec */
__attribute__((noinline))
void ProfileTargetInfo::SetBasicIconPath(const char *iconPath)
{
	m_basicIconPath.assign(iconPath, (iconPath != NULL) ? sce_paf_strlen(iconPath) : 0);
}

/* 0x8100cc0c */
__attribute__((noinline))
void ProfileTargetInfo::SetBasicJoinAckReason(const char *reason)
{
	m_basicJoinAckReason.assign(reason, (reason != NULL) ? sce_paf_strlen(reason) : 0);
}

/* 0x8100cc2c */
bool ProfileTargetInfo::HasJoinableOrSession() const
{
	if (m_joinableState != 0)
		return true;
	return m_joinableSession.m_maxUser > 0;
}

/* 0x8100cc42 */
const char *ProfileTargetInfo::FindPartySessionId() const
{
	if (m_presenceItems.size() == 0)
		return NULL;
	for (paf::list<ProfilePresenceItem>::iterator it = m_presenceItems.begin();
	     it != m_presenceItems.end(); ++it) {
		if (it->m_type == 2 && it->m_availableOnVita &&
		    it->m_platform == FRIEND_PLATFORM_PSVITA)
			return it->m_sessionId.c_str();
	}
	for (paf::list<ProfilePresenceItem>::iterator it = m_presenceItems.begin();
	     it != m_presenceItems.end(); ++it) {
		if (it->m_type == 2 && it->m_availableOnVita)
			return it->m_sessionId.c_str();
	}
	return NULL;
}

/* 0x8100cc98 */
const char *ProfileTargetInfo::FindGameSessionId() const
{
	if (m_presenceItems.size() == 0)
		return NULL;
	for (paf::list<ProfilePresenceItem>::iterator it = m_presenceItems.begin();
	     it != m_presenceItems.end(); ++it) {
		if (it->m_type == 1 && it->m_availableOnVita &&
		    it->m_platform == FRIEND_PLATFORM_PSVITA)
			return it->m_sessionId.c_str();
	}
	for (paf::list<ProfilePresenceItem>::iterator it = m_presenceItems.begin();
	     it != m_presenceItems.end(); ++it) {
		if (it->m_type == 1 && it->m_availableOnVita)
			return it->m_sessionId.c_str();
	}
	return NULL;
}

/* 0x8100ccf0 / 0x8100cd70 / 0x8100cdd8 */
ProfileTargetStack::ProfileTargetStack()
	: m_current(),
	  m_backStack()
{
}

ProfileTargetStack::~ProfileTargetStack()
{
}

/* 0x8100ce42 */
void ProfileTargetStack::PushFromFriendProfile(int32_t sourceKind, const FriendUserProfile *user)
{
	if (user != NULL && user->m_relation != 0) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = 0;
		m_backStack.push_front(entry);
		m_current.AssignFromFriendProfile(user);
	}
}

/* 0x8100ceee */
void ProfileTargetStack::PushNpId(int32_t sourceKind, const SceNpId *npId)
{
	if (npId != NULL) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = 0;
		m_backStack.push_front(entry);
		m_current.SetNpId(npId);
	}
}

/* 0x8100cf94 */
void ProfileTargetStack::PushActivity(int32_t sourceKind, const SceNpId *npId, uint64_t activityId)
{
	if (npId != NULL) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = activityId;
		m_backStack.push_front(entry);
		m_current.SetNpId(npId);
	}
}

/* 0x8100d042 */
void ProfileTargetStack::PushSession(int32_t sourceKind, const SceNpId *npId,
				     const paf::string &sessionId)
{
	if (npId != NULL) {
		ProfileTargetBackEntry entry;
		entry.m_sourceKind = sourceKind;
		entry.m_npId = m_current.m_npId;
		entry.m_activityId = 0;
		entry.m_sessionId = sessionId;
		m_backStack.push_front(entry);
		m_current.SetNpId(npId);
	}
}

/* 0x8100d0fe */
bool ProfileTargetStack::Pop(int32_t *outKind, uint64_t *outActivityId, paf::string *outSessionId)
{
	if (m_backStack.size() == 0) {
		*outKind = 0;
		*outActivityId = 0;
		return false;
	}
	const ProfileTargetBackEntry &top = m_backStack.front();
	*outKind = top.m_sourceKind;
	*outActivityId = top.m_activityId;
	*outSessionId = top.m_sessionId;
	m_current.SetNpId(&top.m_npId);
	m_backStack.pop_front();
	return true;
}

/* 0x8100d18e */
bool ProfileTargetStack::IsFull() const
{
	return m_backStack.size() >= 99u;
}

/* 0x8100d19c */
bool ProfileTargetStack::HasBack() const
{
	return m_backStack.size() != 0;
}

/* ---------------- HistoryListPage / HistoryListCache (0x8100afe6..0x8100b4d2) ---------------- */

void HistoryListPage::Clear()
{
	m_items.clear();
	m_startOffset = -1;
}

/* 0x8100afe6 */
__attribute__((noinline))
void HistoryListPage::Prepare(int32_t startOffset, uint32_t reserveCount)
{
	m_items.clear();
	m_startOffset = startOffset;
	if (m_items.capacity() < reserveCount)
		m_items.reserve(reserveCount);
}

/* 0x8100b03c */
void HistoryListPage::AddEntry(const char *iconPath, const char *titleName,
			       const uint64_t *timestamp, const char *comment)
{
	m_items.push_back(HistoryListItem());
	HistoryListItem &item = m_items.back();
	item.m_valid = true;
	item.m_iconPath.assign(iconPath, (iconPath != NULL) ? sce_paf_strlen(iconPath) : 0);
	item.m_titleName.assign(titleName, (titleName != NULL) ? sce_paf_strlen(titleName) : 0);
	item.m_timestamp = *timestamp;
	item.m_comment.assign(comment, (comment != NULL) ? sce_paf_strlen(comment) : 0);
}

/* 0x8100b18e */
HistoryListCache::HistoryListCache()
	: m_mutex("SceFriendProfileHistoryList", 0),
	  m_pages(),
	  m_fetchingPage(NULL),
	  m_totalCount(-1)
{
	for (int i = 0; i < 3; ++i)
		m_pages.push_back(new HistoryListPage());
}

/* 0x8100b244 / 0x8100b2be */
HistoryListCache::~HistoryListCache()
{
	for (paf::list<HistoryListPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	if (m_fetchingPage != NULL)
		delete m_fetchingPage;
}

/* 0x8100b2ce */
void HistoryListCache::Clear()
{
	m_mutex.Lock();
	for (paf::list<HistoryListPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		(*it)->Clear();
	}
	m_totalCount = -1;
	m_mutex.Unlock();
}

/* 0x8100b354 */
__attribute__((noinline))
SceInt32 HistoryListCache::BeginFetch()
{
	m_mutex.Lock();
	if (m_fetchingPage != NULL) {
		m_mutex.Unlock();
		return kErrLibInvalid;
	}
	m_fetchingPage = m_pages.back();
	m_pages.pop_back();
	m_mutex.Unlock();
	return SCE_OK;
}

/* 0x8100b3a2 */
void HistoryListCache::EndFetch(int32_t totalOrError)
{
	m_mutex.Lock();
	if (m_fetchingPage != NULL) {
		if (totalOrError >= 0) {
			m_totalCount = totalOrError;
			m_pages.push_front(m_fetchingPage);
		} else {
			m_fetchingPage->Clear();
			m_pages.push_back(m_fetchingPage);
		}
		m_fetchingPage = NULL;
	}
	m_mutex.Unlock();
}

/* 0x8100b426 */
const HistoryListItem &HistoryListCache::GetAt(int32_t index)
{
	m_mutex.Lock();
	if (m_totalCount >= 0) {
		for (paf::list<HistoryListPage *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			HistoryListPage *page = *it;
			if (page->m_startOffset >= 0 && index >= page->m_startOffset &&
			    index < page->m_startOffset +
					    static_cast<int32_t>(page->m_items.size())) {
				HistoryListItem &item =
					page->m_items[static_cast<size_t>(
						index - page->m_startOffset)];
				m_pages.erase(it);
				m_pages.push_front(page);
				m_mutex.Unlock();
				return item;
			}
		}
	}
	m_mutex.Unlock();
	return s_emptyHistoryItem;
}

/* ---------------- MyHistoryListPage / MyHistoryListCache (0x8100b6f8..0x8100be28) ---------------- */

/* 0x8100b6f8 */
SceInt32 MyHistoryListPage::HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
					    int fieldIndex, int arrayFlag,
					    const JsonTokenValue *value)
{
	(void)parserHandle;
	(void)arrayFlag;
	if (eventType == 6) {
		if (value != NULL && depth == 3u) {
			switch (fieldIndex) {
			case 0:
				ParseJsonNpId(value, &m_scratchItem->m_npId);
				break;
			case 1:
				ParseJsonString(value, &m_scratchItem->m_avatarUrl);
				break;
			case 2:
				ParseJsonHexColor(value, &m_scratchItem->m_panelBgColor);
				break;
			case 3:
				ParseJsonString(value, &m_scratchItem->m_panelUrl);
				break;
			case 4: {
				int32_t plusVal = 0;
				ParseJsonInt(value, &plusVal);
				m_scratchItem->m_isPlus = (plusVal == 1);
				break;
			}
			case 5: {
				paf::string relStr;
				ParseJsonString(value, &relStr);
				m_scratchItem->m_relation =
					(relStr == paf::string("blocked")) ? 2 : 1;
				break;
			}
			default:
				break;
			}
		}
	} else if (eventType == 1) {
		if (depth == 0u)
			m_scratchItem = new MyHistoryListItem();
	} else if (eventType == 2) {
		if (depth == 2u) {
			for (size_t i = 0; i < m_items.size(); ++i) {
				if (sce_paf_strcmp(m_items[i].m_npId.handle.data,
						   m_scratchItem->m_npId.handle.data) == 0) {
					m_items[i].m_relation = m_scratchItem->m_relation;
					m_items[i].m_avatarUrl = m_scratchItem->m_avatarUrl;
					m_items[i].m_panelBgColor = m_scratchItem->m_panelBgColor;
					m_items[i].m_panelUrl = m_scratchItem->m_panelUrl;
					m_items[i].m_isPlus = m_scratchItem->m_isPlus;
				}
			}
			sce_paf_memset(&m_scratchItem->m_npId, 0, sizeof(m_scratchItem->m_npId));
			m_scratchItem->m_relation = 1;
			m_scratchItem->m_avatarUrl.assign(NULL, 0);
			m_scratchItem->m_panelBgColor = FRIEND_SELECT_DEFAULT_PANEL_COLOR;
			m_scratchItem->m_panelUrl.assign(NULL, 0);
			m_scratchItem->m_isPlus = false;
		} else if (depth == 0u) {
			if (m_scratchItem != NULL) {
				delete m_scratchItem;
				m_scratchItem = NULL;
			}
		}
	}
	return 0;
}

/* 0x8100b980 */
__attribute__((noinline))
SceInt32 MyHistoryListPage::InitJsonParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(
		parserCtx, &kMyHistoryProfilesSchema,
		reinterpret_cast<void *>(MyHistoryPageJsonTrampoline), this);
}

/* 0x8100b99e */
void MyHistoryListPage::Clear()
{
	m_items.clear();
	m_startOffset = -1;
	if (m_scratchItem != NULL) {
		delete m_scratchItem;
		m_scratchItem = NULL;
	}
}

/* 0x8100b9ee */
__attribute__((noinline))
void MyHistoryListPage::Prepare(int32_t startOffset, uint32_t reserveCount)
{
	Clear();
	m_startOffset = startOffset;
	if (m_items.capacity() < reserveCount)
		m_items.reserve(reserveCount);
}

/* 0x8100ba0e */
void MyHistoryListPage::AddEntry(const SceNpId *npId, const char *titleName,
				 const uint64_t *timestamp)
{
	m_items.push_back(MyHistoryListItem());
	MyHistoryListItem &item = m_items.back();
	item.m_relation = 1;
	sce_paf_memcpy(&item.m_npId, npId, sizeof(item.m_npId));
	item.m_titleName.assign(titleName, (titleName != NULL) ? sce_paf_strlen(titleName) : 0);
	item.m_timestamp = *timestamp;
}

/* 0x8100bb36 */
__attribute__((noinline))
MyHistoryListItem *MyHistoryListPage::GetItem(int32_t index)
{
	if (m_startOffset >= 0 && index >= m_startOffset &&
	    index < m_startOffset + static_cast<int32_t>(m_items.size()))
		return &m_items[static_cast<size_t>(index - m_startOffset)];
	return NULL;
}

/* 0x8100bb5a */
MyHistoryListCache::MyHistoryListCache()
	: m_mutex("SceFriendProfileMyHistoryList", 0),
	  m_pages(),
	  m_fetchingPage(NULL),
	  m_totalCount(-1)
{
	for (int i = 0; i < 3; ++i)
		m_pages.push_back(new MyHistoryListPage());
}

/* 0x8100bc12 / 0x8100bc8c */
MyHistoryListCache::~MyHistoryListCache()
{
	for (paf::list<MyHistoryListPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	if (m_fetchingPage != NULL)
		delete m_fetchingPage;
}

/* 0x8100bc9c */
void MyHistoryListCache::Clear()
{
	m_mutex.Lock();
	for (paf::list<MyHistoryListPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		(*it)->Clear();
	}
	m_totalCount = -1;
	m_mutex.Unlock();
}

/* 0x8100bcde */
__attribute__((noinline))
SceInt32 MyHistoryListCache::BeginFetch()
{
	m_mutex.Lock();
	if (m_fetchingPage != NULL) {
		m_mutex.Unlock();
		return kErrLibInvalid;
	}
	m_fetchingPage = m_pages.back();
	m_pages.pop_back();
	m_mutex.Unlock();
	return SCE_OK;
}

/* 0x8100bd2c */
__attribute__((noinline))
void MyHistoryListCache::EndFetch(int32_t totalOrError)
{
	m_mutex.Lock();
	if (m_fetchingPage != NULL) {
		if (totalOrError >= 0) {
			m_totalCount = totalOrError;
			m_pages.push_front(m_fetchingPage);
		} else {
			m_fetchingPage->Clear();
			m_pages.push_back(m_fetchingPage);
		}
		m_fetchingPage = NULL;
	}
	m_mutex.Unlock();
}

/* 0x8100bd7c */
const MyHistoryListItem &MyHistoryListCache::GetAt(int32_t index)
{
	m_mutex.Lock();
	if (m_totalCount >= 0) {
		for (paf::list<MyHistoryListPage *>::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			MyHistoryListPage *page = *it;
			MyHistoryListItem *item = page->GetItem(index);
			if (item != NULL) {
				m_pages.erase(it);
				m_pages.push_front(page);
				m_mutex.Unlock();
				return *item;
			}
		}
	}
	m_mutex.Unlock();
	return s_emptyMyHistoryItem;
}

/* ---------------- SessionMemberListPage / SessionMemberListCache (0x8100d5f8..0x8100dc6c) ---------------- */

/* 0x8100d5f8 */
SceInt32 SessionMemberListPage::HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
						uint32_t fieldIndex, int arrayFlag,
						const JsonTokenValue *value)
{
	(void)parserHandle;
	(void)arrayFlag;
	if (eventType == 6) {
		if (value != NULL && depth == 3u) {
			switch (fieldIndex) {
			case 0u:
				ParseJsonNpId(value, &m_scratchItem->m_npId);
				break;
			case 1u:
				ParseJsonString(value, &m_scratchItem->m_avatarUrl);
				break;
			case 2u:
				ParseJsonHexColor(value, &m_scratchItem->m_panelBgColor);
				break;
			case 3u:
				ParseJsonString(value, &m_scratchItem->m_panelUrl);
				break;
			default:
				break;
			}
		}
	} else if (eventType == 1) {
		if (depth == 0u)
			m_scratchItem = new SessionMemberListItem(3);
	} else if (eventType == 2) {
		if (depth == 2u) {
			for (size_t i = 0; i < m_items.size(); ++i) {
				size_t memIdx = static_cast<size_t>(m_startOffset) + i;
				if ((*m_members)[memIdx].m_onlineId ==
				    paf::string(m_scratchItem->m_npId.handle.data)) {
					sce_paf_memcpy(&m_items[i].m_npId, &m_scratchItem->m_npId,
						       sizeof(SceNpId));
					m_items[i].m_avatarUrl = m_scratchItem->m_avatarUrl;
					m_items[i].m_panelBgColor = m_scratchItem->m_panelBgColor;
					m_items[i].m_panelUrl = m_scratchItem->m_panelUrl;
				}
			}
			sce_paf_memset(&m_scratchItem->m_npId, 0, sizeof(m_scratchItem->m_npId));
			m_scratchItem->m_avatarUrl.assign(NULL, 0);
			m_scratchItem->m_panelBgColor = FRIEND_SELECT_DEFAULT_PANEL_COLOR;
			m_scratchItem->m_panelUrl.assign(NULL, 0);
		} else if (depth == 0u) {
			if (m_scratchItem != NULL) {
				delete m_scratchItem;
				m_scratchItem = NULL;
			}
		}
	}
	return 0;
}

/* 0x8100d840 */
__attribute__((noinline))
SceInt32 SessionMemberListPage::InitJsonParser(void *parserCtx)
{
	return SceNpCommonPs4_EB1B7375(
		parserCtx, &kSessionMemberProfilesSchema,
		reinterpret_cast<void *>(SessionMemberPageJsonTrampoline), this);
}

/* 0x8100d85e */
void SessionMemberListPage::Clear()
{
	m_items.clear();
	m_startOffset = -1;
	if (m_scratchItem != NULL) {
		delete m_scratchItem;
		m_scratchItem = NULL;
	}
}

/* 0x8100d8ae */
void SessionMemberListPage::Prepare(int32_t startOffset, uint32_t count)
{
	Clear();
	m_startOffset = startOffset;
	if (m_items.capacity() < count)
		m_items.reserve(count);
	for (uint32_t i = 0; i < count; ++i) {
		int32_t plat = (*m_members)[static_cast<size_t>(m_startOffset) + i].m_platform;
		m_items.push_back(SessionMemberListItem(plat));
	}
}

/* 0x8100d998 */
SessionMemberListCache::SessionMemberListCache(
	const paf::vector<ProfileSessionMemberBasic> *members)
	: m_members(members),
	  m_mutex("SceFriendProfileSessionMemberList", 0),
	  m_pages(),
	  m_fetchingPage(NULL)
{
	for (int i = 0; i < 3; ++i)
		m_pages.push_back(new SessionMemberListPage(m_members));
}

/* 0x8100da4a / 0x8100dac4 */
SessionMemberListCache::~SessionMemberListCache()
{
	for (paf::list<SessionMemberListPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (*it != NULL)
			delete *it;
	}
	if (m_fetchingPage != NULL)
		delete m_fetchingPage;
}

/* 0x8100dad4 */
void SessionMemberListCache::Clear()
{
	m_mutex.Lock();
	for (paf::list<SessionMemberListPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		(*it)->Clear();
	}
	m_mutex.Unlock();
}

/* 0x8100db0c */
__attribute__((noinline))
SceInt32 SessionMemberListCache::BeginFetch()
{
	m_mutex.Lock();
	if (m_fetchingPage != NULL) {
		m_mutex.Unlock();
		return kErrLibInvalid;
	}
	m_fetchingPage = m_pages.back();
	m_pages.pop_back();
	m_mutex.Unlock();
	return SCE_OK;
}

/* 0x8100db5a */
__attribute__((noinline))
void SessionMemberListCache::EndFetch(int32_t result)
{
	m_mutex.Lock();
	if (m_fetchingPage != NULL) {
		if (result >= 0) {
			m_pages.push_front(m_fetchingPage);
		} else {
			m_fetchingPage->Clear();
			m_pages.push_back(m_fetchingPage);
		}
		m_fetchingPage = NULL;
	}
	m_mutex.Unlock();
}

/* 0x8100dbaa */
__attribute__((noinline))
const char *SessionMemberListCache::GetOnlineIdAt(int32_t index) const
{
	if (index >= 0 && index < static_cast<int32_t>(m_members->size()))
		return (*m_members)[static_cast<size_t>(index)].m_onlineId.c_str();
	return NULL;
}

/* 0x8100dbc2 */
const SessionMemberListItem &SessionMemberListCache::GetAt(int32_t index)
{
	m_mutex.Lock();
	for (paf::list<SessionMemberListPage *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		SessionMemberListPage *page = *it;
		if (page->m_startOffset >= 0 && index >= page->m_startOffset &&
		    index < page->m_startOffset +
				    static_cast<int32_t>(page->m_items.size())) {
			SessionMemberListItem &item =
				page->m_items[static_cast<size_t>(
					index - page->m_startOffset)];
			m_pages.erase(it);
			m_pages.push_front(page);
			m_mutex.Unlock();
			return item;
		}
	}
	m_mutex.Unlock();
	return s_emptySessionMemberItem;
}

/* ---------------- AppLaunchJobQueue & Concrete Launch Jobs (0x8100e348..0x8100f19c) ---------------- */

/* 0x8100e348 */
void AppLaunchInit(paf::job::JobQueue *queue)
{
	s_appLaunchQueue = queue;
	if (s_appLaunchQueue == NULL)
		s_appLaunchQueue = ProfileGetJobQueue();
	s_appLaunchPendingDoneCb = NULL;
}

/* 0x8100e372 */
void AppLaunchTerm()
{
	if (s_appLaunchQueue->NumItems() != 0)
		s_appLaunchQueue->WaitEmpty();
	s_appLaunchQueue = NULL;
	if (s_appLaunchPendingDoneCb != NULL) {
		delete s_appLaunchPendingDoneCb;
		s_appLaunchPendingDoneCb = NULL;
	}
}

/* 0x8100e3c4 */
bool AppLaunchIsBusy()
{
	if (s_appLaunchQueue != NULL)
		return s_appLaunchQueue->NumItems() != 0;
	return false;
}

/* 0x8100e3e2 */
void AppLaunchWaitOrInvoke(Callback0 *cb)
{
	if (cb == NULL)
		return;
	if (s_appLaunchQueue != NULL && s_appLaunchQueue->NumItems() != 0) {
		if (s_appLaunchPendingDoneCb != NULL)
			delete s_appLaunchPendingDoneCb;
		s_appLaunchPendingDoneCb = cb;
	} else {
		cb->Invoke();
		delete cb;
	}
}

/* 0x8100e430 */
void AppLaunchEnqueue(AppLaunchJobBase *job)
{
	if (job == NULL)
		return;
	if (s_appLaunchQueue != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		s_appLaunchQueue->Enqueue(item);
	} else {
		job->OnDone(kErrLibBusy);
		delete job;
	}
}

AppLaunchJobBase::AppLaunchJobBase(Callback1<int32_t> *cb)
	: paf::job::JobItem("SceFriendProfileAppLaunch", NULL),
	  m_callback(cb)
{
}

/* 0x8100e504 / 0x8100e530 */
AppLaunchJobBase::~AppLaunchJobBase()
{
	if (m_callback != NULL) {
		delete m_callback;
		m_callback = NULL;
	}
}

/* 0x8100e560 */
void AppLaunchJobBase::Finish(int32_t result)
{
	if (IsCanceled())
		result = -1;
	OnDone(result);
}

/* 0x8100e57e */
void AppLaunchJobBase::OnDone(int32_t result)
{
	if (m_callback != NULL) {
		Callback1<int32_t> *cb = m_callback;
		m_callback = NULL;
		cb->Invoke(result);
		delete cb;
	}
	if (s_appLaunchPendingDoneCb != NULL && s_appLaunchQueue->NumItems() == 0) {
		Callback0 *doneCb = s_appLaunchPendingDoneCb;
		s_appLaunchPendingDoneCb = NULL;
		doneCb->Invoke();
		delete doneCb;
	}
}

UriAppLaunchJob::UriAppLaunchJob(Callback1<int32_t> *cb)
	: AppLaunchJobBase(cb),
	  m_uri(),
	  m_flags(0)
{
}

UriAppLaunchJob::~UriAppLaunchJob()
{
}

/* 0x8100e5da */
int32_t UriAppLaunchJob::Run()
{
	return sceAppMgrLaunchAppByUri(m_flags, m_uri.c_str());
}

/* 0x8100e5e8 */
MessageAppLaunchJob::MessageAppLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	m_uri = "psnmsg:send?to=";
	m_uri += target->m_npId.handle.data;
	m_flags = kLaunchFlagsNormal;
}

/* 0x8100e6a0 */
TrophyCompareAppLaunchJob::TrophyCompareAppLaunchJob(const ProfileTargetInfo *target,
						     Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	m_uri = "pstc://browse?mode=online";
	if (target->m_relation != FRIEND_RELATION_SELF) {
		paf::string jid;
		FriendLibNpIdToJid(jid, &target->m_npId, false);
		FriendLibEscapeJid(jid);
		m_uri += "&jid=";
		m_uri.append(jid);
	}
	m_flags = kLaunchFlagsNormal;
}

/* 0x8100e80c */
PartyAppLaunchJob::PartyAppLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	m_uri = "pspy:presence?jid=";
	paf::string jid;
	FriendLibNpIdToJid(jid, &target->m_npId, false);
	m_uri.append(jid);
	m_flags = kLaunchFlagsNormal;
}

/* 0x8100e8fc */
NearAppLaunchJob::NearAppLaunchJob(Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	m_uri = "near:1,PlayerProfile";
	m_flags = kLaunchFlagsNormal;
}

/* 0x8100e954 */
SettingsProfileAppLaunchJob::SettingsProfileAppLaunchJob(Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	m_uri = "settings_dlg:psn::profile";
	m_flags = kLaunchFlagsSettings;
}

/* 0x8100e9ac */
SettingsPanelAppLaunchJob::SettingsPanelAppLaunchJob(Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	m_uri = "settings_dlg:psn::account_panel_selection";
	m_flags = kLaunchFlagsSettings;
}

/* 0x8100ea04 */
JoinablePresenceAppLaunchJob::JoinablePresenceAppLaunchJob(const ProfileTargetInfo *target,
							   Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	paf::string jid;
	FriendLibNpIdToJid(jid, &target->m_npId, false);
	if (sce_paf_strlen(target->m_npId.handle.data) < 5u)
		jid += "%2Fpsp2";
	FriendLibEscapeJid(jid);

	paf::string encTitle;
	FriendLibUriEscape(encTitle, target->m_basicTitle.c_str());

	char uriBuf[1024];
	if (target->m_basicContent.size() != 0) {
		sce_paf_snprintf(
			uriBuf, sizeof(uriBuf),
			"psgm:play?npcommid=%s&titleid=%s&type=BASIC_JOINABLE_PRESENCE"
			"&jid=%s&titlename=%s&content=%s",
			target->m_basicCommId.c_str(),
			target->m_basicTitleId.c_str(),
			jid.c_str(),
			encTitle.c_str(),
			target->m_basicContent.c_str());
	} else {
		sce_paf_snprintf(
			uriBuf, sizeof(uriBuf),
			"psgm:play?npcommid=%s&titleid=%s&type=BASIC_JOINABLE_PRESENCE"
			"&jid=%s&titlename=%s",
			target->m_basicCommId.c_str(),
			target->m_basicTitleId.c_str(),
			jid.c_str(),
			encTitle.c_str());
	}
	m_uri = uriBuf;
	m_flags = kLaunchFlagsNormal;
}

/* 0x8100eba2 */
SessionInvAppLaunchJob::SessionInvAppLaunchJob(const ProfileSessionInfo *session,
					       Callback1<int32_t> *cb)
	: UriAppLaunchJob(cb)
{
	paf::string titleIdParam("&titleid=");
	char tidBuf[12];
	sce_paf_strncpy(tidBuf, session->m_titleId.c_str(), 9u);
	tidBuf[9] = '\0';
	titleIdParam += tidBuf;

	paf::string altParam;
	if (session->m_altTitleIds.size() != 0) {
		altParam = "&alttitleids=";
		int idx = 0;
		for (paf::list<paf::string>::iterator it = session->m_altTitleIds.begin();
		     it != session->m_altTitleIds.end(); ++it, ++idx) {
			char entry[12];
			int off = 0;
			if (idx != 0) {
				entry[0] = ',';
				off = 1;
			}
			sce_paf_strncpy(entry + off, it->c_str(), 9u);
			entry[off + 9] = '\0';
			altParam += entry;
		}
	}

	paf::string titleNameParam;
	if (session->m_titleName.size() != 0) {
		titleNameParam = "&titlename=";
		paf::string enc;
		FriendLibUriEscape(enc, session->m_titleName.c_str());
		titleNameParam.append(enc);
	}

	paf::string sessionIdParam("&sessionid=");
	sessionIdParam.append(session->m_sessionId);

	m_uri = "psgm:play?type=SESSION_INVITATION";
	m_uri.append(titleIdParam);
	m_uri.append(altParam);
	m_uri.append(titleNameParam);
	m_uri.append(sessionIdParam);
	m_flags = kLaunchFlagsNormal;
}

/* 0x8100f0b6 */
GriefReportLaunchJob::GriefReportLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb)
	: AppLaunchJobBase(cb),
	  m_target(target)
{
}

/* 0x8100f0e2 / 0x8100f10e */
GriefReportLaunchJob::~GriefReportLaunchJob()
{
}

/* 0x8100f13e */
int32_t GriefReportLaunchJob::Run()
{
	GriefReportProfilePayload *payload = new GriefReportProfilePayload();
	SceInt32 ret = kErrLibNoMem;
	if (payload != NULL) {
		sce_paf_memset(payload, 0, sizeof(*payload));
		sce_paf_memcpy(&payload->npId, &m_target->m_npId, sizeof(SceNpId));
		if (m_target->m_requestMessage.size() != 0)
			sce_paf_strncpy(payload->requestMessage,
					m_target->m_requestMessage.c_str(), 0x801u);
		ret = filelist::activityGriefReportProfile(payload);
		delete payload;
	}
	return ret;
}

/* ---------------- FriendOpTaskBase & 5 Subclasses (0x8100f20e..0x8100f38c) ---------------- */

/* 0x8100f20e */
FriendOpTaskBase::FriendOpTaskBase(const SceNpId *targetNpId, Callback1<int32_t> *cb)
	: FriendLibQueuedTask(NULL, cb, "SceFriendProfileFriendOp"),
	  m_targetNpId(targetNpId),
	  m_flblHandle(-1)
{
}

/* 0x8100f240 / 0x8100f262 */
FriendOpTaskBase::~FriendOpTaskBase()
{
}

/* 0x8100f28a */
int32_t FriendOpTaskBase::Run()
{
	SceInt32 ret = FlblCreateHandle(s_webApiCtxId, &m_flblHandle);
	if (ret >= 0) {
		if (IsCanceled())
			ret = -1;
		else
			ret = ExecuteOp();
	}
	if (m_flblHandle >= 0) {
		FlblDestroyHandle(m_flblHandle);
		m_flblHandle = -1;
	}
	return ret;
}

/* 0x8100f2d8 */
void FriendOpTaskBase::Cancel()
{
	if (m_flblHandle >= 0)
		FlblAbortHandle(m_flblHandle);
	paf::job::JobItem::Cancel();
}

/* 0x8100f2f0 */
int32_t SendFriendRequestTask::ExecuteOp()
{
	const char *msg = (m_message.size() != 0) ? m_message.c_str() : NULL;
	return FlblSendFriendRequest(m_flblHandle, m_targetNpId, msg);
}

/* 0x8100f308 */
int32_t AcceptFriendRequestTask::ExecuteOp()
{
	return FlblAcceptFriendRequest(m_flblHandle, m_targetNpId);
}

/* 0x8100f314 */
int32_t DeleteFriendTask::ExecuteOp()
{
	SceInt32 ret = FlblDeleteFriend(m_flblHandle, m_targetNpId);
	if (ret == kErrWebApiNotFriendA || ret == kErrWebApiNotFriendB)
		return SCE_OK;
	return ret;
}

/* 0x8100f33a */
int32_t BlockUserTask::ExecuteOp()
{
	return FlblBlockUser(m_flblHandle, m_targetNpId);
}

/* 0x8100f346 */
int32_t UnblockUserTask::ExecuteOp()
{
	return FlblUnblockUser(m_flblHandle, m_targetNpId);
}

/* ---------------- ProfileWebApiJob Base (0x81011462..0x81011990) ---------------- */

/* 0x8101142c */
__attribute__((noinline))
ProfileWebApiJob::ProfileWebApiJob(Callback1<int32_t> *callback)
	: FriendLibQueuedTask(ProfileGetJobQueue(), callback, "SceFriendProfileWebApi"),
	  m_requestId(-1)
{
}

ProfileWebApiJob::~ProfileWebApiJob()
{
}

/* 0x810114cc */
void ProfileWebApiJob::Cancel()
{
	paf::job::JobItem::Cancel();
	if (m_requestId >= 0)
		sceNpWebApiAbortRequest(m_requestId);
}

/* 0x810114f4: Streaming JSON GET request via SceNpWebApi + SceNpCommonPs4 */
__attribute__((noinline))
SceInt32 ProfileWebApiJob::ExecuteGetRequest(const char *apiGroup, const char *path,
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
SceInt32 ProfileWebApiJob::ExecuteGetSurface(const char *apiGroup, const char *path,
					     paf::intrusive_ptr<paf::graph::Surface> *outSurf,
					     const int32_t dims[2])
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
											opt.scale.w = dims[0];
											opt.scale.h = dims[1];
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

/* ---------------- 3 History Tasks (0x8100f38c..0x8100fa18) ---------------- */

/* 0x8100f38c */
FetchMyHistoryTask::FetchMyHistoryTask(MyHistoryListCache *cache, int32_t index,
				       Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_cache(cache),
	  m_alignedOffset(kWebApiPageLimit * (index / kWebApiPageLimit))
{
	if (m_cache->BeginFetch() < 0)
		m_cache = NULL;
}

/* 0x8100f3d8 */
SceInt32 FetchMyHistoryTask::FetchBatchProfiles(int32_t totalCount)
{
	int32_t endIdx = totalCount;
	if (endIdx > m_alignedOffset + kWebApiPageLimit)
		endIdx = m_alignedOffset + kWebApiPageLimit;
	if (endIdx <= m_alignedOffset)
		return SCE_OK;

	MyHistoryListPage *page = m_cache->m_fetchingPage;
	paf::string path(
		"/v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl,plus,relation&avatarSize=n&onlineId=");
	int32_t count = 0;
	for (int32_t i = m_alignedOffset; i < endIdx; ++i) {
		MyHistoryListItem *item = page->GetItem(i);
		if (item != NULL) {
			char seg[20];
			sce_paf_snprintf(seg, 18u, (count != 0) ? ",%s" : "%s",
					 item->m_npId.handle.data);
			path += seg;
			++count;
		}
	}
	if (count == 0)
		return SCE_OK;
	return ExecuteGetRequest("userProfile", path.c_str(),
				 new MyHistoryJsonReceiver(m_cache));
}

/* 0x8100f554 */
SceInt32 FetchMyHistoryTask::FetchLocalPlayLogs()
{
	SceSize logSize = 0;
	SceInt32 ret = sceNpBasicGetPlaySessionLogSize(
		SCE_NP_BASIC_PLAY_SESSION_LOG_TYPE_ALL, &logSize);
	if (ret < 0)
		return ret;
	int32_t total = static_cast<int32_t>(logSize);
	if (total == 0)
		return 0;

	SceNpBasicPlaySessionLog *log = new SceNpBasicPlaySessionLog();
	if (log != NULL) {
		int32_t endIdx = total;
		if (endIdx > m_alignedOffset + kWebApiPageLimit)
			endIdx = m_alignedOffset + kWebApiPageLimit;
		int32_t idx = m_alignedOffset;
		int32_t revIdx = total - idx - 1;
		while (idx < endIdx) {
			if (sceNpBasicGetPlaySessionLog(
				    SCE_NP_BASIC_PLAY_SESSION_LOG_TYPE_ALL,
				    static_cast<unsigned int>(revIdx), log) < 0)
				break;
			m_cache->m_fetchingPage->AddEntry(
				&log->withWhom, log->title, &log->date.tick);
			++idx;
			--revIdx;
		}
		delete log;
		return total;
	}
	return kErrLibNoMem;
}

/* 0x8100f602 */
int32_t FetchMyHistoryTask::Run()
{
	if (m_cache == NULL)
		return kErrLibInvalid;
	m_cache->m_fetchingPage->Prepare(m_alignedOffset, kWebApiPageLimit);
	SceInt32 total = FetchLocalPlayLogs();
	if (total < 0)
		return total;
	SceInt32 ret = FetchBatchProfiles(total);
	if (ret >= 0)
		return total;
	return ret;
}

/* 0x8100f63a */
void FetchMyHistoryTask::NotifyCallback(int32_t result)
{
	if (m_cache != NULL)
		m_cache->EndFetch(result);
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x8100f654 */
FetchHistoryTask::FetchHistoryTask(const ProfileTargetInfo *target, HistoryListCache *cache,
				   int32_t index, Callback1<int32_t> *cb)
	: FriendLibQueuedTask(NULL, cb, "SceFriendProfileHistory"),
	  m_target(target),
	  m_cache(cache),
	  m_alignedOffset(kWebApiPageLimit * (index / kWebApiPageLimit))
{
	if (m_cache->BeginFetch() < 0)
		m_cache = NULL;
}

/* 0x8100f6b4 */
int32_t FetchHistoryTask::Run()
{
	if (m_cache == NULL)
		return kErrLibInvalid;

	m_cache->m_fetchingPage->Prepare(m_alignedOffset, kWebApiPageLimit);
	int count = 0;
	SceInt32 ret = SceNpBasic_1CAAF066(&m_target->m_npId, &count);
	if (ret < 0)
		return ret;
	if (count == 0)
		return 0;

	PlaySessionLogWithTitleId *entry = new PlaySessionLogWithTitleId();
	if (entry == NULL)
		return kErrLibNoMem;

	int32_t endIdx = count;
	if (endIdx > m_alignedOffset + kWebApiPageLimit)
		endIdx = m_alignedOffset + kWebApiPageLimit;
	int32_t idx = m_alignedOffset;
	int32_t revIdx = count - idx - 1;
	while (idx < endIdx) {
		ret = SceNpBasic_748925A4(&m_target->m_npId, revIdx, entry);
		if (ret < 0)
			break;

		LsdbIconPtr iconPtr(new LsdbIcon());
		const char *iconPath = NULL;
		AppInfoSClientG *client = new AppInfoSClientG();
		if (client != NULL) {
			if (client->Initialize() >= 0) {
				paf::string tid(entry->titleId);
				if (client->FindTitleIcon(&tid, &iconPtr, false) >= 0)
					iconPath = iconPtr->iconPath.c_str();
			}
		}
		m_cache->m_fetchingPage->AddEntry(
			iconPath, entry->log.title, &entry->log.date.tick,
			entry->log.description.text);
		if (client != NULL)
			delete client;
		++idx;
		--revIdx;
	}
	delete entry;
	return (ret >= 0) ? count : ret;
}

/* 0x8100f924 */
void FetchHistoryTask::NotifyCallback(int32_t result)
{
	if (m_cache != NULL)
		m_cache->EndFetch(result);
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x8100f93e */
ClearHistoryTask::ClearHistoryTask(Callback1<int32_t> *cb)
	: FriendLibQueuedTask(NULL, cb, "SceFriendProfileHistory")
{
}

/* 0x8100f96a */
int32_t ClearHistoryTask::Run()
{
	return SceNpBasic_A6BFBBFF();
}

/* ---------------- JoinGameAckTask (0x8100fa18..0x8100fc48) ---------------- */

/* 0x8100fada */
JoinGameAckTask::JoinGameAckTask(const SceNpId *targetNpId, Callback1<int32_t> *cb)
	: FriendLibAsyncTask(cb),
	  m_targetNpId(targetNpId),
	  m_reqId(0)
{
}

/* 0x8100fafe / 0x8100fb1a */
JoinGameAckTask::~JoinGameAckTask()
{
}

/* 0x8100fa22 */
void JoinGameAckTask::HandleJgaEvent(int32_t eventType, const char *denyReason)
{
	SceInt32 mapped = kErrHistoryCanceled;
	switch (eventType) {
	case 1:
		mapped = SCE_OK;
		break;
	case 2:
		mapped = kErrJgaDenied;
		break;
	case 3:
		mapped = kErrJgaNotJoinable;
		break;
	case 4:
		mapped = kErrJgaDenyWithReason;
		GetProfileTargetStack()->m_current.SetBasicJoinAckReason(denyReason);
		break;
	case 5:
		mapped = kErrJgaTimeout;
		break;
	case 7:
		mapped = kErrJgaCancelledByPeer;
		break;
	default:
		mapped = kErrHistoryCanceled;
		break;
	}
	paf::common::MainThreadCallList::Unregister(OnJgaPollTimer, NULL);
	JgaSysTerm();
	OnComplete(mapped);
}

/* 0x8100fb3a */
void JoinGameAckTask::Start()
{
	SceInt32 ret = JgaSysInit(OnJgaCallbackStatic, this);
	if (ret < 0) {
		OnComplete(ret);
		return;
	}
	SceNpId npIdCopy;
	sce_paf_memcpy(&npIdCopy, m_targetNpId, sizeof(npIdCopy));
	ret = sceNpSetPlatformType(&npIdCopy, 2);
	if (ret < 0) {
		OnComplete(ret);
		return;
	}
	ret = JgaSysSendRequest(&m_reqId, npIdCopy);
	if (ret < 0) {
		OnComplete(ret);
		return;
	}
	paf::common::MainThreadCallList::Register(OnJgaPollTimer, NULL);
}

/* 0x8100fc1a */
void JoinGameAckTask::RequestCancel()
{
	if (m_reqId != 0)
		JgaSysAbortRequest(m_reqId);
	paf::common::MainThreadCallList::Unregister(OnJgaPollTimer, NULL);
	JgaSysTerm();
	OnComplete(-1);
}

/* ---------------- 7 Concrete ProfileWebApiJob Subclasses (0x8100fc48..0x81010dc8) ---------------- */

/* 0x8100fc48 */
FetchProfileWebApiJob::FetchProfileWebApiJob(ProfileTargetInfo *target, Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_target(target),
	  m_activityFetcher(target)
{
}

/* 0x8100fc78 */
__attribute__((noinline))
void FetchProfileWebApiJob::FetchLastPlayedForOther()
{
	int count = 0;
	if (SceNpBasic_1CAAF066(&m_target->m_npId, &count) >= 0 && count != 0) {
		PlaySessionLogWithTitleId *entry = new PlaySessionLogWithTitleId();
		if (entry != NULL) {
			if (SceNpBasic_748925A4(&m_target->m_npId, count - 1, entry) >= 0)
				m_target->m_lastPlayedTimestamp = entry->log.date.tick;
			delete entry;
		}
	}
}

/* 0x8100fce0 */
SceInt32 FetchProfileWebApiJob::FetchGameSessionDetail()
{
	if (m_target->HasJoinableOrSession())
		return SCE_OK;
	const char *sessionId = m_target->FindGameSessionId();
	if (sessionId == NULL)
		return SCE_OK;

	char path[256];
	sce_paf_snprintf(
		path, sizeof(path),
		"/v1/sessions/%s?fields=@default,npTitleDetail,npTitleDetail.platform"
		"&titleIconSize=s&npLanguage=%s",
		sessionId, GetNpLanguageString());
	SceInt32 ret = ExecuteGetRequest("sessionInvitation", path,
					 new JoinableSessionJsonReceiver(
						 &m_target->m_joinableSession));
	if (ret >= 0)
		m_target->m_joinableSession.m_sessionId.assign(
			sessionId, sce_paf_strlen(sessionId));
	return ret;
}

/* 0x8100fd9a */
SceInt32 FetchProfileWebApiJob::FetchPartySessionDetail()
{
	const char *sessionId = m_target->FindPartySessionId();
	if (sessionId == NULL)
		return SCE_OK;

	char path[256];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/sessions/%s?fields=@default,members", sessionId);
	SceInt32 ret = ExecuteGetRequest("sessionInvitation", path,
					 new PrimarySessionJsonReceiver(
						 &m_target->m_primarySession));
	if (ret >= 0)
		m_target->m_primarySession.m_sessionId.assign(
			sessionId, sce_paf_strlen(sessionId));
	return ret;
}

/* 0x8100fe3e */
void FetchProfileWebApiJob::ApplyBasicPresence(const void *friendInfoPtr)
{
	const NpBasicFriendInfo *info = static_cast<const NpBasicFriendInfo *>(friendInfoPtr);
	if (sce_paf_strlen(info->commId.data) != 0)
		m_target->SetBasicPresenceTitle(info->gamePresence.title,
						info->gamePresence.inGamePresence.status);

	int32_t joinState = 0;
	int32_t presType = info->gamePresence.inGamePresence.type;
	if (presType == 2)
		joinState = 1;
	else if (presType == 4)
		joinState = 2;
	m_target->SetJoinableState(joinState);

	if (joinState != 0) {
		m_target->SetBasicJoinableInfo(
			info->gamePresence.title,
			info->gamePresence.inGamePresence.status,
			info->friendCommId.data,
			reinterpret_cast<const char *>(info->block));
		if (sce_paf_strlen(info->commId.data) != 0) {
			char commStr[16];
			sce_paf_memset(commStr, 0, 13u);
			if (SceNpCommon_E426FEE8(&info->commId, commStr, 13u) >= 0)
				m_target->SetBasicCommId(commStr);
		}
		AppInfoSClientG *client = new AppInfoSClientG();
		if (client != NULL) {
			if (client->Initialize() >= 0) {
				LsdbIconPtr iconPtr(new LsdbIcon());
				paf::string tid(info->friendCommId.data);
				if (client->FindTitleIcon(&tid, &iconPtr, false) >= 0)
					m_target->SetBasicIconPath(iconPtr->iconPath.c_str());
			}
			delete client;
		}
	}
}

/* 0x810100b6 */
void FetchProfileWebApiJob::FetchBasicPresence()
{
	NpBasicFriendInfo *info = new NpBasicFriendInfo();
	if (info != NULL) {
		sce_paf_memset(info, 0, sizeof(*info));
		if (m_target->m_relation == FRIEND_RELATION_SELF) {
			NpBasicPresenceTail *tail = new NpBasicPresenceTail();
			if (tail != NULL) {
				sce_paf_memset(tail, 0, sizeof(*tail));
				int state = 0;
				if (SceNpBasic_375EABF2(&state, info, tail) >= 0)
					ApplyBasicPresence(info);
				delete tail;
			}
		} else if (SceNpBasic_B93ADCDA(&m_target->m_npId, info) >= 0) {
			ApplyBasicPresence(info);
		}
		delete info;
	}
}

/* 0x8101014e */
__attribute__((noinline))
void FetchProfileWebApiJob::FetchNearStats()
{
	if (!IsProfileHandheldModel())
		return;
	void *raw = operator new(4);
	if (raw == NULL)
		return;
	void *client = SceNearProfile_D595DAE0(raw);
	if (client != NULL) {
		if (m_target->m_relation == FRIEND_RELATION_SELF) {
			uint8_t selfInfo[12];
			int32_t ret = SceNearProfile_BE9CBDC3(client, selfInfo);
			m_target->SetNearStats(ret, 0, 0);
		} else {
			int32_t stats[2];
			sce_paf_memset(stats, 0, sizeof(stats));
			int32_t ret = SceNearProfile_5528D78C(client, &m_target->m_npId, stats);
			m_target->SetNearStats(ret, stats[0], stats[1]);
		}
		void *destroyed = SceNearProfile_58780C39(client);
		operator delete(destroyed);
	}
}

/* 0x810101de */
__attribute__((noinline))
SceInt32 FetchProfileWebApiJob::FetchFriendCount()
{
	char path[256];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/users/%s/friendList?friendStatus=friend&limit=0",
			 m_target->m_npId.handle.data);
	SceInt32 ret = ExecuteGetRequest("userProfile", path,
					 new FriendCountJsonReceiver(m_target));
	if (ret == kErrWebApiFriendListPrivate)
		ret = SCE_OK;
	return ret;
}

/* 0x81010258 */
int32_t FetchProfileWebApiJob::Run()
{
	char path[256];
	sce_paf_snprintf(
		path, sizeof(path),
		"/v1/users/%s/profile?fields=npId,avatarUrl,panelBgc,panelUrl,aboutMe,"
		"languagesUsed,plus,trophySummary,relation,requestMessageFlag,presence"
		"&avatarSize=n&languagesUsedLanguageSet=set3",
		m_target->m_npId.handle.data);
	SceInt32 ret = ExecuteGetRequest("userProfile", path,
					 new UserProfileJsonReceiver(m_target));
	if (ret < 0)
		return ret;

	int32_t rel = m_target->m_relation;
	if (rel == FRIEND_RELATION_REQUESTED && m_target->m_hasRequestMessage) {
		char reqPath[256];
		sce_paf_snprintf(reqPath, sizeof(reqPath),
				 "/v1/users/%s/friendList/%s/requestMessage",
				 g_selfNpId.handle.data,
				 m_target->m_npId.handle.data);
		ret = ExecuteGetRequest("userProfile", reqPath,
					new RequestMessageJsonReceiver(m_target));
		if (ret < 0)
			return ret;
	}

	ret = FetchFriendCount();
	if (ret < 0)
		return ret;

	FetchNearStats();
	if (IsCanceled())
		return -1;

	if (rel == FRIEND_RELATION_SELF || rel == FRIEND_RELATION_FRIEND) {
		FetchBasicPresence();
		char sessPath[256];
		sce_paf_snprintf(sessPath, sizeof(sessPath),
				 "/v1/users/%s/sessions?fields=@default,availablePlatforms",
				 m_target->m_npId.handle.data);
		ret = ExecuteGetRequest("sessionInvitation", sessPath,
					new UserSessionsJsonReceiver(m_target));
		if (ret >= 0) {
			if (IsCanceled())
				return -1;
			FetchPartySessionDetail();
			if (IsCanceled())
				return -1;
			FetchGameSessionDetail();
			if (IsCanceled())
				return -1;
		}
		ResetWebApiContext();
	}

	if (rel == FRIEND_RELATION_SELF) {
		SceSize logSize = 0;
		if (sceNpBasicGetPlaySessionLogSize(
			    SCE_NP_BASIC_PLAY_SESSION_LOG_TYPE_ALL, &logSize) >= 0 &&
		    logSize != 0) {
			SceNpBasicPlaySessionLog *log = new SceNpBasicPlaySessionLog();
			if (log != NULL) {
				if (sceNpBasicGetPlaySessionLog(
					    SCE_NP_BASIC_PLAY_SESSION_LOG_TYPE_ALL,
					    logSize - 1, log) >= 0)
					m_target->m_lastPlayedTimestamp = log->date.tick;
				delete log;
			}
		}
	} else {
		FetchLastPlayedForOther();
	}

	m_activityFetcher.Run();
	return IsCanceled() ? -1 : ret;
}

/* 0x81010470 */
void FetchProfileWebApiJob::Cancel()
{
	m_activityFetcher.Cancel();
	ProfileWebApiJob::Cancel();
}

/* 0x81010484 */
void FetchProfileWebApiJob::NotifyCallback(int32_t result)
{
	if (result < 0)
		m_target->Reset();
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x810104a0 */
FetchProfilePanelWebApiJob::FetchProfilePanelWebApiJob(ProfileTargetInfo *target,
						       Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_target(target)
{
}

/* 0x810104c4 */
int32_t FetchProfilePanelWebApiJob::Run()
{
	char path[256];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/users/%s/profile?fields=panelBgc,panelUrl",
			 m_target->m_npId.handle.data);
	return ExecuteGetRequest("userProfile", path,
				 new ProfilePanelJsonReceiver(m_target));
}

/* 0x8101052e */
void FetchProfilePanelWebApiJob::NotifyCallback(int32_t result)
{
	if (result < 0)
		m_target->Reset();
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x8101054a */
FetchFriendListWebApiJob::FetchFriendListWebApiJob(const ProfileTargetInfo *target,
						   FriendListCache *cache,
						   int32_t index, Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_target(target),
	  m_cache(cache),
	  m_alignedOffset(kWebApiPageLimit * (index / kWebApiPageLimit))
{
	if (m_cache->BeginFetch() < 0)
		m_cache = NULL;
}

/* 0x810105a0 */
int32_t FetchFriendListWebApiJob::Run()
{
	if (m_cache == NULL)
		return kErrLibInvalid;

	char path[256];
	sce_paf_snprintf(
		path, sizeof(path),
		"/v1/users/%s/friendList?friendStatus=friend&fields=npId,avatarUrls,"
		"panelBgc,panelUrl,plus,trophySummary,relation&offset=%d&limit=%d"
		"&sort=onlineId&avatarSizes=n&presenceType=primary",
		m_target->m_npId.handle.data, m_alignedOffset, kWebApiPageLimit);
	return ExecuteGetRequest("userProfile", path,
				 new FriendListJsonReceiver(m_cache));
}

/* 0x8101061e */
void FetchFriendListWebApiJob::NotifyCallback(int32_t result)
{
	if (m_cache != NULL)
		m_cache->EndFetch(result);
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x81010638 */
FetchSessionMembersWebApiJob::FetchSessionMembersWebApiJob(ProfileTargetInfo *target,
							   Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_target(target)
{
}

/* 0x8101065c */
int32_t FetchSessionMembersWebApiJob::Run()
{
	char path[256];
	sce_paf_snprintf(path, sizeof(path),
			 "/v1/sessions/%s?fields=@default,members",
			 m_target->m_primarySession.m_sessionId.c_str());
	SceInt32 ret = ExecuteGetRequest(
		"sessionInvitation", path,
		new SessionMembersOnlyJsonReceiver(&m_target->m_primarySession));
	if (ret >= 0) {
		bool found = false;
		const paf::vector<ProfileSessionMemberBasic> &members =
			m_target->m_primarySession.m_members;
		for (size_t i = 0; i < members.size(); ++i) {
			if (members[i].m_onlineId == paf::string(m_target->m_npId.handle.data)) {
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

/* 0x81010762 */
void FetchSessionMembersWebApiJob::NotifyCallback(int32_t result)
{
	if (result < 0)
		m_target->m_primarySession.Reset();
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x81010784 */
FetchSessionDetailImageWebApiJob::FetchSessionDetailImageWebApiJob(ProfileTargetInfo *target,
								   Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_target(target)
{
}

/* 0x810107a8 */
SceInt32 FetchSessionDetailImageWebApiJob::FetchSessionDetailAndImage()
{
	char path[256];
	sce_paf_snprintf(
		path, sizeof(path),
		"/v1/sessions/%s?fields=@default,members,npTitleDetail,"
		"npTitleDetail.platform&psVitaTitleIcon=circled&titleIconSize=s&npLanguage=%s",
		m_target->m_joinableSession.m_sessionId.c_str(),
		GetNpLanguageString());
	SceInt32 ret = ExecuteGetRequest(
		"sessionInvitation", path,
		new SessionDetailImageJsonReceiver(&m_target->m_joinableSession));
	if (ret >= 0) {
		if (IsCanceled()) {
			ret = -1;
		} else {
			bool found = false;
			const paf::vector<ProfileSessionMemberBasic> &members =
				m_target->m_joinableSession.m_members;
			for (size_t i = 0; i < members.size(); ++i) {
				if (members[i].m_onlineId ==
				    paf::string(m_target->m_npId.handle.data)) {
					found = true;
					break;
				}
			}
			if (!found) {
				ret = kErrWebApiSessionMemberMiss;
			} else {
				sce_paf_snprintf(path, sizeof(path),
						 "/v1/sessions/%s/sessionImage",
						 m_target->m_joinableSession.m_sessionId.c_str());
				paf::intrusive_ptr<paf::graph::Surface> surf;
				const int32_t dims[2] = { 296, 167 };
				ret = ExecuteGetSurface("sessionInvitation", path, &surf, dims);
				if (ret == kErrLibNoMem || ret == kErrSessionImageInvalid) {
					ret = SCE_OK;
				} else if (ret >= 0) {
					m_target->m_joinableSession.m_sessionImage = surf;
				}
			}
		}
	}
	ResetWebApiContext();
	return ret;
}

/* 0x81010976 */
int32_t FetchSessionDetailImageWebApiJob::Run()
{
	return FetchSessionDetailAndImage();
}

/* 0x8101097e */
void FetchSessionDetailImageWebApiJob::NotifyCallback(int32_t result)
{
	if (result < 0)
		m_target->m_joinableSession.Reset();
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x810109a0 */
FetchProfilesBatchWebApiJob::FetchProfilesBatchWebApiJob(const ProfileTargetInfo *target,
							 SessionMemberListCache *cache,
							 int32_t index, Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_target(target),
	  m_cache(cache),
	  m_alignedOffset(kWebApiPageLimit * (index / kWebApiPageLimit))
{
	if (m_cache->BeginFetch() < 0)
		m_cache = NULL;
}

/* 0x810109f8 */
int32_t FetchProfilesBatchWebApiJob::Run()
{
	if (m_cache == NULL)
		return kErrLibInvalid;

	int32_t endIdx = static_cast<int32_t>(m_cache->m_members->size());
	if (m_alignedOffset + kWebApiPageLimit < endIdx)
		endIdx = m_alignedOffset + kWebApiPageLimit;
	m_cache->m_fetchingPage->Prepare(
		m_alignedOffset, static_cast<uint32_t>(endIdx - m_alignedOffset));

	paf::string path(
		"/v1/profiles?fields=npId,avatarUrl,panelBgc,panelUrl&avatarSize=n&onlineId=");
	int32_t count = 0;
	for (int32_t i = m_alignedOffset; i < endIdx; ++i) {
		const char *onlineId = m_cache->GetOnlineIdAt(i);
		if (onlineId != NULL) {
			char seg[20];
			sce_paf_snprintf(seg, 18u, (count != 0) ? ",%s" : "%s", onlineId);
			path += seg;
			++count;
		}
	}
	return ExecuteGetRequest("userProfile", path.c_str(),
				 new SessionMemberProfilesJsonReceiver(m_cache));
}

/* 0x81010b7a */
void FetchProfilesBatchWebApiJob::NotifyCallback(int32_t result)
{
	if (m_cache != NULL)
		m_cache->EndFetch(result);
	FriendLibAsyncTask::NotifyCallback(result);
}

/* 0x81010bac */
FetchSessionInvGamesWebApiJob::FetchSessionInvGamesWebApiJob(ProfileTargetInfo *target,
							     Callback1<int32_t> *cb)
	: ProfileWebApiJob(cb),
	  m_target(target),
	  m_ps4Handle(-1)
{
}

/* 0x81010bd8 */
SceInt32 FetchSessionInvGamesWebApiJob::FetchAltTitleIds()
{
	ProfileSessionInfo &session = m_target->m_joinableSession;
	char tidBuf[16];
	sce_paf_memset(tidBuf, 0, sizeof(tidBuf));
	sce_paf_strncpy(tidBuf, session.m_titleId.c_str(), 12u);

	SessionInvAllocCallbacks cbs;
	cbs.allocFn = SessionInvAlloc;
	cbs.reallocFn = SessionInvRealloc;
	cbs.freeFn = SessionInvFree;
	cbs.userArg = this;

	SceInt32 ret = SceNpCommonPs4_A525742F(&cbs);
	if (ret >= 0) {
		m_ps4Handle = ret;
		int count = 0;
		ret = SceNpCommonPs4_337328A1(m_ps4Handle, "sessionInvitation", tidBuf, &count);
		if (ret >= 0) {
			if (IsCanceled()) {
				ret = -1;
			} else if (count != 0) {
				char *items = new char[16 * count];
				if (items != NULL) {
					ret = SceNpCommonPs4_CA8A4A5E(m_ps4Handle, items, count);
					if (ret >= 0)
						session.SetAltTitleIds(
							items, static_cast<uint32_t>(count));
					delete[] items;
				} else {
					ret = kErrLibNoMem;
				}
			}
		}
	}
	if (m_ps4Handle >= 0) {
		SceNpCommonPs4_09C98408(m_ps4Handle);
		m_ps4Handle = -1;
	}
	return ret;
}

/* 0x81010cc4 */
__attribute__((noinline))
SceInt32 FetchSessionInvGamesWebApiJob::CheckSessionLock()
{
	ProfileSessionInfo &session = m_target->m_joinableSession;
	char path[256];
	sce_paf_snprintf(
		path, sizeof(path),
		"/v1/sessions/%s?fields=npTitleDetail,sessionLockFlag"
		"&titleIconSize=s&npLanguage=%s",
		session.m_sessionId.c_str(),
		GetNpLanguageString());
	SceInt32 ret = ExecuteGetRequest("sessionInvitation", path,
					 new SessionLockCheckJsonReceiver(&session));
	ResetWebApiContext();
	return ret;
}

/* 0x81010d54 */
int32_t FetchSessionInvGamesWebApiJob::Run()
{
	m_target->m_joinableSession.ClearAltTitleIds();
	SceInt32 ret = CheckSessionLock();
	if (ret < 0)
		return ret;
	if (IsCanceled())
		return -1;
	if (m_target->m_joinableSession.m_lockFlag)
		return kErrSessionLocked;
	return FetchAltTitleIds();
}

/* 0x81010d96 */
void FetchSessionInvGamesWebApiJob::Cancel()
{
	ProfileWebApiJob::Cancel();
	if (m_ps4Handle >= 0)
		SceNpCommonPs4_602C6A9A(m_ps4Handle);
}

/* 0x81010daa */
void FetchSessionInvGamesWebApiJob::NotifyCallback(int32_t result)
{
	if (result < 0)
		m_target->m_joinableSession.ClearAltTitleIds();
	FriendLibAsyncTask::NotifyCallback(result);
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

/* ---------------- WebAPI & NpCommonPs4 initialization (0x8101114c / 0x810111ca / 0x81011954) ---------------- */

__attribute__((noinline))
int ResetWebApiContext()
{
	return SceNpWebApi_07913970(s_webApiCtxId);
}

int WebApiSystemInit()
{
	if (sceSysmoduleLoadModuleInternal(kWebApiSysmoduleId) >= 0) {
		s_webApiModuleLoaded = true;
		s_webApiPoolA = ProfileAlloc(kWebApiPoolSize);
		if (s_webApiPoolA != NULL) {
			int ctx = SceNpWebApi_A11FBA1A(kWebApiPoolSize, s_webApiPoolA,
						       "SceFriendProfile");
			if (ctx >= 0) {
				s_webApiCtxId = ctx;
				if (SceNpWebApi_C42F1E67(ctx) >= 0) {
					SceNpCommonPs4_32D6023F();
					s_webApiReadBuf = ProfileAlloc(kWebApiReadBufSize);
					if (s_webApiReadBuf != NULL)
						return SCE_OK;
				}
			}
		}
	}
	WebApiSystemTerm();
	return -1;
}

void WebApiSystemTerm()
{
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

/* ---------------- SceNpFLBLWebApiWrapper (0x81021368..0x81022abe) ---------------- */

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
