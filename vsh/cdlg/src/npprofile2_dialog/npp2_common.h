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
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <common/job_slots.h>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include <plugin.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane_button.h>
#include <widget/w_scene.h>

#include "common_gui_dialog/common_gui_dialog.h"
#include "np/activity/np_activity.h"
#include "np/np_utility/np_utility.h"
#include "np_common/np_common.h"
#include "npprofile2_dialog_plugin.h"

/* External Sony library C/C++ imports used by libcdlg_npprofile2 */
extern "C" {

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

int sceSysmoduleLoadModuleInternal(SceUInt32 id);
int sceSysmoduleUnloadModuleInternal(SceUInt32 id);

} /* extern "C" */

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

/* Cross-TU plugin & flow globals (defined in npprofile2_dialog_plugin.cpp) */
paf::Plugin *GetFriendProfilePlugin();
ProfileData *GetActiveProfileData();
const SceNpId *GetSelfNpId();
SceUInt32 GetProfileBgColor();
const wchar_t *GetProfileString(SceUInt32 hash);
paf::intrusive_ptr<paf::graph::Surface> GetProfileTexture(SceUInt32 hash);
paf::ui::Widget *OpenProfilePage(const paf::IDParam &pageId, SceInt32 priorityOffset);
void CloseProfilePage(const paf::IDParam &pageId);
void RequestFlowTransition(ProfileFlowState nextState, SceInt32 resultCode);
void NotifyProfileExit(SceInt32 exitCode);

/* Friends.db cache, history/session lists, app launch, WebAPI, FLBL & JGA (npp2_data_webapi.cpp) */
int MountFriendsDbPath(paf::string &outDbPath);
int GetFriendsDbMountPoint(paf::string &outMount);
int UnmountFriendsDb();

int WebApiSystemInit();
void WebApiSystemTerm();
int WebApiFetchProfile(const char *onlineId, ProfileData *outProfile);
int WebApiFetchSessionDetail(const char *sessionId, const char *npLang, int mode,
			     ProfileData *outProfile);
int ResetWebApiContext();

/* SceFriendLib JID, URI escape, and time text helpers (0x810568da..0x81056ad4, 0x81058796) */
SceInt32 FriendLibJidToNpId(SceNpId *outNpId, const paf::string &jidStr, bool includeResource);
SceInt32 FriendLibNpIdToJid(paf::string &outJid, const SceNpId *npId, bool includeResource);
SceInt32 FriendLibUriEscape(paf::string &outEscaped, const char *rawText);
void FriendLibSetTimeText(paf::ui::Widget *widget, const SceDateTime *dt);

int FetchPlayedGamesHistory(const SceNpId *npId, bool isSelf,
			    paf::vector<PlayedGameEntry> *outGames);
int FetchSessionMemberProfiles(const ProfileData *profile,
			       paf::vector<SessionMemberEntry> *outMembers);
int ExecuteFriendOp(FriendOpKind opKind, const char *targetOnlineId, const char *requestMessage);
int LaunchProfileApp(AppLaunchKind kind, const ProfileData *profile);

/* SceNpFLBLWebApiWrapper & JGA request helpers (npp2_data_webapi.cpp) */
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

/* Profile UI pages, CommonGuiDialog wrappers, ActivityNet (npp2_profile_ui.cpp) */
void InitProfileUiState(paf::Plugin *plugin);
void TermProfileUiState();
void UpdateProfileBackground(SceUInt32 bgColor);
int ShowProfileListDialog(paf::Plugin *plugin, CommonGuiDialogHandler *handler);
int ShowProfileConfirmDialog(paf::Plugin *plugin, const paf::wstring &message,
			     CommonGuiDialogHandler *handler, bool withWarningIcon);
int ShowProfileErrorDialog(paf::Plugin *plugin, SceInt32 errorCode,
			   CommonGuiDialogHandler *handler);
int ShowProfileInfoDialog(paf::Plugin *plugin, const paf::wstring &message,
			  CommonGuiDialogHandler *handler);
void CloseActiveProfileDialog();
int CheckActivityNetPrivacy(const char *onlineId, int *outLevel);
int SetActivityNetPrivacy(int level);
void BuildProfileMainPage(paf::Plugin *plugin, paf::ui::Widget *page, const ProfileData *profile);
void BuildProfileHistoryPage(paf::Plugin *plugin, paf::ui::Widget *page,
			     const paf::vector<PlayedGameEntry> &games, bool isSelf);
void BuildProfileSessionPage(paf::Plugin *plugin, paf::ui::Widget *page,
			     const ProfileData *profile,
			     const paf::vector<SessionMemberEntry> &members);
void BuildProfileActionMenu(paf::Plugin *plugin, paf::ui::Widget *anchor,
			    const ProfileData *profile);

/* Contacts PA sub-plugin & SceNpUtility init/term (npp2_contacts_pa.cpp) */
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

/* Contacts Near sub-plugin & FriendsImageCacheManager (npp2_contacts_near.cpp) */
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
