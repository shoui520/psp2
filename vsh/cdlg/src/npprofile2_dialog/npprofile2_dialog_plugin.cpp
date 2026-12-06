/*
 * SceNpProfile2DialogPlugin (vs0:sys/external/libcdlg_npprofile2.suprx):
 * module entry points, launcher plugin (InitLauncherPlugin / LoadMainPlugin /
 * OnFinishMainPlugin / OnUpdate / CommonDialogMain work bridge), and the
 * friend_profile_plugin 12-state flow host (0x81000000..0x81002fe0).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <libssl.h>
#include <common_dialog.h>
#include <std/string>
#include <plugin.h>
#include <module/module.h>
#include <common/main_thread_call_list.h>
#include <framework.h>
#include <thread/thread.h>
#include <widget/w_scene.h>
#include <widget/w_button.h>

#include "npp2_common.h"
#include "../../../../sys/internal/usermode/src/friend_select/friend_select_internal.h"

extern "C" {
#include "../../../paf/src/std/stdc++/atexit.h"
}

using namespace paf;

extern "C" void *__dso_handle;
void *__dso_handle;

extern "C" void (*__start__Zpreinit_array[])(void);
extern "C" void (*__stop__Zpreinit_array[])(void);
extern "C" void (*__start__Zinit_array[])(void);
extern "C" void (*__stop__Zinit_array[])(void);

namespace npp2 {

namespace {

/* RCO hashes used by friend_profile_plugin flow and header (0x81000000..0x81002fe0) */
enum {
	kRcoPageHeader            = 0x8E7551ECu,
	kRcoPageProfileMain       = 0x9573096Eu,
	kRcoPageProfileContent    = 0x118A9989u,
	kRcoPageHistory           = 0x14EB14ECu,
	kRcoPageMyHistory         = 0x28BE1C5Cu,
	kRcoPageSessionDetail     = 0x416526B2u,
	kRcoPageSessionMembers    = 0x514BC8E5u,
	kRcoBtnHeaderBack         = 0x61BB8D29u,
	kRcoBtnHeaderOption       = 0x632B6733u,
	kRcoBtnHeaderUpdate       = 0x83163A26u,
	kRcoBtnTabProfile         = 0x965B8EA1u,
	kRcoBtnTabGames           = 0x9C3BB49Fu,
	kRcoBtnTabActivities      = 0xA809C2B2u,
	kRcoBtnTabNear            = 0xB3AF1549u,
	kRcoTexDefaultAvatar      = 0xAA3E58D1u,
	kRcoHeaderTitleText       = 0xC8E58A1Fu,
	kRcoHeaderSubText         = 0xDA38860Cu,
	kRcoDefaultPanelColor     = 0xFF989898u,
	kDialogExitCancel         = -1,
	kDialogExitAbort          = -2,
	kMainPluginPriority       = 70,
	kHttpMinFreePool          = 0x18000u,
	kSslMinFreePool           = 0x20000u
};

/* Active state for the launcher and friend_profile_plugin flow */
static Plugin *s_launcherPlugin = NULL;
static bool s_poolReady = false;
static bool s_profilePluginLoaded = false;

static Plugin *s_friendProfilePlugin = NULL;
static SceUInt32 s_bgColor = FRIEND_SELECT_DEFAULT_BG_COLOR;
static SceInt32 s_launchMode = 0;
static SceNpId s_targetNpId;
static SceNpId s_selfNpId;
static bool s_hasSelfNpId = false;
static ProfileData s_activeProfile;
static paf::vector<PlayedGameEntry> s_playedGames;
static paf::vector<SessionMemberEntry> s_sessionMembers;
static ProfileFlowState s_currentFlowState = kFlowStateInit;
static bool s_flowRunning = false;
static bool s_flowAborted = false;
static SceInt32 s_exitCode = 0;
static paf::ui::Widget *s_headerPage = NULL;
static paf::ui::Widget *s_activeContentPage = NULL;

static void npProfile2PluginSetParam(Plugin::InitParam2 *param);
static void npProfile2PluginInit(Plugin *plugin);
static void npProfile2PluginStart(Plugin *plugin);
static void npProfile2PluginStop(Plugin *plugin);
static void npProfile2PluginExit(Plugin *plugin);

static Plugin::ModuleInterface s_moduleInterface = {
	npProfile2PluginSetParam,
	npProfile2PluginInit,
	npProfile2PluginStart,
	npProfile2PluginStop,
	npProfile2PluginExit
};

/* 0x81000568: Lock CommonDialogMain work memory for NPProfile2 */
__attribute__((noinline))
static SceInt32 LockWorkMemory(CommonDialogNpProfileParam **outWork, const char *apiName)
{
	if (outWork == NULL)
		return kErrDialogLockFail;

	*outWork = NULL;
	SceInt32 ret = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_NPPROFILE2);
	if (ret != SCE_OK)
		return kErrDialogLockFail;

	CommonDialogNpProfileParam *work = static_cast<CommonDialogNpProfileParam *>(
		SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_NPPROFILE2));
	if (work == NULL) {
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NPPROFILE2);
		return kErrDialogLockFail;
	}

	if (apiName != NULL) {
		sce_paf_strncpy(work->apiName, apiName, sizeof(work->apiName));
		work->apiName[sizeof(work->apiName) - 1] = '\0';
	}
	*outWork = work;
	return SCE_OK;
}

/* 0x810005b4: Unlock CommonDialogMain work memory */
__attribute__((noinline))
static SceInt32 UnlockWorkMemory(CommonDialogNpProfileParam *work, const char *apiName)
{
	if (work == NULL)
		return kErrDialogUnlockFail;

	if (apiName == NULL ||
	    sce_paf_strncmp(work->apiName, apiName, sizeof(work->apiName)) == 0) {
		sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
		SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NPPROFILE2);
		return SCE_OK;
	}
	return kErrDialogUnlockFail;
}

/* 0x81000518: Main-thread abort poll */
static void OnUpdate(void *userData)
{
	(void)userData;
	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "OnUpdate") < 0)
		return;

	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_NPPROFILE2)) {
		work->result.result = SCE_COMMON_DIALOG_RESULT_ABORTED;
		common::MainThreadCallList::Unregister(OnUpdate, NULL);
		Plugin *mainPlg = Plugin::Find("friend_profile_plugin");
		if (mainPlg != NULL)
			Plugin::UnloadAsync(mainPlg, NULL, Plugin::LoadUnloadOption_None);
		s_flowAborted = true;
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NPPROFILE2);
	}
	UnlockWorkMemory(work, "OnUpdate");
}

/* 0x81000446: Finish callback when friend_profile_plugin completes */
static void OnFinishMainPlugin(SceInt32 exitCode)
{
	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "OnFinishMainPlugin") >= 0) {
		if (exitCode == kDialogExitAbort)
			work->result.result = kErrDialogAborted;
		else if (exitCode < 0)
			work->result.result = kErrDialogCanceled;
		else
			work->result.result = SCE_COMMON_DIALOG_RESULT_OK;
		UnlockWorkMemory(work, "OnFinishMainPlugin");
	}

	common::MainThreadCallList::Unregister(OnUpdate, NULL);
	Plugin *mainPlg = Plugin::Find("friend_profile_plugin");
	if (mainPlg != NULL)
		Plugin::UnloadAsync(mainPlg, NULL, Plugin::LoadUnloadOption_None);
	s_profilePluginLoaded = false;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NPPROFILE2);
}

/* Helper event listener forwarding widget click callbacks to the flow host */
class ProfileButtonListener : public paf::ui::EventListener {
public:
	typedef void (*CallbackFn)(paf::ui::Widget *widget, SceInt32 tag);

	ProfileButtonListener(CallbackFn fn, SceInt32 tag)
		: m_fn(fn),
		  m_tag(tag)
	{
	}

	virtual ~ProfileButtonListener()
	{
	}

	virtual int32_t Do(SceInt32 type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)e;
		if (m_fn != NULL)
			m_fn(static_cast<paf::ui::Widget *>(self), m_tag);
		return 0;
	}

private:
	CallbackFn m_fn;
	SceInt32 m_tag;
};

/* Error dialog dismiss handler returning to close or main profile page */
class FlowErrorDialogHandler : public CommonGuiDialogHandler {
public:
	explicit FlowErrorDialogHandler(bool closeAfter)
		: m_closeAfter(closeAfter)
	{
	}

	virtual ~FlowErrorDialogHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_closeAfter)
			RequestFlowTransition(kFlowStateClose, kDialogExitCancel);
	}

private:
	bool m_closeAfter;
};

/* Callback when Contacts PA or Contacts Near sub-plugin finishes */
static void OnSubPluginFinished(SceInt32 resultCode, void *userArg)
{
	(void)userArg;
	if (s_flowAborted || resultCode == kDialogExitAbort) {
		RequestFlowTransition(kFlowStateClose, kDialogExitAbort);
		return;
	}
	RequestFlowTransition(kFlowStateProfileMain, SCE_OK);
}

/* Header and tab click dispatch (0x8100127c..0x81001da0) */
static void OnHeaderButtonClicked(paf::ui::Widget *widget, SceInt32 tag)
{
	switch (tag) {
	case 0: /* Back / Close */
		if (s_currentFlowState == kFlowStateProfileMain ||
		    s_currentFlowState == kFlowStateInit) {
			RequestFlowTransition(kFlowStateClose, SCE_OK);
		} else {
			RequestFlowTransition(kFlowStateProfileMain, SCE_OK);
		}
		break;
	case 1: /* Option popup menu (Report / Block / Remove / Privacy) */
		BuildProfileActionMenu(s_friendProfilePlugin, widget, &s_activeProfile);
		break;
	case 2: /* Refresh profile */
		RequestFlowTransition(kFlowStateLoadProfile, SCE_OK);
		break;
	case 3: /* Profile tab */
		RequestFlowTransition(kFlowStateProfileMain, SCE_OK);
		break;
	case 4: /* Played Games / History tab */
		if (s_activeProfile.relation == kRelationSelf)
			RequestFlowTransition(kFlowStateMyHistory, SCE_OK);
		else
			RequestFlowTransition(kFlowStateHistory, SCE_OK);
		break;
	case 5: /* Activities (contacts_pa_plugin) tab */
		RequestFlowTransition(kFlowStateContactsPa, SCE_OK);
		break;
	case 6: /* Near (contacts_near_plugin) tab */
		RequestFlowTransition(kFlowStateContactsNear, SCE_OK);
		break;
	default:
		break;
	}
}

static void AttachButtonCallback(paf::ui::Widget *root, SceUInt32 widgetHash, SceInt32 tag)
{
	if (root == NULL)
		return;
	paf::IDParam id(widgetHash);
	paf::ui::Widget *btn = root->FindChild(id, 0);
	if (btn == NULL)
		return;
	ProfileButtonListener *listener = new ProfileButtonListener(OnHeaderButtonClicked, tag);
	btn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE, listener, NULL);
}

/* 0x8100127c: Open shared header page and bind navigation buttons */
static void SetupProfileHeader(Plugin *plugin)
{
	if (plugin == NULL)
		return;
	paf::IDParam headerId(kRcoPageHeader);
	s_headerPage = OpenProfilePage(headerId, 2);
	if (s_headerPage == NULL)
		return;

	AttachButtonCallback(s_headerPage, kRcoBtnHeaderBack, 0);
	AttachButtonCallback(s_headerPage, kRcoBtnHeaderOption, 1);
	AttachButtonCallback(s_headerPage, kRcoBtnHeaderUpdate, 2);
	AttachButtonCallback(s_headerPage, kRcoBtnTabProfile, 3);
	AttachButtonCallback(s_headerPage, kRcoBtnTabGames, 4);
	AttachButtonCallback(s_headerPage, kRcoBtnTabActivities, 5);
	AttachButtonCallback(s_headerPage, kRcoBtnTabNear, 6);

	paf::IDParam titleId(kRcoHeaderTitleText);
	paf::ui::Widget *titleWidget = s_headerPage->FindChild(titleId, 0);
	if (titleWidget != NULL && s_activeProfile.onlineId[0] != '\0') {
		paf::wstring wOnlineId;
		paf::common::Utf8ToUtf16(paf::string(s_activeProfile.onlineId), &wOnlineId);
		titleWidget->SetString(wOnlineId);
	}

	paf::IDParam subId(kRcoHeaderSubText);
	paf::ui::Widget *subWidget = s_headerPage->FindChild(subId, 0);
	if (subWidget != NULL) {
		const wchar_t *subStr = GetProfileString(0x6F000000u);
		if (subStr != NULL)
			subWidget->SetString(paf::wstring(subStr));
	}
}

/* 0x81002210: Callback when FriendLibGetSelfNpIdTask finishes */
class SelfNpIdTaskCallback : public Callback1<int32_t> {
public:
	virtual ~SelfNpIdTaskCallback()
	{
	}

	virtual void Invoke(int32_t result)
	{
		if (result == kErrNpOffline || result < 0) {
			ShowProfileErrorDialog(s_friendProfilePlugin, result,
					       new FlowErrorDialogHandler(true));
			return;
		}
		s_hasSelfNpId = true;
		s_activeProfile = ProfileData();
		s_activeProfile.npId = s_targetNpId;
		sce_paf_strncpy(s_activeProfile.onlineId, s_targetNpId.handle.data,
				sizeof(s_activeProfile.onlineId) - 1);
		s_activeProfile.onlineId[sizeof(s_activeProfile.onlineId) - 1] = '\0';
		if (sce_paf_strcmp(s_activeProfile.onlineId, s_selfNpId.handle.data) == 0)
			s_activeProfile.relation = kRelationSelf;
		RequestFlowTransition(kFlowStateLoadProfile, SCE_OK);
	}
};

/* 0x8100219c / 0x81002210: InitTask using FriendLibGetSelfNpIdTask */
static void RunProfileInitTask()
{
	sce_paf_memset(&s_selfNpId, 0, sizeof(s_selfNpId));
	FriendLibStartTask(new FriendLibGetSelfNpIdTask(&s_selfNpId, new SelfNpIdTaskCallback()));
}

/* 0x8100233a..0x81002e08: Load profile, friend count, sessions, and privacy */
static void RunLoadProfileTask()
{
	SceInt32 ret = WebApiFetchProfile(s_activeProfile.onlineId, &s_activeProfile);
	if (ret < 0) {
		ShowProfileErrorDialog(s_friendProfilePlugin, ret,
				       new FlowErrorDialogHandler(true));
		return;
	}

	int friendCount = 0;
	if (WebApiFetchFriendCount(s_activeProfile.onlineId, &friendCount) >= 0)
		s_activeProfile.friendCount = friendCount;

	if (s_activeProfile.hasRequestMessage && s_hasSelfNpId) {
		WebApiFetchRequestMessage(s_selfNpId.handle.data,
					  s_activeProfile.onlineId,
					  &s_activeProfile.requestMessage);
	}

	WebApiFetchUserSessions(s_activeProfile.onlineId, &s_activeProfile);
	if (!s_activeProfile.sessionId.empty()) {
		char npLang[16];
		sce_paf_memset(npLang, 0, sizeof(npLang));
		SceNpCommunicationId commId;
		sce_paf_memset(&commId, 0, sizeof(commId));
		SceNpCommon_E426FEE8(&commId, npLang, sizeof(npLang));
		WebApiFetchSessionDetail(s_activeProfile.sessionId.c_str(),
					 npLang, 0, &s_activeProfile);
	}

	int privacyLevel = 0;
	if (CheckActivityNetPrivacy(s_activeProfile.onlineId, &privacyLevel) >= 0)
		s_activeProfile.activityPrivacyLevel = privacyLevel;

	RequestFlowTransition(kFlowStateProfileMain, SCE_OK);
}

/* Execute the current state in the 12-state FriendProfileFlow state machine */
static void DispatchFlowState(ProfileFlowState state, SceInt32 resultCode)
{
	s_currentFlowState = state;
	s_exitCode = resultCode;

	switch (state) {
	case kFlowStateInit:
		SetupProfileHeader(s_friendProfilePlugin);
		RunProfileInitTask();
		break;

	case kFlowStateLoadProfile:
		RunLoadProfileTask();
		break;

	case kFlowStateProfileMain: {
		paf::IDParam pageId(kRcoPageProfileContent);
		s_activeContentPage = OpenProfilePage(pageId, 3);
		BuildProfileMainPage(s_friendProfilePlugin, s_activeContentPage,
				     &s_activeProfile);
		break;
	}

	case kFlowStateHistory: {
		s_playedGames.clear();
		SceInt32 ret = FetchPlayedGamesHistory(&s_activeProfile.npId, false,
						       &s_playedGames);
		if (ret < 0 && ret != kErrHistoryCanceled) {
			ShowProfileErrorDialog(s_friendProfilePlugin, ret,
					       new FlowErrorDialogHandler(false));
			break;
		}
		paf::IDParam pageId(kRcoPageHistory);
		s_activeContentPage = OpenProfilePage(pageId, 3);
		BuildProfileHistoryPage(s_friendProfilePlugin, s_activeContentPage,
					s_playedGames, false);
		break;
	}

	case kFlowStateMyHistory: {
		s_playedGames.clear();
		SceInt32 ret = FetchPlayedGamesHistory(&s_selfNpId, true, &s_playedGames);
		if (ret < 0 && ret != kErrHistoryCanceled) {
			ShowProfileErrorDialog(s_friendProfilePlugin, ret,
					       new FlowErrorDialogHandler(false));
			break;
		}
		paf::IDParam pageId(kRcoPageMyHistory);
		s_activeContentPage = OpenProfilePage(pageId, 3);
		BuildProfileHistoryPage(s_friendProfilePlugin, s_activeContentPage,
					s_playedGames, true);
		break;
	}

	case kFlowStateSessionDetail:
	case kFlowStateSessionMembers: {
		s_sessionMembers.clear();
		FetchSessionMemberProfiles(&s_activeProfile, &s_sessionMembers);
		paf::IDParam pageId(state == kFlowStateSessionDetail
				    ? kRcoPageSessionDetail
				    : kRcoPageSessionMembers);
		s_activeContentPage = OpenProfilePage(pageId, 3);
		BuildProfileSessionPage(s_friendProfilePlugin, s_activeContentPage,
					&s_activeProfile, s_sessionMembers);
		break;
	}

	case kFlowStateContactsPa:
		LoadContactsPaPlugin(&s_activeProfile.npId, OnSubPluginFinished, NULL);
		break;

	case kFlowStateContactsNear:
		LoadContactsNearPlugin(&s_activeProfile.npId, OnSubPluginFinished, NULL);
		break;

	case kFlowStateFriendOp: {
		FriendOpKind op = static_cast<FriendOpKind>(resultCode);
		SceInt32 ret = ExecuteFriendOp(op, s_activeProfile.onlineId,
					       s_activeProfile.requestMessage.c_str());
		if (ret < 0) {
			ShowProfileErrorDialog(s_friendProfilePlugin, ret,
					       new FlowErrorDialogHandler(false));
		} else {
			RequestFlowTransition(kFlowStateLoadProfile, SCE_OK);
		}
		break;
	}

	case kFlowStateAppLaunch: {
		AppLaunchKind kind = static_cast<AppLaunchKind>(resultCode);
		LaunchProfileApp(kind, &s_activeProfile);
		break;
	}

	case kFlowStateClose:
		s_flowRunning = false;
		OnFinishMainPlugin(resultCode);
		break;

	default:
		break;
	}
}

/* 0x810005ec..0x81000992: friend_profile_plugin lifecycle callbacks */
static void OnProfileSubSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

static void OnProfileSubInit(Plugin *plugin)
{
	s_friendProfilePlugin = plugin;
	s_flowRunning = false;
	s_flowAborted = false;
	s_bgColor = FRIEND_SELECT_DEFAULT_BG_COLOR;
	s_launchMode = 0;
	sce_paf_memset(&s_targetNpId, 0, sizeof(s_targetNpId));

	if (plugin != NULL) {
		paf::thread::Mutex initLock("SceFriendProfile", 0);
		initLock.Lock();
		bool exist = false;
		Plugin::Argument bgArg = plugin->GetArg("bg_color", &exist);
		if (exist) {
			s_bgColor = static_cast<SceUInt32>(static_cast<int32_t>(bgArg));
		}
		exist = false;
		Plugin::Argument modeArg = plugin->GetArg("mode", &exist);
		if (exist)
			s_launchMode = static_cast<int32_t>(modeArg);
		exist = false;
		Plugin::Argument npidArg = plugin->GetArg("npid", &exist);
		if (exist && npidArg.i != 0) {
			const void *npidPtr = reinterpret_cast<const void *>(npidArg.i);
			sce_paf_memcpy(&s_targetNpId, npidPtr, sizeof(s_targetNpId));
		}
		initLock.Unlock();
	}

	FriendLibRegisterWidgetFactory();
	FriendLibInit(NULL, NULL);
	FriendLibStart();
	WebApiSystemInit();
	InitProfileUiState(plugin);
}

static void OnProfileSubStart(Plugin *plugin)
{
	(void)plugin;
	s_profilePluginLoaded = true;
	s_flowRunning = true;
	UpdateProfileBackground(s_bgColor);
	DispatchFlowState(kFlowStateInit, SCE_OK);
}

static void OnProfileSubStop(Plugin *plugin)
{
	(void)plugin;
	s_flowRunning = false;
	FriendLibCancelActiveTask();
	AbortContactsPaPlugin();
	AbortContactsNearPlugin();
	CloseActiveProfileDialog();
	FriendLibStop();
	if (s_activeContentPage != NULL) {
		CloseProfilePage(paf::IDParam(kRcoPageProfileContent));
		s_activeContentPage = NULL;
	}
	if (s_headerPage != NULL) {
		CloseProfilePage(paf::IDParam(kRcoPageHeader));
		s_headerPage = NULL;
	}
}

static void OnProfileSubExit(Plugin *plugin)
{
	(void)plugin;
	TermProfileUiState();
	WebApiSystemTerm();
	FriendLibTerm();
	FriendLibUnregisterWidgetFactory();
	UnmountFriendsDb();
	s_friendProfilePlugin = NULL;
}

/* 0x81000186: Load friend_profile_plugin with NPID and optional bg_color */
static void LoadMainPlugin(void)
{
	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "LoadMainPlugin") < 0)
		return;

	Plugin::InitParam initParam;
	initParam.name = "friend_profile_plugin";
	initParam.caller_name = "npprofile2_dialog_plugin";
	initParam.resource_file = "vs0:data/external/cdlg/friend_profile_plugin.rco";
	initParam.set_param_func = OnProfileSubSetParam;
	initParam.init_func = OnProfileSubInit;
	initParam.start_func = OnProfileSubStart;
	initParam.stop_func = OnProfileSubStop;
	initParam.exit_func = OnProfileSubExit;
	initParam.draw_priority = kMainPluginPriority;

	/* Pass target NP ID and optional dialog background color */
	sce_paf_memcpy(&s_targetNpId, &work->param.npid, sizeof(s_targetNpId));
	if (work->param.mode != 0) {
		s_bgColor = (static_cast<SceUInt32>(work->bgColor.a) << 24) |
			    (static_cast<SceUInt32>(work->bgColor.b) << 16) |
			    (static_cast<SceUInt32>(work->bgColor.g) << 8) |
			    static_cast<SceUInt32>(work->bgColor.r);
	}

	Plugin::LoadAsync(initParam, NULL, Plugin::LoadUnloadOption_None);
	UnlockWorkMemory(work, "LoadMainPlugin");
}

static void npProfile2PluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

/* 0x810000c0: InitLauncherPlugin */
static void npProfile2PluginInit(Plugin *plugin)
{
	s_launcherPlugin = plugin;
	s_poolReady = false;

	SceHttpMemoryPoolStats httpStat;
	SceSslMemoryPoolStats sslStat;
	SceInt32 err = sceHttpGetMemoryPoolStats(&httpStat);
	if (err >= 0) {
		if (httpStat.poolSize - httpStat.currentInuseSize < kHttpMinFreePool) {
			err = kErrHttpPool;
		} else {
			err = sceSslGetMemoryPoolStats(&sslStat);
			if (err >= 0) {
				if (sslStat.poolSize - sslStat.currentInuseSize < kSslMinFreePool) {
					err = kErrSslPool;
				} else if (SceNpManager_A6964218() != 0) {
					s_poolReady = true;
					return;
				} else {
					err = kErrNotSignedIn;
				}
			}
		}
	}

	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "InitLauncherPlugin") >= 0) {
		work->result.result = err;
		UnlockWorkMemory(work, "InitLauncherPlugin");
	}
}

/* 0x8100040c */
static void npProfile2PluginStart(Plugin *plugin)
{
	(void)plugin;
	if (s_poolReady) {
		LoadMainPlugin();
		common::MainThreadCallList::Register(OnUpdate, NULL);
	} else {
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NPPROFILE2);
	}
}

static void npProfile2PluginStop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(OnUpdate, NULL);
}

/* 0x81000432 */
static void npProfile2PluginExit(Plugin *plugin)
{
	(void)plugin;
	if (s_profilePluginLoaded) {
		Plugin *mainPlg = Plugin::Find("friend_profile_plugin");
		if (mainPlg != NULL)
			Plugin::UnloadAsync(mainPlg, NULL, Plugin::LoadUnloadOption_None);
		s_profilePluginLoaded = false;
	}
	s_launcherPlugin = NULL;
}

} /* namespace */

/* Cross-TU accessors */
paf::Plugin *GetFriendProfilePlugin()
{
	return s_friendProfilePlugin;
}

ProfileData *GetActiveProfileData()
{
	return &s_activeProfile;
}

const SceNpId *GetSelfNpId()
{
	return s_hasSelfNpId ? &s_selfNpId : NULL;
}

SceUInt32 GetProfileBgColor()
{
	return s_bgColor;
}

/* 0x8100200c */
const wchar_t *GetProfileString(SceUInt32 hash)
{
	if (s_friendProfilePlugin == NULL)
		return NULL;
	paf::IDParam id(hash);
	return s_friendProfilePlugin->GetString(id);
}

/* 0x81002028 */
paf::intrusive_ptr<paf::graph::Surface> GetProfileTexture(SceUInt32 hash)
{
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (s_friendProfilePlugin == NULL)
		return surf;
	paf::IDParam id(hash);
	return s_friendProfilePlugin->GetTexture(id);
}

/* 0x81002046 */
paf::ui::Widget *OpenProfilePage(const paf::IDParam &pageId, SceInt32 priorityOffset)
{
	if (s_friendProfilePlugin == NULL)
		return NULL;
	Plugin::PageCloseParam closeParam;
	s_friendProfilePlugin->PageClose(pageId, closeParam);

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = priorityOffset;
	return s_friendProfilePlugin->PageOpen(pageId, openParam);
}

/* 0x810020c8 */
void CloseProfilePage(const paf::IDParam &pageId)
{
	if (s_friendProfilePlugin == NULL)
		return;
	Plugin::PageCloseParam closeParam;
	s_friendProfilePlugin->PageClose(pageId, closeParam);
}

void RequestFlowTransition(ProfileFlowState nextState, SceInt32 resultCode)
{
	DispatchFlowState(nextState, resultCode);
}

void NotifyProfileExit(SceInt32 exitCode)
{
	RequestFlowTransition(kFlowStateClose, exitCode);
}

} /* namespace npp2 */

static SceInt32 npProfile2ModuleStart(SceSize arglen, const void *argp)
{
	(void)arglen;
	__dso_handle = &__dso_handle;
	for (void (**fn)(void) = __start__Zpreinit_array; fn < __stop__Zpreinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	for (void (**fn)(void) = __start__Zinit_array; fn < __stop__Zinit_array; fn++) {
		if (*fn != NULL)
			(*fn)();
	}
	Module *module = *(Module *const *)argp;
	module->SetInterface(0, &npp2::s_moduleInterface);
	return SCE_KERNEL_START_SUCCESS;
}

static SceInt32 npProfile2ModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
	return SCE_KERNEL_STOP_SUCCESS;
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	npProfile2ModuleStart(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	npProfile2ModuleStop(arglen, argp);
	return SCE_KERNEL_STOP_SUCCESS;
}
