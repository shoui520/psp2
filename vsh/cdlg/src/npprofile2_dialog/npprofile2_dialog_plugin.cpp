/*
 * SceNpProfile2DialogPlugin (vs0:sys/external/libcdlg_npprofile2.suprx):
 * module entry points, launcher plugin (InitLauncherPlugin / LoadMainPlugin /
 * OnFinishMainPlugin / OnUpdate / CommonDialogMain work bridge),
 * friend_profile_plugin (ProfileApp, 12-state ProfileFlow, ProfileHeaderBar /
 * ProfileHeader, ProfileEnv, ProfileTaskBase / ProfilePageBase,
 * ProfileInitTask / ProfileCloseTask / ProfileContactsPaTask /
 * ProfileContactsNearTask, ContactsCacheCompat, SubPluginHost,
 * ProfileTargetInfo / ProfileTargetStack / ProfileSessionBase /
 * ProfileSessionInfo, 5 data singletons, AppLaunchJobQueue, NpBasicSys,
 * SysmoduleGroup, ProfileSys, and concrete page hosts).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <libssl.h>
#include <common_dialog.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_pool.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <math/ngp/v4.h>
#include <memory/heap_allocator.h>
#include <module/module.h>
#include <plugin.h>
#include <system/system.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/environment.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

#include "npp2_common.h"

paf::wstring shellFormatText(const wchar_t *format, const wchar_t *first = L"",
			     const wchar_t *second = L"", const wchar_t *third = L"",
			     const wchar_t *fourth = L"", const wchar_t *fifth = L"",
			     const wchar_t *sixth = L"", const wchar_t *seventh = L"",
			     const wchar_t *eighth = L"", const wchar_t *ninth = L"",
			     const wchar_t *tenth = L"", const wchar_t *eleventh = L"");
paf::wstring shellTickText(const paf::rtc::Tick *tick, bool flag);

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

/* ---------------- Internal Constants & Interfaces ---------------- */

enum {
	kHttpMinFreePool          = 0x18000u,
	kSslMinFreePool           = 0x20000u,
	kLauncherDrawPriority     = 80,
	kMainPluginPriority       = 70,
	kProfileSubDrawPriority   = 100,
	kProfileSubGraphicsFlag   = 6,
	kInputDeviceMaskAll       = 127,
	kHeaderKeycodeCancel      = 32,

	/* RCO hashes verified from IDA (0x8100127c..0x8100e130) */
	kRcoPageHeader            = 0x8E7551ECu,
	kRcoBtnHeaderClose        = 0xDA38860Cu,
	kRcoBtnHeaderBack         = 0x61BB8D29u,
	kRcoBtnHeaderOption       = 0x14EB14ECu,
	kRcoPageGroupTop          = 0x594FD161u,
	kRcoPageGroupBody         = 0x02083F45u,
	kRcoPageGroupBottom       = 0xD7EB6B34u,

	/* Concrete page RCO hashes verified from IDA (0x81002294..0x810083a8) */
	kRcoPageAboutMe           = 0xB3AF1549u,
	kRcoPageFriendList        = 0xBC296B25u,
	kRcoPageSession           = 0xC50BB1F5u,
	kRcoPageHistory           = 0xAEE287BFu,
	kRcoPageMyHistoryDetail   = 0x51D6541Fu,
	kRcoPageMain              = 0xBD87ADD9u,

	/* Shared widget/string/texture RCO hashes inside concrete pages */
	kRcoWidgetListView        = 0x38B62BE4u,
	kRcoWidgetUpdateBtn       = 0x9621BB66u,
	kRcoWidgetEmptyText       = 0x19F34EE1u,
	kRcoWidgetScrollView      = 0xC8E58A1Fu,
	kRcoWidgetAboutMeBox      = 0x514BC8E5u,
	kRcoWidgetTextBoxWrap     = 0x416526B2u,
	kRcoWidgetTextBox         = 0x118A9989u,
	kRcoWidgetReqAvatar       = 0x9C3BB49Fu,
	kRcoWidgetReqOnlineId     = 0x965B8EA1u,
	kRcoWidgetReqCancelBtn    = 0x28BE1C5Cu,
	kRcoWidgetReqSendBtn      = 0xA809C2B2u,
	kRcoTexDefaultAvatar      = 0xAA3E58D1u,
	kRcoStrReqGuideText       = 0x83163A26u,
	kRcoStrPleaseWait         = 0x632B6733u,
	kRcoStrCheckingSession    = 0x078246E7u,
	kRcoStrJgaDenied          = 0x09D0B5B8u,
	kRcoWidgetFriendTitle     = 0x3C6DE1B7u,
	kRcoStrMyFriendsTitle     = 0xEA8CF14Cu,
	kRcoStrOtherFriendsTitle  = 0xBA872019u,
	kRcoStrNoFriends          = 0x3BDAB4D6u,
	kRcoStrFriendsPrivate     = 0x24B454EAu,
	kRcoStrSession2Members    = 0x06FA09E9u,
	kRcoStrSession1Members    = 0x9363C04Au,
	kRcoWidgetDetailBox       = 0x1405DF66u,
	kRcoWidgetDetailIcon      = 0x22520B2Cu,
	kRcoTexDefaultGameIcon    = 0x9EA236FCu,
	kRcoWidgetDetailTitle     = 0x0152ED47u,
	kRcoWidgetDetailDate      = 0xE927D067u,
	kRcoWidgetDetailDesc      = 0xB7F90D4Cu,
	kRcoStrNoDescription      = 0xAF471967u,
	kRcoStrClearHistoryOpt    = 0x840B1B21u,
	kRcoStrClearHistoryMsg    = 0x136B241Du,
	kRcoStrOptEditProfile     = 0x119D3E63u,
	kRcoStrOptDeleteFriend    = 0x33676A7Bu,
	kRcoStrOptCancelRequest   = 0x5C11F724u,
	kRcoStrOptBlock           = 0xD3AC9C04u,
	kRcoStrOptReport          = 0x5B1457ADu,
	kRcoStrOptUnblock         = 0x7B0262F9u,
	kRcoStrConfirmUnblock     = 0x72C8F689u,
	kRcoStrConfirmBlock       = 0x0CF0F42Cu,
	kRcoStrConfirmCancelReq   = 0xFD55DD34u,
	kRcoStrConfirmDeleteFr    = 0x421C8EABu,
	kErrStackFull             = (int)0x81000001,

	/* Sysmodule IDs loaded by SysmoduleGroupInit (0x81010dc8) */
	kSysmodNpTrophy           = 0x80000009u,
	kSysmodNpBasic            = 0x8000000Au,
	kSysmodNpUtil             = 0x80000023u,
	kSysmodNpActivity         = 0x8000001Au
};

struct ProfileSubInterface {
	void (*abort)(void);
};

struct ContactsPaPluginInterface {
	void *reserved;
	int (*openView)(const SubPluginHostArg *arg);
	int (*closeView)(const char *viewName, int flags);
};

struct ContactsNearPluginInterface {
	int (*openView)(const SubPluginHostArg *arg);
	int (*closeView)(const char *viewName, int flags);
};

struct ProfileHeaderParam {
	bool showClose;
	bool showBack;
	bool showOption;
	Callback1<int32_t> *callback;
};

/* ---------------- Forward Declarations ---------------- */

class ProfileApp;
class ProfileFlow;
class ProfileFlowStateBase;
class ProfileHeader;
class ProfileTaskBase;
class ProfilePageBase;
class ContactsCacheCompatJob;
class ProfileContactsPaData;
class ProfileFriendListData;
class ProfileMyHistoryData;
class ProfileHistoryData;
class ProfileSessionMembersData;

/* ---------------- Module Globals (matching Sony .data/.bss layout) ---------------- */

static Plugin *s_launcherPlugin = NULL;
static bool s_poolReady = false;
static Plugin::ModuleInterface s_moduleInterface;

static ProfileApp *s_app = NULL;
static ProfileHeader *s_activeHeader = NULL;
static ui::Widget *s_headerPage = NULL;
static ui::Widget *s_headerCloseBtn = NULL;
static ui::Widget *s_headerBackBtn = NULL;
static ui::Widget *s_headerOptionBtn = NULL;
static bool s_headerBackVisible = false;
static bool s_headerOptionVisible = false;

static job::JobQueue *s_contactsCacheQueue = NULL;
static SubPluginHost *s_activeSubPluginHost = NULL;
static int32_t (*s_subPluginClockCb)(int32_t, void *) = NULL;
static void *s_subPluginClockArg = NULL;

static ProfileContactsPaData *s_contactsPaData = NULL;
static ProfileFriendListData *s_friendListData = NULL;
static ProfileMyHistoryData *s_myHistoryData = NULL;
static ProfileHistoryData *s_historyData = NULL;
static ProfileSessionMembersData *s_sessionMembersData = NULL;

static int32_t s_transitionMode = 1;

static memory::HeapAllocator *s_profileHeap = NULL;
static graph::SurfacePool *s_profileSurfacePool = NULL;
static job::JobQueue *s_profileJobQueue = NULL;
static bool s_npBasicInitialized = false;

static void ProfileAppAbort();
static ProfileSubInterface s_profileSubInterface = {
	ProfileAppAbort
};

static void ProfileEnvInit();
static void ProfileEnvTerm();
static void CloseAllProfilePages();
static void CloseAllProfileOverlays();
static void ProfileHeaderBarInit();
static void ProfileHeaderBarTerm();
static void ProfileHeaderBarShow(int32_t mode);
static void ProfileHeaderBarHide(int32_t mode);
static void ProfileHeaderBarDisableBackButton();
static void ProfileHeaderBarRestoreBackButton();
static void ContactsCacheCompatInit(job::JobQueue *queue);
static void ContactsCacheCompatTerm();
static void ContactsCacheCompatEnqueue(ContactsCacheCompatJob *job);
static void NpBasicSysInit();
static void NpBasicSysTerm();
static void SysmoduleGroupInit();
static void SysmoduleGroupTerm();
static void DestroyAllDataSingletons();
static void CreateTargetStack();
static void DestroyTargetStack();
static void CreateContactsPaData();
static void DestroyContactsPaData();
static void CreateFriendListData();
static void DestroyFriendListData();
static void CreateMyHistoryData();
static void DestroyMyHistoryData();
static void CreateHistoryData();
static void DestroyHistoryData();
static void CreateSessionMembersData(const ProfileSessionBase *session);
static void DestroySessionMembersData();

/* ---------------- Data Singletons & List Caches (0x8100ad24..0x8100dc96) ---------------- */

/* 48B (align 8): contacts PA selected user + activity ID (0x8100ad24..0x8100adcc) */
class ProfileContactsPaData {
public:
	ProfileContactsPaData()
		: m_activityId(0)
	{
		sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	}
	virtual ~ProfileContactsPaData() {}

	void SetNpId(const SceNpId *npId)
	{
		sce_paf_memcpy(&m_npId, npId, sizeof(m_npId));
	}

	void SetActivityId(const uint64_t *activityId)
	{
		m_activityId = *activityId;
	}

	SceNpId m_npId;
	uint64_t m_activityId;
};
typedef char ProfileContactsPaDataSize[sizeof(ProfileContactsPaData) == 48 ? 1 : -1];

/* 88B (align 8): friend list data singleton (0x8100adee..0x8100aeec) */
class ProfileFriendListData {
public:
	ProfileFriendListData()
		: m_cache(),
		  m_selectedIndex(-1)
	{
		m_cache.SetSortMode(6);
	}
	virtual ~ProfileFriendListData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		const FriendUserProfile &prof = m_cache.GetProfileAt(index);
		if (prof.m_relation == 0)
			return kErrLibNotReady;
		if (g_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const FriendUserProfile *GetSelected()
	{
		return &m_cache.GetProfileAt(m_selectedIndex);
	}

	FriendListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileFriendListDataSize[sizeof(ProfileFriendListData) == 88 ? 1 : -1];

/* 80B (align 8): my-history data singleton (0x8100b4fc..0x8100b5f0) */
class ProfileMyHistoryData {
public:
	ProfileMyHistoryData()
		: m_cache(),
		  m_selectedIndex(-1)
	{
	}
	virtual ~ProfileMyHistoryData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		if (!m_cache.GetAt(index).m_valid)
			return kErrLibNotReady;
		if (g_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const HistoryListItem &GetSelected()
	{
		return m_cache.GetAt(m_selectedIndex);
	}

	HistoryListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileMyHistoryDataSize[sizeof(ProfileMyHistoryData) == 80 ? 1 : -1];

/* 80B (align 8): played-with history data singleton (0x8100be50..0x8100bf4e) */
class ProfileHistoryData {
public:
	ProfileHistoryData()
		: m_cache(),
		  m_selectedIndex(-1)
	{
	}
	virtual ~ProfileHistoryData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		if (m_cache.GetAt(index).m_relation == 0)
			return kErrLibNotReady;
		if (g_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const SceNpId *GetSelectedNpId()
	{
		const MyHistoryListItem &item = m_cache.GetAt(m_selectedIndex);
		if (item.m_relation != 0)
			return &item.m_npId;
		return NULL;
	}

	MyHistoryListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileHistoryDataSize[sizeof(ProfileHistoryData) == 80 ? 1 : -1];

/* 72B (align 8): session members data singleton (0x8100bf4e..0x8100c058) */
class ProfileSessionMembersData {
public:
	explicit ProfileSessionMembersData(const paf::vector<ProfileSessionMemberBasic> *members)
		: m_cache(members),
		  m_selectedIndex(-1)
	{
	}
	virtual ~ProfileSessionMembersData() {}

	SceInt32 SelectIndex(int32_t index)
	{
		if (m_cache.GetAt(index).m_npId.handle.data[0] == '\0')
			return kErrLibNotReady;
		if (g_targetStack->IsFull())
			return kErrLibNoMem;
		m_selectedIndex = index;
		return SCE_OK;
	}

	const SceNpId *GetSelectedNpId()
	{
		const SessionMemberListItem &item = m_cache.GetAt(m_selectedIndex);
		if (item.m_npId.handle.data[0] != '\0')
			return &item.m_npId;
		return NULL;
	}

	SessionMemberListCache m_cache;
	int32_t m_selectedIndex;
};
typedef char ProfileSessionMembersDataSize[sizeof(ProfileSessionMembersData) == 72 ? 1 : -1];

/* Singleton lifecycle helpers (0x8100ad24..0x8100cd70) */
static void CreateContactsPaData()
{
	if (s_contactsPaData == NULL)
		s_contactsPaData = new ProfileContactsPaData();
}

static void DestroyContactsPaData()
{
	if (s_contactsPaData != NULL) {
		delete s_contactsPaData;
		s_contactsPaData = NULL;
	}
}

static void CreateFriendListData()
{
	if (s_friendListData == NULL)
		s_friendListData = new ProfileFriendListData();
}

static void DestroyFriendListData()
{
	if (s_friendListData != NULL) {
		delete s_friendListData;
		s_friendListData = NULL;
	}
}

static void CreateMyHistoryData()
{
	if (s_myHistoryData == NULL)
		s_myHistoryData = new ProfileMyHistoryData();
}

static void DestroyMyHistoryData()
{
	if (s_myHistoryData != NULL) {
		delete s_myHistoryData;
		s_myHistoryData = NULL;
	}
}

static void CreateHistoryData()
{
	if (s_historyData == NULL)
		s_historyData = new ProfileHistoryData();
}

static void DestroyHistoryData()
{
	if (s_historyData != NULL) {
		delete s_historyData;
		s_historyData = NULL;
	}
}

static void CreateSessionMembersData(const ProfileSessionBase *session)
{
	if (s_sessionMembersData == NULL)
		s_sessionMembersData = new ProfileSessionMembersData(&session->m_members);
}

static void DestroySessionMembersData()
{
	if (s_sessionMembersData != NULL) {
		delete s_sessionMembersData;
		s_sessionMembersData = NULL;
	}
}

static void CreateTargetStack()
{
	if (g_targetStack == NULL)
		g_targetStack = new ProfileTargetStack();
}

static void DestroyTargetStack()
{
	if (g_targetStack != NULL) {
		delete g_targetStack;
		g_targetStack = NULL;
	}
}

/* 0x8100adce: Destroy all 6 global data singletons */
static void DestroyAllDataSingletons()
{
	DestroySessionMembersData();
	DestroyContactsPaData();
	DestroyFriendListData();
	DestroyHistoryData();
	DestroyMyHistoryData();
	DestroyTargetStack();
}

/* ---------------- ProfileHeaderBar & ProfileHeader (0x8100127c..0x81001f38) ---------------- */

static void OnHeaderBarButton(int32_t type, ui::Handler *self, ui::Event *e, void *userData);

/* 0x81001da0: Text auto-fit listener reducing font size to 24pt when wrapping > 1 line */
class ProfileTextFitListener : public ui::EventListener {
public:
	ProfileTextFitListener(float expandedWidth, float shiftX)
		: m_expandedWidth(expandedWidth),
		  m_shiftX(shiftX)
	{
	}
	virtual ~ProfileTextFitListener() {}

	virtual int32_t Do(int32_t type, ui::Handler *self, ui::Event *e)
	{
		(void)type;
		(void)e;
		ui::Text *text = static_cast<ui::Text *>(self);
		float fontSize = 0.0f;
		text->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, fontSize);
		uint32_t lines = 0;
		if (fontSize != 24.0f) {
			text->GetLineCount(lines);
			if (lines > 1u) {
				scePafWidgetSetFontSize(text, 24.0f,
							graph::TextStyleAttribute_Point, 0, 0);
				math::v4 sz = *text->GetSize(0);
				sz.set_x(m_expandedWidth);
				text->SetSize(sz, NULL, 0, 0x10004, 0.0f, NULL, NULL);
				if (m_shiftX > 0.0f) {
					math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
					math::v4 pos = text->GetPos(0, NULL, zero);
					pos.set_x(pos.extract_x() + m_shiftX);
					text->SetPos(pos, NULL, 0, 0x10000, 0.0f, NULL, NULL);
				}
				return 0;
			}
		}
		text->DeleteEventListener(ui::Handler::CB_STATE_READY, this);
		text->Show(0xff, NULL, NULL, 0.0f);
		return 0;
	}

	float m_expandedWidth;
	float m_shiftX;
};

/* 0x81001b4a..0x81001da0: ProfileHeader (8 bytes) */
class ProfileHeader {
public:
	__attribute__((noinline)) ProfileHeader()
		: m_callback(NULL)
	{
		s_activeHeader = this;
	}

	virtual ~ProfileHeader()
	{
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
		if (s_activeHeader == this)
			s_activeHeader = NULL;
	}

	/* 0x81001bea */
	__attribute__((noinline)) void SetOptionVisible(bool visible)
	{
		if (visible) {
			if (!s_headerOptionVisible) {
				s_headerOptionVisible = true;
				ScePafWidget_44B22ACA(s_headerOptionBtn,
						      common::transition::Type_Reset,
						      0.0f, NULL, NULL);
			}
		} else if (s_headerOptionVisible) {
			FriendLibPopupDismiss(-1);
			s_headerOptionVisible = false;
			ScePafWidget_F1176ACC(s_headerOptionBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}
	}

	/* 0x81001c58 */
	__attribute__((noinline)) void Configure(const ProfileHeaderParam &param)
	{
		if (m_callback != NULL)
			delete m_callback;
		m_callback = param.callback;
		if (s_activeHeader != this)
			return;

		if (param.showClose) {
			ScePafWidget_44B22ACA(s_headerCloseBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		} else {
			ScePafWidget_F1176ACC(s_headerCloseBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}

		if (param.showBack) {
			if (!s_headerBackVisible) {
				s_headerBackVisible = true;
				ScePafWidget_44B22ACA(s_headerBackBtn,
						      common::transition::Type_Reset,
						      0.0f, NULL, NULL);
			}
		} else if (s_headerBackVisible) {
			s_headerBackVisible = false;
			ScePafWidget_F1176ACC(s_headerBackBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}

		if (param.showClose && !param.showBack)
			ScePafWidget_21125870(s_headerCloseBtn, kHeaderKeycodeCancel);
		else
			ScePafWidget_164BFFA5(s_headerCloseBtn, kHeaderKeycodeCancel);

		if (param.showOption) {
			if (!s_headerOptionVisible) {
				s_headerOptionVisible = true;
				ScePafWidget_44B22ACA(s_headerOptionBtn,
						      common::transition::Type_Reset,
						      0.0f, NULL, NULL);
			}
		} else if (s_headerOptionVisible) {
			FriendLibPopupDismiss(-1);
			s_headerOptionVisible = false;
			ScePafWidget_F1176ACC(s_headerOptionBtn,
					      common::transition::Type_Reset,
					      0.0f, NULL, NULL);
		}
	}

	Callback1<int32_t> *m_callback;
};

/* 0x81001b2e: Header bar button click callback forwarding to active ProfileHeader */
static void OnHeaderBarButton(int32_t type, ui::Handler *self, ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	if (s_activeHeader != NULL && s_activeHeader->m_callback != NULL) {
		s_activeHeader->m_callback->Invoke(
			static_cast<int32_t>(reinterpret_cast<intptr_t>(userData)));
	}
}

/* 0x8100127c */
static void ProfileHeaderBarInit()
{
	s_headerPage = OpenProfilePage(IDParam(kRcoPageHeader), 3);
	s_headerCloseBtn = s_headerPage->FindChild(IDParam(kRcoBtnHeaderClose), 0);
	s_headerCloseBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
					   OnHeaderBarButton, (void *)0);
	s_headerBackBtn = s_headerPage->FindChild(IDParam(kRcoBtnHeaderBack), 0);
	s_headerBackBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
					  OnHeaderBarButton, (void *)1);
	s_headerOptionBtn = s_headerPage->FindChild(IDParam(kRcoBtnHeaderOption), 0);
	s_headerOptionBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
					    OnHeaderBarButton, (void *)2);
	s_headerBackBtn->Hide(0xff, NULL, NULL, 0.0f);
	s_headerOptionBtn->Hide(0xff, NULL, NULL, 0.0f);
	s_headerBackVisible = false;
	s_headerOptionVisible = false;
	s_headerPage->Hide(0xff, NULL, NULL, 0.0f);
}

/* 0x81001644 */
__attribute__((noinline)) static void ProfileHeaderBarTerm()
{
	CloseProfilePage(IDParam(kRcoPageHeader));
	s_activeHeader = NULL;
	s_headerPage = NULL;
	s_headerCloseBtn = NULL;
	s_headerBackBtn = NULL;
	s_headerOptionBtn = NULL;
}

/* 0x810016fa */
__attribute__((noinline)) static void ProfileHeaderBarShow(int32_t mode)
{
	if (s_headerPage != NULL && mode == 1) {
		s_headerPage->Show(0xff, NULL, NULL, 0.0f);
		ScePafCommon_6CF3A3C8(0.0f, s_headerPage,
				      common::transition::Type_SlideFromBottom1,
				      false, false);
	}
}

/* 0x81001770 */
static void ProfileHeaderBarHide(int32_t mode)
{
	if (s_headerPage != NULL && mode == 2) {
		float delay = ScePafCommon_B48C9BDC(0.0f, s_headerPage,
						    common::transition::Type_SlideFromBottom1,
						    false, false);
		s_headerPage->Hide(0.0f, delay);
	}
}

/* 0x810018a0 */
__attribute__((noinline)) static void SetHeaderTitleWithFit(ui::Widget *widget, const wchar_t *text, float extraWidth)
{
	wstring cur;
	widget->GetString(cur, 0);
	wstring next(text);
	if (cur == next)
		return;

	float shiftX = 0.0f;
	widget->Hide(0xff, NULL, NULL, 0.0f);
	float width = widget->GetSize(0)->extract_x();
	if (extraWidth > 0.0f) {
		width += extraWidth;
		shiftX = extraWidth * 0.5f;
	}
	widget->AddEventListener(ui::Handler::CB_STATE_READY,
				 new ProfileTextFitListener(width, shiftX), false);
	widget->SetString(wstring(text));
}

} /* namespace */

/* 0x81001a52 */
ui::Widget *ProfileHeaderBarGetButton(int32_t id)
{
	if (id > 0) {
		if (id <= 1)
			return s_headerBackBtn;
		if (id <= 2)
			return s_headerOptionBtn;
	} else if (id >= 0) {
		return s_headerCloseBtn;
	}
	return NULL;
}

namespace {

/* 0x81001a8e */
__attribute__((noinline)) static void ProfileHeaderBarDisableBackButton()
{
	if (s_headerBackBtn != NULL)
		s_headerBackBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
}

/* 0x81001aac */
__attribute__((noinline)) static void ProfileHeaderBarRestoreBackButton()
{
	if (s_headerBackBtn != NULL) {
		s_headerBackBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
		s_headerBackBtn->SetFocusDirectionWidget(3, NULL);
		s_headerBackBtn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
						  OnHeaderBarButton, (void *)1);
	}
}

/* ---------------- ContactsCacheCompat (0x8100a624..0x8100a826) ---------------- */

/* 32B: base job item for contacts cache compat (0x8100a74a..0x8100a806) */
class ContactsCacheCompatJob : public job::JobItem {
public:
	/* 0x8100a74a */
	__attribute__((noinline)) explicit ContactsCacheCompatJob(Callback1<int32_t> *cb)
		: job::JobItem("SceFriendProfileContactsCacheCompat", NULL),
		  m_callback(cb)
	{
	}

	virtual ~ContactsCacheCompatJob()
	{
		if (m_callback != NULL) {
			delete m_callback;
			m_callback = NULL;
		}
	}

	virtual void Finish(int32_t result)
	{
		if (IsCanceled())
			result = -1;
		NotifyCallback(result);
	}

	virtual void NotifyCallback(int32_t result)
	{
		if (m_callback != NULL) {
			Callback1<int32_t> *cb = m_callback;
			m_callback = NULL;
			cb->Invoke(result);
			delete cb;
		}
	}

	Callback1<int32_t> *m_callback;
};

/* 0x8100a806: init FriendsImageCache on worker queue */
class ContactsCacheInitJob : public ContactsCacheCompatJob {
public:
	explicit ContactsCacheInitJob(Callback1<int32_t> *cb)
		: ContactsCacheCompatJob(cb)
	{
	}
	virtual ~ContactsCacheInitJob() {}

	virtual int32_t Run()
	{
		return FriendsImageCacheManager::Initialize(
			NULL, NULL, NULL, ProfileGetSurfacePool());
	}
};

/* 0x8100a81a: term FriendsImageCache on worker queue */
class ContactsCacheTermJob : public ContactsCacheCompatJob {
public:
	explicit ContactsCacheTermJob(Callback1<int32_t> *cb)
		: ContactsCacheCompatJob(cb)
	{
	}
	virtual ~ContactsCacheTermJob() {}

	virtual int32_t Run()
	{
		return FriendsImageCacheManager::Terminate();
	}
};

/* 0x8100a624 */
__attribute__((noinline))
static void ContactsCacheCompatInit(job::JobQueue *queue)
{
	s_contactsCacheQueue = queue;
	if (s_contactsCacheQueue == NULL)
		s_contactsCacheQueue = ProfileGetJobQueue();
}

/* 0x8100a642 */
__attribute__((noinline))
static void ContactsCacheCompatTerm()
{
	if (s_contactsCacheQueue->NumItems() != 0)
		s_contactsCacheQueue->WaitEmpty();
	s_contactsCacheQueue = NULL;
}

/* 0x8100a674 */
static void ContactsCacheCompatEnqueue(ContactsCacheCompatJob *job)
{
	if (job == NULL)
		return;
	if (s_contactsCacheQueue != NULL) {
		common::SharedPtr<job::JobItem> item(job);
		s_contactsCacheQueue->Enqueue(item);
	} else {
		job->NotifyCallback(kErrLibBusy);
		delete job;
	}
}

/* ---------------- NpBasicSys & SysmoduleGroup (0x8100f19c..0x81010e20) ---------------- */

/* 0x8100f19c */
__attribute__((noinline))
static void NpBasicSysInit()
{
	if (IsProfileNormalMode()) {
		int mode = IsProfileAppMode() ? 1 : 0;
		if (SceNpBasic_999CC1E9(&mode) >= 0)
			s_npBasicInitialized = true;
	}
}

/* 0x8100f1ec */
__attribute__((noinline))
static void NpBasicSysTerm()
{
	if (s_npBasicInitialized) {
		sceNpBasicTerm();
		s_npBasicInitialized = false;
	}
}

/* 0x81010dc8 */
__attribute__((noinline))
static void SysmoduleGroupInit()
{
	ProfileLoadSysmodule(kSysmodNpTrophy);
	ProfileLoadSysmodule(kSysmodNpBasic);
	ProfileLoadSysmodule(kSysmodNpUtil);
	ProfileLoadSysmodule(kSysmodNpActivity);
}

/* 0x81010df4 */
__attribute__((noinline))
static void SysmoduleGroupTerm()
{
	ProfileUnloadSysmodule(kSysmodNpActivity);
	ProfileUnloadSysmodule(kSysmodNpUtil);
	ProfileUnloadSysmodule(kSysmodNpBasic);
	ProfileUnloadSysmodule(kSysmodNpTrophy);
}

/* ---------------- ProfileTaskBase & ProfilePageBase (0x8100dc9a..0x8100e348) ---------------- */

/* 16B: base class for flow tasks and pages (vtable 5 slots: D1, D0, Start, Finish, Abort) */
class ProfileTaskBase {
public:
	ProfileTaskBase()
		: m_finishCb(NULL),
		  m_result(0x7FFFFFFF),
		  m_closing(false)
	{
	}

	virtual ~ProfileTaskBase() {}

	/* 0x8100dce4 (slot 2) */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		m_finishCb = finishCb;
	}

	/* 0x8100dce8 (slot 3) */
	virtual void Finish()
	{
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		CloseAllProfileOverlays();
		if (m_finishCb != NULL) {
			Callback1<int32_t> *cb = m_finishCb;
			int32_t res = m_result;
			m_finishCb = NULL;
			cb->Invoke(res);
			delete cb;
		}
	}

	/* 0x8100dd1a (slot 4) */
	virtual void Abort()
	{
		m_result = -2;
		Finish();
	}

	Callback1<int32_t> *m_finishCb;
	int32_t m_result;
	bool m_closing;
};
typedef char ProfileTaskBaseSize[sizeof(ProfileTaskBase) == 16 ? 1 : -1];

/* 0x8100dd2c */
__attribute__((noinline))
static void SetPageTransitionMode(int32_t mode)
{
	s_transitionMode = mode;
}

/* 48B: base class for the 8 profile UI pages (vtable 12 slots) */
class ProfilePageBase : public ProfileTaskBase {
public:
	explicit ProfilePageBase(const IDParam &pageId)
		: ProfileTaskBase(),
		  m_pageId(pageId),
		  m_page(NULL),
		  m_topGroup(NULL),
		  m_bodyGroup(NULL),
		  m_bottomGroup(NULL)
	{
	}

	virtual ~ProfilePageBase() {}

	/* 0x8100de18 (slot 2) */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		EnterPage();
	}

	/* 0x8100de2a (slot 3) */
	virtual void Finish()
	{
		if (FriendLibHasPendingImages()) {
			FriendLibCancelAllImages(
				new MemberCallback0<ProfilePageBase>(
					this, &ProfilePageBase::OnCancelImagesDone));
		} else if (AppLaunchIsBusy()) {
			AppLaunchWaitOrInvoke(
				new MemberCallback0<ProfilePageBase>(
					this, &ProfilePageBase::OnAppLaunchDone));
		} else {
			ProfileTaskBase::Finish();
		}
	}

	/* 0x8100deb6 (slot 4) */
	virtual void Abort()
	{
		if (m_result == 0x7FFFFFFF)
			ExitPage(-2);
		else
			m_result = -2;
	}

	/* 0x8100df94 (slot 5) */
	virtual void EnterPage()
	{
		m_page = OpenProfilePage(m_pageId, 2);
		m_topGroup = m_page->FindChild(IDParam(kRcoPageGroupTop), 0);
		m_bodyGroup = m_page->FindChild(IDParam(kRcoPageGroupBody), 0);
		m_bottomGroup = m_page->FindChild(IDParam(kRcoPageGroupBottom), 0);
		OnOpen();
		FriendLibClockRegister(
			new MemberClockListener<ProfilePageBase>(
				this, &ProfilePageBase::OnClockChanged));
		PlayEnterTransition();
	}

	/* 0x8100e272 (slot 6) */
	virtual void ExitPage(int32_t result)
	{
		m_result = result;
		m_closing = true;
		FriendLibCancelAllImages(NULL);
		FriendLibClockUnregister(this);
		inputdevice::Lock(kInputDeviceMaskAll);
		UpdateTransitionModeOnExit();
		PlayExitTransition();
	}

	/* slot 7 */
	virtual void OnOpen() = 0;

	/* 0x8100e29e (slot 8) */
	virtual void OnExitFinished()
	{
		m_page->KillTimer(ui::Handler::CB_TIMEOUT);
		CloseProfilePage(m_pageId);
		m_page = NULL;
		m_topGroup = NULL;
		m_bodyGroup = NULL;
		m_bottomGroup = NULL;
		inputdevice::Unlock(kInputDeviceMaskAll);
		m_closing = false;
		Finish();
	}

	/* 0x8100e2d0 (slot 9) */
	virtual void UpdateTransitionModeOnExit()
	{
		int32_t mode = 0;
		if (m_result != -2) {
			mode = 2;
			if (m_result >= 0) {
				mode = 3;
				if (m_result == 2)
					mode = 4;
			}
		}
		s_transitionMode = mode;
	}

	/* 0x8100e300 (slot 10) */
	virtual void OnHeaderButton(int32_t buttonId, void *userArg)
	{
		(void)userArg;
		if (m_result != 0x7FFFFFFF)
			return;
		if (buttonId > 0) {
			if (buttonId <= 1)
				ExitPage(2);
		} else if (buttonId >= 0) {
			ExitPage(-1);
		}
	}

	/* 0x8100e332 (slot 11) */
	virtual void OnClockChanged() {}

	/* 0x8100ded6 */
	__attribute__((noinline)) void PlayEnterTransition()
	{
		if (s_transitionMode <= 2) {
			if (s_transitionMode == 1) {
				ProfileBgShow();
				ProfileHeaderBarShow(1);
				ScePafCommon_6CF3A3C8(0.0f, m_page,
						      common::transition::Type_SlideFromBottom1,
						      false, false);
			}
			return;
		}
		if (s_transitionMode <= 3) {
			if (m_topGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_bodyGroup,
						      common::transition::Type_3D_SlideFromFront,
						      false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		} else if (s_transitionMode <= 4) {
			if (m_topGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_bodyGroup,
						      common::transition::Type_3D_SlideToBack2,
						      false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_6CF3A3C8(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		}
	}

	/* 0x8100e130 */
	__attribute__((noinline)) void PlayExitTransition()
	{
		float waitTime = 0.0f;
		if (s_transitionMode <= 2) {
			if (s_transitionMode > 1) {
				ProfileBgHide();
				ProfileHeaderBarHide(2);
				waitTime = ScePafCommon_B48C9BDC(
					0.0f, m_page,
					common::transition::Type_SlideFromBottom1,
					false, false);
			}
		} else if (s_transitionMode <= 3) {
			if (m_topGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				waitTime = ScePafCommon_6CF3A3C8(
					0.0f, m_bodyGroup,
					common::transition::Type_3D_SlideToBack2,
					false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		} else if (s_transitionMode <= 4) {
			if (m_topGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_topGroup,
						      common::transition::Type_SlideFromTop1,
						      false, false);
			}
			if (m_bodyGroup != NULL) {
				waitTime = ScePafCommon_B48C9BDC(
					0.0f, m_bodyGroup,
					common::transition::Type_3D_SlideFromFront,
					false, false);
			}
			if (m_bottomGroup != NULL) {
				ScePafCommon_B48C9BDC(0.0f, m_bottomGroup,
						      common::transition::Type_SlideFromBottom2,
						      false, false);
			}
		}

		if (waitTime > 0.0f) {
			m_page->SetTimerListener(
				ui::Handler::CB_TIMEOUT, waitTime,
				new MemberEventListener<ProfilePageBase>(
					this, &ProfilePageBase::OnExitTimer, NULL));
		} else {
			OnExitFinished();
		}
	}

	/* 0x8100e2f6 */
	void OnExitTimer(int32_t type, ui::Handler *self, ui::Event *e, void *userData)
	{
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		OnExitFinished();
	}

	/* 0x8100e334 */
	void OnCancelImagesDone(void *arg)
	{
		(void)arg;
		Finish();
	}

	/* 0x8100e33e */
	void OnAppLaunchDone(void *arg)
	{
		(void)arg;
		Finish();
	}

	IDParam m_pageId;
	ui::Widget *m_page;
	ui::Widget *m_topGroup;
	ui::Widget *m_bodyGroup;
	ui::Widget *m_bottomGroup;
};
typedef char ProfilePageBaseSize[sizeof(ProfilePageBase) == 48 ? 1 : -1];

/* ---------------- Concrete Tasks: Init / Close / ContactsPa / ContactsNear ---------------- */

/* 16B: ProfileInitTask (0x8100219c..0x81002294) */
class ProfileInitTask : public ProfileTaskBase {
public:
	ProfileInitTask() : ProfileTaskBase() {}
	virtual ~ProfileInitTask() {}

	/* 0x8100219c */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		TaskMemberCallback1<ProfileInitTask, int32_t> *cb =
			new TaskMemberCallback1<ProfileInitTask, int32_t>(
				this, &ProfileInitTask::OnSelfNpIdDone);
		FriendLibStartTask(new FriendLibGetSelfNpIdTask(&g_selfNpId, cb));
	}

	/* 0x81002210 */
	void OnSelfNpIdDone(int32_t result, void *arg)
	{
		(void)arg;
		if (result == kErrNpOffline) {
			m_result = kErrNpOffline;
			Finish();
		} else if (result >= 0) {
			m_result = 0;
			Finish();
		} else {
			ProfileErrorShow(
				result,
				new MemberCallback0<ProfileInitTask>(
					this, &ProfileInitTask::OnErrorDismissed));
		}
	}

	/* 0x81002284 */
	void OnErrorDismissed(void *arg)
	{
		(void)arg;
		m_result = -3;
		Finish();
	}
};

/* 16B: ProfileCloseTask (0x8100a5d4..0x8100a624) */
class ProfileCloseTask : public ProfileTaskBase {
public:
	ProfileCloseTask() : ProfileTaskBase() {}
	virtual ~ProfileCloseTask() {}

	/* 0x8100a5d4 */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		FriendLibCancelAllImages(
			new MemberCallback0<ProfileCloseTask>(
				this, &ProfileCloseTask::OnCancelImagesDone));
	}

	/* 0x8100a614 */
	virtual void Abort() {}

	/* 0x8100a616 */
	void OnCancelImagesDone(void *arg)
	{
		(void)arg;
		m_result = 1;
		Finish();
	}
};

/* 156B: ProfileContactsPaTask (0x81002fe0..0x810034ec) */
class ProfileContactsPaTask : public ProfileTaskBase {
public:
	ProfileContactsPaTask()
		: ProfileTaskBase(),
		  m_header(),
		  m_host()
	{
	}
	virtual ~ProfileContactsPaTask() {}

	/* 0x81002fe0 */
	__attribute__((noinline)) void OnPluginLoaded(Plugin *plugin)
	{
		if (m_result == -2) {
			Plugin *found = Plugin::Find("contacts_pa_plugin");
			if (found != NULL)
				Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
			return;
		}
		sce_paf_memcpy(&m_host.m_arg.m_npId, &g_targetStack->m_current.m_npId,
			       sizeof(SceNpId));
		sce_paf_strncpy(m_host.m_arg.m_pluginName, "contacts_pa_plugin",
				sizeof(m_host.m_arg.m_pluginName));
		sce_paf_strncpy(m_host.m_arg.m_viewName, "t_pa_list",
				sizeof(m_host.m_arg.m_viewName));
		uint64_t actId = s_contactsPaData->m_activityId;
		uint32_t extraSize = 0;
		if (actId != 0) {
			sce_paf_memcpy(m_host.m_arg.m_extraData, &actId, sizeof(actId));
			extraSize = sizeof(actId);
		}
		m_host.m_arg.m_extraDataSize = extraSize;
		ContactsPaPluginInterface *iface =
			static_cast<ContactsPaPluginInterface *>(plugin->GetInterface(1));
		if (iface != NULL)
			iface->openView(&m_host.m_arg);
	}

	/* 0x810030b6 */
	static void OnPluginLoadedStatic(Plugin *plugin)
	{
		ProfileContactsPaTask *self =
			static_cast<ProfileContactsPaTask *>(plugin->m_param);
		self->OnPluginLoaded(plugin);
	}

	/* 0x810030c4 */
	static void OnSubPluginEvent(int32_t eventCode, void *userArg)
	{
		ProfileContactsPaTask *self = static_cast<ProfileContactsPaTask *>(userArg);
		if (self->m_result != -2) {
			self->m_result = eventCode;
			self->m_closing = true;
			if (eventCode == 0) {
				s_contactsPaData->SetNpId(&self->m_host.m_arg.m_npId);
				uint64_t actId = 0;
				sce_paf_memcpy(&actId, self->m_host.m_arg.m_extraData,
					       sizeof(actId));
				s_contactsPaData->SetActivityId(&actId);
			}
		}
		Plugin *found = Plugin::Find("contacts_pa_plugin");
		if (found != NULL)
			Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
	}

	/* 0x8100313c */
	__attribute__((noinline)) void OnPluginUnloaded()
	{
		ContactsCacheCompatEnqueue(
			new ContactsCacheTermJob(
				new MemberCallback1<ProfileContactsPaTask, int32_t>(
					this, &ProfileContactsPaTask::OnCacheTermDone)));
	}

	/* 0x8100319c */
	static void OnPluginUnloadedStatic(void *userdata)
	{
		static_cast<ProfileContactsPaTask *>(userdata)->OnPluginUnloaded();
	}

	/* 0x810031a4 */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = false;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = NULL;
		m_header.Configure(hdrParam);

		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}
		m_host.Start(OnSubPluginEvent, this);
		FriendLibClearImageCache();
		ContactsCacheCompatEnqueue(
			new ContactsCacheInitJob(
				new MemberCallback1<ProfileContactsPaTask, int32_t>(
					this, &ProfileContactsPaTask::OnCacheInitDone)));
		FriendLibStartTask(
			new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileContactsPaTask, int32_t>(
					this, &ProfileContactsPaTask::OnPanelFetched)));
	}

	/* 0x81003314 */
	virtual void Finish()
	{
		m_host.Stop();
		ProfileTaskBase::Finish();
	}

	/* 0x81003328 */
	virtual void Abort()
	{
		m_result = -2;
		m_closing = true;
		Plugin *found = Plugin::Find("contacts_pa_plugin");
		if (found != NULL) {
			ContactsPaPluginInterface *iface =
				static_cast<ContactsPaPluginInterface *>(found->GetInterface(1));
			if (iface != NULL)
				iface->closeView("t_pa_list", 0);
		}
	}

	/* 0x81003360 */
	void OnPanelFetched(int32_t result, void *arg)
	{
		(void)arg;
		if (result >= 0) {
			ProfileTargetInfo &cur = g_targetStack->m_current;
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}
	}

	/* 0x8100337e */
	__attribute__((noinline)) void LoadSubPlugin()
	{
		Plugin::InitParam initParam;
		initParam.name = "contacts_pa_plugin";
		initParam.caller_name = "friend_profile_plugin";
		initParam.resource_file = "vs0:data/external/cdlg/contacts_pa_plugin.rco";
		initParam.set_param_func = ContactsPaSetParam;
		initParam.init_func = ContactsPaInit;
		initParam.start_func = ContactsPaStart;
		initParam.stop_func = ContactsPaStop;
		initParam.exit_func = ContactsPaExit;
		Plugin *hostPlg = GetFriendProfilePlugin();
		initParam.draw_priority = hostPlg->m_draw_priority - 2;
		initParam.unload_callback = OnPluginUnloadedStatic;
		initParam.param = this;
		initParam.graphics_flag = kProfileSubGraphicsFlag;
		Plugin::LoadAsync(initParam, OnPluginLoadedStatic, Plugin::LoadUnloadOption_None);
	}

	/* 0x810034d2 */
	void OnCacheInitDone(int32_t result, void *arg)
	{
		(void)result;
		(void)arg;
		LoadSubPlugin();
	}

	/* 0x810034da */
	void OnCacheTermDone(int32_t result, void *arg)
	{
		(void)result;
		(void)arg;
		m_closing = false;
		Finish();
	}

	ProfileHeader m_header;
	SubPluginHost m_host;
};
typedef char ProfileContactsPaTaskSize[sizeof(ProfileContactsPaTask) == 156 ? 1 : -1];

/* 156B: ProfileContactsNearTask (0x81007548..0x81007824) */
class ProfileContactsNearTask : public ProfileTaskBase {
public:
	ProfileContactsNearTask()
		: ProfileTaskBase(),
		  m_header(),
		  m_host()
	{
	}
	virtual ~ProfileContactsNearTask() {}

	/* 0x81007548 */
	__attribute__((noinline)) void OnPluginLoaded(Plugin *plugin)
	{
		if (m_result == -2) {
			Plugin *found = Plugin::Find("contacts_near_plugin");
			if (found != NULL)
				Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
			return;
		}
		sce_paf_memcpy(&m_host.m_arg.m_npId, &g_targetStack->m_current.m_npId,
			       sizeof(SceNpId));
		sce_paf_strncpy(m_host.m_arg.m_pluginName, "contacts_near_plugin",
				sizeof(m_host.m_arg.m_pluginName));
		sce_paf_strncpy(m_host.m_arg.m_viewName, "near_view",
				sizeof(m_host.m_arg.m_viewName));
		sce_paf_strncpy(reinterpret_cast<char *>(m_host.m_arg.m_extraData), "data",
				sizeof(m_host.m_arg.m_extraData));
		m_host.m_arg.m_extraDataSize = sce_paf_strlen("data");
		ContactsNearPluginInterface *iface =
			static_cast<ContactsNearPluginInterface *>(plugin->GetInterface(1));
		if (iface != NULL)
			iface->openView(&m_host.m_arg);
	}

	/* 0x810075e8 */
	static void OnPluginLoadedStatic(Plugin *plugin)
	{
		ProfileContactsNearTask *self =
			static_cast<ProfileContactsNearTask *>(plugin->m_param);
		self->OnPluginLoaded(plugin);
	}

	/* 0x810075f6 */
	static void OnSubPluginEvent(int32_t eventCode, void *userArg)
	{
		ProfileContactsNearTask *self = static_cast<ProfileContactsNearTask *>(userArg);
		if (self->m_result != -2)
			self->m_result = eventCode;
		Plugin *found = Plugin::Find("contacts_near_plugin");
		if (found != NULL)
			Plugin::UnloadAsync(found, NULL, Plugin::LoadUnloadOption_None);
	}

	/* 0x81007620 */
	static void OnPluginUnloadedStatic(void *userdata)
	{
		static_cast<ProfileContactsNearTask *>(userdata)->Finish();
	}

	/* 0x8100762a */
	__attribute__((noinline)) void LoadSubPlugin()
	{
		Plugin::InitParam initParam;
		initParam.name = "contacts_near_plugin";
		initParam.caller_name = "friend_profile_plugin";
		initParam.resource_file = "vs0:data/external/cdlg/contacts_near_plugin.rco";
		initParam.set_param_func = ContactsNearSetParam;
		initParam.init_func = ContactsNearInit;
		initParam.start_func = ContactsNearStart;
		initParam.stop_func = ContactsNearStop;
		initParam.exit_func = ContactsNearExit;
		Plugin *hostPlg = GetFriendProfilePlugin();
		initParam.draw_priority = hostPlg->m_draw_priority - 2;
		initParam.unload_callback = OnPluginUnloadedStatic;
		initParam.param = this;
		initParam.graphics_flag = kProfileSubGraphicsFlag;
		Plugin::LoadAsync(initParam, OnPluginLoadedStatic, Plugin::LoadUnloadOption_None);
	}

	/* 0x8100777e */
	virtual void Start(Callback1<int32_t> *finishCb)
	{
		ProfileTaskBase::Start(finishCb);
		ProfileHeaderParam hdrParam;
		hdrParam.showClose = false;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = NULL;
		m_header.Configure(hdrParam);
		m_host.Start(OnSubPluginEvent, this);
		LoadSubPlugin();
	}

	/* 0x810077da */
	virtual void Finish()
	{
		m_host.Stop();
		ProfileTaskBase::Finish();
	}

	/* 0x810077ee */
	virtual void Abort()
	{
		m_result = -2;
		Plugin *found = Plugin::Find("contacts_near_plugin");
		if (found != NULL) {
			ContactsNearPluginInterface *iface =
				static_cast<ContactsNearPluginInterface *>(found->GetInterface(1));
			if (iface != NULL)
				iface->closeView("near_view", 0);
		}
	}

	ProfileHeader m_header;
	SubPluginHost m_host;
};
typedef char ProfileContactsNearTaskSize[sizeof(ProfileContactsNearTask) == 156 ? 1 : -1];

/* ---------------- 8 Concrete Profile Page Classes (0x81002294..0x8100a5d4) ---------------- */

/* 72B: ProfileAboutMePage — Friend request compose screen (0x81002294..0x81002fe0) */
class ProfileAboutMePage : public ProfilePageBase {
public:
	/* 0x81002294 */
	__attribute__((noinline)) ProfileAboutMePage()
		: ProfilePageBase(IDParam(kRcoPageAboutMe)),
		  m_header(),
		  m_scrollView(NULL),
		  m_box(NULL),
		  m_textBoxContainer(NULL),
		  m_textBox(NULL)
	{
	}
	virtual ~ProfileAboutMePage() {}

	/* 0x8100233a */
	virtual void OnOpen()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = false;
		hdrParam.showBack = false;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);

		m_scrollView = static_cast<ui::ScrollView *>(
			m_page->FindChild(IDParam(kRcoWidgetScrollView), 0));
		m_box = static_cast<ui::Box *>(
			m_scrollView->FindChild(IDParam(kRcoWidgetAboutMeBox), 0));
		m_textBoxContainer = m_page->FindChild(IDParam(kRcoWidgetTextBoxWrap), 0);
		m_textBox = static_cast<ui::TextBox *>(
			m_page->FindChild(IDParam(kRcoWidgetTextBox), 0));

		ui::Widget *avatar = m_page->FindChild(IDParam(kRcoWidgetReqAvatar), 0);
		ui::Widget *onlineId = m_page->FindChild(IDParam(kRcoWidgetReqOnlineId), 0);
		ui::Widget *cancelBtn = m_page->FindChild(IDParam(kRcoWidgetReqCancelBtn), 0);
		ui::Widget *sendBtn = m_page->FindChild(IDParam(kRcoWidgetReqSendBtn), 0);

		avatar->SetTexture(GetProfileTexture(IDParam(kRcoTexDefaultAvatar)));
		if (!cur.m_avatarUrl.empty())
			FriendLibRequestWidgetImage(cur.m_avatarUrl.c_str(), avatar);

		wstring onlineW;
		common::Utf8ToUtf16(cur.m_npId.handle.data, &onlineW);
		onlineId->SetString(wstring(onlineW.c_str()));

		ScePafWidget_3CA096AE(m_textBox,
				      wstring(GetProfileString(IDParam(kRcoStrReqGuideText))));
		ScePafWidget_DA5F91F8(m_textBox, m_scrollView);
		m_textBox->SetMaxLength(512);

		ui::TextBox::ImeParam imeParam;
		imeParam.option = 1;
		m_textBox->SetImeParam(imeParam);

		m_textBox->AddEventListener(
			ui::Handler::CB_STATE_READY,
			new CardEventListener<ProfileAboutMePage>(
				this, &ProfileAboutMePage::OnTextBoxStateReady),
			false);
		m_textBox->AddEventListener(
			ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN,
			new CardEventListener<ProfileAboutMePage>(
				this, &ProfileAboutMePage::OnTextBoxEditBegin),
			false);
		m_textBox->AddEventListener(
			ui::TextBox::CB_TEXT_BOX_EDIT_END,
			new CardEventListener<ProfileAboutMePage>(
				this, &ProfileAboutMePage::OnTextBoxEditEnd),
			false);
		cancelBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileAboutMePage>(
				this, &ProfileAboutMePage::OnCancelClick),
			false);
		sendBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileAboutMePage>(
				this, &ProfileAboutMePage::OnSendClick),
			false);
	}

	/* 0x81002a6c */
	virtual void ExitPage(int32_t result)
	{
		ui::TextBoxEditListener *editListener = ui::wutil::GetEditListener();
		if (editListener != NULL && editListener->GetTextBox() != NULL)
			editListener->GetTextBox()->EndEdit();
		m_textBox->DeleteEventListener(ui::Handler::CB_STATE_READY, NULL);
		m_textBox->DeleteEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, NULL);
		m_textBox->DeleteEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END, NULL);
		ProfilePageBase::ExitPage(result);
	}

	/* 0x81002abc */
	virtual void OnClockChanged()
	{
		ui::TextBoxEditListener *editListener = ui::wutil::GetEditListener();
		if (editListener != NULL && editListener->GetTextBox() != NULL)
			editListener->GetTextBox()->EndEdit();
	}

	/* 0x81002ad6 */
	void OnTextBoxStateReady(ui::EventListener *listener, int32_t type, ui::Handler *self,
				 ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		float lineHeight = 0.0f;
		uint32_t lines = 0;
		m_textBox->GetLayoutAttribute(static_cast<graph::TextLayoutAttribute>(5),
					      lineHeight);
		if (m_textBox->GetLineCount(lines) >= 0) {
			if (lines < 3u)
				lines = 3u;
			math::v4 extra(0.0f, static_cast<float>(lines - 3u) * lineHeight, 0.0f,
				       0.0f);
			math::v4 boxSize = math::v4(660.0f, 126.0f, 0.0f, 0.0f) + extra;
			m_textBoxContainer->SetSize(boxSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);

			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 relPos = m_textBox->GetPosCenter(0, m_textBoxContainer, zero);
			ui::FocusShape shape;
			shape.m_offset = math::v3(0.0f, -relPos.extract_y(), 0.0f);
			shape.m_size = math::v2(boxSize.extract_x(), boxSize.extract_y());
			ScePafWidget_13B246E0(m_textBox, &shape);
		}
	}

	/* 0x81002c22 */
	void OnTextBoxEditBegin(ui::EventListener *listener, int32_t type, ui::Handler *self,
				ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		m_scrollView->SetSize(math::v4(960.0f, 202.0f, 0.0f, 0.0f), NULL, 0, 0x10004,
				      0.0f, NULL, NULL);
		ui::Box::LayoutVars vars = m_box->GetLayoutVars();
		vars.min_size = math::v4(0.0f, 202.0f, 0.0f, 0.0f);
		vars.bottom_margin = 78.0f;
		m_box->SetLayoutVars(vars);
	}

	/* 0x81002d10 */
	void OnTextBoxEditEnd(ui::EventListener *listener, int32_t type, ui::Handler *self,
			      ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		m_scrollView->SetSize(math::v4(960.0f, 384.0f, 0.0f, 0.0f), NULL, 0, 0x10004,
				      0.0f, NULL, NULL);
		ui::Box::LayoutVars vars = m_box->GetLayoutVars();
		vars.min_size = math::v4(0.0f, 384.0f, 0.0f, 0.0f);
		vars.bottom_margin = 18.0f;
		m_box->SetLayoutVars(vars);
	}

	/* 0x81002dfc */
	void OnCancelClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ExitPage(2);
	}

	/* 0x81002e08 */
	void OnSendClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			 ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ProfileModalShow(0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				 NULL, NULL);
		paf::string utf8Msg;
		wstring msgW;
		m_textBox->GetString(msgW);
		common::Utf16ToUtf8(msgW, &utf8Msg);
		FriendLibStartTask(new SendFriendRequestTask(
			&g_targetStack->m_current.m_npId, utf8Msg,
			new MemberCallback1<ProfileAboutMePage, int32_t>(
				this, &ProfileAboutMePage::OnSendDone)));
	}

	/* 0x81002fb8 */
	void OnSendDone(int32_t result, void *arg)
	{
		(void)arg;
		ProfileModalClose(-2);
		if (result >= 0)
			ExitPage(0);
		else
			ProfileErrorShow(result, NULL);
	}

	ProfileHeader m_header;
	ui::ScrollView *m_scrollView;
	ui::Box *m_box;
	ui::Widget *m_textBoxContainer;
	ui::TextBox *m_textBox;
};
typedef char ProfileAboutMePageSize[sizeof(ProfileAboutMePage) == 72 ? 1 : -1];

/* 76B: ProfileFriendListPage (0x810034ec..0x81004244) */
class ProfileFriendListPage : public ProfilePageBase {
public:
	/* 0x810034ec */
	__attribute__((noinline)) ProfileFriendListPage()
		: ProfilePageBase(IDParam(kRcoPageFriendList)),
		  m_header(),
		  m_listView(NULL),
		  m_updateBtn(NULL),
		  m_emptyText(NULL),
		  m_savedTopIndex(-1),
		  m_factory(NULL)
	{
	}
	virtual ~ProfileFriendListPage() {}

	/* 0x81003594 */
	virtual void OnOpen()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}

		m_listView = static_cast<ui::ListView *>(
			m_page->FindChild(IDParam(kRcoWidgetListView), 0));
		m_updateBtn = static_cast<UpdateButtonWidget *>(
			m_page->FindChild(IDParam(kRcoWidgetUpdateBtn), 0));
		m_emptyText = m_page->FindChild(IDParam(kRcoWidgetEmptyText), 0);
		ui::Widget *titleText = m_page->FindChild(IDParam(kRcoWidgetFriendTitle), 0);

		wstring titleW;
		if (cur.IsSelf()) {
			titleW = GetProfileString(IDParam(kRcoStrMyFriendsTitle));
		} else {
			wstring onlineW;
			common::Utf8ToUtf16(cur.m_npId.handle.data, &onlineW);
			titleW = shellFormatText(
				GetProfileString(IDParam(kRcoStrOtherFriendsTitle)),
				onlineW.c_str());
		}
		SetHeaderTitleWithFit(titleText, titleW.c_str(), 0.0f);

		m_factory = new ProfileListItemFactory(
			new MemberFuncCallback1<ProfileFriendListPage, ui::ListItem *, ui::Widget *>(
				this, &ProfileFriendListPage::OnCreateItem),
			new MemberCallback2<ProfileFriendListPage, ui::Widget *, int32_t>(
				this, &ProfileFriendListPage::OnBindItem),
			new MemberCallback2<ProfileFriendListPage, ui::Widget *, int32_t>(
				this, &ProfileFriendListPage::OnDisposeItem),
			new MemberCallback1<ProfileFriendListPage, int32_t>(
				this, &ProfileFriendListPage::OnSelectItem));
		m_listView->SetItemFactory(m_factory);
		m_listView->InsertSegment(0, 1);

		m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
		m_updateBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileFriendListPage>(
				this, &ProfileFriendListPage::OnUpdateClick),
			false);
		m_updateBtn->StartSpin();
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileFriendListPage, int32_t>(
				this, &ProfileFriendListPage::OnPanelFetched)));
	}

	/* 0x81003ba0 */
	void OnBindItem(ui::Widget *widget, int32_t index, void *arg)
	{
		(void)arg;
		if (g_targetStack != NULL && s_friendListData != NULL) {
			const FriendUserProfile &prof =
				s_friendListData->m_cache.GetProfileAt(index);
			BindFriendListItem(widget, prof);
			if (prof.m_relation == 0 && !FriendLibIsTaskRunning()) {
				FriendLibStartTask(new FetchFriendListWebApiJob(
					&g_targetStack->m_current, &s_friendListData->m_cache,
					index,
					new MemberCallback1<ProfileFriendListPage, int32_t>(
						this, &ProfileFriendListPage::OnListFetched)));
			}
		}
	}

	/* 0x81003c4c */
	__attribute__((noinline)) void UpdateListView()
	{
		m_listView->BlockSync();
		int32_t total = s_friendListData->m_cache.m_totalResults;
		int32_t curNum = m_listView->GetCellNum(0);
		if (total > 0) {
			m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
			m_listView->Show(0xff, NULL, NULL, 0.0f);
		} else {
			m_listView->Hide(0xff, NULL, NULL, 0.0f);
			uint32_t strHash = (total == 0) ? kRcoStrNoFriends : kRcoStrFriendsPrivate;
			m_emptyText->SetString(wstring(GetProfileString(IDParam(strHash))));
			m_emptyText->Show(0xff, NULL, NULL, 0.0f);
			total = 0;
		}
		if (curNum < total)
			m_listView->InsertCell(0, curNum, static_cast<uint32_t>(total - curNum));
		else if (curNum > total)
			m_listView->DeleteCell(0, total, static_cast<uint32_t>(curNum - total));

		int32_t genNum = m_listView->GetGeneratedNum();
		for (int32_t i = 0; i < genNum; ++i) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL)
				OnBindItem(item->GetChild(0), item->GetCellIndex(), NULL);
		}
		m_listView->UnblockSync();
	}

	/* 0x81003ed0 */
	virtual void OnExitFinished()
	{
		if (m_factory != NULL) {
			m_factory->Stop();
			m_factory = NULL;
		}
		ProfilePageBase::OnExitFinished();
	}

	/* 0x81003ee8 */
	void OnUpdateClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		m_updateBtn->StartSpin();
		ui::ListItem *topItem = m_listView->ScePafWidget_E744731A(0);
		m_savedTopIndex = (topItem != NULL) ? topItem->GetCellIndex() : 0;
		m_listView->DeleteCell(0, 0, static_cast<uint32_t>(m_listView->GetCellNum(0)));
		s_friendListData->m_cache.ClearAll();
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileFriendListPage, int32_t>(
				this, &ProfileFriendListPage::OnPanelFetched)));
	}

	/* 0x81003fa4 */
	virtual void OnClockChanged()
	{
		if (m_updateBtn->m_spinning)
			FriendLibCancelActiveTask();
		else
			OnUpdateClick(NULL, 0, NULL, NULL, NULL);
	}

	/* 0x81003fca */
	ui::ListItem *OnCreateItem(ui::Widget *parent, void *arg)
	{
		(void)arg;
		return CreateFriendListItem(parent);
	}

	/* 0x81003fd4 */
	void OnDisposeItem(ui::Widget *widget, int32_t index, void *arg)
	{
		(void)arg;
		if (s_friendListData != NULL)
			DisposeFriendListItem(widget, s_friendListData->m_cache.GetProfileAt(index));
	}

	/* 0x81003ff6 */
	void OnSelectItem(int32_t index, void *arg)
	{
		(void)arg;
		if (s_friendListData != NULL) {
			SceInt32 ret = s_friendListData->SelectIndex(index);
			if (ret == kErrLibNoMem)
				ProfileErrorShow(kErrStackFull, NULL);
			else if (ret >= 0)
				ExitPage(0);
		}
	}

	/* 0x81004032 */
	void OnPanelFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileFriendListPage, int32_t>(
					this, &ProfileFriendListPage::OnPanelFetched)));
		} else if (result >= 0) {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
			int32_t startIdx = m_savedTopIndex;
			if (startIdx < 0) {
				ui::listview::ListPos pos = m_listView->GetGeneratedPos(0);
				ui::ListItem *item =
					m_listView->GetListItem(pos.m_segment, pos.m_cell);
				startIdx = (item != NULL) ? item->GetCellIndex() : 0;
			}
			FriendLibStartTask(new FetchFriendListWebApiJob(
				&cur, &s_friendListData->m_cache, startIdx,
				new MemberCallback1<ProfileFriendListPage, int32_t>(
					this, &ProfileFriendListPage::OnListFetched)));
		} else {
			m_updateBtn->StopSpin();
			ProfileErrorShow(result, NULL);
		}
	}

	/* 0x81004176 */
	void OnListFetched(int32_t result, void *arg)
	{
		(void)arg;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&g_targetStack->m_current,
				new MemberCallback1<ProfileFriendListPage, int32_t>(
					this, &ProfileFriendListPage::OnPanelFetched)));
		} else {
			m_updateBtn->StopSpin();
			if (result >= 0) {
				UpdateListView();
				if (m_savedTopIndex >= 0) {
					m_listView->SetFocus(
						0, m_savedTopIndex,
						ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
					m_savedTopIndex = -1;
				}
			} else {
				m_listView->DeleteCell(
					0, 0, static_cast<uint32_t>(m_listView->GetCellNum(0)));
				s_friendListData->m_cache.ClearAll();
				ProfileErrorShow(result, NULL);
			}
		}
	}

	ProfileHeader m_header;
	ui::ListView *m_listView;
	UpdateButtonWidget *m_updateBtn;
	ui::Widget *m_emptyText;
	int32_t m_savedTopIndex;
	ProfileListItemFactory *m_factory;
};
typedef char ProfileFriendListPageSize[sizeof(ProfileFriendListPage) == 76 ? 1 : -1];

/* 68B: ProfileSession2Page — Joinable game session detail page (0x81004244..0x81004fbc) */
class ProfileSession2Page : public ProfilePageBase {
public:
	/* 0x81004244 */
	__attribute__((noinline)) ProfileSession2Page()
		: ProfilePageBase(IDParam(kRcoPageSession)),
		  m_header(),
		  m_listView(NULL),
		  m_updateBtn(NULL),
		  m_factory(NULL)
	{
	}
	virtual ~ProfileSession2Page() {}

	/* 0x810042e8 */
	virtual void OnOpen()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}

		m_listView = static_cast<ui::ListView *>(
			m_page->FindChild(IDParam(kRcoWidgetListView), 0));
		m_updateBtn = static_cast<UpdateButtonWidget *>(
			m_page->FindChild(IDParam(kRcoWidgetUpdateBtn), 0));

		m_factory = new SessionListItemFactory(
			new MemberFuncCallback2<ProfileSession2Page, ui::ListItem *, ui::Widget *,
						int32_t>(
				this, &ProfileSession2Page::OnCreateItem),
			new MemberCallback3<ProfileSession2Page, ui::Widget *, int32_t, int32_t>(
				this, &ProfileSession2Page::OnBindItem),
			new MemberCallback3<ProfileSession2Page, ui::Widget *, int32_t, int32_t>(
				this, &ProfileSession2Page::OnDisposeItem),
			new MemberCallback1<ProfileSession2Page, int32_t>(
				this, &ProfileSession2Page::OnSelectItem));
		m_listView->SetItemFactory(m_factory);
		m_listView->InsertSegment(0, 4);
		if (IsProfileAppMode())
			m_listView->m_clip_mode = 1;

		m_updateBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileSession2Page>(
				this, &ProfileSession2Page::OnUpdateClick),
			false);
		static_cast<ui::Widget *>(m_listView)->SetFocus(
			static_cast<ui::Widget::SetFocusInfo *>(NULL));
		m_updateBtn->StartSpin();
		cur.m_joinableSession.Reset();
		s_sessionMembersData->m_cache.Clear();
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileSession2Page, int32_t>(
				this, &ProfileSession2Page::OnPanelFetched)));
	}

	/* 0x81004696 */
	void OnBindItem(ui::Widget *widget, int32_t segment, int32_t cell, void *arg)
	{
		(void)arg;
		if (g_targetStack == NULL || s_sessionMembersData == NULL)
			return;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		switch (segment) {
		case -1:
			BindSession2Top(widget, cur.m_joinableSession);
			break;
		case 0:
			BindSession2Detail(widget, cur.m_joinableSession);
			break;
		case 1:
			BindSessionJoinBtn(
				widget,
				new CardEventListener<ProfileSession2Page>(
					this, &ProfileSession2Page::OnJoinClick));
			break;
		case 2:
			BindSessionHeaderText(widget, IDParam(kRcoStrSession2Members));
			break;
		case 3: {
			const SessionMemberListItem &member =
				s_sessionMembersData->m_cache.GetAt(cell);
			if (member.m_npId.handle.data[0] != '\0') {
				BindSessionMemberFull(widget, member);
			} else {
				BindSessionMemberBasic(
					widget,
					cur.m_joinableSession.m_members[static_cast<size_t>(cell)]);
			}
			if (member.m_npId.handle.data[0] == '\0' && !FriendLibIsTaskRunning()) {
				FriendLibStartTask(new FetchProfilesBatchWebApiJob(
					&cur, &s_sessionMembersData->m_cache, cell,
					new MemberCallback1<ProfileSession2Page, int32_t>(
						this,
						&ProfileSession2Page::OnMembersBatchFetched)));
			}
			break;
		}
		default:
			break;
		}
	}

	/* 0x81004854 */
	__attribute__((noinline)) void UpdateMemberCells()
	{
		m_listView->BlockSync();
		int32_t total = static_cast<int32_t>(
			g_targetStack->m_current.m_joinableSession.m_members.size());
		int32_t curNum = m_listView->GetCellNum(3);
		if (curNum < total)
			m_listView->InsertCell(0, curNum, static_cast<uint32_t>(total - curNum));
		else if (curNum > total)
			m_listView->DeleteCell(0, total, static_cast<uint32_t>(curNum - total));

		int32_t genNum = m_listView->GetGeneratedNum();
		for (int32_t i = 0; i < genNum; ++i) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL && item->GetSegmentIndex() == 3)
				OnBindItem(item->GetChild(0), 3, item->GetCellIndex(), NULL);
		}
		m_listView->UnblockSync();
	}

	/* 0x81004938 */
	virtual void OnExitFinished()
	{
		if (m_factory != NULL) {
			m_factory->Stop();
			m_factory = NULL;
		}
		g_targetStack->m_current.m_joinableSession.m_sessionImage.clear();
		ProfilePageBase::OnExitFinished();
	}

	/* 0x8100496e */
	void OnUpdateClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		m_updateBtn->StartSpin();
		if (m_factory != NULL)
			m_factory->ClearAllCells(m_listView);
		cur.m_joinableSession.Reset();
		s_sessionMembersData->m_cache.Clear();
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileSession2Page, int32_t>(
				this, &ProfileSession2Page::OnPanelFetched)));
	}

	/* 0x81004a1c */
	virtual void OnClockChanged()
	{
		if (!AppLaunchIsBusy()) {
			if (m_updateBtn->m_spinning)
				FriendLibCancelActiveTask();
			else
				OnUpdateClick(NULL, 0, NULL, NULL, NULL);
		}
	}

	/* 0x81004a4e */
	void OnJoinClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			 ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ProfileModalShow(
			1, wstring(GetProfileString(IDParam(kRcoStrCheckingSession))), NULL,
			new MemberCallback1<ProfileSession2Page, int32_t>(
				this, &ProfileSession2Page::OnJoinModalClosed));
		FriendLibStartTask(new FetchSessionInvGamesWebApiJob(
			&g_targetStack->m_current,
			new MemberCallback1<ProfileSession2Page, int32_t>(
				this, &ProfileSession2Page::OnInvGamesFetched)));
	}

	/* 0x81004baa */
	ui::ListItem *OnCreateItem(ui::Widget *parent, int32_t segment, void *arg)
	{
		(void)arg;
		if (g_targetStack == NULL || s_sessionMembersData == NULL)
			return NULL;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (segment == 0)
			return CreateSession2DetailCell(parent, cur.m_joinableSession);
		if (segment == 1)
			return CreateSessionJoinCell(parent);
		if (segment == 2)
			return CreateSessionHeaderCell(parent);
		if (segment == 3)
			return CreateSessionMemberItem(parent);
		return NULL;
	}

	/* 0x81004c02 */
	void OnDisposeItem(ui::Widget *widget, int32_t segment, int32_t cell, void *arg)
	{
		(void)arg;
		if (g_targetStack == NULL || s_sessionMembersData == NULL)
			return;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		switch (segment) {
		case -1:
			DisposeSession2Top(widget, cur.m_joinableSession);
			break;
		case 0:
			DisposeSession2Detail(widget);
			break;
		case 1:
			DisposeSessionJoinBtn(widget);
			break;
		case 2:
			DisposeSessionHeader(widget);
			break;
		case 3:
			DisposeSessionMember(widget, s_sessionMembersData->m_cache.GetAt(cell));
			break;
		default:
			break;
		}
	}

	/* 0x81004c6c */
	void OnSelectItem(int32_t index, void *arg)
	{
		(void)arg;
		if (s_sessionMembersData != NULL) {
			SceInt32 ret = s_sessionMembersData->SelectIndex(index);
			if (ret == kErrLibNoMem)
				ProfileErrorShow(kErrStackFull, NULL);
			else if (ret >= 0)
				ExitPage(0);
		}
	}

	/* 0x81004ca8 */
	void OnPanelFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession2Page, int32_t>(
					this, &ProfileSession2Page::OnPanelFetched)));
		} else if (result >= 0) {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
			FriendLibStartTask(new FetchSessionDetailImageWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession2Page, int32_t>(
					this, &ProfileSession2Page::OnSessionFetched)));
		} else {
			m_updateBtn->StopSpin();
			ProfileErrorShow(result, NULL);
		}
	}

	/* 0x81004d84 */
	void OnSessionFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession2Page, int32_t>(
					this, &ProfileSession2Page::OnPanelFetched)));
		} else {
			m_updateBtn->StopSpin();
			if (result >= 0) {
				if (m_factory != NULL)
					m_factory->InsertAllCells(m_listView,
								  &cur.m_joinableSession);
			} else {
				Callback0 *errCb = NULL;
				if (result == kErrWebApiSessionMemberMiss) {
					errCb = new MemberCallback0<ProfileSession2Page>(
						this, &ProfileSession2Page::OnSessionGoneClosed);
				}
				ProfileErrorShow(result, errCb);
			}
		}
	}

	/* 0x81004e58 */
	void OnMembersBatchFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession2Page, int32_t>(
					this, &ProfileSession2Page::OnPanelFetched)));
		} else if (result >= 0) {
			UpdateMemberCells();
		} else {
			if (m_factory != NULL)
				m_factory->ClearAllCells(m_listView);
			cur.m_joinableSession.Reset();
			s_sessionMembersData->m_cache.Clear();
			ProfileErrorShow(result, NULL);
		}
	}

	/* 0x81004f0c */
	void OnInvGamesFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileModalClose(-2);
		if (result == -1)
			return;
		if (result >= 0) {
			AppLaunchEnqueue(new SessionInvAppLaunchJob(
				&g_targetStack->m_current.m_joinableSession, NULL));
		} else {
			Callback0 *errCb = NULL;
			if (result == kErrWebApiSessionMemberMiss) {
				errCb = new MemberCallback0<ProfileSession2Page>(
					this, &ProfileSession2Page::OnSessionGoneClosed);
				result = kErrJgaCancelledByPeer;
			}
			ProfileErrorShow(result, errCb);
		}
	}

	/* 0x81004fa0 */
	void OnJoinModalClosed(int32_t result, void *arg)
	{
		(void)arg;
		if (result == -1)
			FriendLibCancelActiveTask();
	}

	/* 0x81004fae */
	void OnSessionGoneClosed(void *arg)
	{
		(void)arg;
		ExitPage(2);
	}

	ProfileHeader m_header;
	ui::ListView *m_listView;
	UpdateButtonWidget *m_updateBtn;
	SessionListItemFactory *m_factory;
};
typedef char ProfileSession2PageSize[sizeof(ProfileSession2Page) == 68 ? 1 : -1];

/* 76B: ProfileMyHistoryPage — Shared played-with games list (0x81004fbc..0x81005a68) */
class ProfileMyHistoryPage : public ProfilePageBase {
public:
	/* 0x81004fbc */
	__attribute__((noinline)) ProfileMyHistoryPage()
		: ProfilePageBase(IDParam(kRcoPageHistory)),
		  m_header(),
		  m_listView(NULL),
		  m_updateBtn(NULL),
		  m_emptyText(NULL),
		  m_savedTopIndex(-1),
		  m_factory(NULL)
	{
	}
	virtual ~ProfileMyHistoryPage() {}

	/* 0x81005064 */
	virtual void OnOpen()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}

		m_listView = static_cast<ui::ListView *>(
			m_page->FindChild(IDParam(kRcoWidgetListView), 0));
		m_updateBtn = static_cast<UpdateButtonWidget *>(
			m_page->FindChild(IDParam(kRcoWidgetUpdateBtn), 0));
		m_emptyText = m_page->FindChild(IDParam(kRcoWidgetEmptyText), 0);

		m_factory = new ProfileListItemFactory(
			new MemberFuncCallback1<ProfileMyHistoryPage, ui::ListItem *, ui::Widget *>(
				this, &ProfileMyHistoryPage::OnCreateItem),
			new MemberCallback2<ProfileMyHistoryPage, ui::Widget *, int32_t>(
				this, &ProfileMyHistoryPage::OnBindItem),
			new MemberCallback2<ProfileMyHistoryPage, ui::Widget *, int32_t>(
				this, &ProfileMyHistoryPage::OnDisposeItem),
			new MemberCallback1<ProfileMyHistoryPage, int32_t>(
				this, &ProfileMyHistoryPage::OnSelectItem));
		m_listView->SetItemFactory(m_factory);
		m_listView->InsertSegment(0, 1);

		m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
		m_updateBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileMyHistoryPage>(
				this, &ProfileMyHistoryPage::OnUpdateClick),
			false);
		m_updateBtn->StartSpin();
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileMyHistoryPage, int32_t>(
				this, &ProfileMyHistoryPage::OnPanelFetched)));
	}

	/* 0x81005484 */
	void OnBindItem(ui::Widget *widget, int32_t index, void *arg)
	{
		(void)arg;
		if (g_targetStack != NULL && s_myHistoryData != NULL) {
			const HistoryListItem &item = s_myHistoryData->m_cache.GetAt(index);
			BindMyHistoryItem(widget, item);
			if (!item.m_valid && !FriendLibIsTaskRunning()) {
				FriendLibStartTask(new FetchHistoryTask(
					&g_targetStack->m_current, &s_myHistoryData->m_cache,
					index,
					new MemberCallback1<ProfileMyHistoryPage, int32_t>(
						this, &ProfileMyHistoryPage::OnListFetched)));
			}
		}
	}

	/* 0x81005530 */
	__attribute__((noinline)) void UpdateListView()
	{
		m_listView->BlockSync();
		int32_t total = s_myHistoryData->m_cache.m_totalCount;
		int32_t curNum = m_listView->GetCellNum(0);
		if (total > 0) {
			m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
			m_listView->Show(0xff, NULL, NULL, 0.0f);
		} else {
			m_listView->Hide(0xff, NULL, NULL, 0.0f);
			m_emptyText->Show(0xff, NULL, NULL, 0.0f);
			total = 0;
		}
		if (curNum < total)
			m_listView->InsertCell(0, curNum, static_cast<uint32_t>(total - curNum));
		else if (curNum > total)
			m_listView->DeleteCell(0, total, static_cast<uint32_t>(curNum - total));

		int32_t genNum = m_listView->GetGeneratedNum();
		for (int32_t i = 0; i < genNum; ++i) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL)
				OnBindItem(item->GetChild(0), item->GetCellIndex(), NULL);
		}
		m_listView->UnblockSync();
	}

	/* 0x810056f4 */
	virtual void OnExitFinished()
	{
		if (m_factory != NULL) {
			m_factory->Stop();
			m_factory = NULL;
		}
		ProfilePageBase::OnExitFinished();
	}

	/* 0x8100570c */
	void OnUpdateClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		m_updateBtn->StartSpin();
		ui::ListItem *topItem = m_listView->ScePafWidget_E744731A(0);
		m_savedTopIndex = (topItem != NULL) ? topItem->GetCellIndex() : 0;
		m_listView->DeleteCell(0, 0, static_cast<uint32_t>(m_listView->GetCellNum(0)));
		s_myHistoryData->m_cache.Clear();
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileMyHistoryPage, int32_t>(
				this, &ProfileMyHistoryPage::OnPanelFetched)));
	}

	/* 0x810057c8 */
	virtual void OnClockChanged()
	{
		if (m_updateBtn->m_spinning)
			FriendLibCancelActiveTask();
		else
			OnUpdateClick(NULL, 0, NULL, NULL, NULL);
	}

	/* 0x810057ee */
	ui::ListItem *OnCreateItem(ui::Widget *parent, void *arg)
	{
		(void)arg;
		return CreateMyHistoryItem(parent);
	}

	/* 0x810057f8 */
	void OnDisposeItem(ui::Widget *widget, int32_t index, void *arg)
	{
		(void)arg;
		if (s_myHistoryData != NULL)
			DisposeMyHistoryItem(widget, s_myHistoryData->m_cache.GetAt(index));
	}

	/* 0x8100581a */
	void OnSelectItem(int32_t index, void *arg)
	{
		(void)arg;
		if (s_myHistoryData != NULL) {
			SceInt32 ret = s_myHistoryData->SelectIndex(index);
			if (ret == kErrLibNoMem)
				ProfileErrorShow(kErrStackFull, NULL);
			else if (ret >= 0)
				ExitPage(0);
		}
	}

	/* 0x81005856 */
	void OnPanelFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileMyHistoryPage, int32_t>(
					this, &ProfileMyHistoryPage::OnPanelFetched)));
		} else if (result >= 0) {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
			int32_t startIdx = m_savedTopIndex;
			if (startIdx < 0) {
				ui::listview::ListPos pos = m_listView->GetGeneratedPos(0);
				ui::ListItem *item =
					m_listView->GetListItem(pos.m_segment, pos.m_cell);
				startIdx = (item != NULL) ? item->GetCellIndex() : 0;
			}
			FriendLibStartTask(new FetchHistoryTask(
				&cur, &s_myHistoryData->m_cache, startIdx,
				new MemberCallback1<ProfileMyHistoryPage, int32_t>(
					this, &ProfileMyHistoryPage::OnListFetched)));
		} else {
			m_updateBtn->StopSpin();
			ProfileErrorShow(result, NULL);
		}
	}

	/* 0x8100599a */
	void OnListFetched(int32_t result, void *arg)
	{
		(void)arg;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&g_targetStack->m_current,
				new MemberCallback1<ProfileMyHistoryPage, int32_t>(
					this, &ProfileMyHistoryPage::OnPanelFetched)));
		} else {
			m_updateBtn->StopSpin();
			if (result >= 0) {
				UpdateListView();
				if (m_savedTopIndex >= 0) {
					m_listView->SetFocus(
						0, m_savedTopIndex,
						ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
					m_savedTopIndex = -1;
				}
			} else {
				m_listView->DeleteCell(
					0, 0, static_cast<uint32_t>(m_listView->GetCellNum(0)));
				s_myHistoryData->m_cache.Clear();
				ProfileErrorShow(result, NULL);
			}
		}
	}

	ProfileHeader m_header;
	ui::ListView *m_listView;
	UpdateButtonWidget *m_updateBtn;
	ui::Widget *m_emptyText;
	int32_t m_savedTopIndex;
	ProfileListItemFactory *m_factory;
};
typedef char ProfileMyHistoryPageSize[sizeof(ProfileMyHistoryPage) == 76 ? 1 : -1];

/* 64B: ProfileMyHistoryDetailPage (0x81005a68..0x810064e0) */
class ProfileMyHistoryDetailPage : public ProfilePageBase {
public:
	/* 0x81005a68 */
	__attribute__((noinline)) ProfileMyHistoryDetailPage()
		: ProfilePageBase(IDParam(kRcoPageMyHistoryDetail)),
		  m_header(),
		  m_scrollView(NULL),
		  m_reservedWidget(NULL)
	{
	}
	virtual ~ProfileMyHistoryDetailPage() {}

	/* 0x81005b0c */
	virtual void OnOpen()
	{
		const HistoryListItem &item = s_myHistoryData->GetSelected();

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		m_scrollView = static_cast<ui::ScrollView *>(
			m_page->FindChild(IDParam(kRcoWidgetScrollView), 0));
		ui::Widget *contentBox = m_scrollView->FindChild(IDParam(kRcoWidgetDetailBox), 0);

		ui::Widget *icon = m_page->FindChild(IDParam(kRcoWidgetDetailIcon), 0);
		if (icon != NULL) {
			icon->SetTexture(GetProfileTexture(IDParam(kRcoTexDefaultGameIcon)));
			if (!item.m_iconPath.empty())
				FriendLibRequestWidgetImage(item.m_iconPath.c_str(), icon);
		}

		ui::Widget *titleText = m_page->FindChild(IDParam(kRcoWidgetDetailTitle), 0);
		if (titleText != NULL) {
			titleText->Hide(0xff, NULL, NULL, 0.0f);
			titleText->AddEventListener(
				ui::Handler::CB_STATE_READY,
				new CardEventListener<ProfileMyHistoryDetailPage>(
					this, &ProfileMyHistoryDetailPage::OnTitleResize,
					contentBox),
				false);
			wstring titleW;
			common::Utf8ToUtf16(item.m_titleName, &titleW);
			titleText->SetString(wstring(titleW.c_str()));
		}

		ui::Widget *dateText = m_page->FindChild(IDParam(kRcoWidgetDetailDate), 0);
		if (dateText != NULL) {
			dateText->Hide(0xff, NULL, NULL, 0.0f);
			dateText->AddEventListener(
				ui::Handler::CB_STATE_READY,
				new CardEventListener<ProfileMyHistoryDetailPage>(
					this, &ProfileMyHistoryDetailPage::OnBodyResize,
					contentBox),
				false);
			paf::rtc::Tick tick = item.m_timestamp;
			wstring dateW = shellTickText(&tick, true);
			dateText->SetString(dateW);
		}

		ui::Widget *descText = m_page->FindChild(IDParam(kRcoWidgetDetailDesc), 0);
		if (descText != NULL) {
			descText->Hide(0xff, NULL, NULL, 0.0f);
			descText->AddEventListener(
				ui::Handler::CB_STATE_READY,
				new CardEventListener<ProfileMyHistoryDetailPage>(
					this, &ProfileMyHistoryDetailPage::OnBodyResize,
					contentBox),
				false);
			if (!item.m_comment.empty()) {
				wstring descW;
				common::Utf8ToUtf16(item.m_comment, &descW);
				descText->SetString(wstring(descW.c_str()));
			} else {
				descText->SetString(
					wstring(GetProfileString(IDParam(kRcoStrNoDescription))));
			}
		}

		ui::Widget *sv = m_page->FindChild(IDParam(kRcoWidgetScrollView), 0);
		static_cast<ui::Widget *>(sv)->SetFocus(
			static_cast<ui::Widget::SetFocusInfo *>(NULL));
	}

	/* 0x810062c6 */
	void OnTitleResize(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)type;
		(void)e;
		ui::Text *text = static_cast<ui::Text *>(self);
		ui::Widget *box = static_cast<ui::Widget *>(userData);
		uint32_t lines = 0;
		if (text->GetLineCount(lines) >= 0) {
			if (lines > 1u) {
				text->SetPos(math::v4(-298.0f, -25.0f, 0.0f, 0.0f), NULL, 0,
					     0x10000, 0.0f, NULL, NULL);
				float lineHeight = 0.0f;
				text->GetLayoutAttribute(
					static_cast<graph::TextLayoutAttribute>(5), lineHeight);
				math::v4 extra(0.0f, static_cast<float>(lines - 1u) * lineHeight,
					       0.0f, 0.0f);
				math::v4 nextSize = *box->GetSize(0) + extra;
				box->SetSize(nextSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);
			}
			text->Show(0xff, NULL, NULL, 0.0f);
			text->DeleteEventListener(ui::Handler::CB_STATE_READY, listener);
		}
	}

	/* 0x810063f8 */
	void OnBodyResize(ui::EventListener *listener, int32_t type, ui::Handler *self,
			  ui::Event *e, void *userData)
	{
		(void)type;
		(void)e;
		ui::Text *text = static_cast<ui::Text *>(self);
		ui::Widget *box = static_cast<ui::Widget *>(userData);
		uint32_t lines = 0;
		if (text->GetLineCount(lines) >= 0) {
			if (lines > 1u) {
				float lineHeight = 0.0f;
				text->GetLayoutAttribute(
					static_cast<graph::TextLayoutAttribute>(5), lineHeight);
				math::v4 extra(0.0f, static_cast<float>(lines - 1u) * lineHeight,
					       0.0f, 0.0f);
				math::v4 nextSize = *box->GetSize(0) + extra;
				box->SetSize(nextSize, NULL, 0, 0x10004, 0.0f, NULL, NULL);
			}
			text->Show(0xff, NULL, NULL, 0.0f);
			text->DeleteEventListener(ui::Handler::CB_STATE_READY, listener);
		}
	}

	ProfileHeader m_header;
	ui::ScrollView *m_scrollView;
	ui::Widget *m_reservedWidget;
};
typedef char ProfileMyHistoryDetailPageSize[sizeof(ProfileMyHistoryDetailPage) == 64 ? 1 : -1];

/* 80B: ProfileHistoryPage — Players met history list with clear option (0x810064e0..0x81007548) */
class ProfileHistoryPage : public ProfilePageBase {
public:
	/* 0x810064e0 */
	__attribute__((noinline)) ProfileHistoryPage()
		: ProfilePageBase(IDParam(kRcoPageHistory)),
		  m_header(),
		  m_listView(NULL),
		  m_updateBtn(NULL),
		  m_emptyText(NULL),
		  m_savedTopIndex(-1),
		  m_factory(NULL),
		  m_clearing(false)
	{
	}
	virtual ~ProfileHistoryPage() {}

	/* 0x8100658c */
	virtual void OnOpen()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}

		m_listView = static_cast<ui::ListView *>(
			m_page->FindChild(IDParam(kRcoWidgetListView), 0));
		m_updateBtn = static_cast<UpdateButtonWidget *>(
			m_page->FindChild(IDParam(kRcoWidgetUpdateBtn), 0));
		m_emptyText = m_page->FindChild(IDParam(kRcoWidgetEmptyText), 0);

		m_factory = new ProfileListItemFactory(
			new MemberFuncCallback1<ProfileHistoryPage, ui::ListItem *, ui::Widget *>(
				this, &ProfileHistoryPage::OnCreateItem),
			new MemberCallback2<ProfileHistoryPage, ui::Widget *, int32_t>(
				this, &ProfileHistoryPage::OnBindItem),
			new MemberCallback2<ProfileHistoryPage, ui::Widget *, int32_t>(
				this, &ProfileHistoryPage::OnDisposeItem),
			new MemberCallback1<ProfileHistoryPage, int32_t>(
				this, &ProfileHistoryPage::OnSelectItem));
		m_listView->SetItemFactory(m_factory);
		m_listView->InsertSegment(0, 1);

		math::v4 barMargin = m_listView->m_vertical_bar_margin;
		barMargin.set_y(84.0f);
		m_listView->SetVerticalBarMargin(barMargin);

		m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
		m_updateBtn->SetFocusDirectionWidget(1, ProfileHeaderBarGetButton(2));
		m_updateBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileHistoryPage>(
				this, &ProfileHistoryPage::OnUpdateClick),
			false);
		m_updateBtn->StartSpin();
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileHistoryPage, int32_t>(
				this, &ProfileHistoryPage::OnPanelFetched)));
	}

	/* 0x810069ee */
	void OnBindItem(ui::Widget *widget, int32_t index, void *arg)
	{
		(void)arg;
		if (g_targetStack != NULL && s_historyData != NULL) {
			const MyHistoryListItem &item = s_historyData->m_cache.GetAt(index);
			BindHistoryItem(widget, item);
			if (item.m_relation == 0 && !FriendLibIsTaskRunning()) {
				FriendLibStartTask(new FetchMyHistoryTask(
					&s_historyData->m_cache, index,
					new MemberCallback1<ProfileHistoryPage, int32_t>(
						this, &ProfileHistoryPage::OnListFetched)));
			}
		}
	}

	/* 0x81006a8e */
	__attribute__((noinline)) void UpdateListView()
	{
		m_listView->BlockSync();
		int32_t total = s_historyData->m_cache.m_totalCount;
		int32_t curNum = m_listView->GetCellNum(0);
		if (total > 0) {
			m_emptyText->Hide(0xff, NULL, NULL, 0.0f);
			m_listView->Show(0xff, NULL, NULL, 0.0f);
			m_header.SetOptionVisible(true);
		} else {
			m_listView->Hide(0xff, NULL, NULL, 0.0f);
			m_emptyText->Show(0xff, NULL, NULL, 0.0f);
			m_header.SetOptionVisible(false);
			total = 0;
		}
		if (curNum < total)
			m_listView->InsertCell(0, curNum, static_cast<uint32_t>(total - curNum));
		else if (curNum > total)
			m_listView->DeleteCell(0, total, static_cast<uint32_t>(curNum - total));

		int32_t genNum = m_listView->GetGeneratedNum();
		for (int32_t i = 0; i < genNum; ++i) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL)
				OnBindItem(item->GetChild(0), item->GetCellIndex(), NULL);
		}
		m_listView->UnblockSync();
	}

	/* 0x81006c6e */
	virtual void OnExitFinished()
	{
		if (m_factory != NULL) {
			m_factory->Stop();
			m_factory = NULL;
		}
		ProfilePageBase::OnExitFinished();
	}

	/* 0x81006c86 */
	virtual void OnHeaderButton(int32_t buttonId, void *userArg)
	{
		if (m_result != 0x7FFFFFFF)
			return;
		if (buttonId == 2) {
			PopupListOpenArg arg;
			arg.plugin = GetFriendProfilePlugin();
			arg.anchorWidget = ProfileHeaderBarGetButton(2);
			arg.callback = new MemberCallback1<ProfileHistoryPage, int32_t>(
				this, &ProfileHistoryPage::OnOptionSelected);
			arg.items.resize(1);
			arg.items[0].text = wstring(
				GetProfileString(IDParam(kRcoStrClearHistoryOpt)));
			arg.items[0].disabled = false;
			arg.items[0].hasSubMenu = false;
			arg.items[0].value = 0;
			FriendLibPopupOpen(arg);
			return;
		}
		ProfilePageBase::OnHeaderButton(buttonId, userArg);
	}

	/* 0x81006e2a */
	void OnUpdateClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		m_updateBtn->StartSpin();
		m_header.SetOptionVisible(false);
		ui::ListItem *topItem = m_listView->ScePafWidget_E744731A(0);
		m_savedTopIndex = (topItem != NULL) ? topItem->GetCellIndex() : 0;
		m_listView->DeleteCell(0, 0, static_cast<uint32_t>(m_listView->GetCellNum(0)));
		s_historyData->m_cache.Clear();
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileHistoryPage, int32_t>(
				this, &ProfileHistoryPage::OnPanelFetched)));
	}

	/* 0x81006ef0 */
	virtual void OnClockChanged()
	{
		if (!m_clearing) {
			if (m_updateBtn->m_spinning)
				FriendLibCancelActiveTask();
			else
				OnUpdateClick(NULL, 0, NULL, NULL, NULL);
		}
	}

	/* 0x81006f1c */
	ui::ListItem *OnCreateItem(ui::Widget *parent, void *arg)
	{
		(void)arg;
		return CreateHistoryItem(parent);
	}

	/* 0x81006f26 */
	void OnDisposeItem(ui::Widget *widget, int32_t index, void *arg)
	{
		(void)arg;
		if (s_historyData != NULL)
			DisposeHistoryItem(widget, s_historyData->m_cache.GetAt(index));
	}

	/* 0x81006f48 */
	void OnSelectItem(int32_t index, void *arg)
	{
		(void)arg;
		if (s_historyData != NULL) {
			SceInt32 ret = s_historyData->SelectIndex(index);
			if (ret == kErrLibNoMem)
				ProfileErrorShow(kErrStackFull, NULL);
			else if (ret >= 0)
				ExitPage(0);
		}
	}

	/* 0x81006f84 */
	void OnPanelFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			if (m_clearing) {
				FriendLibStartTask(new ClearHistoryTask(
					new MemberCallback1<ProfileHistoryPage, int32_t>(
						this, &ProfileHistoryPage::OnHistoryCleared)));
			} else {
				FriendLibStartTask(new FetchProfilePanelWebApiJob(
					&cur,
					new MemberCallback1<ProfileHistoryPage, int32_t>(
						this, &ProfileHistoryPage::OnPanelFetched)));
			}
		} else if (result >= 0) {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
			int32_t startIdx = m_savedTopIndex;
			if (startIdx < 0) {
				ui::listview::ListPos pos = m_listView->GetGeneratedPos(0);
				ui::ListItem *item =
					m_listView->GetListItem(pos.m_segment, pos.m_cell);
				startIdx = (item != NULL) ? item->GetCellIndex() : 0;
			}
			FriendLibStartTask(new FetchMyHistoryTask(
				&s_historyData->m_cache, startIdx,
				new MemberCallback1<ProfileHistoryPage, int32_t>(
					this, &ProfileHistoryPage::OnListFetched)));
		} else {
			m_updateBtn->StopSpin();
			ProfileErrorShow(result, NULL);
		}
	}

	/* 0x8100711c */
	void OnListFetched(int32_t result, void *arg)
	{
		(void)arg;
		if (result == -1) {
			if (m_clearing) {
				FriendLibStartTask(new ClearHistoryTask(
					new MemberCallback1<ProfileHistoryPage, int32_t>(
						this, &ProfileHistoryPage::OnHistoryCleared)));
			} else {
				FriendLibStartTask(new FetchProfilePanelWebApiJob(
					&g_targetStack->m_current,
					new MemberCallback1<ProfileHistoryPage, int32_t>(
						this, &ProfileHistoryPage::OnPanelFetched)));
			}
		} else {
			m_updateBtn->StopSpin();
			if (result >= 0) {
				UpdateListView();
				if (m_savedTopIndex >= 0) {
					m_listView->SetFocus(
						0, m_savedTopIndex,
						ui::ListView::FOCUS_ALIGN_TYPE_HEAD, NULL);
					m_savedTopIndex = -1;
				}
			} else {
				m_listView->DeleteCell(
					0, 0, static_cast<uint32_t>(m_listView->GetCellNum(0)));
				s_historyData->m_cache.Clear();
				m_header.SetOptionVisible(false);
				ProfileErrorShow(result, NULL);
			}
		}
	}

	/* 0x81007248 */
	void OnHistoryCleared(int32_t result, void *arg)
	{
		(void)arg;
		ProfileModalClose(-2);
		m_clearing = false;
		if (result < 0) {
			ProfileErrorShow(result, NULL);
			return;
		}
		m_updateBtn->StartSpin();
		m_header.SetOptionVisible(false);
		m_listView->DeleteCell(0, 0, static_cast<uint32_t>(m_listView->GetCellNum(0)));
		s_historyData->m_cache.Clear();
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&g_targetStack->m_current,
			new MemberCallback1<ProfileHistoryPage, int32_t>(
				this, &ProfileHistoryPage::OnPanelFetched)));
	}

	/* 0x81007312 */
	void OnOptionSelected(int32_t index, void *arg)
	{
		(void)arg;
		if (index >= 0) {
			ProfileModalShow(
				3, wstring(GetProfileString(IDParam(kRcoStrClearHistoryMsg))),
				NULL,
				new MemberCallback1<ProfileHistoryPage, int32_t>(
					this, &ProfileHistoryPage::OnClearConfirmed));
		}
	}

	/* 0x8100740e */
	void OnClearConfirmed(int32_t result, void *arg)
	{
		(void)arg;
		if (result != 0)
			return;
		ProfileModalShow(0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				 NULL, NULL);
		m_clearing = true;
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
		} else {
			FriendLibStartTask(new ClearHistoryTask(
				new MemberCallback1<ProfileHistoryPage, int32_t>(
					this, &ProfileHistoryPage::OnHistoryCleared)));
		}
	}

	ProfileHeader m_header;
	ui::ListView *m_listView;
	UpdateButtonWidget *m_updateBtn;
	ui::Widget *m_emptyText;
	int32_t m_savedTopIndex;
	ProfileListItemFactory *m_factory;
	bool m_clearing;
};
typedef char ProfileHistoryPageSize[sizeof(ProfileHistoryPage) == 80 ? 1 : -1];

/* 68B: ProfileSession1Page — Party session detail page (0x81007824..0x810083a8) */
class ProfileSession1Page : public ProfilePageBase {
public:
	/* 0x81007824 */
	__attribute__((noinline)) ProfileSession1Page()
		: ProfilePageBase(IDParam(kRcoPageSession)),
		  m_header(),
		  m_listView(NULL),
		  m_updateBtn(NULL),
		  m_factory(NULL)
	{
	}
	virtual ~ProfileSession1Page() {}

	/* 0x810078c8 */
	virtual void OnOpen()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = true;
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}

		m_listView = static_cast<ui::ListView *>(
			m_page->FindChild(IDParam(kRcoWidgetListView), 0));
		m_updateBtn = static_cast<UpdateButtonWidget *>(
			m_page->FindChild(IDParam(kRcoWidgetUpdateBtn), 0));

		m_factory = new SessionListItemFactory(
			new MemberFuncCallback2<ProfileSession1Page, ui::ListItem *, ui::Widget *,
						int32_t>(
				this, &ProfileSession1Page::OnCreateItem),
			new MemberCallback3<ProfileSession1Page, ui::Widget *, int32_t, int32_t>(
				this, &ProfileSession1Page::OnBindItem),
			new MemberCallback3<ProfileSession1Page, ui::Widget *, int32_t, int32_t>(
				this, &ProfileSession1Page::OnDisposeItem),
			new MemberCallback1<ProfileSession1Page, int32_t>(
				this, &ProfileSession1Page::OnSelectItem));
		m_listView->SetItemFactory(m_factory);
		m_listView->InsertSegment(0, 4);
		if (IsProfileAppMode())
			m_listView->m_clip_mode = 1;

		m_updateBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileSession1Page>(
				this, &ProfileSession1Page::OnUpdateClick),
			false);
		static_cast<ui::Widget *>(m_listView)->SetFocus(
			static_cast<ui::Widget::SetFocusInfo *>(NULL));
		m_updateBtn->StartSpin();
		cur.m_primarySession.Reset();
		s_sessionMembersData->m_cache.Clear();
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileSession1Page, int32_t>(
				this, &ProfileSession1Page::OnPanelFetched)));
	}

	/* 0x81007c76 */
	void OnBindItem(ui::Widget *widget, int32_t segment, int32_t cell, void *arg)
	{
		(void)arg;
		if (g_targetStack == NULL || s_sessionMembersData == NULL)
			return;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		switch (segment) {
		case -1:
			BindSession1Top(widget, cur.m_primarySession);
			break;
		case 0:
			BindSession1Detail(widget, cur.m_primarySession);
			break;
		case 1:
			BindSessionJoinBtn(
				widget,
				new CardEventListener<ProfileSession1Page>(
					this, &ProfileSession1Page::OnJoinClick));
			break;
		case 2:
			BindSessionHeaderText(widget, IDParam(kRcoStrSession1Members));
			break;
		case 3: {
			const SessionMemberListItem &member =
				s_sessionMembersData->m_cache.GetAt(cell);
			if (member.m_npId.handle.data[0] != '\0') {
				BindSessionMemberFull(widget, member);
			} else {
				BindSessionMemberBasic(
					widget,
					cur.m_primarySession.m_members[static_cast<size_t>(cell)]);
			}
			if (member.m_npId.handle.data[0] == '\0' && !FriendLibIsTaskRunning()) {
				FriendLibStartTask(new FetchProfilesBatchWebApiJob(
					&cur, &s_sessionMembersData->m_cache, cell,
					new MemberCallback1<ProfileSession1Page, int32_t>(
						this,
						&ProfileSession1Page::OnMembersBatchFetched)));
			}
			break;
		}
		default:
			break;
		}
	}

	/* 0x81007e34 */
	__attribute__((noinline)) void UpdateMemberCells()
	{
		m_listView->BlockSync();
		int32_t total = static_cast<int32_t>(
			g_targetStack->m_current.m_primarySession.m_members.size());
		int32_t curNum = m_listView->GetCellNum(3);
		if (curNum < total)
			m_listView->InsertCell(0, curNum, static_cast<uint32_t>(total - curNum));
		else if (curNum > total)
			m_listView->DeleteCell(0, total, static_cast<uint32_t>(curNum - total));

		int32_t genNum = m_listView->GetGeneratedNum();
		for (int32_t i = 0; i < genNum; ++i) {
			ui::listview::ListPos pos = m_listView->GetGeneratedPos(i);
			ui::ListItem *item = m_listView->GetListItem(pos.m_segment, pos.m_cell);
			if (item != NULL && item->GetSegmentIndex() == 3)
				OnBindItem(item->GetChild(0), 3, item->GetCellIndex(), NULL);
		}
		m_listView->UnblockSync();
	}

	/* 0x81007f18 */
	virtual void OnExitFinished()
	{
		if (m_factory != NULL) {
			m_factory->Stop();
			m_factory = NULL;
		}
		ProfilePageBase::OnExitFinished();
	}

	/* 0x81007f30 */
	void OnUpdateClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		m_updateBtn->StartSpin();
		if (m_factory != NULL)
			m_factory->ClearAllCells(m_listView);
		cur.m_primarySession.Reset();
		s_sessionMembersData->m_cache.Clear();
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		FriendLibStartTask(new FetchProfilePanelWebApiJob(
			&cur,
			new MemberCallback1<ProfileSession1Page, int32_t>(
				this, &ProfileSession1Page::OnPanelFetched)));
	}

	/* 0x81007fde */
	virtual void OnClockChanged()
	{
		if (!AppLaunchIsBusy()) {
			if (m_updateBtn->m_spinning)
				FriendLibCancelActiveTask();
			else
				OnUpdateClick(NULL, 0, NULL, NULL, NULL);
		}
	}

	/* 0x81008010 */
	void OnJoinClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			 ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		AppLaunchEnqueue(new PartyAppLaunchJob(&g_targetStack->m_current, NULL));
	}

	/* 0x8100803c */
	ui::ListItem *OnCreateItem(ui::Widget *parent, int32_t segment, void *arg)
	{
		(void)arg;
		if (g_targetStack == NULL || s_sessionMembersData == NULL)
			return NULL;
		if (segment == 0)
			return CreateSession1DetailCell(parent);
		if (segment == 1)
			return CreateSessionJoinCell(parent);
		if (segment == 2)
			return CreateSessionHeaderCell(parent);
		if (segment == 3)
			return CreateSessionMemberItem(parent);
		return NULL;
	}

	/* 0x81008090 */
	void OnDisposeItem(ui::Widget *widget, int32_t segment, int32_t cell, void *arg)
	{
		(void)arg;
		if (g_targetStack == NULL || s_sessionMembersData == NULL)
			return;
		switch (segment) {
		case -1:
			DisposeSession1Top(widget);
			break;
		case 0:
			DisposeSession1Detail(widget);
			break;
		case 1:
			DisposeSessionJoinBtn(widget);
			break;
		case 2:
			DisposeSessionHeader(widget);
			break;
		case 3:
			DisposeSessionMember(widget, s_sessionMembersData->m_cache.GetAt(cell));
			break;
		default:
			break;
		}
	}

	/* 0x810080fa */
	void OnSelectItem(int32_t index, void *arg)
	{
		(void)arg;
		if (s_sessionMembersData != NULL) {
			SceInt32 ret = s_sessionMembersData->SelectIndex(index);
			if (ret == kErrLibNoMem)
				ProfileErrorShow(kErrStackFull, NULL);
			else if (ret >= 0)
				ExitPage(0);
		}
	}

	/* 0x81008136 */
	void OnPanelFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession1Page, int32_t>(
					this, &ProfileSession1Page::OnPanelFetched)));
		} else if (result >= 0) {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
			FriendLibStartTask(new FetchSessionMembersWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession1Page, int32_t>(
					this, &ProfileSession1Page::OnSessionFetched)));
		} else {
			m_updateBtn->StopSpin();
			ProfileErrorShow(result, NULL);
		}
	}

	/* 0x81008212 */
	void OnSessionFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession1Page, int32_t>(
					this, &ProfileSession1Page::OnPanelFetched)));
		} else {
			m_updateBtn->StopSpin();
			if (result >= 0) {
				if (m_factory != NULL)
					m_factory->InsertAllCells(m_listView,
								  &cur.m_primarySession);
			} else {
				Callback0 *errCb = NULL;
				if (result == kErrWebApiSessionMemberMiss) {
					errCb = new MemberCallback0<ProfileSession1Page>(
						this, &ProfileSession1Page::OnSessionGoneClosed);
				}
				ProfileErrorShow(result, errCb);
			}
		}
	}

	/* 0x810082e6 */
	void OnMembersBatchFetched(int32_t result, void *arg)
	{
		(void)arg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		if (result == -1) {
			FriendLibStartTask(new FetchProfilePanelWebApiJob(
				&cur,
				new MemberCallback1<ProfileSession1Page, int32_t>(
					this, &ProfileSession1Page::OnPanelFetched)));
		} else if (result >= 0) {
			UpdateMemberCells();
		} else {
			if (m_factory != NULL)
				m_factory->ClearAllCells(m_listView);
			cur.m_primarySession.Reset();
			s_sessionMembersData->m_cache.Clear();
			ProfileErrorShow(result, NULL);
		}
	}

	/* 0x8100839a */
	void OnSessionGoneClosed(void *arg)
	{
		(void)arg;
		ExitPage(2);
	}

	ProfileHeader m_header;
	ui::ListView *m_listView;
	UpdateButtonWidget *m_updateBtn;
	SessionListItemFactory *m_factory;
};
typedef char ProfileSession1PageSize[sizeof(ProfileSession1Page) == 68 ? 1 : -1];

/* 72B: ProfileMainPage — Main profile screen with 9 card segments (0x810083a8..0x8100a5d4) */
class ProfileMainPage : public ProfilePageBase {
public:
	/* 0x810083a8 */
	__attribute__((noinline)) ProfileMainPage()
		: ProfilePageBase(IDParam(kRcoPageMain)),
		  m_header(),
		  m_listView(NULL),
		  m_updateBtn(NULL),
		  m_factory(NULL),
		  m_busyOp(false)
	{
	}
	virtual ~ProfileMainPage() {}

	/* 0x81008450 */
	virtual void OnOpen()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;

		ProfileHeaderParam hdrParam;
		hdrParam.showClose = true;
		hdrParam.showBack = g_targetStack->HasBack();
		hdrParam.showOption = false;
		hdrParam.callback = new MemberCallback1<ProfilePageBase, int32_t>(
			this, &ProfilePageBase::OnHeaderButton);
		m_header.Configure(hdrParam);

		if (cur.m_relation == 0 && cur.m_panelBgColor == FRIEND_SELECT_DEFAULT_PANEL_COLOR) {
			paf::string emptyUrl;
			ProfileBgApply(0, emptyUrl);
		} else {
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
		}

		m_listView = static_cast<ui::ListView *>(
			m_page->FindChild(IDParam(kRcoWidgetListView), 0));
		m_updateBtn = static_cast<UpdateButtonWidget *>(
			m_page->FindChild(IDParam(kRcoWidgetUpdateBtn), 0));

		m_factory = new MainPageItemFactory(
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnCardAction));
		m_listView->SetItemFactory(m_factory);
		m_listView->InsertSegment(0, 9);
		math::v2 genMargin(1000.0f, 1000.0f);
		m_listView->SetGenerateMargin(genMargin);
		if (IsProfileAppMode())
			m_listView->m_clip_mode = 1;

		m_updateBtn->AddEventListener(
			ui::ButtonBase::CB_BTN_DECIDE,
			new CardEventListener<ProfileMainPage>(
				this, &ProfileMainPage::OnUpdateClick),
			false);
		static_cast<ui::Widget *>(m_listView)->SetFocus(
			static_cast<ui::Widget::SetFocusInfo *>(NULL));
		m_updateBtn->StartSpin();
		cur.Reset();
		FriendLibStartTask(new FetchProfileWebApiJob(
			&cur,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnProfileFetched)));
	}

	/* 0x8100875c */
	__attribute__((noinline)) void StartRefresh()
	{
		ProfileTargetInfo &cur = g_targetStack->m_current;
		m_updateBtn->StartSpin();
		m_header.SetOptionVisible(false);
		if (m_factory != NULL)
			m_factory->ClearAllCells(m_listView);
		cur.Reset();
		if (FriendLibIsTaskRunning()) {
			FriendLibCancelActiveTask();
			return;
		}
		FriendLibStartTask(new FetchProfileWebApiJob(
			&cur,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnProfileFetched)));
	}

	/* 0x810087f2 */
	virtual void OnExitFinished()
	{
		if (m_factory != NULL) {
			m_factory->Stop();
			m_factory = NULL;
		}
		ProfilePageBase::OnExitFinished();
	}

	/* 0x8100880a */
	virtual void OnHeaderButton(int32_t buttonId, void *userArg)
	{
		if (m_result != 0x7FFFFFFF)
			return;
		if (buttonId == 2) {
			ProfileTargetInfo &cur = g_targetStack->m_current;
			if (cur.m_relation == 0)
				return;

			PopupListOpenArg arg;
			arg.plugin = GetFriendProfilePlugin();
			arg.anchorWidget = ProfileHeaderBarGetButton(2);
			arg.callback = new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnOptionSelected);

			switch (cur.m_relation) {
			case FRIEND_RELATION_SELF:
				arg.items.resize(1);
				arg.items[0].text = wstring(
					GetProfileString(IDParam(kRcoStrOptEditProfile)));
				break;
			case FRIEND_RELATION_FRIEND:
				arg.items.resize(2);
				arg.items[0].text = wstring(
					GetProfileString(IDParam(kRcoStrOptDeleteFriend)));
				arg.items[1].text = wstring(
					GetProfileString(IDParam(kRcoStrOptBlock)));
				break;
			case FRIEND_RELATION_REQUESTING:
				arg.items.resize(2);
				arg.items[0].text = wstring(
					GetProfileString(IDParam(kRcoStrOptCancelRequest)));
				arg.items[1].text = wstring(
					GetProfileString(IDParam(kRcoStrOptBlock)));
				break;
			case FRIEND_RELATION_REQUESTED:
				if (cur.m_hasRequestMessage) {
					arg.items.resize(2);
					arg.items[0].text = wstring(
						GetProfileString(IDParam(kRcoStrOptBlock)));
					arg.items[1].text = wstring(
						GetProfileString(IDParam(kRcoStrOptReport)));
				} else {
					arg.items.resize(1);
					arg.items[0].text = wstring(
						GetProfileString(IDParam(kRcoStrOptBlock)));
				}
				break;
			case FRIEND_RELATION_BLOCKED:
				arg.items.resize(1);
				arg.items[0].text = wstring(
					GetProfileString(IDParam(kRcoStrOptUnblock)));
				break;
			case FRIEND_RELATION_OTHER:
				arg.items.resize(1);
				arg.items[0].text = wstring(
					GetProfileString(IDParam(kRcoStrOptBlock)));
				break;
			default:
				break;
			}
			FriendLibPopupOpen(arg);
			return;
		}
		ProfilePageBase::OnHeaderButton(buttonId, userArg);
	}

	/* 0x810091e0 */
	virtual void OnClockChanged()
	{
		if (!m_busyOp && !AppLaunchIsBusy()) {
			if (m_updateBtn->m_spinning)
				FriendLibCancelActiveTask();
			else
				StartRefresh();
		}
	}

	/* 0x81009208 */
	void OnUpdateClick(ui::EventListener *listener, int32_t type, ui::Handler *self,
			   ui::Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		StartRefresh();
	}

	/* 0x81009210 */
	void OnCardAction(int32_t actionId, void *userArg)
	{
		(void)userArg;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		switch (actionId) {
		case 0:
			ExitPage(0);
			break;
		case 1:
			FriendLibPlayCommonSEWithVolume(0, 1.0f);
			AppLaunchEnqueue(new MessageAppLaunchJob(&cur, NULL));
			break;
		case 2:
			ExitPage(3);
			break;
		case 3:
			ProfileModalShow(
				0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				NULL, NULL);
			m_busyOp = true;
			FriendLibStartTask(new DeleteFriendTask(
				&cur.m_npId,
				new MemberCallback1<ProfileMainPage, int32_t>(
					this, &ProfileMainPage::OnFriendOpDone)));
			break;
		case 4:
			ProfileModalShow(
				0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				NULL, NULL);
			m_busyOp = true;
			FriendLibStartTask(new AcceptFriendRequestTask(
				&cur.m_npId,
				new MemberCallback1<ProfileMainPage, int32_t>(
					this, &ProfileMainPage::OnFriendOpDone)));
			break;
		case 5:
			AppLaunchEnqueue(new JoinablePresenceAppLaunchJob(&cur, NULL));
			break;
		case 6:
			ProfileModalShow(
				1, wstring(GetProfileString(IDParam(kRcoStrCheckingSession))),
				NULL,
				new MemberCallback1<ProfileMainPage, int32_t>(
					this, &ProfileMainPage::OnModalCancelTask));
			FriendLibStartTask(new JoinGameAckTask(
				&cur.m_npId,
				new MemberCallback1<ProfileMainPage, int32_t>(
					this, &ProfileMainPage::OnJgaDone)));
			break;
		case 7:
			ProfileModalShow(
				1, wstring(GetProfileString(IDParam(kRcoStrCheckingSession))),
				NULL,
				new MemberCallback1<ProfileMainPage, int32_t>(
					this, &ProfileMainPage::OnModalCancelTask));
			FriendLibStartTask(new FetchSessionInvGamesWebApiJob(
				&cur,
				new MemberCallback1<ProfileMainPage, int32_t>(
					this, &ProfileMainPage::OnSessionInvDone)));
			break;
		case 8:
			ExitPage(8);
			break;
		case 9:
			AppLaunchEnqueue(new PartyAppLaunchJob(&cur, NULL));
			break;
		case 10:
			ExitPage(9);
			break;
		case 11:
			ExitPage(4);
			break;
		case 12:
			AppLaunchEnqueue(new TrophyCompareAppLaunchJob(&cur, NULL));
			break;
		case 13:
			AppLaunchEnqueue(new NearAppLaunchJob(NULL));
			break;
		case 14:
			ExitPage(5);
			break;
		case 15:
			if (cur.m_relation == FRIEND_RELATION_SELF)
				ExitPage(6);
			else
				ExitPage(7);
			break;
		default:
			break;
		}
	}

	/* 0x81009808 */
	void OnProfileFetched(int32_t result, void *arg)
	{
		(void)arg;
		if (result == -1) {
			FriendLibStartTask(new FetchProfileWebApiJob(
				&g_targetStack->m_current,
				new MemberCallback1<ProfileMainPage, int32_t>(
					this, &ProfileMainPage::OnProfileFetched)));
			return;
		}
		m_updateBtn->StopSpin();
		if (result >= 0) {
			m_header.SetOptionVisible(true);
			ProfileTargetInfo &cur = g_targetStack->m_current;
			ProfileBgApply(cur.m_panelBgColor, cur.m_panelUrl);
			if (m_factory != NULL)
				m_factory->InsertAllCells(m_listView);
			if (!IsProfileNormalMode() && cur.m_relation == FRIEND_RELATION_SELF &&
			    cur.m_panelUrl.empty() && !FriendLibHasShownPanelGuide()) {
				ProfileModalShow(
					5, wstring(), NULL,
					new MemberCallback1<ProfileMainPage, int32_t>(
						this, &ProfileMainPage::OnPanelPromptClosed));
			}
		} else {
			Callback0 *errCb = NULL;
			if (result == kErrWebApiProfileNotFound) {
				errCb = new MemberCallback0<ProfileMainPage>(
					this, &ProfileMainPage::OnNotFoundErrorClosed);
			}
			ProfileErrorShow(result, errCb);
		}
	}

	/* 0x81009996 */
	void OnSessionInvDone(int32_t result, void *arg)
	{
		(void)arg;
		ProfileModalClose(-2);
		if (result == -1)
			return;
		if (result >= 0) {
			AppLaunchEnqueue(new SessionInvAppLaunchJob(
				&g_targetStack->m_current.m_joinableSession, NULL));
		} else {
			Callback0 *errCb = NULL;
			if (result == kErrWebApiSessionMemberMiss) {
				errCb = new MemberCallback0<ProfileMainPage>(
					this, &ProfileMainPage::OnRefreshErrorClosed);
			}
			ProfileErrorShow(result, errCb);
		}
	}

	/* 0x81009a28 */
	void OnNotFoundErrorClosed(void *arg)
	{
		(void)arg;
		if (g_targetStack->HasBack())
			ExitPage(2);
		else
			ExitPage(-3);
	}

	/* 0x81009a5c */
	void OnRefreshErrorClosed(void *arg)
	{
		(void)arg;
		StartRefresh();
	}

	/* 0x81009a64 */
	__attribute__((noinline)) void ConfirmUnblock()
	{
		ProfileModalShow(
			3, wstring(GetProfileString(IDParam(kRcoStrConfirmUnblock))),
			&g_targetStack->m_current,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnUnblockConfirmed));
	}

	/* 0x81009b68 */
	__attribute__((noinline)) void ConfirmBlock()
	{
		ProfileModalShow(
			2, wstring(GetProfileString(IDParam(kRcoStrConfirmBlock))),
			&g_targetStack->m_current,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnBlockConfirmed));
	}

	/* 0x81009c6c */
	__attribute__((noinline)) void ConfirmCancelRequest()
	{
		ProfileModalShow(
			3, wstring(GetProfileString(IDParam(kRcoStrConfirmCancelReq))),
			&g_targetStack->m_current,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnCancelReqConfirmed));
	}

	/* 0x81009d70 */
	__attribute__((noinline)) void ConfirmDeleteFriend()
	{
		ProfileModalShow(
			3, wstring(GetProfileString(IDParam(kRcoStrConfirmDeleteFr))),
			&g_targetStack->m_current,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnDeleteFriendConfirmed));
	}

	/* 0x81009e74 */
	void OnOptionSelected(int32_t index, void *arg)
	{
		(void)arg;
		if (index < 0)
			return;
		ProfileTargetInfo &cur = g_targetStack->m_current;
		switch (cur.m_relation) {
		case FRIEND_RELATION_SELF:
			if (index == 0)
				AppLaunchEnqueue(new SettingsProfileAppLaunchJob(NULL));
			break;
		case FRIEND_RELATION_FRIEND:
			if (index == 0)
				ConfirmDeleteFriend();
			else if (index == 1)
				ConfirmBlock();
			break;
		case FRIEND_RELATION_REQUESTING:
			if (index == 0)
				ConfirmCancelRequest();
			else if (index == 1)
				ConfirmBlock();
			break;
		case FRIEND_RELATION_REQUESTED:
			if (index == 0)
				ConfirmBlock();
			else if (index == 1)
				AppLaunchEnqueue(new GriefReportLaunchJob(&cur, NULL));
			break;
		case FRIEND_RELATION_BLOCKED:
			if (index == 0)
				ConfirmUnblock();
			break;
		case FRIEND_RELATION_OTHER:
			if (index == 0)
				ConfirmBlock();
			break;
		default:
			break;
		}
	}

	/* 0x81009f1e */
	void OnCancelReqConfirmed(int32_t result, void *arg)
	{
		(void)arg;
		if (result != 0)
			return;
		ProfileModalShow(0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				 NULL, NULL);
		m_busyOp = true;
		FriendLibStartTask(new DeleteFriendTask(
			&g_targetStack->m_current.m_npId,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnFriendOpDone)));
	}

	/* 0x8100a06a */
	void OnDeleteFriendConfirmed(int32_t result, void *arg)
	{
		(void)arg;
		if (result != 0)
			return;
		ProfileModalShow(0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				 NULL, NULL);
		m_busyOp = true;
		FriendLibStartTask(new DeleteFriendTask(
			&g_targetStack->m_current.m_npId,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnFriendOpDone)));
	}

	/* 0x8100a1b6 */
	void OnBlockConfirmed(int32_t result, void *arg)
	{
		(void)arg;
		if (result != 0)
			return;
		ProfileModalShow(0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				 NULL, NULL);
		m_busyOp = true;
		FriendLibStartTask(new BlockUserTask(
			&g_targetStack->m_current.m_npId,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnFriendOpDone)));
	}

	/* 0x8100a302 */
	void OnUnblockConfirmed(int32_t result, void *arg)
	{
		(void)arg;
		if (result != 0)
			return;
		ProfileModalShow(0, wstring(GetProfileString(IDParam(kRcoStrPleaseWait))),
				 NULL, NULL);
		m_busyOp = true;
		FriendLibStartTask(new UnblockUserTask(
			&g_targetStack->m_current.m_npId,
			new MemberCallback1<ProfileMainPage, int32_t>(
				this, &ProfileMainPage::OnFriendOpDone)));
	}

	/* 0x8100a44e */
	void OnModalCancelTask(int32_t result, void *arg)
	{
		(void)arg;
		if (result == -1)
			FriendLibCancelActiveTask();
	}

	/* 0x8100a45c */
	void OnPanelPromptClosed(int32_t result, void *arg)
	{
		(void)arg;
		FriendLibSetShownPanelGuide(true);
		if (result == 0)
			AppLaunchEnqueue(new SettingsPanelAppLaunchJob(NULL));
	}

	/* 0x8100a486 */
	void OnFriendOpDone(int32_t result, void *arg)
	{
		(void)arg;
		ProfileModalClose(-2);
		m_busyOp = false;
		if (result >= 0)
			StartRefresh();
		else
			ProfileErrorShow(result, NULL);
	}

	/* 0x8100a4b0 */
	void OnJgaDone(int32_t result, void *arg)
	{
		(void)arg;
		ProfileModalClose(-2);
		if (result == -1)
			return;
		if (result == kErrJgaDenyWithReason) {
			ProfileModalShow(
				4, wstring(GetProfileString(IDParam(kRcoStrJgaDenied))),
				&g_targetStack->m_current, NULL);
		} else if (result >= 0) {
			AppLaunchEnqueue(
				new JoinablePresenceAppLaunchJob(&g_targetStack->m_current, NULL));
		} else {
			ProfileErrorShow(result, NULL);
		}
	}

	ProfileHeader m_header;
	ui::ListView *m_listView;
	UpdateButtonWidget *m_updateBtn;
	MainPageItemFactory *m_factory;
	bool m_busyOp;
};
typedef char ProfileMainPageSize[sizeof(ProfileMainPage) == 72 ? 1 : -1];

/* ---------------- 12-State ProfileFlow State Machine (0x8100092c..0x81001278) ---------------- */

/* 8B: base state node (vtable 4 slots: D1, D0, CreateTask, NextState) */
class ProfileFlowStateBase {
public:
	ProfileFlowStateBase() : m_task(NULL) {}
	virtual ~ProfileFlowStateBase() {}

	virtual void CreateTask() = 0;
	virtual ProfileFlowStateBase *NextState(int32_t *result) = 0;

	ProfileTaskBase *m_task;
};

class InitFlowState;
class MainPageFlowState;
class FriendListFlowState;
class ContactsNearFlowState;
class HistoryFlowState;
class MyHistoryFlowState;
class MyHistoryDetailFlowState;
class ContactsPaFlowState;
class AboutMeFlowState;
class Session1FlowState;
class Session2FlowState;
class CloseFlowState;

/* 0x8108a748 / 0x81001278: CloseFlowState */
class CloseFlowState : public ProfileFlowStateBase {
public:
	virtual ~CloseFlowState() {}
	virtual void CreateTask() { m_task = new ProfileCloseTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result)
	{
		(void)result;
		return NULL;
	}
};

/* 0x8108a640 / 0x81000ba6: InitFlowState */
class InitFlowState : public ProfileFlowStateBase {
public:
	virtual ~InitFlowState() {}
	virtual void CreateTask() { m_task = new ProfileInitTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a658 / 0x81000bd6: MainPageFlowState */
class MainPageFlowState : public ProfileFlowStateBase {
public:
	virtual ~MainPageFlowState() {}
	virtual void CreateTask() { m_task = new ProfileMainPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a670 / 0x81000f26: FriendListFlowState */
class FriendListFlowState : public ProfileFlowStateBase {
public:
	virtual ~FriendListFlowState() {}
	virtual void CreateTask() { m_task = new ProfileFriendListPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a688 / 0x81000f9c: ContactsNearFlowState */
class ContactsNearFlowState : public ProfileFlowStateBase {
public:
	virtual ~ContactsNearFlowState() {}
	virtual void CreateTask() { m_task = new ProfileContactsNearTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6a0 / 0x81000fc8: HistoryFlowState */
class HistoryFlowState : public ProfileFlowStateBase {
public:
	virtual ~HistoryFlowState() {}
	virtual void CreateTask() { m_task = new ProfileHistoryPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6b8 / 0x8100103e: MyHistoryFlowState */
class MyHistoryFlowState : public ProfileFlowStateBase {
public:
	virtual ~MyHistoryFlowState() {}
	virtual void CreateTask() { m_task = new ProfileMyHistoryPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6d0 / 0x81001090: MyHistoryDetailFlowState */
class MyHistoryDetailFlowState : public ProfileFlowStateBase {
public:
	virtual ~MyHistoryDetailFlowState() {}
	virtual void CreateTask() { m_task = new ProfileMyHistoryDetailPage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a6e8 / 0x810010bc: ContactsPaFlowState */
class ContactsPaFlowState : public ProfileFlowStateBase {
public:
	virtual ~ContactsPaFlowState() {}
	virtual void CreateTask() { m_task = new ProfileContactsPaTask(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a700 / 0x81001156: AboutMeFlowState */
class AboutMeFlowState : public ProfileFlowStateBase {
public:
	virtual ~AboutMeFlowState() {}
	virtual void CreateTask() { m_task = new ProfileAboutMePage(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a718 / 0x81001184: Session1FlowState */
class Session1FlowState : public ProfileFlowStateBase {
public:
	virtual ~Session1FlowState() {}
	virtual void CreateTask() { m_task = new ProfileSession1Page(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x8108a730 / 0x810011fe: Session2FlowState */
class Session2FlowState : public ProfileFlowStateBase {
public:
	virtual ~Session2FlowState() {}
	virtual void CreateTask() { m_task = new ProfileSession2Page(); }
	virtual ProfileFlowStateBase *NextState(int32_t *result);
};

/* 0x81000ba6 */
ProfileFlowStateBase *InitFlowState::NextState(int32_t *result)
{
	if (*result != 0)
		return NULL;
	SetPageTransitionMode(1);
	return new MainPageFlowState();
}

/* 0x81000bd6 */
ProfileFlowStateBase *MainPageFlowState::NextState(int32_t *result)
{
	switch (*result) {
	case 0:
		CreateFriendListData();
		return new FriendListFlowState();
	case 3:
		return new AboutMeFlowState();
	case 4:
		CreateContactsPaData();
		return new ContactsPaFlowState();
	case 5:
		return new ContactsNearFlowState();
	case 6:
		CreateHistoryData();
		return new HistoryFlowState();
	case 7:
		CreateMyHistoryData();
		return new MyHistoryFlowState();
	case 8:
		CreateSessionMembersData(&g_targetStack->m_current.m_joinableSession);
		return new Session2FlowState();
	case 9:
		CreateSessionMembersData(&g_targetStack->m_current.m_primarySession);
		return new Session1FlowState();
	case 2: {
		int32_t backKind = 0;
		uint64_t backActId = 0;
		paf::string backSessionId;
		g_targetStack->Pop(&backKind, &backActId, &backSessionId);
		switch (backKind) {
		case 1:
			CreateFriendListData();
			return new FriendListFlowState();
		case 2:
			CreateContactsPaData();
			s_contactsPaData->SetActivityId(&backActId);
			return new ContactsPaFlowState();
		case 3:
			CreateHistoryData();
			return new HistoryFlowState();
		case 4:
			g_targetStack->m_current.m_primarySession.m_sessionId =
				backSessionId.c_str();
			CreateSessionMembersData(&g_targetStack->m_current.m_primarySession);
			return new Session1FlowState();
		case 5:
			g_targetStack->m_current.m_joinableSession.m_sessionId =
				backSessionId.c_str();
			CreateSessionMembersData(&g_targetStack->m_current.m_joinableSession);
			return new Session2FlowState();
		default:
			return NULL;
		}
	}
	default:
		return NULL;
	}
}

/* 0x81000f26 */
ProfileFlowStateBase *FriendListFlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const FriendUserProfile *sel = s_friendListData->GetSelected();
		g_targetStack->PushFromFriendProfile(1, sel);
		DestroyFriendListData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroyFriendListData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x81000f9c */
ProfileFlowStateBase *ContactsNearFlowState::NextState(int32_t *result)
{
	if (*result != 2)
		return NULL;
	return new MainPageFlowState();
}

/* 0x81000fc8 */
ProfileFlowStateBase *HistoryFlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const SceNpId *npId = s_historyData->GetSelectedNpId();
		g_targetStack->PushNpId(3, npId);
		DestroyHistoryData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroyHistoryData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x8100103e */
ProfileFlowStateBase *MyHistoryFlowState::NextState(int32_t *result)
{
	if (*result == 0)
		return new MyHistoryDetailFlowState();
	if (*result == 2) {
		DestroyMyHistoryData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x81001090 */
ProfileFlowStateBase *MyHistoryDetailFlowState::NextState(int32_t *result)
{
	if (*result != 2)
		return NULL;
	return new MyHistoryFlowState();
}

/* 0x810010bc */
ProfileFlowStateBase *ContactsPaFlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		uint64_t actId = s_contactsPaData->m_activityId;
		g_targetStack->PushActivity(2, &s_contactsPaData->m_npId, actId);
		DestroyContactsPaData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroyContactsPaData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x81001156 */
ProfileFlowStateBase *AboutMeFlowState::NextState(int32_t *result)
{
	if (*result != 0 && *result != 2)
		return NULL;
	return new MainPageFlowState();
}

/* 0x81001184 */
ProfileFlowStateBase *Session1FlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const SceNpId *npId = s_sessionMembersData->GetSelectedNpId();
		g_targetStack->PushSession(4, npId,
					   g_targetStack->m_current.m_primarySession.m_sessionId);
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 0x810011fe */
ProfileFlowStateBase *Session2FlowState::NextState(int32_t *result)
{
	if (*result == 0) {
		const SceNpId *npId = s_sessionMembersData->GetSelectedNpId();
		g_targetStack->PushSession(5, npId,
					   g_targetStack->m_current.m_joinableSession.m_sessionId);
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	if (*result == 2) {
		DestroySessionMembersData();
		return new MainPageFlowState();
	}
	return NULL;
}

/* 16B: ProfileFlow state driver (0x8100092c..0x81000ba6) */
class ProfileFlow {
public:
	/* 0x8100092c */
	__attribute__((noinline)) ProfileFlow()
		: m_finishCb(NULL),
		  m_state(NULL),
		  m_exitResult(0)
	{
		ProfileEnvInit();
	}

	/* 0x81000950 / 0x8100096e */
	virtual ~ProfileFlow()
	{
		CloseAllProfilePages();
		ProfileEnvTerm();
	}

	/* 0x81000992 */
	__attribute__((noinline)) void Start(Callback1<int32_t> *finishCb)
	{
		m_finishCb = finishCb;
		bool exists = false;
		Plugin *plg = GetFriendProfilePlugin();
		const SceNpId *npIdArg = reinterpret_cast<const SceNpId *>(
			static_cast<intptr_t>(
				static_cast<int32_t>(plg->GetArg("npid", &exists))));
		if (!exists || npIdArg == NULL) {
			m_exitResult = -4;
			DestroyTargetStack();
			DestroyAllDataSingletons();
			if (m_finishCb != NULL) {
				Callback1<int32_t> *cb = m_finishCb;
				m_finishCb = NULL;
				cb->Invoke(m_exitResult);
				delete cb;
			}
			return;
		}
		CreateTargetStack();
		g_targetStack->m_current.SetNpId(npIdArg);
		m_state = new InitFlowState();
		MemberCallback1<ProfileFlow, int32_t> *cb =
			new MemberCallback1<ProfileFlow, int32_t>(
				this, &ProfileFlow::OnStateFinished);
		m_state->CreateTask();
		m_state->m_task->Start(cb);
	}

	/* 0x81000ab2 */
	__attribute__((noinline)) void Abort()
	{
		if (m_state != NULL && m_state->m_task != NULL)
			m_state->m_task->Abort();
	}

	/* 0x81000ac2 */
	void OnStateFinished(int32_t result, void *arg)
	{
		(void)arg;
		int32_t res = result;
		if (m_state->m_task != NULL) {
			delete m_state->m_task;
			m_state->m_task = NULL;
		}
		ProfileFlowStateBase *next = m_state->NextState(&res);
		if (m_state != NULL)
			delete m_state;
		m_state = next;
		if (m_state == NULL) {
			if (res == 1) {
				DestroyTargetStack();
				DestroyAllDataSingletons();
				if (m_finishCb != NULL) {
					Callback1<int32_t> *cb = m_finishCb;
					int32_t code = m_exitResult;
					m_finishCb = NULL;
					cb->Invoke(code);
					delete cb;
				}
				return;
			}
			m_exitResult = res;
			m_state = new CloseFlowState();
		}
		MemberCallback1<ProfileFlow, int32_t> *cb =
			new MemberCallback1<ProfileFlow, int32_t>(
				this, &ProfileFlow::OnStateFinished);
		m_state->CreateTask();
		m_state->m_task->Start(cb);
	}

	Callback1<int32_t> *m_finishCb;
	ProfileFlowStateBase *m_state;
	int32_t m_exitResult;
};
typedef char ProfileFlowSize[sizeof(ProfileFlow) == 16 ? 1 : -1];

/* ---------------- ProfileApp & friend_profile_plugin (0x810005e4..0x8100092c) ---------------- */

/* 56B (align 8): ProfileApp singleton host (0x8100064c..0x8100092c) */
class ProfileApp {
public:
	/* 0x8100064c */
	__attribute__((noinline)) explicit ProfileApp(Plugin *plugin)
		: m_plugin(plugin),
		  m_flow(NULL),
		  m_mutex("SceFriendProfile", 0),
		  m_bgColor(FRIEND_SELECT_DEFAULT_PANEL_COLOR),
		  m_mode(0)
	{
		bool exists = false;
		m_bgColor = static_cast<uint32_t>(
			static_cast<int32_t>(plugin->GetArg("bg_color", &exists)));
		if (!exists)
			m_bgColor = FRIEND_SELECT_DEFAULT_PANEL_COLOR;

		m_mode = static_cast<int32_t>(plugin->GetArg("mode", &exists));
		if (!exists)
			m_mode = 0;
	}

	/* 0x810008ea / 0x8100090a */
	virtual ~ProfileApp() {}

	/* 0x8100078e */
	void OnFlowFinished(int32_t result, void *arg)
	{
		(void)arg;
		if (m_flow != NULL) {
			delete m_flow;
			m_flow = NULL;
		}
		switch (result) {
		case 0:
		case -1:
			result = 0;
			break;
		case -2:
			result = -2;
			break;
		case -3:
			result = -3;
			break;
		case kErrNpOffline:
			result = -5;
			break;
		default:
			break;
		}
		m_plugin->Notify(result);
		m_mutex.Unlock();
	}

	/* 0x810007f2 */
	__attribute__((noinline)) void Start()
	{
		m_mutex.Lock();
		m_flow = new ProfileFlow();
		if (m_flow == NULL) {
			OnFlowFinished(kErrLibNoMem, NULL);
			return;
		}
		m_flow->Start(new MemberCallback1<ProfileApp, int32_t>(
			this, &ProfileApp::OnFlowFinished));
	}

	Plugin *m_plugin;
	ProfileFlow *m_flow;
	thread::Mutex m_mutex;
	uint32_t m_bgColor;
	int32_t m_mode;
};
typedef char ProfileAppSize[sizeof(ProfileApp) == 56 ? 1 : -1];

/* 0x81000716 */
__attribute__((noinline)) static void ProfileAppCreate(Plugin *plugin)
{
	g_friendProfilePlugin = plugin;
	s_app = new ProfileApp(plugin);
	ProfileSysInit();
	ContactsCacheCompatInit(NULL);
}

/* 0x81000744 */
__attribute__((noinline)) static void ProfileAppDestroy()
{
	if (s_app != NULL) {
		s_app->m_mutex.Lock();
		s_app->m_mutex.Unlock();
	}
	ContactsCacheCompatTerm();
	ProfileSysTerm();
	if (s_app != NULL) {
		delete s_app;
		s_app = NULL;
	}
	g_friendProfilePlugin = NULL;
}

/* 0x81000864 */
__attribute__((noinline)) static void ProfileAppStart()
{
	if (s_app != NULL)
		s_app->Start();
}

/* 0x81000878 */
static void ProfileAppAbort()
{
	if (s_app != NULL && s_app->m_flow != NULL)
		s_app->m_flow->Abort();
}

/* 0x810005e4 */
static void ProfileSubAbortEntry()
{
	ProfileAppAbort();
}

/* 0x810005ec */
static void OnProfileSubSetParam(Plugin::InitParam2 *param)
{
	FriendLibRegisterWidgetFactory();
	param->draw_priority = kProfileSubDrawPriority;
	param->graphics_flag = kProfileSubGraphicsFlag;
}

/* 0x810005fe */
static void OnProfileSubInit(Plugin *plugin)
{
	s_profileSubInterface.abort = ProfileSubAbortEntry;
	plugin->SetInterface(1, &s_profileSubInterface);
	FriendLibInit(plugin->m_private_heap, plugin->m_surface_pool);
	ProfileAppCreate(plugin);
}

/* 0x81000624 */
static void OnProfileSubStart(Plugin *plugin)
{
	(void)plugin;
	FriendLibStart();
	ProfileAppStart();
}

/* 0x81000630 */
static void OnProfileSubStop(Plugin *plugin)
{
	(void)plugin;
	ProfileAppAbort();
	FriendLibStop();
}

/* 0x8100063c */
static void OnProfileSubExit(Plugin *plugin)
{
	(void)plugin;
	ProfileAppDestroy();
	FriendLibTerm();
	FriendLibUnregisterWidgetFactory();
}

/* ---------------- ProfileEnv Helpers (0x81001f38..0x8100219c) ---------------- */

/* 0x81001f38 */
__attribute__((noinline)) static void ProfileEnvInit()
{
	ProfileBgCreate();
	ProfileHeaderBarInit();
	ProfileErrorInit();
	ProfileModalInit();

	Plugin *plg = GetFriendProfilePlugin();
	uint32_t prio = static_cast<uint32_t>(plg->m_draw_priority);
	ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
	ui::EntryRange range;
	range.m_first = prio - 3u;
	range.m_last = prio;
	ScePafWidget_094DF388(env, &range);
}

/* 0x81001f92 */
__attribute__((noinline)) static void ProfileEnvTerm()
{
	ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
	Plugin *plg = GetFriendProfilePlugin();
	uint32_t prio = static_cast<uint32_t>(plg->m_draw_priority);
	const ui::EntryRange *found = NULL;
	if (ScePafWidget_F5842A6B(env, prio - 3u, &found) >= 0) {
		paf::vector<ui::EntryRange>::iterator it(const_cast<ui::EntryRange *>(found));
		paf::vector<ui::EntryRange>::iterator nextIt = it;
		++nextIt;
		env->m_entry_ranges.erase(it, nextIt);
	}
	ProfileModalTerm();
	ProfileErrorTerm();
	ProfileHeaderBarTerm();
	ProfileBgDestroy();
}

/* 0x8100211c */
__attribute__((noinline)) static void CloseAllProfilePages()
{
	Plugin *plg = GetFriendProfilePlugin();
	plg->PageCloseAll();
}

/* 0x8100218c */
__attribute__((noinline)) static void CloseAllProfileOverlays()
{
	FriendLibPopupClose();
	ProfileModalCloseNoCallback();
	ProfileErrorCloseNoCallback();
}

/* ---------------- Launcher Plugin & CommonDialogMain Work Bridge (0x810000c0..0x810005e4) ---------------- */

/* 0x81000568 */
__attribute__((noinline))
static SceInt32 LockWorkMemory(CommonDialogNpProfileParam **outWork, const char *apiName, int line)
{
	(void)line;
	SceInt32 ret = SceCommonDialogMain_B9D0E5A8(COMMON_DIALOG_TYPE_NPPROFILE2);
	if (ret >= 0) {
		CommonDialogNpProfileParam *work = static_cast<CommonDialogNpProfileParam *>(
			SceCommonDialogMain_DD2CAC30(COMMON_DIALOG_TYPE_NPPROFILE2));
		if (work == NULL) {
			ret = kErrDialogLockFail;
		} else {
			sce_paf_strncpy(work->apiName, apiName, sizeof(work->apiName) - 1);
			work->apiName[sizeof(work->apiName) - 1] = '\0';
			*outWork = work;
		}
		if (ret < 0)
			SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NPPROFILE2);
	}
	return ret;
}

/* 0x810005b4 */
__attribute__((noinline))
static SceInt32 UnlockWorkMemory(CommonDialogNpProfileParam *work, const char *apiName, int line)
{
	(void)line;
	if (sce_paf_strncmp(work->apiName, apiName, sizeof(work->apiName)) != 0)
		return kErrDialogUnlockFail;
	sce_paf_memset(work->apiName, 0, sizeof(work->apiName));
	return SceCommonDialogMain_5739BC42(COMMON_DIALOG_TYPE_NPPROFILE2);
}

/* 0x8100050e */
static void OnMainPluginUnloaded(const char *name)
{
	(void)name;
	SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NPPROFILE2);
}

/* 0x81000518 */
static void OnUpdate(void *userData)
{
	if (!s_poolReady) {
		SceCommonDialogMain_05EFC635(COMMON_DIALOG_TYPE_NPPROFILE2);
		common::MainThreadCallList::Unregister(OnUpdate, userData);
		return;
	}
	if (SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_NPPROFILE2) != 0) {
		Plugin *mainPlg = Plugin::Find("friend_profile_plugin");
		if (mainPlg != NULL) {
			ProfileSubInterface *iface =
				static_cast<ProfileSubInterface *>(mainPlg->GetInterface(1));
			if (iface != NULL) {
				iface->abort();
				common::MainThreadCallList::Unregister(OnUpdate, userData);
			}
		}
	}
}

/* 0x81000446 */
static void OnFinishMainPlugin(int32_t exitCode, void *userdata)
{
	(void)userdata;
	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "OnFinishMainPlugin", 107) >= 0) {
		switch (exitCode) {
		case -5:
			work->result.result = kErrDialogAborted;
			break;
		case -4:
		case -3:
			work->result.result = kErrDialogCanceled;
			break;
		case -2:
			work->result.result = 2;
			break;
		case -1:
			work->result.result = 1;
			break;
		case 0:
			work->result.result = 0;
			break;
		default:
			break;
		}
		common::MainThreadCallList::Unregister(OnUpdate, s_launcherPlugin);
		if (Plugin::Find("friend_profile_plugin") != NULL) {
			Plugin::UnloadAsync("friend_profile_plugin", OnMainPluginUnloaded,
					    Plugin::LoadUnloadOption_None);
		}
		UnlockWorkMemory(work, "OnFinishMainPlugin", 143);
	}
}

/* 0x81000186 */
static void LoadMainPlugin()
{
	CommonDialogNpProfileParam *work = NULL;
	if (LockWorkMemory(&work, "LoadMainPlugin", 63) < 0)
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
	initParam.notify_callback = OnFinishMainPlugin;
	initParam.draw_priority = kMainPluginPriority;

	initParam.arguments[paf::string("npid")] = Plugin::Argument(
		static_cast<int32_t>(reinterpret_cast<intptr_t>(&work->param.npid)));

	if (work->param.mode != 0) {
		uint32_t bgRgba =
			(static_cast<uint32_t>(work->bgColor.a) << 24) |
			(static_cast<uint32_t>(work->bgColor.b) << 16) |
			(static_cast<uint32_t>(work->bgColor.g) << 8) |
			static_cast<uint32_t>(work->bgColor.r);
		initParam.arguments[paf::string("bg_color")] =
			Plugin::Argument(static_cast<int32_t>(bgRgba));
	}

	Plugin::LoadAsync(initParam, NULL, Plugin::LoadUnloadOption_None);
	UnlockWorkMemory(work, "LoadMainPlugin", 97);
}

/* 0x81000440 */
static void npProfile2PluginSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = kLauncherDrawPriority;
}

/* 0x810000c0 */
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
	if (LockWorkMemory(&work, "InitLauncherPlugin", 254) >= 0) {
		work->result.result = err;
		UnlockWorkMemory(work, "InitLauncherPlugin", 256);
	}
}

/* 0x8100040c */
static void npProfile2PluginStart(Plugin *plugin)
{
	if (s_poolReady)
		LoadMainPlugin();
	common::MainThreadCallList::Register(OnUpdate, plugin);
}

/* 0x81000430 */
static void npProfile2PluginStop(Plugin *plugin)
{
	(void)plugin;
}

/* 0x81000432 */
static void npProfile2PluginExit(Plugin *plugin)
{
	(void)plugin;
	s_launcherPlugin = NULL;
}

} /* namespace */

/* ---------------- SubPluginHost Methods & Global Bridge (0x8100a826..0x8100ab20) ---------------- */

/* 0x8100a826 */
__attribute__((noinline))
SubPluginHost::SubPluginHost()
	: m_eventCb(NULL),
	  m_eventArg(NULL),
	  m_arg()
{
}

/* 0x8100a87a / 0x8100a896 */
SubPluginHost::~SubPluginHost()
{
}

/* 0x8100a8b8 */
__attribute__((noinline)) void SubPluginHost::Start(EventCallback cb, void *arg)
{
	s_activeSubPluginHost = this;
	m_eventCb = cb;
	m_eventArg = arg;
	ProfileHeaderBarDisableBackButton();
	FriendLibClockRegister(
		new MemberClockListener<SubPluginHost>(this, &SubPluginHost::OnClockChanged));
}

/* 0x8100a904 */
__attribute__((noinline)) int32_t SubPluginHost::Stop()
{
	FriendLibClockUnregister(this);
	ProfileHeaderBarRestoreBackButton();
	m_eventCb = NULL;
	m_eventArg = NULL;
	s_activeSubPluginHost = NULL;
	return 0;
}

/* 0x8100a922 */
void SubPluginHost::OnClockChanged()
{
	if (s_subPluginClockCb != NULL)
		s_subPluginClockCb(0, s_subPluginClockArg);
}

/* 0x8100a942 */
int32_t SubPluginIsSupported()
{
	return 1;
}

/* 0x8100a946 */
int32_t SubPluginOnVisibleChanged(bool visible)
{
	if (!visible) {
		ProfileBgHide();
		ProfileHeaderBarHide(2);
		ui::Widget *backBtn = ProfileHeaderBarGetButton(1);
		if (backBtn != NULL)
			backBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE, NULL, NULL);
	}
	return 0;
}

/* 0x8100a972 */
int32_t SubPluginSetBackground(const math::v4 *color, const char *panelUrl)
{
	uint32_t r = static_cast<uint32_t>(color->extract_x() * 255.0f) & 0xFFu;
	uint32_t g = static_cast<uint32_t>(color->extract_y() * 255.0f) & 0xFFu;
	uint32_t b = static_cast<uint32_t>(color->extract_z() * 255.0f) & 0xFFu;
	uint32_t a = static_cast<uint32_t>(color->extract_w() * 255.0f) & 0xFFu;
	uint32_t rgba = r | (g << 8) | (b << 16) | (a << 24);
	paf::string url;
	if (panelUrl != NULL)
		url.assign(panelUrl, sce_paf_strlen(panelUrl));
	ProfileBgApply(rgba, url);
	return 0;
}

/* 0x8100a9fc */
int32_t SubPluginSetBackButtonCallback(int32_t type, ui::HandlerCB fn, void *arg)
{
	ui::Widget *backBtn = ProfileHeaderBarGetButton(1);
	if (backBtn != NULL) {
		ui::EventListener *listener = new ui::EventCBListener(fn, arg);
		return backBtn->AddEventListener(type, listener, true);
	}
	return 0;
}

/* 0x8100aa50 */
int32_t SubPluginDeleteBackButtonCallback(int32_t type, ui::HandlerCB fn, void *arg)
{
	ui::Widget *backBtn = ProfileHeaderBarGetButton(1);
	if (backBtn != NULL)
		return backBtn->DeleteEventCallback(type, fn, arg);
	return 0;
}

/* 0x8100aa6e */
ui::Widget *SubPluginGetBackButton()
{
	return ProfileHeaderBarGetButton(1);
}

/* 0x8100aa78 */
int32_t SubPluginNotifyBack()
{
	if (s_activeSubPluginHost != NULL && s_activeSubPluginHost->m_eventCb != NULL)
		s_activeSubPluginHost->m_eventCb(2, s_activeSubPluginHost->m_eventArg);
	return 0;
}

/* 0x8100aa96 */
int32_t SubPluginNotifyClose()
{
	if (s_activeSubPluginHost != NULL && s_activeSubPluginHost->m_eventCb != NULL)
		s_activeSubPluginHost->m_eventCb(-1, s_activeSubPluginHost->m_eventArg);
	return 0;
}

/* 0x8100aab6 */
bool SubPluginCanPushTarget()
{
	return !g_targetStack->IsFull();
}

/* 0x8100aad2 */
int32_t SubPluginNotifySelectProfile(const SubPluginHostArg *arg)
{
	if (s_activeSubPluginHost != NULL) {
		if (arg != NULL) {
			sce_paf_memcpy(&s_activeSubPluginHost->m_arg.m_npId, &arg->m_npId,
				       sizeof(SceNpId));
			s_activeSubPluginHost->m_arg.m_extraDataSize = arg->m_extraDataSize;
			sce_paf_memcpy(s_activeSubPluginHost->m_arg.m_extraData,
				       arg->m_extraData, arg->m_extraDataSize);
		}
		if (s_activeSubPluginHost->m_eventCb != NULL)
			s_activeSubPluginHost->m_eventCb(0, s_activeSubPluginHost->m_eventArg);
	}
	return 0;
}

/* 0x8100ab10 */
SceInt32 SubPluginLoadSysmodule(SceUInt32 id)
{
	return ProfileLoadSysmodule(id);
}

/* 0x8100ab18 */
SceInt32 SubPluginUnloadSysmodule(SceUInt32 id)
{
	return ProfileUnloadSysmodule(id);
}

/* 0x8100ac70 */
SceInt32 SubPluginJidToNpId(SceNpId *outNpId, const char *jid, bool includeResource)
{
	paf::string jidStr;
	if (jid != NULL)
		jidStr.assign(jid, sce_paf_strlen(jid));
	return FriendLibJidToNpId(outNpId, jidStr, includeResource);
}

/* 0x8100ace4 */
SceInt32 SubPluginNpIdToJid(const SceNpId *npId, paf::string *outJid, bool includeResource)
{
	return FriendLibNpIdToJid(*outJid, npId, includeResource);
}

/* 0x8100acf4 */
SceInt32 SubPluginRegisterClockCallback(int32_t (*cb)(int32_t, void *), void *arg)
{
	s_subPluginClockCb = cb;
	s_subPluginClockArg = arg;
	return 0;
}

/* 0x8100ad0c */
void SubPluginUnregisterClockCallback(int32_t (*cb)(int32_t, void *), void *arg)
{
	(void)cb;
	(void)arg;
	s_subPluginClockCb = NULL;
	s_subPluginClockArg = NULL;
}

/* ---------------- Cross-TU Accessors & ProfileEnv (0x81000890..0x8100211c) ---------------- */

paf::Plugin *g_friendProfilePlugin = NULL;

ProfileTargetStack *g_targetStack = NULL;

/* 0x81000890 */
SceUInt32 GetProfileBgColor()
{
	return (s_app != NULL) ? s_app->m_bgColor : FRIEND_SELECT_DEFAULT_PANEL_COLOR;
}

/* 0x810008a8 */
bool IsProfileNormalMode()
{
	return s_app == NULL || s_app->m_mode == 0;
}

/* 0x810008c2 */
bool IsProfileAppMode()
{
	return Framework::Instance()->GetMode() == 5;
}

/* 0x810008d8 */
bool IsProfileHandheldModel()
{
	return system::Model::GetType() != system::Model::Type_Dolce;
}

/* 0x8100200c */
const wchar_t *GetProfileString(const IDParam &id)
{
	Plugin *plg = GetFriendProfilePlugin();
	return plg->GetString(id);
}

/* 0x81002028 */
intrusive_ptr<graph::Surface> GetProfileTexture(const IDParam &id)
{
	Plugin *plg = GetFriendProfilePlugin();
	return plg->GetTexture(id);
}

/* 0x81002046 */
ui::Widget *OpenProfilePage(const IDParam &pageId, SceInt32 priorityOffset)
{
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = priorityOffset;
	Plugin *plg = GetFriendProfilePlugin();
	Plugin::PageCloseParam closeParam;
	plg->PageClose(pageId, closeParam);
	if (openParam.overwrite_draw_priority >= 0)
		openParam.overwrite_draw_priority =
			plg->m_draw_priority - openParam.overwrite_draw_priority;
	return plg->PageOpen(pageId, openParam);
}

/* 0x810020c8 */
void CloseProfilePage(const IDParam &pageId)
{
	Plugin *plg = GetFriendProfilePlugin();
	Plugin::PageCloseParam closeParam;
	plg->PageClose(pageId, closeParam);
}

/* 0x81002134 */
SceInt32 OpenProfileTemplate(ui::Widget *parent, const IDParam &id,
			     const Plugin::TemplateOpenParam &param)
{
	Plugin *plg = GetFriendProfilePlugin();
	return plg->TemplateOpen(parent, id, param);
}

/* 0x8100215c */
ui::Widget *CreateProfileWidget(ui::Widget *parent, const char *type,
				const IDParam &id, const IDParam &style)
{
	Plugin *plg = GetFriendProfilePlugin();
	return plg->CreateWidget(parent, type, id, style);
}

/* ---------------- ProfileSys & Sysmodule Helpers (0x81010f98..0x8101114c, 0x8106b300) ---------------- */

/* 0x8106b300 */
SceInt32 SysmoduleLoadInternalWithArg(SceUInt32 id, SceSize args, void *argp,
				      SceUInt32 flags, int *result)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = result;
	return sceSysmoduleLoadModuleInternalWithArg(
		static_cast<SceSysmoduleInternalModuleId>(id), args, argp, &opt);
}

/* 0x8106b314 */
SceInt32 SysmoduleUnloadInternalWithArg(SceUInt32 id, SceSize args, void *argp,
					SceUInt32 flags, int *result)
{
	SysmoduleUserOpt opt;
	opt.flags = flags;
	opt.status = result;
	return sceSysmoduleUnloadModuleInternalWithArg(
		static_cast<SceSysmoduleInternalModuleId>(id), args, argp, &opt);
}

/* 0x81010f98 */
__attribute__((noinline))
void ProfileSysInit()
{
	Plugin *plg = GetFriendProfilePlugin();
	s_profileHeap = plg->m_private_heap;
	if (s_profileHeap == NULL)
		s_profileHeap = GetGlobalHeapAllocator();
	plg = GetFriendProfilePlugin();
	s_profileSurfacePool = plg->m_surface_pool;
	s_profileJobQueue = new job::JobQueue("SceFriendProfileJobQueue", NULL);
	AppLaunchInit(NULL);
	WebApiSystemInit();
	NpBasicSysInit();
	SysmoduleGroupInit();
	ProfileActivityEnvInit();
}

/* 0x81011024 */
__attribute__((noinline))
void ProfileSysTerm()
{
	ProfileActivityEnvTerm();
	SysmoduleGroupTerm();
	NpBasicSysTerm();
	WebApiSystemTerm();
	AppLaunchTerm();
	if (s_profileJobQueue != NULL) {
		if (s_profileJobQueue->NumItems() != 0) {
			s_profileJobQueue->CancelAllItems();
			s_profileJobQueue->WaitEmpty();
		}
		delete s_profileJobQueue;
		s_profileJobQueue = NULL;
	}
	s_profileSurfacePool = NULL;
	s_profileHeap = NULL;
}

/* 0x8101109a */
void *ProfileAlloc(SceSize size)
{
	return s_profileHeap->sce_paf_malloc(size);
}

/* 0x810110b0 */
void *ProfileRealloc(void *ptr, SceSize size)
{
	return s_profileHeap->sce_paf_realloc(ptr, size);
}

/* 0x810110c8 */
void ProfileFree(void *ptr)
{
	s_profileHeap->sce_paf_free(ptr);
}

/* 0x810110e0 */
__attribute__((noinline))
graph::SurfacePool *ProfileGetSurfacePool()
{
	return s_profileSurfacePool;
}

/* 0x810110ec */
job::JobQueue *ProfileGetJobQueue()
{
	return s_profileJobQueue;
}

/* 0x810110f8 */
__attribute__((noinline))
SceInt32 ProfileLoadSysmodule(SceUInt32 id)
{
	if (IsProfileAppMode())
		return SysmoduleLoadInternalWithArg(id, 0, NULL, 16, NULL);
	return sceSysmoduleLoadModuleInternal(static_cast<SceSysmoduleInternalModuleId>(id));
}

/* 0x81011122 */
__attribute__((noinline))
SceInt32 ProfileUnloadSysmodule(SceUInt32 id)
{
	if (IsProfileAppMode())
		return SysmoduleUnloadInternalWithArg(id, 0, NULL, 0, NULL);
	return sceSysmoduleUnloadModuleInternal(static_cast<SceSysmoduleInternalModuleId>(id));
}

} /* namespace npp2 */

/* ---------------- Module Entry Points (0x81000000..0x810000c0) ---------------- */

/* 0x81000014 */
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
	npp2::s_moduleInterface.init_func = npp2::npProfile2PluginInit;
	npp2::s_moduleInterface.start_func = npp2::npProfile2PluginStart;
	npp2::s_moduleInterface.stop_func = npp2::npProfile2PluginStop;
	npp2::s_moduleInterface.exit_func = npp2::npProfile2PluginExit;
	npp2::s_moduleInterface.set_param_func = npp2::npProfile2PluginSetParam;
	module->SetInterface(0, &npp2::s_moduleInterface);
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x810000ae */
static SceInt32 npProfile2ModuleStop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	__cxa_finalize(&__dso_handle);
	return SCE_KERNEL_STOP_SUCCESS;
}

/* 0x81000000 */
extern "C" int module_start(SceSize arglen, const void *argp)
{
	npProfile2ModuleStart(arglen, argp);
	return SCE_KERNEL_START_SUCCESS;
}

/* 0x8100000a */
extern "C" int module_stop(SceSize arglen, const void *argp)
{
	npProfile2ModuleStop(arglen, argp);
	return SCE_KERNEL_STOP_SUCCESS;
}
