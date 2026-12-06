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
#include <sysmodule/sysmodule.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <common/job_slots.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <memory/heap_allocator.h>
#include <plugin.h>
#include <system/system.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/environment.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_dialog.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane_button.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

#include "common_gui_dialog/common_gui_dialog.h"
#include "friend_select/friend_select_internal.h"
#include "np/activity/np_activity.h"
#include "np/np_utility/np_utility.h"
#include "np_common/np_common.h"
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

int SceNearProfile_4172E56B(void);
int SceNearProfile_D595DAE0(void);
int SceNearProfile_58780C39(int ctx);
int SceNearProfile_BE9CBDC3(int ctx, int flags);
int SceNearProfile_198A0293(int ctx, const SceNpId *npId, void *outProfile);
int SceNearProfile_5528D78C(int ctx, const SceNpId *npId, void *outGames);
int SceNearProfile_6CAE5051(int ctx, const SceNpId *npId, void *outMatching);
int SceNearProfile_773510AF(int ctx, const SceNpId *npId, void *outStats);

int SceShellUtil_BB54D049(int type, int flags, int reserved);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *outVal);
int sceRegMgrGetKeyStr(const char *category, const char *name, char *buf, SceSize size, int flags);
int sceRegMgrIsBlueScreen(void);

int sceAppMgrAppDataMount(int id, char *mountPoint);
int sceAppMgrLaunchAppByUri(int flags, const char *uri);
int sceAppMgrUmount(const char *mountPoint);

int sceMd5Digest(const void *plain, SceSize len, SceUInt8 digest[16]);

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
	kErrSessionLocked           = (int)0x81000007,
	kErrWebApiAuthBadRequest    = (int)0x82200400,
	kErrWebApiAuthUnauthorized  = (int)0x82200401,
	kErrWebApiFriendListPrivate = (int)0x8220220C,
	kErrWebApiSessionMemberMiss = (int)0x8220400D,
	kErrWebApiTokenExpired      = (int)0x82204101
};

/* ---------------- Exact Sony Core Structs (M2A) ---------------- */

/* 16B: session member entry inside ProfileSessionBase::m_members */
struct ProfileSessionMemberBasic {
	ProfileSessionMemberBasic() : m_onlineId(), m_platform(3) {}

	paf::string m_onlineId;
	int32_t m_platform;
};
typedef char ProfileSessionMemberBasicSize[sizeof(ProfileSessionMemberBasic) == 16 ? 1 : -1];

/* 80B (align 8): base session info (0x8100d1d0..0x8100d396) */
class ProfileSessionBase {
public:
	ProfileSessionBase();
	virtual ~ProfileSessionBase();

	void Reset();

	paf::string m_sessionId;
	paf::string m_sessionName;
	uint64_t m_createTimestamp;
	paf::vector<int32_t> m_availablePlatforms;
	int32_t m_maxUser;
	paf::vector<ProfileSessionMemberBasic> m_members;
};
typedef char ProfileSessionBaseSize[sizeof(ProfileSessionBase) == 80 ? 1 : -1];

/* 152B (align 8): extended joinable session info (0x81019f34..0x8101a2d4) */
class ProfileSessionInfo : public ProfileSessionBase {
public:
	ProfileSessionInfo();
	virtual ~ProfileSessionInfo();

	void Reset();

	paf::string m_npTitleId;
	paf::string m_altTitleIds;
	paf::string m_titleName;
	int32_t m_platform;
	paf::string m_imageUrl;
	paf::intrusive_ptr<paf::graph::Surface> m_image;
	paf::list<paf::string> m_extraTitles;
	bool m_lockFlag;
};
typedef char ProfileSessionInfoSize[sizeof(ProfileSessionInfo) == 152 ? 1 : -1];

/* 24B (list node = 32B): presence session entry inside ProfileTargetInfo::m_presenceItems */
struct ProfilePresenceItem {
	ProfilePresenceItem() : m_type(0), m_platform(3), m_sessionId(), m_flags(0) {}

	int32_t m_type;
	int32_t m_platform;
	paf::string m_sessionId;
	int32_t m_flags;
};
typedef char ProfilePresenceItemSize[sizeof(ProfilePresenceItem) == 24 ? 1 : -1];

/* 544B (align 8): active target user profile (0x8100c530..0x8100ccae) */
class ProfileTargetInfo : public FriendUserProfile {
public:
	ProfileTargetInfo();
	virtual ~ProfileTargetInfo();
	virtual void Reset();

	void SetNpId(const SceNpId *npId);
	void AssignFromFriendProfile(const FriendUserProfile *user);

	paf::string m_aboutMe;
	paf::list<int32_t> m_languagesUsed;
	int32_t m_trophyProgress;
	int32_t m_trophyPlatinum;
	int32_t m_trophyGold;
	int32_t m_trophySilver;
	int32_t m_trophyBronze;
	int32_t m_trophyTotal;
	paf::string m_gameStatus;
	paf::string m_npTitleId;
	int32_t m_friendCount;
	int32_t m_activityCount;
	int32_t m_historyCount;
	int32_t m_presenceFlags;
	paf::string m_presenceCommId;
	paf::string m_presenceTitleId;
	paf::string m_presenceTitleName;
	paf::string m_presenceData;
	paf::string m_presenceStatus;
	paf::string m_presenceExtra;
	paf::string m_requestMessage;
	paf::list<ProfilePresenceItem> m_presenceItems;
	ProfileSessionBase m_primarySession;
	ProfileSessionInfo m_joinableSession;
	int32_t m_sessionFlags;
	int32_t m_nearFlags;
	int32_t m_activityPrivacy;
	int32_t m_activityOption;
	int32_t m_extraFlagsA;
	int32_t m_extraFlagsB;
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

/* ---------------- Legacy M1 Structs (kept for npp2_data_webapi / contacts_pa / contacts_near) ---------------- */

/* Target profile relation state */
enum ProfileRelation {
	kRelationNone = 0,
	kRelationSelf = 1,
	kRelationFriend = 2,
	kRelationRequestSent = 3,
	kRelationRequestReceived = 4,
	kRelationBlocked = 5
};

/* Target user profile data populated by WebAPI and local cache */
struct ProfileData {
	SceNpId npId;
	char onlineId[20];
	ProfileRelation relation;
	bool isPlus;
	bool hasRequestMessage;
	bool isOnline;
	bool isStandby;
	bool isJoinable;
	int trophyLevel;
	int trophyProgress;
	int trophyPlatinum;
	int trophyGold;
	int trophySilver;
	int trophyBronze;
	int friendCount;
	int activityPrivacyLevel;
	SceUInt32 panelBgColor;
	paf::string avatarUrl;
	paf::string panelUrl;
	paf::string aboutMe;
	paf::string languagesUsed;
	paf::string requestMessage;
	paf::string presenceTitle;
	paf::string presencePlatform;
	paf::string presenceStatus;
	paf::string presenceCommId;
	paf::string presenceTitleId;
	paf::string presenceContent;
	paf::string sessionId;
	paf::string sessionName;
	paf::string sessionPlatform;
	paf::string sessionNpTitleType;
	paf::string sessionTitleId;
	paf::string sessionAltTitleIds;
	paf::string sessionTitleName;
	paf::intrusive_ptr<paf::graph::Surface> sessionImage;
	SceUInt64 sessionCreateTimestamp;
	int sessionMaxUser;
	int sessionMemberCount;
	bool sessionLockFlag;
	paf::vector<paf::string> sessionMembers;
	paf::vector<paf::string> sessionAvailablePlatforms;

	ProfileData()
		: relation(kRelationNone),
		  isPlus(false),
		  hasRequestMessage(false),
		  isOnline(false),
		  isStandby(false),
		  isJoinable(false),
		  trophyLevel(0),
		  trophyProgress(0),
		  trophyPlatinum(0),
		  trophyGold(0),
		  trophySilver(0),
		  trophyBronze(0),
		  friendCount(0),
		  activityPrivacyLevel(0),
		  panelBgColor(0xFF989898u),
		  sessionCreateTimestamp(0),
		  sessionMaxUser(0),
		  sessionMemberCount(0),
		  sessionLockFlag(false)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
		sce_paf_memset(onlineId, 0, sizeof(onlineId));
	}
};

/* History / played game entry */
struct PlayedGameEntry {
	paf::string titleId;
	paf::string titleName;
	paf::string iconUrl;
	paf::string platform;
	int earnedPlatinum;
	int earnedGold;
	int earnedSilver;
	int earnedBronze;
	int progress;
	bool isShared;

	PlayedGameEntry()
		: earnedPlatinum(0),
		  earnedGold(0),
		  earnedSilver(0),
		  earnedBronze(0),
		  progress(0),
		  isShared(false)
	{
	}
};

/* Session member list item */
struct SessionMemberEntry {
	SceNpId npId;
	paf::string onlineId;
	paf::string avatarUrl;
	paf::string panelUrl;
	SceUInt32 panelBgColor;
	bool isPlus;
	ProfileRelation relation;

	SessionMemberEntry()
		: panelBgColor(0xFF989898u),
		  isPlus(false),
		  relation(kRelationNone)
	{
		sce_paf_memset(&npId, 0, sizeof(npId));
	}
};

/* Near profile plugin launch argument (0x81007548 / 0x81025f22) */
struct ContactsNearLaunchArg {
	SceInt32 status;
	SceNpId npId;
	char pluginName[24];
	char viewName[16];
	char dataTag[32];
	SceSize dataTagLen;
};

/* Near profile plugin interface (registered as Plugin interface 1) */
struct ContactsNearInterface {
	int (*openView)(const ContactsNearLaunchArg *arg);
	int (*closeView)(const char *viewName, int flags);
};

/* Contacts PA plugin interface (registered as Plugin interface 1) */
struct ContactsPaInterface {
	int (*openActivityList)(const SceNpId *npId, const char *listName, int flags);
	int (*closeActivityList)(const char *listName, int flags);
};

/* Profile dialog flow states (12-state machine in friend_profile_plugin) */
enum ProfileFlowState {
	kFlowStateInit = 0,
	kFlowStateLoadProfile = 1,
	kFlowStateProfileMain = 2,
	kFlowStateHistory = 3,
	kFlowStateMyHistory = 4,
	kFlowStateSessionDetail = 5,
	kFlowStateSessionMembers = 6,
	kFlowStateContactsPa = 7,
	kFlowStateContactsNear = 8,
	kFlowStateFriendOp = 9,
	kFlowStateAppLaunch = 10,
	kFlowStateClose = 11
};

/* Friend operation types */
enum FriendOpKind {
	kFriendOpSendRequest = 0,
	kFriendOpAcceptRequest = 1,
	kFriendOpCancelRequest = 2,
	kFriendOpDeleteFriend = 3,
	kFriendOpBlockUser = 4,
	kFriendOpUnblockUser = 5
};

/* App launch kinds (0x8100e5e8..0x8100f0b6) */
enum AppLaunchKind {
	kAppLaunchMessage = 0,
	kAppLaunchTrophyCompare = 1,
	kAppLaunchParty = 2,
	kAppLaunchNearPlayerProfile = 3,
	kAppLaunchSettingsProfile = 4,
	kAppLaunchSettingsPanel = 5,
	kAppLaunchJoinablePresence = 6,
	kAppLaunchSessionInvitation = 7
};

/* ---------------- Cross-TU M2A APIs (npprofile2_dialog_plugin.cpp) ---------------- */

extern paf::Plugin *g_friendProfilePlugin;
extern ProfileData *g_activeProfileData;
inline paf::Plugin *GetFriendProfilePlugin()
{
	return g_friendProfilePlugin;
}
SceUInt32 GetProfileBgColor();
bool IsProfileNormalMode();
bool IsProfileAppMode();
bool IsProfileHandheldModel();
const wchar_t *GetProfileString(SceUInt32 hash);
paf::intrusive_ptr<paf::graph::Surface> GetProfileTexture(SceUInt32 hash);
paf::ui::Widget *OpenProfilePage(const paf::IDParam &pageId, SceInt32 priorityOffset);
void CloseProfilePage(const paf::IDParam &pageId);

/* Sysmodule & ProfileSys allocator/pool/queue helpers (0x81010f98..0x8101114c, 0x8106b300..0x8106b328) */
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

/* ProfileTargetStack singleton accessors */
ProfileTargetStack *GetProfileTargetStack();

/* Legacy M1 accessors (still called by npp2_data_webapi.cpp / contacts_pa / contacts_near) */
ProfileData *GetActiveProfileData();
const SceNpId *GetSelfNpId();
void RequestFlowTransition(ProfileFlowState nextState, SceInt32 resultCode);
void NotifyProfileExit(SceInt32 exitCode);

/* ---------------- M2A Background, Modal/Error Dialogs & Activity Env (npp2_profile_ui.cpp) ---------------- */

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

/* SceFriendLib time text helper (0x81058796) & ActivityNet privacy */
void FriendLibSetTimeText(paf::ui::Widget *widget, const SceDateTime *dt);
int CheckActivityNetPrivacy(const char *onlineId, int *outLevel);
int SetActivityNetPrivacy(int level);

/* ---------------- Friends.db, WebAPI, FLBL & JGA (npp2_data_webapi.cpp) ---------------- */

int MountFriendsDbPath(paf::string &outDbPath);
int GetFriendsDbMountPoint(paf::string &outMount);
int UnmountFriendsDb();

int WebApiSystemInit();
void WebApiSystemTerm();
int WebApiFetchProfile(const char *onlineId, ProfileData *outProfile);
int WebApiFetchSessionDetail(const char *sessionId, const char *npLang, int mode,
			     ProfileData *outProfile);
int ResetWebApiContext();

/* SceFriendLib JID & URI escape helpers (0x810568da..0x81056ad4) */
SceInt32 FriendLibJidToNpId(SceNpId *outNpId, const paf::string &jidStr, bool includeResource);
SceInt32 FriendLibNpIdToJid(paf::string &outJid, const SceNpId *npId, bool includeResource);
SceInt32 FriendLibUriEscape(paf::string &outEscaped, const char *rawText);

int FetchPlayedGamesHistory(const SceNpId *npId, bool isSelf,
			    paf::vector<PlayedGameEntry> *outGames);
int FetchSessionMemberProfiles(const ProfileData *profile,
			       paf::vector<SessionMemberEntry> *outMembers);
int ExecuteFriendOp(FriendOpKind opKind, const char *targetOnlineId, const char *requestMessage);
int LaunchProfileApp(AppLaunchKind kind, const ProfileData *profile);

int FlblWrapperInitialize(int webApiCtxId);
int FlblWrapperTerminate();
int FlblWrapperSendFriendOp(const char *targetOnlineId, int method, const char *requestMessage);
int FlblWrapperSendBlockOp(const char *targetOnlineId, int method);
int FlblBuildRequestMessageJson(const char *requestMessage, paf::string &outJson);
int JgaReqInitialize(void (*callback)(int reqId, const SceNpId *npId, int eventType,
				      const void *data, void *arg), void *arg);
int JgaReqTerminate();
int JgaReqSendJoinRequest(const SceNpId *targetNpId, int *outReqId);
int JgaReqPollTimeout();
int JgaReqHandleIncomingPacket(const void *packet, SceSize size);

/* ---------------- Contacts PA & Contacts Near sub-plugins ---------------- */

SceInt32 NpUtilInitInternal(SceUInt32 mode, void *(*allocFn)(SceSize), void (*freeFn)(void *),
			    SceSize poolSize, void *poolMem);
SceInt32 NpUtilInit(void *(*allocFn)(SceSize), void (*freeFn)(void *));
SceInt32 NpUtilTerm();
void LoadContactsPaPlugin(const SceNpId *targetNpId, void (*onFinished)(SceInt32, void *),
			  void *userArg);
void AbortContactsPaPlugin();
void ContactsPaSetParam(paf::Plugin::InitParam2 *param);
void ContactsPaInit(paf::Plugin *plugin);
void ContactsPaStart(paf::Plugin *plugin);
void ContactsPaStop(paf::Plugin *plugin);
void ContactsPaExit(paf::Plugin *plugin);

void LoadContactsNearPlugin(const SceNpId *targetNpId, void (*onFinished)(SceInt32, void *),
			    void *userArg);
void AbortContactsNearPlugin();
void ContactsNearSetParam(paf::Plugin::InitParam2 *param);
void ContactsNearInit(paf::Plugin *plugin);
void ContactsNearStart(paf::Plugin *plugin);
void ContactsNearStop(paf::Plugin *plugin);
void ContactsNearExit(paf::Plugin *plugin);

class FriendsImageCacheManager {
public:
	FriendsImageCacheManager();
	~FriendsImageCacheManager();

	SceInt32 Initialize(paf::graph::SurfacePool *pool, const char *cacheRoot);
	SceInt32 Terminate();
	SceInt32 BuildCachePath(const char *url, paf::string &outPath);
	void ClearMemoryCache();
	void *GetCacheManager() const { return m_cacheManager; }
	paf::graph::SurfacePool *GetSurfacePool() const { return m_pool; }

private:
	paf::thread::RMutex m_lock;
	paf::graph::SurfacePool *m_pool;
	paf::string m_cacheDir;
	void *m_cacheManager;
	bool m_initialized;
};

FriendsImageCacheManager *GetFriendsImageCache();

} /* namespace npp2 */

#endif /* VSH_CDLG_NPPROFILE2_COMMON_H */
