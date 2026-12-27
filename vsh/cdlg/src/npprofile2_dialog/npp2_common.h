/*
 * npp2_common.h: shared internal types, error codes, resource hashes, and
 * cross-TU interfaces for SceNpProfile2DialogPlugin
 * (vs0:sys/external/libcdlg_npprofile2.suprx).
 */
#ifndef VSH_CDLG_NPPROFILE2_COMMON_H
#define VSH_CDLG_NPPROFILE2_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sceerror.h>
#include <np/np_common.h>
#include <np/np_basic.h>
#include <np/np_manager.h>
#include <rtc.h>
#include <kernel/sysmodule.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <cache/cache_manager.h>
#include <common/char_encoding.h>
#include <common/job_slots.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <system/system.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/environment.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_dialog.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane_button.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>

#include "vsh/app/common/include/common_gui_dialog/common_gui_dialog.h"
#include <vsh/cdlg/src/friend_select/friend_select_internal.h>
#include "np/activity/np_activity.h"
#include "np/np_utility/np_utility.h"
#include "vsh/app/common/include/np_common/np_common.h"
#include "npprofile2_dialog_plugin.h"

/* External Sony library C/C++ imports used by libcdlg_npprofile2 */
extern "C" {

paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);

int SceNpBasic_999CC1E9(const int *mode);
int sceNpBasicTerm(void);

int SceActivityDb_7B0C84A3(const char *path, int flags);
int SceActivityDb_36B8046C(void);

int SceNpManager_A6964218(void);
int SceNpManager_8D7981D4(void);
int SceNpManager_82DA7CFD(int ticketCtx, char *outOnlineId);
int SceNpManager_80036A44(int ticketCtx);

int SceNpWebApi_A11FBA1A(SceSize poolSize, void *poolMem, const char *name);
int SceNpWebApi_C42F1E67(int ctxId);
int SceNpWebApi_66CEC1A6(int ctxId);
int SceNpWebApi_07913970(int ctxId);
int SceNpWebApi_0D910413(int ctxId, const char *apiGroup, const char *path,
			 int method, const void *contentParam, const void *extraHeader,
			 SceInt64 *outReqId);
int SceNpWebApi_CB51F139(SceInt64 reqId, SceUInt64 *outContentLen);
int sceNpWebApiSendRequest(SceInt64 reqId, const void *data, SceSize dataSize);
int sceNpWebApiGetHttpStatusCode(SceInt64 reqId, int *outStatus);
int sceNpWebApiReadData(SceInt64 reqId, void *buf, SceSize size);
int sceNpWebApiGetErrorCode(int statusCode, const void *body, SceSize bodySize);
int sceNpWebApiAbortRequest(SceInt64 reqId);
int sceNpWebApiDeleteRequest(SceInt64 reqId);

int SceNpCommonPs4_32D6023F(void);
int SceNpCommonPs4_05C0A191(void);
int SceNpCommonPs4_602C6A9A(int handle);
int SceNpCommonPs4_A525742F(const void *callbacks);
int SceNpCommonPs4_09C98408(int handle);
int SceNpCommonPs4_337328A1(int handle, const char *apiGroup, const char *titleId, int *outCount);
int SceNpCommonPs4_CA8A4A5E(int handle, void *outItems, int count);
int SceNpCommonPs4_EB1B7375(void *parserCtx, const void *schema, void *callback, void *userData);
int SceNpCommonPs4_F5EE219F(void *parserCtx, const void *data, SceSize size);
int sceHttpUriEscape(char *out, SceSize *require, SceSize prepare, const char *in);

int SceNearProfile_4172E56B(void *self);
void *SceNearProfile_D595DAE0(void *self);
void *SceNearProfile_58780C39(void *self);
int SceNearProfile_BE9CBDC3(void *self, void *outInfo);
int SceNearProfile_198A0293(void *self, const SceNpId *npId, bool *outIsSelf);
int SceNearProfile_5528D78C(void *self, const SceNpId *npId, void *outGames);
int SceNearProfile_6CAE5051(void *self, const SceNpId *npId, void *outOtherProfile);
int SceNearProfile_773510AF(void *self, void *outSelfProfile, int reserved);

int SceShellUtil_BB54D049(int type, int flags, int reserved);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *outVal);
int sceRegMgrGetKeyStr(const char *category, const char *name, char *buf, SceSize size, int flags);
int sceRegMgrIsBlueScreen(void);

int sceAppMgrAppDataMount(int id, char *mountPoint);
int sceAppMgrLaunchAppByUri(int flags, const char *uri);
int sceAppMgrUmount(const char *mountPoint);

int sceMd5Digest(const void *plain, SceSize len, SceUInt8 digest[16]);
int sceRtcGetCurrentRetainedNetworkTick(SceRtcTick *tick);

} /* extern "C" */

/* Activity UI init/term from vsh/app/shell/src/filelist/base_activity2_visualizer.cpp */
void activityUiInit(void);
void activityUiTerm(void);

namespace filelist {
int activityGriefReportProfile(const void *profilePayload);
}

namespace npp2 {

/* Error codes authentic to libcdlg_npprofile2 */
enum Npp2Error {
	kErrOk                      = 0,
	kErrHttpPool                = (int)0x80100F04,
	kErrSslPool                 = (int)0x80100F05,
	kErrContactsCacheIo         = (int)0x80101C00,
	kErrHistoryCanceled         = (int)0x80101C10,
	kErrPaNotAvailable          = (int)0x80101CA3,
	kErrImgCacheInvalid         = (int)0x80101CB0,
	kErrImgCacheNotInit         = (int)0x80101CB1,
	kErrImgCacheBusy            = (int)0x80101CB2,
	kErrImgCacheAlreadyTerm     = (int)0x80101CB3,
	kErrFriendsDbNotMounted     = (int)0x80101CB5,
	kErrDialogCanceled          = (int)0x80101F01,
	kErrDialogAborted           = (int)0x80101F03,
	kErrDialogUnlockFail        = (int)0x80101F51,
	kErrDialogLockFail          = (int)0x80101F52,
	kErrProfileNotFound         = (int)0x80105503,
	kErrProfileBlocked          = (int)0x80105504,
	kErrProfileFriendFull       = (int)0x80105505,
	kErrProfileTargetFull       = (int)0x80105506,
	kErrNearUnavailable         = (int)0x80105508,
	kErrProfileRequestPending   = (int)0x80105509,
	kErrHttpRedirect            = (int)0x80431071,
	kErrHttpForbidden           = (int)0x80431072,
	kErrNotSignedIn             = (int)0x80550002,
	kErrNpUtilAlreadyInit       = (int)0x80550701,
	kErrNpUtilNotInit           = (int)0x80550702,
	kErrNpUtilInvalidArg        = (int)0x80550704,
	kErrNpSignInRequired        = (int)0x80552906,
	kErrNpOffline               = (int)0x80552907,
	kErrActivityNetClosed       = (int)0x8055890C,
	kErrActivityNetPrivate      = (int)0x8055890D,
	kErrActivityNetRestricted   = (int)0x8055890E,
	kErrActivityNetAuth         = (int)0x80558A6F,
	kErrJgaReqInvalid           = (int)0x80559801,
	kErrJgaReqAlreadyInit       = (int)0x80559802,
	kErrJgaReqNotInit           = (int)0x80559803,
	kErrJgaReqBadParam          = (int)0x80559804,
	kErrJgaReqBusy              = (int)0x80559806,
	kErrFlblInvalidArg          = (int)0x8055A001,
	kErrFlblState               = (int)0x8055A002,
	kErrFlblJsonBuild           = (int)0x8055A003,
	kErrFlblHttpError           = (int)0x8055A004,
	kErrFlblNoMem               = (int)0x8055A005,
	kErrStoreAgeRestricted      = (int)0x805BECA6,
	kErrAppMgrAlreadyMounted    = (int)0x80800003,
	kErrLibBusy                 = (int)0x80AF0001,
	kErrLibInvalid              = (int)0x80AF0021,
	kErrLibNoMem                = (int)0x80AF0022,
	kErrLibNotReady             = (int)0x80AF0025,
	kErrWebApiHttpStatus        = (int)0x80AF5054,
	kErrCacheNoMemory           = (int)0x80AF5404,
	kErrCacheNotFound           = (int)0x80AF5405,
	kErrCacheDecode             = (int)0x80AF5406,
	kErrCacheAlloc              = (int)0x80AF5408,
	kErrCacheExpired            = (int)0x80AF5409,
	kErrCachePluginNotFound     = (int)0x80AF542F,
	kErrSessionImageInvalid     = (int)0x80AF5507,
	kErrJgaDenyWithReason       = (int)0x81000002,
	kErrJgaCancelledByPeer      = (int)0x81000003,
	kErrJgaDenied               = (int)0x81000004,
	kErrJgaNotJoinable          = (int)0x81000005,
	kErrJgaTimeout              = (int)0x81000006,
	kErrSessionLocked           = (int)0x81000007,
	kErrWebApiAuthBadRequest    = (int)0x82200400,
	kErrWebApiAuthUnauthorized  = (int)0x82200401,
	kErrWebApiProfileNotFound   = (int)0x8220200C,
	kErrWebApiFriendListPrivate = (int)0x8220220C,
	kErrWebApiNotFriendA        = (int)0x82202900,
	kErrWebApiNotFriendB        = (int)0x82202901,
	kErrWebApiSessionMemberMiss = (int)0x8220400D,
	kErrWebApiTokenExpired      = (int)0x82204101
};

/* ---------------- Exact Sony Core Structs & List Caches ---------------- */

/* 16B: session member entry inside ProfileSessionBase::m_members */
struct ProfileSessionMemberBasic {
	ProfileSessionMemberBasic() : m_onlineId(), m_platform(3) {}

	paf::string m_onlineId;
	int32_t m_platform;
};
typedef char ProfileSessionMemberBasicSize[sizeof(ProfileSessionMemberBasic) == 16 ? 1 : -1];

/* 80B (align 8): base session info (0x8100d1d0..0x8100d50a) */
class ProfileSessionBase {
public:
	ProfileSessionBase();
	virtual ~ProfileSessionBase();

	virtual void Reset();
	virtual SceInt32 InitJsonParser(void *parserCtx);
	virtual SceInt32 HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
					 uint32_t fieldIndex, int arrayFlag,
					 const JsonTokenValue *value, int arrayIndex);

	paf::string m_sessionId;
	paf::string m_sessionName;
	uint64_t m_createTimestamp;
	paf::vector<int32_t> m_availablePlatforms;
	int32_t m_maxUser;
	paf::vector<ProfileSessionMemberBasic> m_members;
};
typedef char ProfileSessionBaseSize[sizeof(ProfileSessionBase) == 80 ? 1 : -1];

/* 152B (align 8): extended joinable session info (0x81019f34..0x8101a404) */
class ProfileSessionInfo : public ProfileSessionBase {
public:
	ProfileSessionInfo();
	virtual ~ProfileSessionInfo();

	virtual void Reset();
	virtual SceInt32 InitJsonParser(void *parserCtx);
	virtual SceInt32 HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
					 uint32_t fieldIndex, int arrayFlag,
					 const JsonTokenValue *value, int arrayIndex);

	void ClearAltTitleIds();
	void SetAltTitleIds(const char *items, uint32_t count);

	paf::string m_sessionStatus;
	paf::string m_titleName;
	paf::string m_titleIconUrl;
	int32_t m_titlePlatform;
	paf::string m_titleId;
	paf::intrusive_ptr<paf::graph::Surface> m_sessionImage;
	paf::list<paf::string> m_altTitleIds;
	bool m_lockFlag;
};
typedef char ProfileSessionInfoSize[sizeof(ProfileSessionInfo) == 152 ? 1 : -1];

/* 24B (list node = 32B): presence session entry inside ProfileTargetInfo::m_presenceItems */
struct ProfilePresenceItem {
	ProfilePresenceItem()
		: m_type(0),
		  m_platform(3),
		  m_sessionId(),
		  m_availableOnVita(false),
		  m_defaultAvailable(true)
	{
	}

	int32_t m_type;
	int32_t m_platform;
	paf::string m_sessionId;
	bool m_availableOnVita;
	bool m_defaultAvailable;
};
typedef char ProfilePresenceItemSize[sizeof(ProfilePresenceItem) == 24 ? 1 : -1];

/* 544B (align 8): active target user profile (0x8100c058..0x8100ccf0) */
class ProfileTargetInfo : public FriendUserProfile {
public:
	ProfileTargetInfo();
	virtual ~ProfileTargetInfo();
	virtual void Reset();

	void SetNpId(const SceNpId *npId);
	void AssignFromFriendProfile(const FriendUserProfile *user);

	void AddLanguageUsed(const paf::string &lang);
	SceInt32 HandleProfileJson(int parserHandle, int eventType, int depth,
				   uint32_t fieldIndex, int arrayFlag,
				   const JsonTokenValue *value, int arrayIndex);
	SceInt32 InitProfileJsonParser(void *parserCtx);
	SceInt32 HandleSessionsJson(int parserHandle, int eventType, int depth,
				    uint32_t fieldIndex, int arrayFlag,
				    const JsonTokenValue *value, int arrayIndex);
	SceInt32 InitSessionsJsonParser(void *parserCtx);

	void SetBasicPresenceTitle(const char *title, const char *status);
	void SetNearStats(int32_t nearResult, int32_t meetCount, int32_t gameCount);
	void SetJoinableState(int32_t state);
	void SetBasicJoinableInfo(const char *title, const char *status,
				  const char *titleId, const char *content);
	void SetBasicCommId(const char *commId);
	void SetBasicIconPath(const char *iconPath);
	void SetBasicJoinAckReason(const char *reason);
	bool HasJoinableOrSession() const;
	const char *FindPartySessionId() const;
	const char *FindGameSessionId() const;

	paf::string m_aboutMe;                       /* +100 */
	paf::list<int32_t> m_languagesUsed;          /* +112 */
	int32_t m_trophyProgress;                    /* +124 */
	int32_t m_trophyPlatinum;                    /* +128 */
	int32_t m_trophyGold;                        /* +132 */
	int32_t m_trophySilver;                      /* +136 */
	int32_t m_trophyBronze;                      /* +140 */
	int32_t m_friendCount;                       /* +144 */
	paf::string m_gameStatus;                    /* +148 */
	paf::string m_requestMessage;                /* +160 */
	int32_t m_nearResult;                        /* +172 */
	int32_t m_nearMeetCount;                     /* +176 */
	int32_t m_nearGameCount;                     /* +180 */
	int32_t m_joinableState;                     /* +184 */
	paf::string m_basicTitle;                    /* +188 */
	paf::string m_basicStatus;                   /* +200 */
	paf::string m_basicIconPath;                 /* +212 */
	paf::string m_basicCommId;                   /* +224 */
	paf::string m_basicTitleId;                  /* +236 */
	paf::string m_basicContent;                  /* +248 */
	paf::string m_basicJoinAckReason;            /* +260 */
	paf::list<ProfilePresenceItem> m_presenceItems; /* +272 */
	ProfileSessionBase m_primarySession;         /* +288 */
	ProfileSessionInfo m_joinableSession;        /* +368 */
	uint64_t m_lastPlayedTimestamp;              /* +520 */
	int32_t m_activityPrivacy;                   /* +528 */
	uint64_t m_lastActivityTimestamp;            /* +536 */
};
typedef char ProfileTargetInfoSize[sizeof(ProfileTargetInfo) == 544 ? 1 : -1];

/* 64B (align 8, list node = 72B): backstack entry inside ProfileTargetStack */
struct ProfileTargetBackEntry {
	ProfileTargetBackEntry()
		: m_sourceKind(0), m_activityId(0), m_sessionId()
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}

	int32_t m_sourceKind;
	SceNpId m_npId;
	uint64_t m_activityId;
	paf::string m_sessionId;
};
typedef char ProfileTargetBackEntrySize[sizeof(ProfileTargetBackEntry) == 64 ? 1 : -1];

/* 568B (align 8): global active target & navigation backstack (0x8100ccf0..0x8100d1a8) */
class ProfileTargetStack {
public:
	ProfileTargetStack();
	virtual ~ProfileTargetStack();

	void PushFromFriendProfile(int32_t sourceKind, const FriendUserProfile *user);
	void PushNpId(int32_t sourceKind, const SceNpId *npId);
	void PushActivity(int32_t sourceKind, const SceNpId *npId, uint64_t activityId);
	void PushSession(int32_t sourceKind, const SceNpId *npId, const paf::string &sessionId);
	bool Pop(int32_t *outKind, uint64_t *outActivityId, paf::string *outSessionId);
	bool IsFull() const;
	bool HasBack() const;

	ProfileTargetInfo m_current;
	paf::list<ProfileTargetBackEntry> m_backStack;
};
typedef char ProfileTargetStackSize[sizeof(ProfileTargetStack) == 568 ? 1 : -1];

/* 56B (align 8): history item in SceFriendProfileHistoryList (0x8100aeec..0x8100b18e) */
struct HistoryListItem {
	HistoryListItem()
		: m_valid(false),
		  m_iconPath(),
		  m_titleName(),
		  m_timestamp(0),
		  m_comment()
	{
	}
	virtual ~HistoryListItem() {}

	bool m_valid;
	paf::string m_iconPath;
	paf::string m_titleName;
	uint64_t m_timestamp;
	paf::string m_comment;
};
typedef char HistoryListItemSize[sizeof(HistoryListItem) == 56 ? 1 : -1];

/* 24B: cached page inside HistoryListCache (0x8100afe6..0x8100b18e) */
struct HistoryListPage {
	HistoryListPage()
		: m_startOffset(-1),
		  m_items()
	{
	}
	virtual ~HistoryListPage() {}

	void Clear();
	void Prepare(int32_t startOffset, uint32_t reserveCount);
	void AddEntry(const char *iconPath, const char *titleName,
		      const uint64_t *timestamp, const char *comment);

	int32_t m_startOffset;
	paf::vector<HistoryListItem> m_items;
};

/* 64B (align 8): SceFriendProfileHistoryList LRU page cache (0x8100b18e..0x8100b4d2) */
class HistoryListCache {
public:
	HistoryListCache();
	virtual ~HistoryListCache();

	void Clear();
	SceInt32 BeginFetch();
	void EndFetch(int32_t totalOrError);
	const HistoryListItem &GetAt(int32_t index);

	paf::thread::RMutex m_mutex;
	paf::list<HistoryListPage *> m_pages;
	HistoryListPage *m_fetchingPage;
	int32_t m_totalCount;
};

/* 96B (align 8): played-with user item in SceFriendProfileMyHistoryList (0x8100b5f0..0x8100b6f8) */
struct MyHistoryListItem {
	MyHistoryListItem()
		: m_relation(0),
		  m_avatarUrl(),
		  m_panelBgColor(FRIEND_SELECT_DEFAULT_PANEL_COLOR),
		  m_panelUrl(),
		  m_isPlus(false),
		  m_titleName(),
		  m_timestamp(0)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~MyHistoryListItem() {}

	int32_t m_relation;
	SceNpId m_npId;
	paf::string m_avatarUrl;
	uint32_t m_panelBgColor;
	paf::string m_panelUrl;
	bool m_isPlus;
	paf::string m_titleName;
	uint64_t m_timestamp;
};
typedef char MyHistoryListItemSize[sizeof(MyHistoryListItem) == 96 ? 1 : -1];

/* 28B: cached page inside MyHistoryListCache (0x8100b6f8..0x8100bb5a) */
struct MyHistoryListPage {
	MyHistoryListPage()
		: m_startOffset(-1),
		  m_items(),
		  m_scratchItem(NULL)
	{
	}
	virtual ~MyHistoryListPage()
	{
		Clear();
	}

	SceInt32 HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
				 int fieldIndex, int arrayFlag,
				 const JsonTokenValue *value);
	SceInt32 InitJsonParser(void *parserCtx);
	void Clear();
	void Prepare(int32_t startOffset, uint32_t reserveCount);
	void AddEntry(const SceNpId *npId, const char *titleName, const uint64_t *timestamp);
	MyHistoryListItem *GetItem(int32_t index);

	int32_t m_startOffset;
	paf::vector<MyHistoryListItem> m_items;
	MyHistoryListItem *m_scratchItem;
};

/* 64B (align 8): SceFriendProfileMyHistoryList LRU page cache (0x8100bb5a..0x8100be28) */
class MyHistoryListCache {
public:
	MyHistoryListCache();
	virtual ~MyHistoryListCache();

	void Clear();
	SceInt32 BeginFetch();
	void EndFetch(int32_t totalOrError);
	const MyHistoryListItem &GetAt(int32_t index);

	paf::thread::RMutex m_mutex;
	paf::list<MyHistoryListPage *> m_pages;
	MyHistoryListPage *m_fetchingPage;
	int32_t m_totalCount;
};

/* 72B: session member item in SceFriendProfileSessionMemberList (0x8100d50a..0x8100d5f8) */
struct SessionMemberListItem {
	SessionMemberListItem(int32_t platform = 3)
		: m_avatarUrl(),
		  m_panelBgColor(FRIEND_SELECT_DEFAULT_PANEL_COLOR),
		  m_panelUrl(),
		  m_platform(platform)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~SessionMemberListItem() {}

	SceNpId m_npId;
	paf::string m_avatarUrl;
	uint32_t m_panelBgColor;
	paf::string m_panelUrl;
	int32_t m_platform;
};
typedef char SessionMemberListItemSize[sizeof(SessionMemberListItem) == 72 ? 1 : -1];

/* 32B: cached page inside SessionMemberListCache (0x8100d5f8..0x8100d998) */
struct SessionMemberListPage {
	explicit SessionMemberListPage(const paf::vector<ProfileSessionMemberBasic> *members)
		: m_members(members),
		  m_startOffset(-1),
		  m_items(),
		  m_scratchItem(NULL)
	{
	}
	virtual ~SessionMemberListPage()
	{
		Clear();
	}

	SceInt32 HandleJsonEvent(int parserHandle, int eventType, uint32_t depth,
				 uint32_t fieldIndex, int arrayFlag,
				 const JsonTokenValue *value);
	SceInt32 InitJsonParser(void *parserCtx);
	void Clear();
	void Prepare(int32_t startOffset, uint32_t count);

	const paf::vector<ProfileSessionMemberBasic> *m_members;
	int32_t m_startOffset;
	paf::vector<SessionMemberListItem> m_items;
	SessionMemberListItem *m_scratchItem;
};

/* 56B (align 8): SceFriendProfileSessionMemberList LRU cache (0x8100d998..0x8100dc6c) */
class SessionMemberListCache {
public:
	explicit SessionMemberListCache(const paf::vector<ProfileSessionMemberBasic> *members);
	virtual ~SessionMemberListCache();

	void Clear();
	SceInt32 BeginFetch();
	void EndFetch(int32_t result);
	const char *GetOnlineIdAt(int32_t index) const;
	const SessionMemberListItem &GetAt(int32_t index);

	const paf::vector<ProfileSessionMemberBasic> *m_members;
	paf::thread::RMutex m_mutex;
	paf::list<SessionMemberListPage *> m_pages;
	SessionMemberListPage *m_fetchingPage;
};

/* 12B: ActivityNet privacy & last-activity fetcher (0x8101a51c..0x8101a804) */
class ActivityNetPrivacyFetcher {
public:
	explicit ActivityNetPrivacyFetcher(ProfileTargetInfo *target);
	virtual ~ActivityNetPrivacyFetcher();

	SceInt32 Run();
	void Cancel();

private:
	SceInt32 FetchOther();
	SceInt32 FetchSelf();

	ProfileTargetInfo *m_target;
	bool m_connOpen;
	bool m_canceled;
};
typedef char ActivityNetPrivacyFetcherSize[sizeof(ActivityNetPrivacyFetcher) == 12 ? 1 : -1];

/* 120B: argument payload passed to contacts_pa_plugin / contacts_near_plugin interface */
struct SubPluginHostArg {
	SubPluginHostArg()
		: m_extraDataSize(0), m_reserved(0)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
		sce_paf_memset(m_pluginName, 0, sizeof(m_pluginName));
		sce_paf_memset(m_viewName, 0, sizeof(m_viewName));
		sce_paf_memset(m_extraData, 0, sizeof(m_extraData));
	}
	virtual ~SubPluginHostArg() {}

	SceNpId m_npId;
	char m_pluginName[24];
	char m_viewName[16];
	uint8_t m_extraData[32];
	uint32_t m_extraDataSize;
	int32_t m_reserved;
};
typedef char SubPluginHostArgSize[sizeof(SubPluginHostArg) == 120 ? 1 : -1];

/* 132B: sub-plugin host controller (0x8100a826..0x8100ab20) */
class SubPluginHost {
public:
	typedef void (*EventCallback)(int32_t eventCode, void *userArg);

	SubPluginHost();
	virtual ~SubPluginHost();

	void Start(EventCallback cb, void *arg);
	int32_t Stop();
	void OnClockChanged();

	EventCallback m_eventCb;
	void *m_eventArg;
	SubPluginHostArg m_arg;
};
typedef char SubPluginHostSize[sizeof(SubPluginHost) == 132 ? 1 : -1];

int32_t SubPluginIsSupported();
int32_t SubPluginOnVisibleChanged(bool visible);
int32_t SubPluginSetBackground(const paf::math::v4 *color, const char *panelUrl);
int32_t SubPluginSetBackButtonCallback(int32_t type, paf::ui::HandlerCB fn, void *arg);
int32_t SubPluginDeleteBackButtonCallback(int32_t type, paf::ui::HandlerCB fn, void *arg);
paf::ui::Widget *SubPluginGetBackButton();
int32_t SubPluginNotifyBack();
int32_t SubPluginNotifyClose();
bool SubPluginCanPushTarget();
int32_t SubPluginNotifySelectProfile(const SubPluginHostArg *arg);
SceInt32 SubPluginLoadSysmodule(SceUInt32 id);
SceInt32 SubPluginUnloadSysmodule(SceUInt32 id);
SceInt32 SubPluginJidToNpId(SceNpId *outNpId, const char *jid, bool includeResource);
SceInt32 SubPluginNpIdToJid(const SceNpId *npId, paf::string *outJid, bool includeResource);
SceInt32 SubPluginRegisterClockCallback(int32_t (*cb)(int32_t, void *), void *arg);
void SubPluginUnregisterClockCallback(int32_t (*cb)(int32_t, void *), void *arg);

/* ---------------- Sub-plugin interfaces (contacts_near / contacts_pa) ---------------- */

struct ContactsNearInterface {
	int (*openView)(const SubPluginHostArg *arg);
	int (*closeView)(const char *viewName, int flags);
};

struct ContactsPaInterface {
	int (*openParam)(const void *param, void (*cb)(int32_t, int32_t, int32_t, void *),
			 void *cbArg);
	int (*openView)(const SubPluginHostArg *arg);
	int (*closeView)(const char *viewName);
};

/* ---------------- AppLaunch Queue & Concrete Jobs (0x8100e348..0x8100f19c) ---------------- */

class AppLaunchJobBase : public paf::job::JobItem {
public:
	explicit AppLaunchJobBase(Callback1<int32_t> *cb);
	virtual ~AppLaunchJobBase();
	virtual void Finish(int32_t result);
	virtual void OnDone(int32_t result);

	Callback1<int32_t> *m_callback;
};

class UriAppLaunchJob : public AppLaunchJobBase {
public:
	explicit UriAppLaunchJob(Callback1<int32_t> *cb);
	virtual ~UriAppLaunchJob();
	virtual int32_t Run();

	paf::string m_uri;
	int32_t m_flags;
};

class MessageAppLaunchJob : public UriAppLaunchJob {
public:
	MessageAppLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~MessageAppLaunchJob() {}
};

class TrophyCompareAppLaunchJob : public UriAppLaunchJob {
public:
	TrophyCompareAppLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~TrophyCompareAppLaunchJob() {}
};

class PartyAppLaunchJob : public UriAppLaunchJob {
public:
	PartyAppLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~PartyAppLaunchJob() {}
};

class NearAppLaunchJob : public UriAppLaunchJob {
public:
	explicit NearAppLaunchJob(Callback1<int32_t> *cb);
	virtual ~NearAppLaunchJob() {}
};

class SettingsProfileAppLaunchJob : public UriAppLaunchJob {
public:
	explicit SettingsProfileAppLaunchJob(Callback1<int32_t> *cb);
	virtual ~SettingsProfileAppLaunchJob() {}
};

class SettingsPanelAppLaunchJob : public UriAppLaunchJob {
public:
	explicit SettingsPanelAppLaunchJob(Callback1<int32_t> *cb);
	virtual ~SettingsPanelAppLaunchJob() {}
};

class JoinablePresenceAppLaunchJob : public UriAppLaunchJob {
public:
	JoinablePresenceAppLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~JoinablePresenceAppLaunchJob() {}
};

class SessionInvAppLaunchJob : public UriAppLaunchJob {
public:
	SessionInvAppLaunchJob(const ProfileSessionInfo *session, Callback1<int32_t> *cb);
	virtual ~SessionInvAppLaunchJob() {}
};

class GriefReportLaunchJob : public AppLaunchJobBase {
public:
	GriefReportLaunchJob(const ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~GriefReportLaunchJob();
	virtual int32_t Run();

	const ProfileTargetInfo *m_target;
};

void AppLaunchInit(paf::job::JobQueue *queue);
void AppLaunchTerm();
bool AppLaunchIsBusy();
void AppLaunchWaitOrInvoke(Callback0 *cb);
void AppLaunchEnqueue(AppLaunchJobBase *job);

/* ---------------- FriendOp, History, JGA & WebAPI Tasks (0x8100f20e..0x81011990) ---------------- */

class FriendOpTaskBase : public FriendLibQueuedTask {
public:
	FriendOpTaskBase(const SceNpId *targetNpId, Callback1<int32_t> *cb);
	virtual ~FriendOpTaskBase();

	virtual int32_t Run();
	virtual int32_t ExecuteOp() = 0;
	virtual void Cancel();

	const SceNpId *m_targetNpId;
	int32_t m_flblHandle;
};

class SendFriendRequestTask : public FriendOpTaskBase {
public:
	inline SendFriendRequestTask(const SceNpId *targetNpId, const paf::string &message,
				     Callback1<int32_t> *cb)
		: FriendOpTaskBase(targetNpId, cb), m_message(message)
	{
	}
	virtual ~SendFriendRequestTask() {}
	virtual int32_t ExecuteOp();

	paf::string m_message;
};

class AcceptFriendRequestTask : public FriendOpTaskBase {
public:
	inline AcceptFriendRequestTask(const SceNpId *targetNpId, Callback1<int32_t> *cb)
		: FriendOpTaskBase(targetNpId, cb)
	{
	}
	virtual ~AcceptFriendRequestTask() {}
	virtual int32_t ExecuteOp();
};

class DeleteFriendTask : public FriendOpTaskBase {
public:
	inline DeleteFriendTask(const SceNpId *targetNpId, Callback1<int32_t> *cb)
		: FriendOpTaskBase(targetNpId, cb)
	{
	}
	virtual ~DeleteFriendTask() {}
	virtual int32_t ExecuteOp();
};

class BlockUserTask : public FriendOpTaskBase {
public:
	inline BlockUserTask(const SceNpId *targetNpId, Callback1<int32_t> *cb)
		: FriendOpTaskBase(targetNpId, cb)
	{
	}
	virtual ~BlockUserTask() {}
	virtual int32_t ExecuteOp();
};

class UnblockUserTask : public FriendOpTaskBase {
public:
	inline UnblockUserTask(const SceNpId *targetNpId, Callback1<int32_t> *cb)
		: FriendOpTaskBase(targetNpId, cb)
	{
	}
	virtual ~UnblockUserTask() {}
	virtual int32_t ExecuteOp();
};

class ProfileJsonReceiver {
public:
	virtual ~ProfileJsonReceiver() {}
	virtual SceInt32 InitParser(void *parserCtx) = 0;
};

class ProfileWebApiJob : public FriendLibQueuedTask {
public:
	explicit ProfileWebApiJob(Callback1<int32_t> *callback);
	virtual ~ProfileWebApiJob();
	virtual int32_t Run() = 0;
	virtual void Cancel();

protected:
	SceInt32 ExecuteGetRequest(const char *apiGroup, const char *path,
				   ProfileJsonReceiver *receiver);
	SceInt32 ExecuteGetSurface(const char *apiGroup, const char *path,
				   paf::intrusive_ptr<paf::graph::Surface> *outSurf,
				   const int32_t dims[2]);

	SceInt64 m_requestId;
};

class FetchMyHistoryTask : public ProfileWebApiJob {
public:
	FetchMyHistoryTask(MyHistoryListCache *cache, int32_t index, Callback1<int32_t> *cb);
	virtual ~FetchMyHistoryTask() {}
	virtual int32_t Run();
	virtual void NotifyCallback(int32_t result);

private:
	SceInt32 FetchLocalPlayLogs();
	SceInt32 FetchBatchProfiles(int32_t totalCount);

	MyHistoryListCache *m_cache;
	int32_t m_alignedOffset;
};

class FetchHistoryTask : public FriendLibQueuedTask {
public:
	FetchHistoryTask(const ProfileTargetInfo *target, HistoryListCache *cache,
			 int32_t index, Callback1<int32_t> *cb);
	virtual ~FetchHistoryTask() {}
	virtual int32_t Run();
	virtual void NotifyCallback(int32_t result);

	const ProfileTargetInfo *m_target;
	HistoryListCache *m_cache;
	int32_t m_alignedOffset;
};

class ClearHistoryTask : public FriendLibQueuedTask {
public:
	explicit ClearHistoryTask(Callback1<int32_t> *cb);
	virtual ~ClearHistoryTask() {}
	virtual int32_t Run();
};

class JoinGameAckTask : public FriendLibAsyncTask {
public:
	JoinGameAckTask(const SceNpId *targetNpId, Callback1<int32_t> *cb);
	virtual ~JoinGameAckTask();
	virtual void Start();
	virtual void RequestCancel();

	void HandleJgaEvent(int32_t eventType, const char *denyReason);

	const SceNpId *m_targetNpId;
	int32_t m_reqId;
};

class FetchProfileWebApiJob : public ProfileWebApiJob {
public:
	FetchProfileWebApiJob(ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~FetchProfileWebApiJob() {}
	virtual int32_t Run();
	virtual void Cancel();
	virtual void NotifyCallback(int32_t result);

private:
	void FetchLastPlayedForOther();
	SceInt32 FetchGameSessionDetail();
	SceInt32 FetchPartySessionDetail();
	void ApplyBasicPresence(const void *friendInfo);
	void FetchBasicPresence();
	void FetchNearStats();
	SceInt32 FetchFriendCount();

	ProfileTargetInfo *m_target;
	ActivityNetPrivacyFetcher m_activityFetcher;
};

class FetchProfilePanelWebApiJob : public ProfileWebApiJob {
public:
	FetchProfilePanelWebApiJob(ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~FetchProfilePanelWebApiJob() {}
	virtual int32_t Run();
	virtual void NotifyCallback(int32_t result);

	ProfileTargetInfo *m_target;
};

class FetchFriendListWebApiJob : public ProfileWebApiJob {
public:
	FetchFriendListWebApiJob(const ProfileTargetInfo *target, FriendListCache *cache,
				 int32_t index, Callback1<int32_t> *cb);
	virtual ~FetchFriendListWebApiJob() {}
	virtual int32_t Run();
	virtual void NotifyCallback(int32_t result);

	const ProfileTargetInfo *m_target;
	FriendListCache *m_cache;
	int32_t m_alignedOffset;
};

class FetchSessionMembersWebApiJob : public ProfileWebApiJob {
public:
	FetchSessionMembersWebApiJob(ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~FetchSessionMembersWebApiJob() {}
	virtual int32_t Run();
	virtual void NotifyCallback(int32_t result);

	ProfileTargetInfo *m_target;
};

class FetchSessionDetailImageWebApiJob : public ProfileWebApiJob {
public:
	FetchSessionDetailImageWebApiJob(ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~FetchSessionDetailImageWebApiJob() {}
	virtual int32_t Run();
	virtual void NotifyCallback(int32_t result);

private:
	SceInt32 FetchSessionDetailAndImage();

	ProfileTargetInfo *m_target;
};

class FetchProfilesBatchWebApiJob : public ProfileWebApiJob {
public:
	FetchProfilesBatchWebApiJob(const ProfileTargetInfo *target,
				    SessionMemberListCache *cache,
				    int32_t index, Callback1<int32_t> *cb);
	virtual ~FetchProfilesBatchWebApiJob() {}
	virtual int32_t Run();
	virtual void NotifyCallback(int32_t result);

	const ProfileTargetInfo *m_target;
	SessionMemberListCache *m_cache;
	int32_t m_alignedOffset;
};

class FetchSessionInvGamesWebApiJob : public ProfileWebApiJob {
public:
	FetchSessionInvGamesWebApiJob(ProfileTargetInfo *target, Callback1<int32_t> *cb);
	virtual ~FetchSessionInvGamesWebApiJob() {}
	virtual int32_t Run();
	virtual void Cancel();
	virtual void NotifyCallback(int32_t result);

private:
	SceInt32 FetchAltTitleIds();
	SceInt32 CheckSessionLock();

	ProfileTargetInfo *m_target;
	int32_t m_ps4Handle;
};

/* ---------------- Cross-TU M2A APIs (npprofile2_dialog_plugin.cpp) ---------------- */

extern paf::Plugin *g_friendProfilePlugin;
inline paf::Plugin *GetFriendProfilePlugin()
{
	return g_friendProfilePlugin;
}
SceUInt32 GetProfileBgColor();
bool IsProfileNormalMode();
bool IsProfileAppMode();
bool IsProfileHandheldModel();
const wchar_t *GetProfileString(const paf::IDParam &id);
inline const wchar_t *GetProfileString(SceUInt32 hash)
{
	return GetProfileString(paf::IDParam(hash));
}
paf::intrusive_ptr<paf::graph::Surface> GetProfileTexture(const paf::IDParam &id);
inline paf::intrusive_ptr<paf::graph::Surface> GetProfileTexture(SceUInt32 hash)
{
	return GetProfileTexture(paf::IDParam(hash));
}
paf::ui::Widget *OpenProfilePage(const paf::IDParam &pageId, SceInt32 priorityOffset);
void CloseProfilePage(const paf::IDParam &pageId);
SceInt32 OpenProfileTemplate(paf::ui::Widget *parent, const paf::IDParam &id,
			     const paf::Plugin::TemplateOpenParam &param);
paf::ui::Widget *CreateProfileWidget(paf::ui::Widget *parent, const char *type,
				     const paf::IDParam &id, const paf::IDParam &style);

/* Sysmodule & ProfileSys allocator/pool/queue helpers */
SceInt32 SysmoduleLoadInternalWithArg(SceUInt32 id, SceSize args, void *argp,
				      SceUInt32 flags, int *result);
SceInt32 SysmoduleUnloadInternalWithArg(SceUInt32 id, SceSize args, void *argp,
					SceUInt32 flags, int *result);
void ProfileSysInit();
void ProfileSysTerm();
void *ProfileAlloc(SceSize size);
void *ProfileRealloc(void *ptr, SceSize size);
void ProfileFree(void *ptr);
paf::graph::SurfacePool *ProfileGetSurfacePool();
paf::job::JobQueue *ProfileGetJobQueue();
SceInt32 ProfileLoadSysmodule(SceUInt32 id);
SceInt32 ProfileUnloadSysmodule(SceUInt32 id);

/* ProfileTargetStack singleton accessor */
extern ProfileTargetStack *g_targetStack;
inline ProfileTargetStack *GetProfileTargetStack()
{
	return g_targetStack;
}

/* ---------------- Background, Modal/Error Dialogs & Activity Env (npp2_profile_ui.cpp) ---------------- */

void ProfileBgCreate();
void ProfileBgDestroy();
void ProfileBgShow();
void ProfileBgHide();
void ProfileBgApply(uint32_t color, const paf::string &panelUrl);

void ProfileModalInit();
void ProfileModalTerm();
SceInt32 ProfileModalShow(uint32_t kind, const paf::wstring &text,
			  const ProfileTargetInfo *user, Callback1<int32_t> *callback);
void ProfileModalClose(int32_t result);
void ProfileModalCloseNoCallback();

void ProfileErrorInit();
void ProfileErrorTerm();
SceInt32 ProfileErrorShow(SceInt32 errorCode, Callback0 *callback);
void ProfileErrorCloseNoCallback();

void ProfileActivityEnvInit();
void ProfileActivityEnvTerm();
void *ActivityAlloc(SceSize size);
void ActivityFree(void *ptr);

/* SceFriendLib time/duration/fraction, panel guide & SE helpers */
SceInt32 FriendLibCalcElapsedDateTime(paf::rtc::DateTime *outDt, const uint64_t *startTick);
void FriendLibSetTimeText(paf::ui::Widget *widget, const paf::rtc::DateTime *dt);
void FriendLibSetFractionText(paf::ui::Widget *widget, int32_t maxVal, int32_t curVal,
			      int32_t maxDigits);
#ifdef FRIEND_LIB_PANEL_GUIDE_HOOKS
struct PanelGuideHooks {
	int32_t (*hasShown)(void);
	void (*setShown)(int32_t);
};
void FriendLibSetPanelGuideHooks(const PanelGuideHooks *hooks);
#endif
bool FriendLibHasShownPanelGuide();
void FriendLibSetShownPanelGuide(bool shown);
void FriendLibPlayCommonSEWithVolume(int32_t index, float volume);

/* ---------------- ListView ItemFactories & Row Binders (npp2_list_factories.cpp) ---------------- */

template <typename A1, typename A2, typename A3>
class Callback3 {
public:
	virtual ~Callback3() {}
	virtual void Invoke(A1 first, A2 second, A3 third) = 0;
};

template <typename R, typename A1, typename A2>
class FuncCallback2 {
public:
	virtual ~FuncCallback2() {}
	virtual R Invoke(A1 first, A2 second) = 0;
};

template <typename Obj, typename A1, typename A2, typename A3, typename Arg = void *>
class MemberCallback3 : public Callback3<A1, A2, A3> {
public:
	typedef void (Obj::*Method)(A1, A2, A3, Arg);

	MemberCallback3(Obj *obj, Method method, Arg arg = (Arg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberCallback3() {}

	virtual void Invoke(A1 first, A2 second, A3 third)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(first, second, third, m_arg);
	}

	Obj *m_obj;
	Method m_method;
	Arg m_arg;
};

template <typename Obj, typename R, typename A1, typename A2, typename Arg = void *>
class MemberFuncCallback2 : public FuncCallback2<R, A1, A2> {
public:
	typedef R (Obj::*Method)(A1, A2, Arg);

	MemberFuncCallback2(Obj *obj, Method method, Arg arg = (Arg)0)
		: m_obj(obj), m_method(method), m_arg(arg)
	{
	}

	virtual ~MemberFuncCallback2() {}

	virtual R Invoke(A1 first, A2 second)
	{
		if (m_obj != NULL && m_method != NULL)
			return (m_obj->*m_method)(first, second, m_arg);
		return (R)0;
	}

	Obj *m_obj;
	Method m_method;
	Arg m_arg;
};

/* 36B: ListItem recycling factory for FriendList / History / MyHistory (0x81015c64..0x81016004) */
class ProfileListItemFactory : public paf::ui::listview::ItemFactory {
public:
	ProfileListItemFactory(FuncCallback1<paf::ui::ListItem *, paf::ui::Widget *> *createCb,
			       Callback2<paf::ui::Widget *, int32_t> *bindCb,
			       Callback2<paf::ui::Widget *, int32_t> *disposeCb,
			       Callback1<int32_t> *selectCb);
	virtual ~ProfileListItemFactory();

	void Stop();

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param);

	void OnItemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);

	FuncCallback1<paf::ui::ListItem *, paf::ui::Widget *> *m_createCb;
	Callback2<paf::ui::Widget *, int32_t> *m_bindCb;
	Callback2<paf::ui::Widget *, int32_t> *m_disposeCb;
	Callback1<int32_t> *m_selectCb;
	paf::list<paf::ui::ListItem *> m_recycled;
	bool m_stopped;
};
typedef char ProfileListItemFactorySize[sizeof(ProfileListItemFactory) == 36 ? 1 : -1];

/* 36B: 4-segment session detail & member ListItem factory (0x8101641c..0x81016aca) */
class SessionListItemFactory : public paf::ui::listview::ItemFactory {
public:
	SessionListItemFactory(
		FuncCallback2<paf::ui::ListItem *, paf::ui::Widget *, int32_t> *createCb,
		Callback3<paf::ui::Widget *, int32_t, int32_t> *bindCb,
		Callback3<paf::ui::Widget *, int32_t, int32_t> *disposeCb,
		Callback1<int32_t> *selectCb);
	virtual ~SessionListItemFactory();

	void InsertAllCells(paf::ui::ListView *listView, const ProfileSessionBase *session);
	void ClearAllCells(paf::ui::ListView *listView);
	void Stop();

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param);

	void OnMemberDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);

private:
	paf::ui::ListItem *CreateMemberCell(paf::ui::Widget *parent, int32_t segment, int32_t cell);
	paf::ui::ListItem *CreateFixedCell(paf::ui::Widget *parent, int32_t segment, int32_t cell);
	void DisposeMemberCell(paf::ui::ListItem *item, int32_t segment, int32_t cell);

public:
	FuncCallback2<paf::ui::ListItem *, paf::ui::Widget *, int32_t> *m_createCb;
	Callback3<paf::ui::Widget *, int32_t, int32_t> *m_bindCb;
	Callback3<paf::ui::Widget *, int32_t, int32_t> *m_disposeCb;
	Callback1<int32_t> *m_selectCb;
	paf::list<paf::ui::ListItem *> m_recycled;
	bool m_stopped;
};
typedef char SessionListItemFactorySize[sizeof(SessionListItemFactory) == 36 ? 1 : -1];

/* Shared platform icon helpers (0x81016004, 0x810161c0) */
paf::ui::Widget *CreatePlatformIconPlane(paf::ui::Widget *parent, int32_t platform);
void SetPlatformIconWidget(paf::ui::Widget *widget, int32_t platform);

/* FriendList, History & MyHistory list item creators/binders/disposers (0x81013406..0x81015c64) */
paf::ui::ListItem *CreateFriendListItem(paf::ui::Widget *parent);
void BindFriendListItem(paf::ui::Widget *widget, const FriendUserProfile &profile);
void DisposeFriendListItem(paf::ui::Widget *widget, const FriendUserProfile &profile);

paf::ui::ListItem *CreateHistoryItem(paf::ui::Widget *parent);
void BindHistoryItem(paf::ui::Widget *widget, const MyHistoryListItem &item);
void DisposeHistoryItem(paf::ui::Widget *widget, const MyHistoryListItem &item);

paf::ui::ListItem *CreateMyHistoryItem(paf::ui::Widget *parent);
void BindMyHistoryItem(paf::ui::Widget *widget, const HistoryListItem &item);
void DisposeMyHistoryItem(paf::ui::Widget *widget, const HistoryListItem &item);

/* Session1, Session2 & Member list item creators/binders/disposers (0x81016aca..0x81018b58) */
void BindSession1Top(paf::ui::Widget *parent, const ProfileSessionBase &session);
void DisposeSession1Top(paf::ui::Widget *parent);
paf::ui::ListItem *CreateSession1DetailCell(paf::ui::Widget *parent);
void BindSession1Detail(paf::ui::Widget *widget, const ProfileSessionBase &session);
void DisposeSession1Detail(paf::ui::Widget *widget);

void BindSession2Top(paf::ui::Widget *parent, const ProfileSessionInfo &session);
void DisposeSession2Top(paf::ui::Widget *parent, const ProfileSessionInfo &session);
paf::ui::ListItem *CreateSession2DetailCell(paf::ui::Widget *parent,
					    const ProfileSessionInfo &session);
void BindSession2Detail(paf::ui::Widget *widget, const ProfileSessionInfo &session);
void DisposeSession2Detail(paf::ui::Widget *widget);

paf::ui::ListItem *CreateSessionJoinCell(paf::ui::Widget *parent);
void BindSessionJoinBtn(paf::ui::Widget *widget, paf::ui::EventListener *listener);
void DisposeSessionJoinBtn(paf::ui::Widget *widget);

paf::ui::ListItem *CreateSessionHeaderCell(paf::ui::Widget *parent);
void BindSessionHeaderText(paf::ui::Widget *widget, const paf::IDParam &textId);
void DisposeSessionHeader(paf::ui::Widget *widget);

paf::ui::ListItem *CreateSessionMemberItem(paf::ui::Widget *parent);
void BindSessionMemberFull(paf::ui::Widget *widget, const SessionMemberListItem &member);
void BindSessionMemberBasic(paf::ui::Widget *widget, const ProfileSessionMemberBasic &member);
void DisposeSessionMember(paf::ui::Widget *widget, const SessionMemberListItem &member);

paf::ui::Widget *ProfileHeaderBarGetButton(int32_t id);

/* 24B: Sony member event listener with 5-arg signature (EventListener*, type, self, event, userData) */
template<typename T>
class CardEventListener : public paf::ui::EventListener {
public:
	typedef void (T::*HandlerFn)(paf::ui::EventListener *, int32_t, paf::ui::Handler *,
				     paf::ui::Event *, void *);

	CardEventListener(T *obj, HandlerFn fn, void *userData = NULL)
		: m_obj(obj), m_fn(fn), m_userData(userData)
	{
	}
	virtual ~CardEventListener() {}
	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		if (m_killed)
			return -1;
		if (m_obj != NULL && m_fn != NULL)
			(m_obj->*m_fn)(this, type, self, e, m_userData);
		return 0;
	}

	T *m_obj;
	HandlerFn m_fn;
	void *m_userData;
};

/* 16B: ProfileMainPage card list item factory (0x81018b58..0x81019f34, 0x8101a804..0x81020506) */
class MainPageItemFactory : public paf::ui::listview::ItemFactory {
public:
	explicit MainPageItemFactory(Callback1<int32_t> *actionCb);
	virtual ~MainPageItemFactory()
	{
		if (m_actionCb != NULL)
			delete m_actionCb;
	}

	void BindTopHeader(paf::ui::Widget *topGroup);
	void InsertAllCells(paf::ui::ListView *listView);
	void DisposeTopHeader(paf::ui::Widget *topGroup);
	void ClearAllCells(paf::ui::ListView *listView);
	bool Stop();

	virtual paf::ui::ListItem *Create(CreateParam &param);
	virtual void Dispose(DisposeParam &param);

	void OnActionDecide(paf::ui::EventListener *listener, int32_t type,
			    paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnTextResize(paf::ui::EventListener *listener, int32_t type,
			  paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnRequestMsgResize(paf::ui::EventListener *listener, int32_t type,
				paf::ui::Handler *self, paf::ui::Event *e, void *userData);

private:
	/* Segment 7: About Me (0x8101a804..0x8101aa4c) */
	paf::ui::ListItem *CreateAboutMeCard(CreateParam &param);
	void DisposeAboutMeCard(DisposeParam &param);

	/* Segment 8: Languages (0x8101aa4c..0x8101acd4) */
	paf::ui::ListItem *CreateLanguagesCard(CreateParam &param);
	void DisposeLanguagesCard(DisposeParam &param);

	/* Segment 3: Activity (0x8101acd4..0x8101b288) */
	paf::ui::ListItem *CreateActivityCard(CreateParam &param);
	void DisposeActivityCard(DisposeParam &param);

	/* Segment 6: Friends / Played Together (0x8101b288..0x8101b66c) */
	paf::ui::ListItem *CreateFriendsCard(CreateParam &param);
	void DisposeFriendsCard(DisposeParam &param);

	/* Segment 1: Game / Joinable Session (0x8101b66c..0x8101c9f2) */
	void BindJoinableSessionCard(paf::ui::ListItem *item, paf::ui::Widget *container);
	void BindBasicPresenceCard(paf::ui::ListItem *item, paf::ui::Widget *container);
	paf::ui::ListItem *CreateSessionCard(CreateParam &param);
	void DisposeSessionCard(DisposeParam &param);

	/* Segment 2: Party (0x8101c9f2..0x8101d428) */
	paf::ui::ListItem *CreatePartyCard(CreateParam &param);
	void DisposePartyCard(DisposeParam &param);

	/* Segment 5: Near (0x8101d428..0x8101e308) */
	void BindNearEmptyContent(paf::ui::ListItem *item);
	void BindNearMessageContent(paf::ui::ListItem *item, int32_t nearErr, bool isSelf);
	void BindNearStatsContent(paf::ui::ListItem *item, int32_t meetCount, int32_t gameCount);
	paf::ui::ListItem *CreateNearCard(CreateParam &param);
	void DisposeNearCard(DisposeParam &param);

	/* Segment 0: Presence / Friend Request / Blocked (0x8101e308..0x8101f90c) */
	paf::ui::ListItem *CreateFriendRequestCard(CreateParam &param);
	paf::ui::ListItem *CreateAddFriendCard(CreateParam &param);
	paf::ui::ListItem *CreatePendingOrBlockedCard(CreateParam &param);
	paf::ui::ListItem *CreateOnlinePresenceCard(CreateParam &param);
	paf::ui::ListItem *CreatePresenceCard(CreateParam &param);
	void DisposeFriendRequestCard(DisposeParam &param);
	void DisposePresenceCard(DisposeParam &param);

	/* Segment 4: Trophy (0x8101f90c..0x81020506) */
	paf::ui::ListItem *CreateTrophyCard(CreateParam &param);
	void DisposeTrophyCard(DisposeParam &param);

	Callback1<int32_t> *m_actionCb;
	uint32_t m_reserved;
	bool m_stopped;
};
typedef char MainPageItemFactorySize[sizeof(MainPageItemFactory) == 16 ? 1 : -1];

/* ---------------- Friends.db, WebAPI, FLBL & JGA (npp2_data_webapi.cpp) ---------------- */

int MountFriendsDbPath(paf::string &outDbPath);
int GetFriendsDbMountPoint(paf::string &outMount);
int UnmountFriendsDb();

int WebApiSystemInit();
void WebApiSystemTerm();
int ResetWebApiContext();

/* SceFriendLib JSON timestamp, JID & URI escape helpers (0x81056092, 0x810567ba..0x81056ad4) */
uint64_t ParseJsonTimestamp(const JsonTokenValue *val, uint64_t *out);
void FriendLibEscapeJid(paf::string &jidStr);
SceInt32 FriendLibJidToNpId(SceNpId *outNpId, const paf::string &jidStr, bool includeResource);
SceInt32 FriendLibNpIdToJid(paf::string &outJid, const SceNpId *npId, bool includeResource);
SceInt32 FriendLibUriEscape(paf::string &outEscaped, const char *rawText);

typedef void (*JgaEventCallback)(int reqId, SceNpId npId, int eventType,
				 const char *denyReason, void *arg);

int FlblCreateHandle(int webApiCtxId, int32_t *outHandle);
int FlblDestroyHandle(int32_t handle);
int FlblAbortHandle(int32_t handle);
int FlblSendFriendRequest(int32_t handle, const SceNpId *target, const char *msg);
int FlblAcceptFriendRequest(int32_t handle, const SceNpId *target);
int FlblDeleteFriend(int32_t handle, const SceNpId *target);
int FlblBlockUser(int32_t handle, const SceNpId *target);
int FlblUnblockUser(int32_t handle, const SceNpId *target);

int JgaSysInit(JgaEventCallback callback, void *arg);
int JgaSysTerm();
int JgaSysSendRequest(int32_t *outReqId, SceNpId targetNpId);
int JgaSysAbortRequest(int32_t reqId);
int JgaSysPoll();

/* ---------------- ProfileTaskBase & ProfilePageBase (npp2_page_base.cpp) ---------------- */

template <typename Obj, typename Arg = void *>
class AppLaunchMemberCallback : public MemberCallback0<Obj, Arg> {
public:
	typedef typename MemberCallback0<Obj, Arg>::Method Method;
	AppLaunchMemberCallback(Obj *obj, Method method, Arg arg = (Arg)0)
		: MemberCallback0<Obj, Arg>(obj, method, arg) {}
	virtual ~AppLaunchMemberCallback() {}
};

template <typename Obj, typename A1, typename Arg = void *>
class HeaderMemberCallback : public MemberCallback1<Obj, A1, Arg> {
public:
	typedef typename MemberCallback1<Obj, A1, Arg>::Method Method;
	HeaderMemberCallback(Obj *obj, Method method, Arg arg = (Arg)0)
		: MemberCallback1<Obj, A1, Arg>(obj, method, arg) {}
	virtual ~HeaderMemberCallback() {}
};

template <typename Obj, typename A1, typename Arg = void *>
class ModalMemberCallback : public MemberCallback1<Obj, A1, Arg> {
public:
	typedef typename MemberCallback1<Obj, A1, Arg>::Method Method;
	ModalMemberCallback(Obj *obj, Method method, Arg arg = (Arg)0)
		: MemberCallback1<Obj, A1, Arg>(obj, method, arg) {}
	virtual ~ModalMemberCallback() {}
};

template <typename Obj, typename A1, typename Arg = void *>
class PopupMemberCallback : public MemberCallback1<Obj, A1, Arg> {
public:
	typedef typename MemberCallback1<Obj, A1, Arg>::Method Method;
	PopupMemberCallback(Obj *obj, Method method, Arg arg = (Arg)0)
		: MemberCallback1<Obj, A1, Arg>(obj, method, arg) {}
	virtual ~PopupMemberCallback() {}
};

template <typename Obj, typename A1, typename Arg = void *>
class CacheCompatMemberCallback : public MemberCallback1<Obj, A1, Arg> {
public:
	typedef typename MemberCallback1<Obj, A1, Arg>::Method Method;
	CacheCompatMemberCallback(Obj *obj, Method method, Arg arg = (Arg)0)
		: MemberCallback1<Obj, A1, Arg>(obj, method, arg) {}
	virtual ~CacheCompatMemberCallback() {}
};

template <typename Obj, typename A1, typename A2, typename Arg = void *>
class ListRowMemberCallback2 : public MemberCallback2<Obj, A1, A2, Arg> {
public:
	typedef typename MemberCallback2<Obj, A1, A2, Arg>::Method Method;
	ListRowMemberCallback2(Obj *obj, Method method, Arg arg = (Arg)0)
		: MemberCallback2<Obj, A1, A2, Arg>(obj, method, arg) {}
	virtual ~ListRowMemberCallback2() {}
};

template <typename Obj, typename A1, typename A2, typename A3, typename Arg = void *>
class ListRowMemberCallback3 : public MemberCallback3<Obj, A1, A2, A3, Arg> {
public:
	typedef typename MemberCallback3<Obj, A1, A2, A3, Arg>::Method Method;
	ListRowMemberCallback3(Obj *obj, Method method, Arg arg = (Arg)0)
		: MemberCallback3<Obj, A1, A2, A3, Arg>(obj, method, arg) {}
	virtual ~ListRowMemberCallback3() {}
};

extern HistoryListItem g_emptyHistoryItem;
extern MyHistoryListItem g_emptyMyHistoryItem;
extern SessionMemberListItem g_emptySessionMemberItem;

struct ProfileHeaderParam {
	bool showClose;
	bool showBack;
	bool showOption;
	Callback1<int32_t> *callback;
};

/* 0x81001b4a..0x81001da0: ProfileHeader (8 bytes) */
class ProfileHeader {
public:
	ProfileHeader();
	virtual ~ProfileHeader();

	void SetOptionVisible(bool visible);
	void Configure(const ProfileHeaderParam &param);

	Callback1<int32_t> *m_callback;
};

extern ProfileHeader *g_activeHeader;

void CloseAllProfileOverlays();
void ProfileHeaderBarShow(int32_t mode);
void ProfileHeaderBarHide(int32_t mode);
void SetPageTransitionMode(int32_t mode);

/* 16B: base class for flow tasks and pages (vtable 5 slots: D1, D0, Start, Finish, Abort) */
class ProfileTaskBase {
public:
	ProfileTaskBase();
	virtual ~ProfileTaskBase();

	virtual void Start(Callback1<int32_t> *finishCb);
	virtual void Finish();
	virtual void Abort();

	Callback1<int32_t> *m_finishCb;
	int32_t m_result;
	bool m_closing;
};
typedef char ProfileTaskBaseSize[sizeof(ProfileTaskBase) == 16 ? 1 : -1];

/* 48B: base class for the 8 profile UI pages (vtable 12 slots) */
class ProfilePageBase : public ProfileTaskBase {
public:
	explicit ProfilePageBase(const paf::IDParam &pageId);
	virtual ~ProfilePageBase();

	virtual void Start(Callback1<int32_t> *finishCb);
	virtual void Finish();
	virtual void Abort();
	virtual void EnterPage();
	virtual void ExitPage(int32_t result);
	virtual void OnOpen() = 0;
	virtual void OnExitFinished();
	virtual void UpdateTransitionModeOnExit();
	virtual void OnHeaderButton(int32_t buttonId, void *userArg);
	virtual void OnClockChanged();

	void PlayEnterTransition();
	void PlayExitTransition();
	void OnExitTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
	void OnCancelImagesDone(void *arg);
	void OnAppLaunchDone(void *arg);

	paf::IDParam m_pageId;
	paf::ui::Widget *m_page;
	paf::ui::Widget *m_topGroup;
	paf::ui::Widget *m_bodyGroup;
	paf::ui::Widget *m_bottomGroup;
};
typedef char ProfilePageBaseSize[sizeof(ProfilePageBase) == 48 ? 1 : -1];

/* ---------------- Contacts PA & Contacts Near sub-plugins ---------------- */

SceInt32 NpUtilInitInternal(SceUInt32 mode, void *(*allocFn)(SceSize), void (*freeFn)(void *),
			    SceSize poolSize, void *poolMem);
SceInt32 NpUtilInit(void *(*allocFn)(SceSize), void (*freeFn)(void *));
SceInt32 NpUtilTerm();
void ContactsPaSetParam(paf::Plugin::InitParam2 *param);
void ContactsPaInit(paf::Plugin *plugin);
void ContactsPaStart(paf::Plugin *plugin);
void ContactsPaStop(paf::Plugin *plugin);
void ContactsPaExit(paf::Plugin *plugin);

void ContactsNearSetParam(paf::Plugin::InitParam2 *param);
void ContactsNearInit(paf::Plugin *plugin);
void ContactsNearStart(paf::Plugin *plugin);
void ContactsNearStop(paf::Plugin *plugin);
void ContactsNearExit(paf::Plugin *plugin);

/* 20B: FriendsImageCacheManager (0x8102b128..0x8102b3e8) */
class FriendsImageCacheManager {
public:
	FriendsImageCacheManager(paf::memory::HeapAllocator *instantHeap,
				 paf::memory::HeapAllocator *longlifeHeap,
				 paf::memory::HeapAllocator *instanceHeap,
				 paf::graph::SurfacePool *pool);
	~FriendsImageCacheManager();

	static SceInt32 Initialize(paf::memory::HeapAllocator *instantHeap,
				   paf::memory::HeapAllocator *longlifeHeap,
				   paf::memory::HeapAllocator *instanceHeap,
				   paf::graph::SurfacePool *pool);
	static SceInt32 Terminate();
	static paf::cache::CacheManager *GetCacheManager();
	static void OnJobFinish(int32_t result, const paf::string &path, void *userdata);

	paf::cache::CacheManager *m_cacheManager;
	paf::memory::HeapAllocator *m_instantHeap;
	paf::memory::HeapAllocator *m_longlifeHeap;
	paf::memory::HeapAllocator *m_instanceHeap;
	paf::graph::SurfacePool *m_surfacePool;
};
typedef char FriendsImageCacheManagerSize[sizeof(FriendsImageCacheManager) == 20 ? 1 : -1];

} /* namespace npp2 */

PAF_VECTOR_NOINLINE_PUSH_BACK(npp2::HistoryListItem, paf::allocator<npp2::HistoryListItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(npp2::MyHistoryListItem, paf::allocator<npp2::MyHistoryListItem>)
PAF_VECTOR_NOINLINE_PUSH_BACK(npp2::ProfileSessionMemberBasic, paf::allocator<npp2::ProfileSessionMemberBasic>)
PAF_VECTOR_NOINLINE_PUSH_BACK(npp2::SessionMemberListItem, paf::allocator<npp2::SessionMemberListItem>)

#endif /* VSH_CDLG_NPPROFILE2_COMMON_H */
