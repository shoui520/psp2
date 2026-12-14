/*
 * ScePocsDialogPlugin (vs0:sys/external/libcdlg_pocketstation.suprx):
 * PocketStation common dialog menu, page controller, list factories,
 * CommonGuiDialog handlers, correspondent polling, and manual viewer.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include <std/memory>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <graphics/surface/surface.h>
#include <graphics/text/text_style.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <math/math.h>
#include <math/rect.h>
#include <plugin.h>
#include <framework.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/environment.h>
#include <widget/core/event.h>
#include <widget/core/show_held.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_corner_button.h>
#include <widget/w_group.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "popup_list_view.h"
#include "pocketstation_dialog_plugin.h"
#include "pocketstation_menu.h"
#include "pocketstation_offscreen.h"
#include "furl_page_stack.h"

using namespace paf;

/* Error codes */
static const SceInt32 kPocsErrInvalidParam = (-2146399487);	/* 0x80108B01 */
static const SceInt32 kPocsErrAlreadyOpen = (-2146399484);	/* 0x80108B04 */
static const SceInt32 kPocsErrIo = (-2147418107);		/* 0x80010005 */

/* Custom internal event tag and timer IDs */
static const SceInt32 kInternalEventTag = -123;
static const SceInt32 kTimerCorrespondentRefresh = 0x01000438;
static const SceInt32 kTimerConnectPoll = 0x01000439;
static const SceInt32 kTimerDeferredClose = 0x01000442;
static const SceInt32 kTimerQueuedDialog = 0x01000445;
static const SceInt32 kTimerDisconnecting = 0x01000447;
static const SceInt32 kTimerDisconnectedNotice = 0x010004AB;

/* Verified Sony resource string / texture / sound hashes */
static const SceUInt32 kStrTopMenuTitle = 0xED3441BFu;
static const SceUInt32 kStrCorrespondentListTitle = 0x83FF4CEDu;
static const SceUInt32 kStrTopItemScreenshot = 0x7189B694u;
static const SceUInt32 kStrTopItemCorrespondent = 0xA07D2D09u;
static const SceUInt32 kStrTopItemScreenMode = 0x74FCF758u;
static const SceUInt32 kStrTopItemManual = 0x5B2BF717u;
static const SceUInt32 kStrTopItemGameIdLabel = 0x0AA4A52Bu;
static const SceUInt32 kStrPeerConnectedSuffix = 0xC1FD253Du;
static const SceUInt32 kStrStatusDisconnected = 0xF8D7E8CFu;
static const SceUInt32 kStrStatusConnected = 0x2BE32A35u;
static const SceUInt32 kStrBgChangeText = 0xC42E7497u;
static const SceUInt32 kTexCheckMark = 0x3E7E52E9u;
static const SceUInt32 kSndButtonClick = 0x20413274u;

static const SceUInt32 kStrBgModeNormal = 0xCE595929u;
static const SceUInt32 kStrBgModeTop = 0x138BCF83u;
static const SceUInt32 kStrBgModeCustom = 0x31A96DFBu;

static const SceUInt32 kStrDlgConnecting = 0xF4D26999u;
static const SceUInt32 kStrDlgConnectFailed = 0xC1715468u;
static const SceUInt32 kStrDlgGeneralError = 0xC51AA4A4u;
static const SceUInt32 kStrDlgIncomingReq = 0x9F244717u;
static const SceUInt32 kStrDlgScreenshotConfirm = 0xA797D183u;
static const SceUInt32 kStrDlgScreenshotSaving = 0x626B14CAu;
static const SceUInt32 kStrDlgIoError = 0xC1DD3600u;
static const SceUInt32 kStrDlgDisconnecting = 0x2C66955Au;
static const SceUInt32 kStrDlgDisconnected = 0x6C32A953u;
static const SceUInt32 kStrDlgMode5Part1 = 0xAB324EE9u;
static const SceUInt32 kStrDlgMode5Part2 = 0x7F29F148u;
static const SceUInt32 kStrDlgHintTitle = 0x667DD236u;
static const SceUInt32 kStrDlgHintBody = 0x711EE443u;
static const SceUInt32 kStrDlgScreenshotOkBtn = 0xA060AED9u;
static const SceUInt32 kStrDlgScreenshotCancelBtn = 0x18A9DA04u;

static const SceInt32 kPageCount = 5;
static const SceInt32 kBgModeCount = 3;

/* Menu open-mode transition configuration (0x81023028) */
struct OpenModeConfig {
	Plugin::TransitionType openTrans;
	Plugin::TransitionType closeTrans;
	bool useFurlAnim;
};

static const OpenModeConfig s_openModeConfigs[7] = {
	{ (Plugin::TransitionType)2, (Plugin::TransitionType)2, true },
	{ (Plugin::TransitionType)0, (Plugin::TransitionType)2, true },
	{ (Plugin::TransitionType)2, (Plugin::TransitionType)2, false },
	{ (Plugin::TransitionType)0, (Plugin::TransitionType)0, false },
	{ (Plugin::TransitionType)0, (Plugin::TransitionType)0, false },
	{ (Plugin::TransitionType)0, (Plugin::TransitionType)0, false },
	{ (Plugin::TransitionType)0, (Plugin::TransitionType)2, true },
};

/* Background mode popup entries (0x8102317C) */
struct BgModeEntry {
	IDParam labelId;
	SceUInt32 mode;
};

static BgModeEntry s_bgModes[kBgModeCount] = {
	{ IDParam(kStrBgModeNormal), 1 },
	{ IDParam(kStrBgModeTop), 3 },
	{ IDParam(kStrBgModeCustom), 5 },
};

/* Page descriptor table (0x81023080) */
typedef void (*PageCreateFn)(ui::Widget *pageWidget, PageHistoryEntry *entry);
typedef void (*PageDestroyFn)(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
typedef void (*PageEventFn)(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
typedef void (*PageAfterCreateFn)(ui::Widget *pageWidget, PageHistoryEntry *entry);
typedef void (*PageRightStickFn)(const math::v2 &stick);
typedef void (*PageButtonFn)(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);

struct PageDesc {
	string id;
	bool reuseRoot;
	PageCreateFn onCreate;
	PageDestroyFn onDestroy;
	PageEventFn onEvent;
	PageAfterCreateFn onAfterCreate;
	PageRightStickFn onRightStick;
	PageButtonFn onCloseBtn;
	PageButtonFn onBackBtn;
};

/* Root menu shell holding the manual right-stick input listener (0x8102307C) */
class PocketStationMenuRoot {
public:
	PocketStationMenuRoot(ui::Widget *rootGroup, PageHistoryEntry *rootEntry);
	~PocketStationMenuRoot();

	__attribute__((noinline)) void PushFurlChild(ui::Widget *pageWidget, const IDParam &childId);
	void PopCurrentPage(PageHistoryEntry *topEntry);
	__attribute__((noinline)) void DestroyPageById(string pageId);
	void CloseToRootAndFinish(void);
	void FadeAllPagesAndClose(SceInt32 transMode);
	void SetTopPageWidgetsVisible(bool visible, bool immediate);
	void SetBackgroundDimmed(bool bright);
	ui::Widget *CreatePageGroup(const IDParam &pageId);

	common::SharedPtr<inputdevice::InputListener> m_analogListener;
};

/* Persistent menu state (568 bytes @ 0x8102315C) */
struct PocketStationMenuState {
	SceInt32 currentPageIdx;
	PageHistoryEntry *rootEntry;
	PocketStationCorrespondentInfo incomingPeer;
	PocketStationCorrespondentInfo pendingConnectPeer;
	SceInt32 topMenuItemIds[5];
	PocketStationCorrespondentInfo correspondentList[16];
	SceInt32 correspondentCount;
	PocketStationCorrespondentInfo currentPeer;
	PocketStationCorrespondentInfo lastConnectedPeer;
	PocketStationCorrespondentInfo selectedPeer;
	SceInt32 currentPeerStatus;
	SceInt32 listRefreshState;
	SceInt32 lastCorrespondentOp;
	SceInt32 lastConnectCheckId;
	ui::Widget *bgChangeBtn;
	SceInt32 bgChangeTriggered;
	SceUInt32 extraStateA;
	SceUInt32 extraStateB;
};

typedef char PocketStationMenuStateSizeCheck[sizeof(PocketStationMenuState) == 568 ? 1 : -1];

/* Global state matching Sony's .data/.bss layout */
static ui::Widget *s_rootScene = NULL;			/* 0x81023018 */
static PocketStationCloseCallback s_closeCb = NULL;	/* 0x8102301C */
static const PocketStationDialogParam *s_dialogParam = NULL;	/* 0x81023020 */
static PageHistoryStack *s_pageStack = NULL;		/* 0x81023024 */
static PocketStationMenuRoot *s_menuRoot = NULL;	/* 0x8102307C */
static PocketStationMenuState *s_menuState = NULL;	/* 0x8102315C */

static SceInt32 s_activeDialogId = -1;			/* 0x81023160 */
static SceInt32 s_noticeDialogId = -1;			/* 0x81023164 */
static SceInt32 s_queuedDialogError = 0;		/* 0x81023168 */
static void (*s_disconnectDoneCb)(void) = NULL;		/* 0x8102316C */
static void (*s_mode5PromptCb)(SceInt32) = NULL;	/* 0x81023170 */
static void (*s_noticeDoneCb)(void) = NULL;		/* 0x81023174 */
static ui::Widget *s_activeDialogPart4 = NULL;		/* 0x81023178 */

PocketStationMenuParam g_pocsMenuParam;			/* 0x810231F4 */

static SceInt32 s_activeDialogType = 0;			/* 0x81023258 */
static bool s_disconnectTimerFired = false;		/* 0x8102325C */
static bool s_disconnectNotified = false;		/* 0x8102325D */
static bool s_suppressDisconnectNotice = false;		/* 0x8102325E */
static bool s_connectAfterDisconnect = false;		/* 0x8102325F */
static bool s_isClosing = false;			/* 0x81023260 */
static SceInt32 s_queuedDialogType = 0;			/* 0x81023264 */
static string s_queuedDialogArg("");			/* 0x81023268 */
static string s_queuedDialogArgUnused("");		/* 0x81023278 */
static SceInt32 s_deferredCloseMode = 0;		/* 0x81023284 */
static math::v4 s_screenSize(960.0f, 544.0f, 0.0f, 0.0f);	/* 0x81023288 */

/* Forward declarations */
static inline __attribute__((always_inline)) void DispatchPageEvent(SceInt32 eventCode, SceInt32 subCode, SceInt32 extraVal);
static void EnqueueWaitJob(float waitMs);
static __attribute__((noinline)) SceInt32 CloseRootScene(void);
static void OnCloseRootSceneDone(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnRootSceneDeletedCleanState(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static __attribute__((noinline)) SceInt32 OpenMenuInternal(const PocketStationDialogParam *param, PocketStationCloseCallback closeCb);
static __attribute__((noinline)) PageHistoryStack *GetPageStack(void);
static __attribute__((noinline)) PocketStationMenuRoot *GetMenuRoot(void);
static __attribute__((noinline)) const wchar_t *GetPluginString(const IDParam &id);
static __attribute__((noinline)) PocketStationMenuState *GetMenuState(bool allowInactive);
static inline __attribute__((always_inline)) void CloseActiveDialog(void);
static inline __attribute__((always_inline)) void CloseActiveDialogResetType(void);
static __attribute__((noinline)) void HoldActiveDialogWidget(void);
static void UpdateScreenshotItemEnabled(ui::Widget *itemWidget, bool enabled);
static inline __attribute__((always_inline)) void RefreshTopMenuItemsAlpha(ui::ListView *listView);
static void ShowWidgetImmediate(ui::Widget *widget, float time);
static __attribute__((noinline)) void ConfigureTopMenuItemIds(PocketStationMenuState *state);
static __attribute__((noinline)) void OpenPageReuseRoot(PocketStationMenuState *state, SceInt32 pageIdx);
static __attribute__((noinline)) void OpenPagePushNew(PocketStationMenuState *state, SceInt32 pageIdx);
static __attribute__((noinline)) void PopPageAndDestroy(PocketStationMenuState *state, SceInt32 pageIdx);
static __attribute__((noinline)) void StartCorrespondentRefresh(PocketStationMenuState *state, PageHistoryEntry *entry);
static __attribute__((noinline)) void TriggerQuickRefresh(PocketStationMenuState *state, PageHistoryEntry *entry);
static void OnCorrespondentPollTimer(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnCorrespondentBuildListTimer(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnCorrespondentRestartPollTimer(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static __attribute__((noinline)) void ShowConnectingDialog(PocketStationMenuState *state, string peerName);
static __attribute__((noinline)) void ShowConnectFailedDialog(PocketStationMenuState *state, string peerName);
static __attribute__((noinline)) void ShowGeneralErrorDialog(void);
static __attribute__((noinline)) void ShowIncomingRequestDialog(PocketStationMenuState *state, string peerName);
static __attribute__((noinline)) void ShowScreenshotConfirmDialog(void);
static __attribute__((noinline)) void ShowScreenshotSavingDialog(void);
static __attribute__((noinline)) void ShowScreenshotErrorDialog(PocketStationMenuState *state, SceInt32 errorCode);
static __attribute__((noinline)) void ShowErrorCodeDialog(PocketStationMenuState *state, SceInt32 errorCode);
static __attribute__((noinline)) void ShowDisconnectingDialog(string peerName);
static __attribute__((noinline)) void ShowDisconnectedNotice(string peerName, SceInt32 reason, void (*onDone)(void));
static inline __attribute__((always_inline)) void QueueDialog(SceInt32 type, const string &arg, SceInt32 errorCode);
static void OnQueuedDialogTimer(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static __attribute__((noinline)) SceUInt32 GetCurrentScreenMode(void);
static __attribute__((noinline)) void OpenBgModePopup(void);
static __attribute__((noinline)) void UpdateBgModeItemText(ui::Widget *itemWidget);
static __attribute__((noinline)) void UpdateCorrespondentItemText(ui::Widget *itemWidget);
static __attribute__((noinline)) void ShowMode5Prompt(void (*onResult)(SceInt32));
static __attribute__((noinline)) void CloseMode5Prompt(void);
static __attribute__((noinline)) SceInt32 InitMenuState(void);
static __attribute__((noinline)) SceInt32 TermMenuState(void);
static __attribute__((noinline)) wstring GetGameIdString(void);
static __attribute__((noinline)) void InitRootMenuPage(PageHistoryEntry *rootEntry);
static void OnBgMergeComplete(void);
static __attribute__((noinline)) SceInt32 OnMenuCancelOrResume(void);

/* Page callbacks */
static void OnCloseButtonDefault(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnCloseButtonShortcut(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnBackButtonPressed(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnTopMenuCreate(ui::Widget *pageWidget, PageHistoryEntry *entry);
static void OnTopMenuDestroy(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnTopMenuEvent(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnTopMenuAfterCreate(ui::Widget *pageWidget, PageHistoryEntry *entry);
static void OnCorrespondentPage1Create(ui::Widget *pageWidget, PageHistoryEntry *entry);
static void OnCorrespondentPage1Destroy(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnCorrespondentPage1Event(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnCorrespondentDirectCreate(ui::Widget *pageWidget, PageHistoryEntry *entry);
static void OnCorrespondentDirectDestroy(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnCorrespondentDirectEvent(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnCorrespondentDirectAfterCreate(ui::Widget *pageWidget, PageHistoryEntry *entry);
static void OnManualCreate(ui::Widget *pageWidget, PageHistoryEntry *entry);
static void OnManualDestroy(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnManualEvent(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData);
static void OnManualRightStick(const math::v2 &stick);

/* Page table (0x81023080) */
static PageDesc s_pages[kPageCount] = {
	{
		"back_ground_page_id", true,
		OnTopMenuCreate, OnTopMenuDestroy, OnTopMenuEvent,
		OnTopMenuAfterCreate, NULL, OnCloseButtonDefault, NULL
	},
	{
		"psi_correspondent_list", false,
		OnCorrespondentPage1Create, OnCorrespondentPage1Destroy, OnCorrespondentPage1Event,
		NULL, NULL, OnCloseButtonDefault, OnBackButtonPressed
	},
	{
		"psi_correspondent_list_direct_open", false,
		OnCorrespondentDirectCreate, OnCorrespondentDirectDestroy, OnCorrespondentDirectEvent,
		OnCorrespondentDirectAfterCreate, NULL, OnCloseButtonDefault, OnBackButtonPressed
	},
	{
		"psi_correspondent_list_direct_open_with_short_cut", false,
		OnCorrespondentDirectCreate, OnCorrespondentDirectDestroy, OnCorrespondentDirectEvent,
		OnCorrespondentDirectAfterCreate, NULL, OnCloseButtonShortcut, NULL
	},
	{
		"psi_read_manual", false,
		OnManualCreate, OnManualDestroy, OnManualEvent,
		NULL, OnManualRightStick, NULL, OnBackButtonPressed
	},
};

/* ============================================================================
 * Helpers for typed FindChild, string replacement, and widget show-hold checks
 * ============================================================================ */

template <typename T>
static inline __attribute__((always_inline)) T *FindChildTyped(ui::Widget *parent, const char *name)
{
	if (parent == NULL)
		return NULL;
	if (parent->FindChild(IDParam(name), 0) != NULL &&
	    parent->FindChild(IDParam(name), 0)->IsInherit(T::TypeName()))
		return static_cast<T *>(parent->FindChild(IDParam(name), 0));
	return NULL;
}

template <typename T>
static inline __attribute__((always_inline)) T *FindChildByNameTyped(ui::Widget *parent, const char *name)
{
	if (parent == NULL)
		return NULL;
	if (parent->FindChild(name, 0) != NULL &&
	    parent->FindChild(name, 0)->IsInherit(T::TypeName()))
		return static_cast<T *>(parent->FindChild(name, 0));
	return NULL;
}

static inline __attribute__((always_inline)) void ReplaceFirstPercent1(wstring &text, const string &utf8Arg)
{
	wstring pat;
	common::Utf8ToUtf16(string("%1"), &pat, 0);
	wstring rep;
	common::Utf8ToUtf16(utf8Arg, &rep, 0);
	size_t pos = text.find(pat, 0);
	if (pos != wstring::npos)
		text.replace(pos, pat.size(), rep);
}

static inline __attribute__((always_inline)) wstring LoadPluginWString(SceUInt32 hash)
{
	const wchar_t *raw = g_pocketStationPlugin->GetString(IDParam(hash));
	return raw != NULL ? wstring(raw) : wstring();
}

/* 0x810164A0: show widget immediately or over time */
__attribute__((noinline))
static void ShowWidgetImmediate(ui::Widget *widget, float time)
{
	if (widget == NULL)
		return;
	if (time > 0.0f)
		widget->Show(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
	else
		widget->Show(0xff, NULL, NULL, 0.0f);
}

/* ============================================================================
 * WaitJob (0x81001C7E, vtable @ 0x8102276C)
 * ============================================================================ */

typedef void (*WaitJobFinishCb)(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData);

class WaitJob : public job::JobItem {
public:
	WaitJob(float waitMs, WaitJobFinishCb cb, void *userData)
		: job::JobItem("WaitJob", NULL)
		, m_sleepMs((SceInt32)(waitMs / 13.3f))
		, m_callback(cb)
		, m_userData(userData)
	{
		if (m_sleepMs <= 0)
			m_sleepMs = 1;
	}

	virtual ~WaitJob()
	{
		m_sleepMs = 0;
	}

	virtual int32_t Run()
	{
		thread::Sleep(m_sleepMs);
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
		m_callback(-1, NULL, NULL, m_userData);
	}

private:
	SceInt32 m_sleepMs;
	WaitJobFinishCb m_callback;
	void *m_userData;
};

static void OnWaitJobFinish(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (userData != NULL)
		CloseRootScene();
}

/* ============================================================================
 * CommonGuiDialog Handlers (0x8101583C..0x81019B1C)
 * ============================================================================ */

static inline __attribute__((always_inline)) void DispatchPageEvent(SceInt32 eventCode, SceInt32 subCode, SceInt32 extraVal)
{
	s_pages[s_menuState->currentPageIdx].onEvent(kInternalEventTag,
		reinterpret_cast<ui::Handler *>(eventCode),
		reinterpret_cast<ui::Event *>(subCode),
		reinterpret_cast<void *>(extraVal));
}

/* Mode 3 error dialog handler (0x8101583C) */
class Mode3ErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~Mode3ErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		bool isAborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_POCKETSTATION) != 0;
		HoldActiveDialogWidget();
		EnqueueWaitJob((float)(isAborted ? 16.66 : 400.0));
	}
};

/* Mode 4 hint dialog handler (0x810158A4) */
class Mode4HintDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~Mode4HintDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		CloseRootScene();
	}
};

/* Dialog 1: Connecting... (0x81018E6C / 0x81018EF8) */
class ConnectingDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ConnectingDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button == 3)
			DispatchPageEvent(1, 0, 0);
		CloseActiveDialogResetType();
	}
};

class ConnectingDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual ~ConnectingDialogOpenHandler() {}
	virtual void operator()(SceInt32 id)
	{
		s_activeDialogPart4 = SceCommonGuiDialog_8947FC23(id, 4);
	}
};

/* Dialog 2: Connect failed (0x81018F34) */
class ConnectFailedDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ConnectFailedDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button == 2)
			DispatchPageEvent(2, 0, 0);
		CloseActiveDialogResetType();
	}
};

/* Dialog 3: General error (0x81018FC0) */
class GeneralErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~GeneralErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button == 2)
			DispatchPageEvent(3, 0, 0);
		CloseActiveDialogResetType();
	}
};

/* Dialog 4: Incoming request (0x8101904C) */
class IncomingReqDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~IncomingReqDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button == 4)
			DispatchPageEvent(4, 1, 0);
		else if (button == 5)
			DispatchPageEvent(4, 2, 0);
		CloseActiveDialogResetType();
	}
};

/* Dialog 5: Screenshot confirm (0x8101910C / 0x810191CC) */
class ScreenshotConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ScreenshotConfirmDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button == 2)
			DispatchPageEvent(5, 1, 0);
		else if (button == 3)
			DispatchPageEvent(5, 2, 0);
		CloseActiveDialogResetType();
	}
};

class ScreenshotConfirmOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual ~ScreenshotConfirmOpenHandler() {}
	virtual void operator()(SceInt32 id)
	{
		ui::Widget *btnOk = SceCommonGuiDialog_8947FC23(id, 12);
		if (btnOk != NULL) {
			wstring label = LoadPluginWString(kStrDlgScreenshotOkBtn);
			btnOk->SetString(label, 0);
		}
		ui::Widget *btnCancel = SceCommonGuiDialog_8947FC23(id, 13);
		if (btnCancel != NULL) {
			wstring label = LoadPluginWString(kStrDlgScreenshotCancelBtn);
			btnCancel->SetString(label, 0);
		}
		ui::Widget *preview = SceCommonGuiDialog_8947FC23(id, 5);
		if (preview != NULL) {
			math::v4 size(214.0f, 120.0f, 0.0f, 0.0f);
			preview->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
	}
};

/* Dialog 6: Screenshot saving (0x810193DC / 0x8101943C) */
class ScreenshotSavingDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ScreenshotSavingDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		CloseActiveDialogResetType();
	}
};

class ScreenshotSavingOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual ~ScreenshotSavingOpenHandler() {}
	virtual void operator()(SceInt32 id)
	{
		ui::Widget *btn = SceCommonGuiDialog_8947FC23(id, 12);
		if (btn != NULL)
			btn->Hide(0xff, NULL, NULL, 0.0f);
		ui::Widget *preview = SceCommonGuiDialog_8947FC23(id, 5);
		if (preview != NULL) {
			math::v4 size(214.0f, 120.0f, 0.0f, 0.0f);
			preview->SetSize(size, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
		ui::Widget *textWidget = SceCommonGuiDialog_8947FC23(id, 1);
		if (textWidget != NULL && g_pocketStationPlugin != NULL) {
			ui::Widget *w = g_pocketStationPlugin->CreateWidget(
				textWidget, ui::BusyIndicator::TypeName(),
				IDParam("screenshot_busy_indicator"),
				IDParam("style_busyindicator"));
			ui::BusyIndicator *busy = static_cast<ui::BusyIndicator *>(w);
			if (busy != NULL) {
				math::v4 busySize(32.0f, 32.0f, 0.0f, 0.0f);
				busy->SetSize(busySize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
				math::v4 textSize = *textWidget->GetSize(0);
				math::v4 busyPos(-textSize.extract_x() * 0.5f - 24.0f, 0.0f, 0.0f, 0.0f);
				busy->SetPos(busyPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
				busy->Start();
			}
		}
	}
};

/* Dialog 7: Screenshot error (0x810196F0) */
class ScreenshotErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ScreenshotErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		CloseActiveDialogResetType();
	}
};

/* Dialog 8: Disconnecting... (0x81019750 / 0x810199D4) */
class DisconnectingOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual ~DisconnectingOpenHandler() {}
	virtual void operator()(SceInt32 id)
	{
		ui::Widget *frame = SceCommonGuiDialog_8947FC23(id, 4);
		if (frame != NULL) {
			math::v4 size = *frame->GetSize(0);
			math::v4 wider(size.extract_x() + 100.0f, size.extract_y(),
				size.extract_z(), size.extract_w());
			frame->SetSize(wider, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
		ui::Widget *textWidget = SceCommonGuiDialog_8947FC23(id, 1);
		if (textWidget != NULL && g_pocketStationPlugin != NULL) {
			ui::Widget *w = g_pocketStationPlugin->CreateWidget(
				textWidget, ui::BusyIndicator::TypeName(),
				IDParam("disconnect_busy_indicator"),
				IDParam("style_busyindicator"));
			ui::BusyIndicator *busy = static_cast<ui::BusyIndicator *>(w);
			if (busy != NULL) {
				math::v4 busySize(32.0f, 32.0f, 0.0f, 0.0f);
				busy->SetSize(busySize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
				math::v4 textSize = *textWidget->GetSize(0);
				math::v4 busyPos(-textSize.extract_x() * 0.5f - 24.0f, 0.0f, 0.0f, 0.0f);
				busy->SetPos(busyPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
				busy->Start();
			}
		}
	}
};

class NoopDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~NoopDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
	}
};

class NoticeDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~NoticeDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
	}
};

class NoopLayoutOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual ~NoopLayoutOpenHandler() {}
	virtual void operator()(SceInt32 id)
	{
		(void)id;
	}
};

/* Dialog 9: Mode 5 prompt (0x810199FC) */
class Mode5PromptDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~Mode5PromptDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (s_mode5PromptCb != NULL) {
			SceInt32 action = (button == 2 || button == 4) ? 3 : 4;
			s_mode5PromptCb(action);
		}
		s_mode5PromptCb = NULL;
		CloseActiveDialogResetType();
	}
};

/* Dialog 10: Error code dialog (0x81019A90) */
class ErrorCodeDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ErrorCodeDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		CloseActiveDialogResetType();
	}
};

/* ============================================================================
 * ListView ItemFactories (0x81016660 & 0x8101801C)
 * ============================================================================ */

/* 0x81015C9C: update screenshot top-menu item enabled/disabled state */
__attribute__((noinline))
static void UpdateScreenshotItemEnabled(ui::Widget *itemWidget, bool enabled)
{
	ui::Button *btn = FindChildTyped<ui::Button>(itemWidget, "list_item_button");
	ui::Text *text = FindChildTyped<ui::Text>(itemWidget, "list_item_1st_text");
	if (text != NULL) {
		const wchar_t *str = GetPluginString(IDParam(kStrTopItemScreenshot));
		wstring ws(str != NULL ? str : L"");
		text->SetString(ws, 0);
	}
	if (btn != NULL) {
		if (enabled) {
			itemWidget->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnTopMenuEvent, NULL), true);
		} else {
			btn->m_sound_mask &= ~(1u << ui::ButtonBase::SOUND_DECIDE);
			itemWidget->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(NULL, NULL), true);
		}
	}
}

static inline __attribute__((always_inline)) void RefreshTopMenuItemsAlpha(ui::ListView *listView)
{
	if (listView == NULL)
		return;
	SceInt32 count = listView->GetCellNum(0);
	PocketStationMenuState *state = GetMenuState(false);
	for (SceInt32 i = 0; i < count; ++i) {
		ui::ListItem *item = listView->GetListItem(0, i);
		if (item != NULL) {
			if (state->topMenuItemIds[i] != 0) {
				item->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			} else {
				UpdateScreenshotItemEnabled(item, g_pocsMenuParam.screenshotState == 0);
			}
		}
	}
}

static inline __attribute__((always_inline)) void ResetListViewItemsAlpha(ui::ListView *listView)
{
	if (listView == NULL)
		return;
	SceInt32 count = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < count; ++i) {
		ui::ListItem *item = listView->GetListItem(0, i);
		if (item != NULL)
			item->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

static inline __attribute__((always_inline)) void DimOtherListViewItems(ui::ListView *listView, SceInt32 keepIndex)
{
	if (listView == NULL)
		return;
	SceInt32 count = listView->GetCellNum(0);
	for (SceInt32 i = 0; i < count; ++i) {
		if (i != keepIndex) {
			ui::ListItem *item = listView->GetListItem(0, i);
			if (item != NULL)
				item->SetMetaAlpha(0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
}

/* Top menu ListView factory (vtable @ 0x810227CC, Create @ 0x81016660) */
class TopMenuItemFactory : public ui::listview::ItemFactory {
public:
	explicit TopMenuItemFactory(PocketStationMenuState *state)
		: m_state(state)
	{
	}

	virtual ~TopMenuItemFactory() {}

	virtual ui::ListItem *Create(CreateParam &param)
	{
		ui::ListItem *item = NULL;
		SceInt32 itemType = m_state->topMenuItemIds[param.m_cell];
		Plugin::TemplateOpenParam openParam;

		switch (itemType) {
		case 0:
		case 3:
			g_pocketStationPlugin->TemplateOpen(param.m_parent,
				IDParam("list_item_03_template"), openParam);
			item = FindChildByNameTyped<ui::ListItem>(param.m_parent, "list_item03");
			break;
		case 1:
			g_pocketStationPlugin->TemplateOpen(param.m_parent,
				IDParam("list_item_04_template"), openParam);
			item = FindChildByNameTyped<ui::ListItem>(param.m_parent, "list_item04");
			break;
		case 2:
			g_pocketStationPlugin->TemplateOpen(param.m_parent,
				IDParam("list_item_01_template"), openParam);
			item = FindChildByNameTyped<ui::ListItem>(param.m_parent, "list_item01");
			break;
		case 4:
			g_pocketStationPlugin->TemplateOpen(param.m_parent,
				IDParam("list_item_label_template"), openParam);
			item = FindChildByNameTyped<ui::ListItem>(param.m_parent, "list_item_label");
			break;
		default:
			return NULL;
		}

		if (item == NULL)
			return NULL;

		item->SetName("");
		math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		item->SetSize(cellSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		item->SetAdjust(1);

		ui::Button *btn = NULL;
		switch (itemType) {
		case 0:
			btn = FindChildTyped<ui::Button>(item, "list_item_button");
			UpdateScreenshotItemEnabled(item, g_pocsMenuParam.screenshotState == 0);
			break;
		case 1: {
			btn = FindChildTyped<ui::Button>(item, "list_item_button");
			ui::Text *t = FindChildTyped<ui::Text>(item, "list_item_1st_text");
			if (t != NULL) {
				const wchar_t *str = GetPluginString(IDParam(kStrTopItemCorrespondent));
				wstring ws(str != NULL ? str : L"");
				t->SetString(ws, 0);
			}
			UpdateCorrespondentItemText(item);
			if (btn != NULL) {
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(OnTopMenuEvent, NULL), false);
			}
			break;
		}
		case 2: {
			btn = FindChildTyped<ui::Button>(item, "list_item_button");
			ui::Text *t = FindChildTyped<ui::Text>(item, "list_item_1st_text");
			if (t != NULL) {
				const wchar_t *str = GetPluginString(IDParam(kStrTopItemScreenMode));
				wstring ws(str != NULL ? str : L"");
				t->SetString(ws, 0);
			}
			UpdateBgModeItemText(item);
			if (btn != NULL) {
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(OnTopMenuEvent, NULL), false);
			}
			break;
		}
		case 3: {
			btn = FindChildTyped<ui::Button>(item, "list_item_button");
			ui::Text *t = FindChildTyped<ui::Text>(item, "list_item_1st_text");
			if (t != NULL) {
				const wchar_t *str = GetPluginString(IDParam(kStrTopItemManual));
				wstring ws(str != NULL ? str : L"");
				t->SetString(ws, 0);
			}
			if (btn != NULL) {
				btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					new ui::EventCBListener(OnTopMenuEvent, NULL), false);
			}
			break;
		}
		case 4: {
			ui::Plane *labelPlane = FindChildTyped<ui::Plane>(item, "list_item_label_plane");
			if (labelPlane != NULL) {
				ui::Text *labelText = FindChildTyped<ui::Text>(labelPlane, "list_item_1st_text");
				if (labelText != NULL) {
					const wchar_t *str = GetPluginString(IDParam(kStrTopItemGameIdLabel));
					wstring ws(str != NULL ? str : L"");
					labelText->SetString(ws, 0);
				}
				ui::Text *valueText = FindChildTyped<ui::Text>(labelPlane, "list_item_2nd_text");
				if (valueText != NULL) {
					wstring gameId = GetGameIdString();
					valueText->SetString(gameId, 0);
				}
			}
			return item;
		}
		default:
			return item;
		}

		if (btn != NULL) {
			btn->SetName("list_item_button");
			btn->SetHitBox(1, math::v4(110.0f, 0.0f, 0.0f, 0.0f),
				math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			btn->EnableLongPressTextAutoScroll(2000);
			ShowWidgetImmediate(btn, 0.0f);
		}
		return item;
	}

private:
	PocketStationMenuState *m_state;
};

/* Correspondent list ListView factory (vtable @ 0x81022904, Create @ 0x8101801C) */
class CorrespondentItemFactory : public ui::listview::ItemFactory {
public:
	explicit CorrespondentItemFactory(PocketStationMenuState *state)
		: m_state(state)
	{
	}

	virtual ~CorrespondentItemFactory() {}

	virtual ui::ListItem *Create(CreateParam &param)
	{
		Plugin::TemplateOpenParam openParam;
		g_pocketStationPlugin->TemplateOpen(param.m_parent,
			IDParam("list_item_03i_template"), openParam);

		ui::ListItem *item = FindChildTyped<ui::ListItem>(param.m_parent, "list_item03");
		if (item == NULL)
			return NULL;

		item->SetName("");
		math::v4 cellSize = param.m_list_view->GetCellSize(param.m_segment, param.m_cell);
		item->SetSize(cellSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		item->SetAdjust(1);

		ui::Button *btn = FindChildTyped<ui::Button>(item, "list_item_button");
		ui::Text *text = FindChildTyped<ui::Text>(item, "list_item_1st_text");
		ui::Plane *indicator = FindChildTyped<ui::Plane>(item, "list_indicator_on");

		bool isConnected = (m_state->currentPeerStatus == 0 &&
			m_state->correspondentList[param.m_cell].id == m_state->currentPeer.id);

		if (text != NULL) {
			string peerName(m_state->correspondentList[param.m_cell].name);
			wstring wname;
			common::Utf8ToUtf16(peerName, &wname, 0);
			if (isConnected) {
				const wchar_t *suffix = g_pocketStationPlugin->GetString(
					IDParam(kStrPeerConnectedSuffix));
				if (suffix != NULL)
					wname.append(suffix);
			}
			text->SetString(wname, 0);
		}

		if (btn != NULL) {
			btn->SetName("list_item_button");
			btn->SetHitBox(1, math::v4(110.0f, 0.0f, 0.0f, 0.0f),
				math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			btn->EnableLongPressTextAutoScroll(2000);
			btn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(s_pages[s_menuState->currentPageIdx].onEvent, NULL),
				false);
			btn->Show(0xff, new Timer(0.0f, 0, 0, -1, NULL), NULL, 0.0f);
			btn->SetFocusDirection(2, IDParam("corner_button_back"));
			if (param.m_list_view->GetCellNum(param.m_segment) - 1 == param.m_cell)
				btn->SetFocusDirection(1, IDParam("corner_button_back"));
		}

		if (indicator != NULL && !isConnected)
			indicator->Hide(0xff, NULL, NULL, 0.0f);

		return item;
	}

private:
	PocketStationMenuState *m_state;
};

/* ============================================================================
 * PocketStationMenu public API (0x810003B4..0x81000400)
 * ============================================================================ */

/* 0x81001C68 */
static __attribute__((noinline)) SceInt32 CopyResultDataInternal(void *outBuffer)
{
	sceClibMemcpy_safe(outBuffer, &g_pocsMenuParam.screenMode, 8);
	return SCE_OK;
}

/* 0x81001D9E */
static __attribute__((noinline)) SceInt32 CloseMenuInternal(bool isAborted)
{
	HoldActiveDialogWidget();
	EnqueueWaitJob((float)(isAborted ? 16.66 : 400.0));
	return SCE_OK;
}

/* 0x8100492E */
static __attribute__((noinline)) SceInt32 InitMenuGlobals(void)
{
	s_menuRoot = NULL;
	s_rootScene = NULL;
	return SCE_OK;
}

/* 0x81004946 */
static __attribute__((noinline)) SceInt32 OpenMenuEntry(const PocketStationDialogParam *param,
	PocketStationCloseCallback closeCb)
{
	return OpenMenuInternal(param, closeCb);
}

/* 0x8100494E */
static __attribute__((noinline)) SceInt32 ResumeMenuInternal(void)
{
	if (s_menuRoot != NULL) {
		OnMenuCancelOrResume();
	} else if (g_pocsMenuParam.openMode == 5 && g_pocsMenuParam.resumeFlag == 0) {
		CloseMode5Prompt();
	}
	return SCE_OK;
}

/* 0x810003B4 */
SceInt32 PocketStationMenu::CopyResultData(void *outBuffer)
{
	return CopyResultDataInternal(outBuffer);
}

/* 0x810003BC */
SceInt32 PocketStationMenu::Initialize(void)
{
	return InitMenuGlobals();
}

/* 0x810003C4 */
SceInt32 PocketStationMenu::Stop(void)
{
	return SCE_OK;
}

/* 0x810003C8 */
SceInt32 PocketStationMenu::Finalize(void)
{
	while (thread::CallQueue::main_thread_callqueue.NumItems() != 0)
		thread::Sleep(16);
	return SCE_OK;
}

/* 0x810003E8 */
SceInt32 PocketStationMenu::Open(const PocketStationDialogParam *param,
	PocketStationCloseCallback closeCb)
{
	return OpenMenuEntry(param, closeCb);
}

/* 0x810003F0 */
SceInt32 PocketStationMenu::Close(bool isAborted)
{
	return CloseMenuInternal(isAborted);
}

/* 0x810003F8 */
SceInt32 PocketStationMenu::Resume(void)
{
	return ResumeMenuInternal();
}

/* ============================================================================
 * PocketStationMenuRoot (0x81000400..0x81003068)
 * ============================================================================ */

static void OnMenuRootCloseBtn(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	s_menuRoot->CloseToRootAndFinish();
}

static void OnFadeOutComplete(Timer *timer, ui::AnimListener *listener,
	void *widget, void *userDataA, void *userDataB)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)userDataA;
	(void)userDataB;
	s_menuRoot->CloseToRootAndFinish();
}

static void OnPopWidgetFadeOutComplete(Timer *timer, ui::AnimListener *listener,
	void *widget, void *targetWidget, void *unusedData)
{
	(void)timer;
	(void)listener;
	(void)widget;
	(void)unusedData;
	ui::Widget *w = static_cast<ui::Widget *>(targetWidget);
	if (w != NULL)
		w->DestroyWidget();
}

/* 0x81000400 */
void PocketStationMenuRoot::PushFurlChild(ui::Widget *pageWidget, const IDParam &childId)
{
	if (pageWidget == NULL)
		return;
	FurlPageController *ctrl = FurlPageController::Instance();
	ui::Widget *child = pageWidget->FindChild(IDParam(childId.m_id), 0);
	if (child != NULL && ctrl != NULL)
		ctrl->PushWithFade(child);
}

/* 0x8100048A */
PocketStationMenuRoot::PocketStationMenuRoot(ui::Widget *rootGroup, PageHistoryEntry *rootEntry)
	: m_analogListener()
{
	(void)rootGroup;
	if (g_pocketStationPlugin == NULL || s_rootScene == NULL)
		return;

	FurlPageController::Create(g_pocketStationPlugin, s_rootScene);

	Plugin::TemplateOpenParam openParam;
	g_pocketStationPlugin->TemplateOpen(rootEntry->widget,
		IDParam("plane_back_ground_template"), openParam);

	ui::Plane *bgPlane = FindChildTyped<ui::Plane>(rootEntry->widget, "plane_back_ground");
	if (bgPlane != NULL) {
		intrusive_ptr<graph::Surface> tex = g_pocketStationPlugin->GetTexture(
			IDParam("tex_back_ground"));
		bgPlane->SetTexture(tex, 0, 0);
	}

	Plugin::TemplateOpenParam hdrOpenParam;
	g_pocketStationPlugin->TemplateOpen(rootEntry->widget,
		IDParam("plane_page_header_template"), hdrOpenParam);

	rootEntry->headerPlane = FindChildTyped<ui::Plane>(rootEntry->widget,
		"plane_top_menu_header");

	ui::Text *titleText = FindChildTyped<ui::Text>(rootEntry->widget, "text_top_menu_title");
	if (titleText != NULL) {
		const wchar_t *str = g_pocketStationPlugin->GetString(IDParam("msg_settings"));
		wstring ws(str != NULL ? str : L"");
		titleText->SetString(ws, 0);
	}

	ui::PlaneButton *closeBtn = FindChildTyped<ui::PlaneButton>(rootEntry->widget,
		"button_close_menu");
	if (closeBtn != NULL) {
		closeBtn->EnableLongPressTextAutoScroll(2000);
		closeBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(OnMenuRootCloseBtn, NULL), true);
	}
	rootEntry->closeButton = closeBtn;

	ui::Widget *bgChild = rootEntry->widget->FindChild(IDParam("plane_back_ground"), 0);
	Plugin::TemplateOpenParam lvOpenParam;
	g_pocketStationPlugin->TemplateOpen(bgChild,
		IDParam("list_view_top_menu_template"), lvOpenParam);

	rootEntry->listView = FindChildTyped<ui::ListView>(rootEntry->widget, "list_view_top_menu");
	PushFurlChild(rootEntry->widget, IDParam("list_view_top_menu"));
}

/* 0x810011E4 */
PocketStationMenuRoot::~PocketStationMenuRoot()
{
	FurlPageController::Instance()->Pop();
	FurlPageController::Destroy();
}

/* 0x81001250 */
bool PocketStationMenuIsFurlAnimEnabled(void)
{
	return s_openModeConfigs[g_pocsMenuParam.openMode].useFurlAnim;
}

/* 0x8100126E */
void PocketStationMenuRoot::PopCurrentPage(PageHistoryEntry *topEntry)
{
	ui::Widget *popped = FurlPageController::Instance()->Pop();
	if (popped != NULL) {
		popped->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
			OnPopWidgetFadeOutComplete, popped);
	}

	if (topEntry != NULL && topEntry->widget != NULL) {
		ui::Plane *hdr = FindChildTyped<ui::Plane>(topEntry->widget, "plane_top_menu_header");
		if (hdr != NULL) {
			hdr->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			if (PocketStationMenuIsFurlAnimEnabled()) {
				math::v4 pos = hdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				math::v4 dst(400.0f, pos.extract_y(), pos.extract_z(), pos.extract_w());
				hdr->SetPos(dst, new Timer(200.0f, 0, 0, -1, NULL),
					ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			}
		}
	}

	if (s_pageStack != NULL && s_pageStack->m_entries != NULL) {
		if (!s_pageStack->m_entries->empty()) {
			PageHistoryEntry *last = s_pageStack->m_entries->back();
			s_pageStack->m_entries->pop_back();
			if (last != NULL) {
				last->widget = NULL;
				if (!last->pageId.empty())
					last->pageId.erase(0, (size_t)-1);
				delete last;
			}
		}

		PageHistoryEntry *prev = s_pageStack->GetFromTop(0);
		if (prev != NULL && prev->widget != NULL) {
			ui::Plane *hdr = FindChildTyped<ui::Plane>(prev->widget, "plane_top_menu_header");
			if (hdr != NULL) {
				hdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
					ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
				if (PocketStationMenuIsFurlAnimEnabled()) {
					math::v4 pos = hdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
					math::v4 dst(0.0f, pos.extract_y(), pos.extract_z(), pos.extract_w());
					hdr->SetPos(dst, new Timer(200.0f, 0, 0, -1, NULL),
						ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
				}
			}

			ui::ListView *lv = FindChildTyped<ui::ListView>(prev->widget, "list_view_top_menu");
			if (lv != NULL) {
				lv->m_hit_detect_mode = 0;
				lv->m_hit_detect_b_mode = 0;
			}

			if (prev->closeButton != NULL)
				prev->closeButton->Show(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
			if (prev->backButton != NULL)
				prev->backButton->Show(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
		}
	}
}

/* 0x81001C7E */
__attribute__((noinline))
static void EnqueueWaitJob(float waitMs)
{
	common::SharedPtr<job::JobItem> item(new WaitJob(waitMs, OnWaitJobFinish, s_pageStack));
	job::JobQueue::default_queue->Enqueue(item);
}

/* 0x81001DD8 */
void PocketStationMenuRoot::DestroyPageById(string pageId)
{
	if (s_rootScene == NULL)
		return;
	ui::Widget *child = s_rootScene->FindChild(IDParam(pageId), 0);
	if (child != NULL)
		child->DestroyWidget();
}

/* 0x81001E58 */
void PocketStationMenuRoot::CloseToRootAndFinish(void)
{
	if (s_menuRoot != NULL && s_pageStack != NULL) {
		while (true) {
			PageHistoryEntry *entry = s_pageStack->GetFromTop(0);
			if (entry == NULL)
				break;

			if (entry->listView != NULL)
				ScePafWidget_A96A0B4A(entry->listView, 1);
			if (entry->closeButton != NULL)
				ScePafWidget_A96A0B4A(entry->closeButton, 1);
			if (entry->backButton != NULL)
				ScePafWidget_A96A0B4A(entry->backButton, 1);

			if (entry->pageId == "back_ground_page_id") {
				if (PocketStationMenuIsFurlAnimEnabled()) {
					ui::Plane *hdr = FindChildTyped<ui::Plane>(
						entry->widget, "plane_top_menu_header");
					if (hdr != NULL) {
						hdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
							ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
						math::v4 pos = hdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
						math::v4 dst(0.0f, pos.extract_y(), pos.extract_z(), pos.extract_w());
						hdr->SetPos(dst, new Timer(200.0f, 0, 0, -1, NULL),
							ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
					}
				}
				if (entry->closeButton != NULL)
					entry->closeButton->Show(0xff, NULL, NULL, 0.0f);
				break;
			}

			ui::Widget *popped = FurlPageController::Instance()->Pop();
			if (popped != NULL)
				popped->DestroyWidget();

			DestroyPageById(entry->pageId);

			if (!s_pageStack->m_entries->empty()) {
				PageHistoryEntry *last = s_pageStack->m_entries->back();
				s_pageStack->m_entries->pop_back();
				if (last != NULL) {
					last->widget = NULL;
					if (!last->pageId.empty())
						last->pageId.erase(0, (size_t)-1);
					delete last;
				}
			}
		}
	}

	bool isAborted = SceCommonDialogMain_75F10F83(COMMON_DIALOG_TYPE_POCKETSTATION) != 0;
	HoldActiveDialogWidget();
	EnqueueWaitJob((float)(isAborted ? 16.66 : 400.0));
}

/* 0x81002350 */
void PocketStationMenuRoot::FadeAllPagesAndClose(SceInt32 transMode)
{
	if (s_menuRoot == NULL || s_pageStack == NULL || s_pageStack->m_entries == NULL)
		return;

	common::transition::Type transType = (transMode == 1)
		? (common::transition::Type)15
		: (common::transition::Type)0;

	SceInt32 count = (SceInt32)s_pageStack->m_entries->size();
	for (SceInt32 i = 0; i < count; ++i) {
		PageHistoryEntry *entry = s_pageStack->GetFromTop(i);
		ScePafWidget_A96A0B4A(entry->widget, 1);
		ScePafCommon_B48C9BDC(0.0f, entry->widget, transType, false, false);
		Timer *t = new Timer(200.0f, 2, 0, -1, NULL);
		if (i == 0) {
			entry->widget->SetMetaAlpha(0.0f, t, ui::Widget::ANIM_META_ALPHA, 0,
				0.0f, OnFadeOutComplete, NULL);
		} else {
			entry->widget->SetMetaAlpha(0.0f, t, ui::Widget::ANIM_META_ALPHA, 0,
				0.0f, NULL, NULL);
		}
	}
}

/* 0x810024DE */
void PocketStationMenuRoot::SetTopPageWidgetsVisible(bool visible, bool immediate)
{
	if (s_pageStack == NULL)
		return;
	float time = immediate ? 0.0f : 400.0f;
	PageHistoryEntry *entry = s_pageStack->GetFromTop(0);
	if (entry == NULL)
		return;

	if (visible) {
		if (entry->listView != NULL) {
			if (time > 0.0f)
				entry->listView->Show(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->listView->Show(0xff, NULL, NULL, 0.0f);
		}
		if (entry->prevListView != NULL) {
			if (time > 0.0f)
				entry->prevListView->Show(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->prevListView->Show(0xff, NULL, NULL, 0.0f);
		}
		if (entry->headerPlane != NULL) {
			if (time > 0.0f)
				entry->headerPlane->Show(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->headerPlane->Show(0xff, NULL, NULL, 0.0f);
		}
		if (entry->closeButton != NULL) {
			if (time > 0.0f)
				entry->closeButton->Show(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->closeButton->Show(0xff, NULL, NULL, 0.0f);
		}
		if (entry->backButton != NULL) {
			if (time > 0.0f)
				entry->backButton->Show(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->backButton->Show(0xff, NULL, NULL, 0.0f);
		}
	} else {
		if (entry->listView != NULL) {
			if (time > 0.0f)
				entry->listView->Hide(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->listView->Hide(0xff, NULL, NULL, 0.0f);
		}
		if (entry->prevListView != NULL) {
			if (time > 0.0f)
				entry->prevListView->Hide(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->prevListView->Hide(0xff, NULL, NULL, 0.0f);
		}
		if (entry->headerPlane != NULL) {
			if (time > 0.0f)
				entry->headerPlane->Hide(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->headerPlane->Hide(0xff, NULL, NULL, 0.0f);
		}
		if (entry->closeButton != NULL) {
			if (time > 0.0f)
				entry->closeButton->Hide(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->closeButton->Hide(0xff, NULL, NULL, 0.0f);
		}
		if (entry->backButton != NULL) {
			if (time > 0.0f)
				entry->backButton->Hide(0xff, new Timer(time, 0, 0, -1, NULL), NULL, 0.0f);
			else
				entry->backButton->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

/* 0x81002E44 */
void PocketStationMenuRoot::SetBackgroundDimmed(bool bright)
{
	if (s_rootScene->FindChild(IDParam("plane_back_ground"), 0) != NULL &&
	    s_rootScene->FindChild(IDParam("plane_back_ground"), 0)->IsInherit(ui::Plane::TypeName())) {
		ui::Widget *bg = s_rootScene->FindChild(IDParam("plane_back_ground"), 0);
		if (bg != NULL) {
			bg->SetMetaAlpha(bright ? 1.0f : 0.5f, NULL, ui::Widget::ANIM_META_ALPHA, 0,
				0.0f, NULL, NULL);
		}
	}
}

/* 0x81003B74 */
ui::Widget *PocketStationMenuRoot::CreatePageGroup(const IDParam &pageId)
{
	ui::Widget *w = g_pocketStationPlugin->CreateWidget(s_rootScene,
		ui::Group::TypeName(), pageId, IDParam((uint32_t)0));
	ScePafCommon_6CF3A3C8(0.0f, w, (common::transition::Type)0, false, false);
	w->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	w->SetMetaAlpha(1.0f, new Timer(200.0f, 2, 0, -1, NULL),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	return w;
}

/* ============================================================================
 * Mode 3 / Mode 4 / Mode 5 Standalone Dialogs (0x81003068..0x81003B74)
 * ============================================================================ */

/* 0x81003068 */
static __attribute__((noinline)) SceUInt32 MapErrorCodeToStringHash(SceInt32 errorCode, SceInt32 *outShowCode)
{
	*outShowCode = 1;
	if (errorCode == kPocsErrIo) {
		*outShowCode = 0;
		return kStrDlgIoError;
	}
	return kStrDlgGeneralError;
}

/* 0x8100308E */
static __attribute__((noinline)) void OpenMode3ErrorDialog(SceInt32 errorCode)
{
	CommonGuiMessageDialogParam param(errorCode);
	param.option.flags = 1;
	param.resourcePlugin = g_pocketStationPlugin;
	sce_paf_memset(param.dimmerColor, 0, sizeof(param.dimmerColor));
	if (errorCode == kPocsErrIo) {
		param.buttonCount = 0;
		param.defaultButton = 0;
		param.title.format = LoadPluginWString(kStrDlgIoError);
	}
	param.handler = new Mode3ErrorDialogHandler();
	SceCommonGuiDialog_20B141F1(&param);
}

/* 0x81003242 */
static __attribute__((noinline)) void OpenMode4HintDialog(void)
{
	CommonGuiListDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	param.handler = new Mode4HintDialogHandler();
	param.heading = LoadPluginWString(kStrDlgHintTitle);

	wstring body = LoadPluginWString(kStrDlgHintBody);
	wstring nl;
	common::Utf8ToUtf16(string("\n"), &nl, 0);
	body.append(nl);
	body.append(nl);
	body.append(nl);
	body.append(nl);

	SceCommonGuiDialog_D44D1EFB(&param, 0, 1, body);
	SceInt32 dlgId = SceCommonGuiDialog_BACBA7F2(&param);

	ui::Widget *part10 = SceCommonGuiDialog_8947FC23(dlgId, 10);
	if (part10 != NULL) {
		ui::Box *hbox = FindChildTyped<ui::Box>(part10, "dialog_item_hbox");
		if (hbox != NULL) {
			ui::Widget *child1 = hbox->GetChild(1);
			if (child1 != NULL && child1->IsInherit(ui::Text::TypeName())) {
				ui::Text *text = static_cast<ui::Text *>(child1);
				wstring curText;
				if (text->GetString(curText, 0) == 0) {
					math::v4 color(109.0f / 255.0f, 107.0f / 255.0f,
						117.0f / 255.0f, 0.33f);
					text->SetStyleAttribute(graph::TextStyleAttribute_Color,
						0, (uint32_t)curText.size(), color);
				}
			}
		}
	}

	ui::Widget *part9 = SceCommonGuiDialog_8947FC23(dlgId, 9);
	if (part9 != NULL) {
		ui::Widget *sym = g_pocketStationPlugin->CreateWidget(part9,
			ui::Plane::TypeName(), IDParam("ps1symbol"),
			IDParam("style_symbol_of_hint"));
		if (sym != NULL) {
			math::v4 symSize(180.8f, 158.4f, 0.0f, 0.0f);
			sym->SetSize(symSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			math::v4 symPos(0.0f, -68.0f, 0.0f, 0.0f);
			sym->SetPos(symPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			intrusive_ptr<graph::Surface> tex = g_pocketStationPlugin->GetTexture(
				IDParam("tex_ps1symbol"));
			sym->SetTexture(tex, 0, 0);
		}
	}
}

/* 0x81003B46 */
static __attribute__((noinline)) void OnMode5DisconnectedNoticeDone(void)
{
	EnqueueWaitJob(700.0f);
}

/* 0x81003B58 */
static __attribute__((noinline)) void OnMode5PromptResult(SceInt32 action)
{
	g_pocsMenuParam.selectedAction = (SceUInt32)action;
	EnqueueWaitJob(16.66f);
}

/* 0x81003A8E */
static __attribute__((noinline)) void OpenMode5Dialog(void)
{
	if (s_dialogParam->menuParam.resumeFlag != 0) {
		const char *peer = g_pocsMenuParam.disconnectedPeerName;
		string peerName(peer != NULL ? peer : "");
		ShowDisconnectedNotice(peerName, 0, OnMode5DisconnectedNoticeDone);
	} else {
		ShowMode5Prompt(OnMode5PromptResult);
	}
}

/* ============================================================================
 * Root Scene Open / Close Lifecycle (0x81003CEA..0x810049E4)
 * ============================================================================ */

/* 0x81003CEA */
static __attribute__((noinline)) SceInt32 CloseRootScene(void)
{
	if (s_menuRoot != NULL) {
		if (s_menuRoot->m_analogListener.get() != NULL) {
			inputdevice::DelInputListener(s_menuRoot->m_analogListener);
			s_menuRoot->m_analogListener.reset();
		}
		PocketStationOffscreenTerm();
		delete s_menuRoot;
		s_menuRoot = NULL;

		Plugin::PageCloseParam closeParam;
		closeParam.fade = true;
		closeParam.fade_time_ms = 0.0f;
		closeParam.transition_type = s_openModeConfigs[g_pocsMenuParam.openMode].closeTrans;
		g_pocketStationPlugin->PageClose(IDParam("root_scene"), closeParam);
	} else {
		Plugin::PageCloseParam closeParam;
		closeParam.fade = true;
		closeParam.fade_time_ms = 0.0f;
		closeParam.transition_type = (Plugin::TransitionType)0;
		g_pocketStationPlugin->PageClose(IDParam("root_scene"), closeParam);
	}

	if (s_pageStack != NULL) {
		if (s_pageStack->m_entries != NULL && !s_pageStack->m_entries->empty()) {
			PageHistoryEntry *last = s_pageStack->m_entries->back();
			s_pageStack->m_entries->pop_back();
			if (last != NULL) {
				last->widget = NULL;
				if (!last->pageId.empty())
					last->pageId.erase(0, (size_t)-1);
				delete last;
			}
		}
		delete s_pageStack;
		s_pageStack = NULL;
	}
	return SCE_OK;
}

/* 0x81003FD2 */
static void OnCloseRootSceneDone(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	s_rootScene = NULL;
	if (s_closeCb != NULL) {
		s_closeCb(0);
		s_closeCb = NULL;
	}
}

/* 0x81004000 */
static void OnRootSceneDeletedCleanState(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	TermMenuState();
}

/* 0x81004008 */
static __attribute__((noinline)) SceInt32 OpenMenuInternal(const PocketStationDialogParam *param,
	PocketStationCloseCallback closeCb)
{
	g_pocketStationPlugin->SetLocale((Locale)0);
	Framework::Instance()->SetCommonResourceLocale((Locale)0);

	s_dialogParam = param;
	s_closeCb = closeCb;
	g_pocsMenuParam = param->menuParam;
	g_pocsMenuParam.selectedAction = 0;

	InitMenuState();

	s_pageStack = new PageHistoryStack();
	if (s_pageStack != NULL)
		s_pageStack->m_entries = new vector<PageHistoryEntry *>();

	SceInt32 ret = SCE_OK;
	SceUInt32 mode = g_pocsMenuParam.openMode;
	if (mode <= 2 || mode == 6) {
		Plugin::PageOpenParam openParam;
		openParam.option = 1;
		openParam.fade = true;
		openParam.transition_type = s_openModeConfigs[mode].openTrans;

		s_rootScene = g_pocketStationPlugin->PageOpen(IDParam("root_scene"), openParam);
		s_rootScene->AddEventListener(ui::Handler::CB_STATE_TERM,
			new ui::EventCBListener(OnRootSceneDeletedCleanState, NULL), false);

		ui::Widget *bgGroup = g_pocketStationPlugin->CreateWidget(s_rootScene,
			ui::Group::TypeName(), IDParam("back_ground_page_id"), IDParam((uint32_t)0));
		math::v4 rootSize = *s_rootScene->GetSize(0);
		bgGroup->SetSize(rootSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

		PageHistoryEntry *rootEntry = new PageHistoryEntry(bgGroup, "back_ground_page_id");
		if (s_pageStack != NULL && rootEntry != NULL) {
			s_pageStack->m_entries->push_back(rootEntry);
			if (s_menuRoot == NULL) {
				s_menuRoot = new PocketStationMenuRoot(bgGroup, rootEntry);
				InitRootMenuPage(rootEntry);

				if (rootEntry->headerPlane != NULL && rootEntry->headerPlane->m_env != NULL) {
					ManualAnalogListener *listener = new ManualAnalogListener(
						rootEntry->headerPlane->m_env);
					if (listener != NULL) {
						s_menuRoot->m_analogListener =
							common::SharedPtr<inputdevice::InputListener>(listener);
						inputdevice::AddInputListener(s_menuRoot->m_analogListener);
					}
				}

				if (mode == 0 || mode == 1 || mode == 6) {
					PocketStationOffscreenInit(g_pocketStationPlugin, s_rootScene);
					PocketStationOffscreenStartMerge(NULL, GetCurrentScreenMode() == 3);
				}
			} else {
				ret = kPocsErrAlreadyOpen;
			}
		} else {
			ret = kPocsErrAlreadyOpen;
		}
	} else {
		Plugin::PageOpenParam openParam;
		openParam.option = 1;
		openParam.fade = true;
		openParam.transition_type = (Plugin::TransitionType)0;

		s_rootScene = g_pocketStationPlugin->PageOpen(IDParam("root_scene"), openParam);
		s_rootScene->AddEventListener(ui::Handler::CB_STATE_TERM,
			new ui::EventCBListener(OnRootSceneDeletedCleanState, NULL), false);

		ui::Widget *bgGroup = g_pocketStationPlugin->CreateWidget(s_rootScene,
			ui::Group::TypeName(), IDParam("back_ground_page_id"), IDParam((uint32_t)0));
		math::v4 rootSize = *s_rootScene->GetSize(0);
		bgGroup->SetSize(rootSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

		if (g_pocketStationPlugin != NULL && s_rootScene != NULL) {
			PageHistoryEntry *entry = new PageHistoryEntry(
				bgGroup, "back_ground_page_for_dialog_id");
			if (s_pageStack != NULL && entry != NULL)
				s_pageStack->m_entries->push_back(entry);
		}

		if (mode == 3) {
			SceInt32 errCode = (s_dialogParam != NULL) ? s_dialogParam->menuParam.errorCode : 0;
			OpenMode3ErrorDialog(errCode);
		} else if (mode == 4) {
			OpenMode4HintDialog();
		} else if (mode == 5) {
			OpenMode5Dialog();
		} else {
			ret = kPocsErrInvalidParam;
		}
	}

	if (s_rootScene != NULL) {
		s_rootScene->AddEventListener(ui::Handler::CB_STATE_TERM,
			new ui::EventCBListener(OnCloseRootSceneDone, NULL), false);
	}
	return ret;
}

/* 0x81004980 */
static __attribute__((noinline)) PageHistoryStack *GetPageStack(void)
{
	return s_pageStack;
}

/* 0x8100ECD4 */
static __attribute__((noinline)) void DispatchRightStickToCurrentPage(const math::v2 &stick)
{
	if (s_menuState != NULL && s_menuState->currentPageIdx != -1) {
		PageRightStickFn fn = s_pages[s_menuState->currentPageIdx].onRightStick;
		if (fn != NULL)
			fn(stick);
	}
}

/* 0x8100498C */
void PocketStationMenuOnRightStick(const math::v2 &stick)
{
	DispatchRightStickToCurrentPage(stick);
}

/* 0x81004994 */
ui::Widget *PocketStationMenuGetRootScene(void)
{
	return s_rootScene;
}

/* 0x810049A0 */
static __attribute__((noinline)) PocketStationMenuRoot *GetMenuRoot(void)
{
	return s_menuRoot;
}

/* 0x810049AC */
static __attribute__((noinline)) const wchar_t *GetPluginString(const IDParam &id)
{
	return g_pocketStationPlugin->GetString(id);
}

/* 0x810049C4 */
static __attribute__((noinline)) PocketStationMenuState *GetMenuState(bool allowInactive)
{
	if (s_menuState != NULL && !allowInactive && s_menuState->currentPageIdx == -1)
		return NULL;
	return s_menuState;
}

/* ============================================================================
 * Correspondent List Polling & Building (0x810049E4..0x810059F8)
 * ============================================================================ */

/* 0x810049E4 */
static void OnCorrespondentListDeleted(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	handler->KillTimer(kTimerCorrespondentRefresh);
}

/* 0x810049FA */
static __attribute__((noinline)) void TriggerQuickRefresh(PocketStationMenuState *state, PageHistoryEntry *entry)
{
	ui::Widget *lv = entry->listView;
	if (!ui::IsShowHeld(lv))
		ScePafWidget_A96A0B4A(lv, 1);
	lv->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	if (state->listRefreshState == 2 || state->listRefreshState == 3) {
		lv->KillTimer(kTimerCorrespondentRefresh);
		lv->SetTimerListener(kTimerCorrespondentRefresh, 10.0f,
			new ui::EventCBListener(OnCorrespondentRestartPollTimer, NULL));
	}
}

/* 0x81004AFA */
static __attribute__((noinline)) void StartCorrespondentRefresh(PocketStationMenuState *state, PageHistoryEntry *entry)
{
	state->listRefreshState = 1;
	ui::Widget *lv = entry->listView;
	lv->AddEventListener(ui::Handler::CB_STATE_TERM,
		new ui::EventCBListener(OnCorrespondentListDeleted, NULL), false);
	lv->SetTimerListener(kTimerCorrespondentRefresh, 1000.0f,
		new ui::EventCBListener(OnCorrespondentPollTimer, NULL));
	lv->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	if (!ui::IsShowHeld(lv))
		ScePafWidget_A96A0B4A(lv, 1);
}

/* 0x81005366 */
static __attribute__((noinline)) void PopulateCorrespondentListView(PocketStationMenuState *state, PageHistoryEntry *entry)
{
	if (entry == NULL || entry->listView == NULL)
		return;
	ui::ListView *lv = static_cast<ui::ListView *>(entry->listView);
	SceInt32 count = state->correspondentCount;

	lv->Clear();
	lv->SetScrollType((ui::ListView::ScrollType)0);
	math::v2 genMargin(250.0f, 250.0f);
	lv->SetGenerateMargin(genMargin);

	CorrespondentItemFactory *factory = new CorrespondentItemFactory(state);
	if (factory == NULL)
		return;

	lv->SetItemFactory(factory);
	lv->InsertSegment(0, 1);
	lv->SetSegmentLayoutType(0, (ui::ListView::LayoutType)2);
	math::v4 cellSize(0.0f, 80.0f, 0.0f, 0.0f);
	lv->SetCellSizeDefault(0, cellSize);
	lv->BlockSync();
	lv->InsertCell(0, 0, (uint32_t)count);
	lv->UnblockSync();
}

/* 0x81004BE4 */
static void OnCorrespondentPollTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *lv = static_cast<ui::Widget *>(handler);
	PocketStationMenuState *state = GetMenuState(false);
	state->listRefreshState = 2;

	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	ui::Widget *pageWidget = topEntry->widget;

	if (!ui::IsShowHeld(lv))
		ScePafWidget_A96A0B4A(lv, 1);

	SceInt32 listRet = g_pocsMenuParam.cbGetCorrespondentList(
		state->correspondentList, &state->correspondentCount);

	bool wasConnected = (state->currentPeerStatus != -5);
	sceClibMemset(&state->currentPeer, 0, sizeof(state->currentPeer));
	SceInt32 curRet = g_pocsMenuParam.cbGetCurrentCorrespondent(&state->currentPeer);
	state->currentPeerStatus = curRet;

	if (curRet == -5) {
		if (wasConnected) {
			DispatchPageEvent(9, 8, 0);
			return;
		}
	} else {
		sceClibMemcpy_safe(&state->lastConnectedPeer, &state->currentPeer,
			sizeof(state->lastConnectedPeer));
	}

	if (listRet == 0) {
		ui::BusyIndicator *busy = FindChildTyped<ui::BusyIndicator>(
			pageWidget, "correspondent_list_busyindicator");
		if (busy != NULL)
			busy->Stop();

		lv->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

		ui::Text *listTitle = FindChildTyped<ui::Text>(
			pageWidget, "text_list_view_correspondent_list_title");
		if (listTitle != NULL) {
			listTitle->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}

		lv->KillTimer(kTimerCorrespondentRefresh);
		lv->SetTimerListener(kTimerCorrespondentRefresh, 700.0f,
			new ui::EventCBListener(OnCorrespondentBuildListTimer, NULL));
	} else if (listRet == 3) {
		DispatchPageEvent(10, 9, 0);
		ui::BusyIndicator *busy = FindChildTyped<ui::BusyIndicator>(
			pageWidget, "correspondent_list_busyindicator");
		if (busy != NULL)
			busy->Stop();
	} else {
		lv->SetTimerListener(kTimerCorrespondentRefresh, 5000.0f,
			new ui::EventCBListener(OnCorrespondentRestartPollTimer, NULL));
	}
}

/* 0x81005444 */
static void OnCorrespondentBuildListTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *lv = static_cast<ui::Widget *>(handler);
	PocketStationMenuState *state = GetMenuState(false);
	state->listRefreshState = 3;

	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	ui::Widget *pageWidget = topEntry->widget;

	if (!ui::IsShowHeld(lv))
		ScePafWidget_A96A0B4A(lv, 1);

	ui::BusyIndicator *busy = FindChildTyped<ui::BusyIndicator>(
		pageWidget, "correspondent_list_busyindicator");
	if (busy != NULL)
		busy->Stop();

	PopulateCorrespondentListView(state, topEntry);
	ScePafWidget_A96A0B4A(lv, -1);

	lv->SetMetaAlpha(1.0f, new Timer(700.0f, 0, 0, -1, NULL),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	lv->SetTimerListener(kTimerCorrespondentRefresh, 5000.0f,
		new ui::EventCBListener(OnCorrespondentRestartPollTimer, NULL));
}

/* 0x8100572E */
static void OnCorrespondentRestartPollTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	ui::Widget *lv = static_cast<ui::Widget *>(handler);
	PocketStationMenuState *state = GetMenuState(false);
	state->listRefreshState = 4;

	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	ui::Widget *pageWidget = topEntry->widget;

	ui::BusyIndicator *busy = FindChildTyped<ui::BusyIndicator>(
		pageWidget, "correspondent_list_busyindicator");
	if (busy != NULL)
		busy->Start();

	if (!ui::IsShowHeld(lv))
		ScePafWidget_A96A0B4A(lv, 1);

	lv->SetMetaAlpha(0.0f, new Timer(700.0f, 0, 0, -1, NULL),
		ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	lv->SetTimerListener(kTimerCorrespondentRefresh, 1000.0f,
		new ui::EventCBListener(OnCorrespondentPollTimer, NULL));
}

/* ============================================================================
 * Navigation Close / Back Button Handlers (0x810059F8..0x81005E10)
 * ============================================================================ */

/* 0x810059F8 */
static void OnCloseButtonDefault(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	s_isClosing = true;
	s_menuRoot->CloseToRootAndFinish();
}

/* 0x81005A16 */
static void OnCloseButtonShortcut(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	s_isClosing = true;
	s_menuRoot->FadeAllPagesAndClose(1);
}

/* 0x81005A36 */
static __attribute__((noinline)) void PopPageAndDestroy(PocketStationMenuState *state, SceInt32 pageIdx)
{
	if (pageIdx >= kPageCount)
		return;

	string oldPageId = s_pages[pageIdx].id;
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	s_menuRoot->PopCurrentPage(topEntry);

	PageHistoryEntry *newTop = GetPageStack()->GetFromTop(0);
	SceInt32 found = -1;
	for (SceInt32 i = 0; i < kPageCount; ++i) {
		if (sce_paf_strcmp(s_pages[i].id.c_str(), newTop->pageId.c_str()) == 0) {
			found = i;
			break;
		}
	}
	state->currentPageIdx = found;

	PocketStationMenuRoot *root = GetMenuRoot();
	root->DestroyPageById(oldPageId);
}

/* 0x81005B22 */
static void OnBackButtonPressed(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SceInt32 pageIdx = static_cast<SceInt32>(reinterpret_cast<intptr_t>(userData));
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	if (topEntry == NULL)
		return;

	ui::CornerButton *backBtn = FindChildTyped<ui::CornerButton>(
		topEntry->widget, "corner_button_back");
	if (backBtn != NULL)
		ScePafWidget_F1176ACC(backBtn, (common::transition::Type)0xff, 0.0f, NULL, NULL);

	ui::ListView *prevLv = static_cast<ui::ListView *>(topEntry->prevListView);
	if (prevLv != NULL) {
		RefreshTopMenuItemsAlpha(prevLv);
		prevLv->m_hit_detect_mode = 0;
		prevLv->m_hit_detect_b_mode = 0;
	}

	PocketStationMenuState *state = GetMenuState(false);
	PopPageAndDestroy(state, pageIdx);
}

/* 0x81005DC2 */
static void OnDeferredCloseTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	s_isClosing = true;
	if (s_deferredCloseMode == 2)
		s_menuRoot->FadeAllPagesAndClose(0);
	else if (s_deferredCloseMode == 1)
		s_menuRoot->FadeAllPagesAndClose(1);
	else
		s_menuRoot->CloseToRootAndFinish();
	s_deferredCloseMode = 0;
}

/* ============================================================================
 * CommonGuiDialog Launchers & Timers (0x81005E10..0x8100751A)
 * ============================================================================ */

static inline __attribute__((always_inline)) void CloseActiveDialog(void)
{
	if (s_activeDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(s_activeDialogId);
		s_activeDialogId = -1;
		s_activeDialogPart4 = NULL;
	}
}

static inline __attribute__((always_inline)) void CloseActiveDialogResetType(void)
{
	if (s_activeDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(s_activeDialogId);
		s_activeDialogId = -1;
		s_activeDialogType = 0;
		s_activeDialogPart4 = NULL;
	}
}

/* 0x8100ED02 */
static __attribute__((noinline)) void HoldActiveDialogWidget(void)
{
	if (s_activeDialogPart4 != NULL)
		ScePafWidget_A96A0B4A(s_activeDialogPart4, 1);
}

/* 0x81005E10: Dialog 1 — Connecting to %1 */
static __attribute__((noinline)) void ShowConnectingDialog(PocketStationMenuState *state, string peerName)
{
	(void)state;
	CloseActiveDialog();
	s_activeDialogType = 1;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	param.text = LoadPluginWString(kStrDlgConnecting);
	ReplaceFirstPercent1(param.text, peerName);
	param.layout = SceCommonGuiDialog_EF7F04DD;
	param.handler = new ConnectingDialogHandler();
	param.openHandler = new ConnectingDialogOpenHandler();

	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x810060BE: Dialog 2 — Could not connect to %1 */
static __attribute__((noinline)) void ShowConnectFailedDialog(PocketStationMenuState *state, string peerName)
{
	(void)state;
	CloseActiveDialog();
	s_activeDialogType = 2;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	param.text = LoadPluginWString(kStrDlgConnectFailed);
	ReplaceFirstPercent1(param.text, peerName);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new ConnectFailedDialogHandler();

	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8100634E: Dialog 3 — General error */
static __attribute__((noinline)) void ShowGeneralErrorDialog(void)
{
	CloseActiveDialog();
	s_activeDialogType = 3;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	param.text = LoadPluginWString(kStrDlgGeneralError);
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new GeneralErrorDialogHandler();

	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8100650A: Dialog 4 — Incoming connection request from %1 */
static __attribute__((noinline)) void ShowIncomingRequestDialog(PocketStationMenuState *state, string peerName)
{
	(void)state;
	CloseActiveDialog();
	s_activeDialogType = 4;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	param.text = LoadPluginWString(kStrDlgIncomingReq);
	ReplaceFirstPercent1(param.text, peerName);
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.handler = new IncomingReqDialogHandler();

	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8100679A: Dialog 5 — Save screenshot confirm */
static __attribute__((noinline)) void ShowScreenshotConfirmDialog(void)
{
	CloseActiveDialog();
	s_activeDialogType = 5;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	param.text = LoadPluginWString(kStrDlgScreenshotConfirm);
	param.layout = SceCommonGuiDialog_C4A714DE;
	param.image = g_pocsMergedBgSurface;
	param.secondImage = g_pocsMergedBgSurface;
	param.openHandler = new ScreenshotConfirmOpenHandler();
	param.handler = new ScreenshotConfirmDialogHandler();

	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x810069B8: Dialog 6 — Saving screenshot... */
static __attribute__((noinline)) void ShowScreenshotSavingDialog(void)
{
	CloseActiveDialog();
	s_activeDialogType = 6;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	param.text = LoadPluginWString(kStrDlgScreenshotSaving);
	param.layout = SceCommonGuiDialog_7D8FE85E;
	param.image = g_pocsMergedBgSurface;
	param.secondImage = g_pocsMergedBgSurface;
	param.openHandler = new ScreenshotSavingOpenHandler();
	param.handler = new ScreenshotSavingDialogHandler();

	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81006BD6: Dialog 7 — Screenshot save error */
static __attribute__((noinline)) void ShowScreenshotErrorDialog(PocketStationMenuState *state, SceInt32 errorCode)
{
	(void)state;
	CloseActiveDialog();
	s_activeDialogType = 7;

	CommonGuiMessageDialogParam param(errorCode);
	param.option.flags = 0;
	param.buttonCount = 0;
	param.defaultButton = 0;
	param.cancelButton = 0;
	param.messageId = kStrDlgIoError;
	param.handler = new ScreenshotErrorDialogHandler();

	s_activeDialogId = SceCommonGuiDialog_A6422883(g_pocketStationPlugin, &param, NULL, NULL);
}

/* 0x81006D3E: Dialog 10 — Error code dialog */
static __attribute__((noinline)) void ShowErrorCodeDialog(PocketStationMenuState *state, SceInt32 errorCode)
{
	(void)state;
	CloseActiveDialog();
	s_activeDialogType = 10;

	CommonGuiMessageDialogParam param(errorCode);
	param.option.flags = 1;
	param.resourcePlugin = g_pocketStationPlugin;
	sce_paf_memset(param.dimmerColor, 0, sizeof(param.dimmerColor));

	SceInt32 showCode = 1;
	SceUInt32 strHash = MapErrorCodeToStringHash(errorCode, &showCode);
	if (showCode == 0) {
		param.buttonCount = 0;
		param.defaultButton = 0;
	}
	if (strHash != kStrDlgGeneralError)
		param.title.format = LoadPluginWString(strHash);

	param.handler = new ErrorCodeDialogHandler();
	s_activeDialogId = SceCommonGuiDialog_20B141F1(&param);
}

/* 0x81006F48 */
static void OnDisconnectingTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	s_disconnectTimerFired = true;
	DispatchPageEvent(7, 7, 0);
	if (s_disconnectDoneCb != NULL)
		s_disconnectDoneCb();
	s_disconnectDoneCb = NULL;
}

/* 0x81006FB0 */
static void OnDisconnectedNoticeTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SceInt32 reason = static_cast<SceInt32>(reinterpret_cast<intptr_t>(userData));
	DispatchPageEvent(13, reason, 0);
	if (s_noticeDoneCb != NULL)
		s_noticeDoneCb();
	s_noticeDoneCb = NULL;
	if (s_noticeDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(s_noticeDialogId);
		s_noticeDialogId = -1;
	}
}

/* 0x8100702E: Dialog 8 — Disconnecting from %1 */
static __attribute__((noinline)) void ShowDisconnectingDialog(string peerName)
{
	CloseActiveDialog();
	s_activeDialogType = 8;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	common::Utf8ToUtf16(string(""), &param.text, 0);
	const wchar_t *msg = g_pocketStationPlugin->GetString(IDParam(kStrDlgDisconnecting));
	if (msg != NULL)
		param.text.append(msg);
	ReplaceFirstPercent1(param.text, peerName);

	param.layout = SceCommonGuiDialog_5C8A2999;
	param.openHandler = new DisconnectingOpenHandler();
	param.handler = new NoopDialogHandler();

	s_disconnectTimerFired = false;
	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	topEntry->widget->SetTimerListener(kTimerDisconnecting, 3000.0f,
		new ui::EventCBListener(OnDisconnectingTimer, NULL));
}

/* 0x8100AC50: Disconnected notice toast */
static __attribute__((noinline)) void ShowDisconnectedNotice(string peerName, SceInt32 reason, void (*onDone)(void))
{
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	s_noticeDoneCb = onDone;

	if (s_suppressDisconnectNotice) {
		s_suppressDisconnectNotice = false;
		topEntry->widget->SetTimerListener(kTimerDisconnectedNotice, 3000.0f,
			new ui::EventCBListener(OnDisconnectedNoticeTimer,
				reinterpret_cast<void *>(static_cast<intptr_t>(reason))));
		return;
	}

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;
	common::Utf8ToUtf16(string(""), &param.text, 0);
	const wchar_t *msg = g_pocketStationPlugin->GetString(IDParam(kStrDlgDisconnected));
	if (msg != NULL)
		param.text.append(msg);
	ReplaceFirstPercent1(param.text, peerName);

	param.layout = SceCommonGuiDialog_5C8A2999;
	param.openHandler = new NoopLayoutOpenHandler();
	param.handler = new NoticeDialogHandler();

	s_noticeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	ui::Widget *root = PocketStationMenuGetRootScene();
	root->SetTimerListener(kTimerDisconnectedNotice, 3000.0f,
		new ui::EventCBListener(OnDisconnectedNoticeTimer,
			reinterpret_cast<void *>(static_cast<intptr_t>(reason))));
}

static inline __attribute__((always_inline)) void QueueDialog(SceInt32 type, const string &arg, SceInt32 errorCode)
{
	s_queuedDialogType = type;
	s_queuedDialogArg = arg;
	s_queuedDialogError = errorCode;

	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	topEntry->widget->SetTimerListener(kTimerQueuedDialog, 13.3f,
		new ui::EventCBListener(OnQueuedDialogTimer, NULL));
}

/* 0x810073AE */
static void OnQueuedDialogTimer(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	PocketStationMenuState *state = GetMenuState(false);

	switch (s_queuedDialogType) {
	case 1:
		ShowConnectingDialog(state, s_queuedDialogArg);
		break;
	case 2:
		ShowConnectFailedDialog(state, s_queuedDialogArg);
		break;
	case 3:
		ShowGeneralErrorDialog();
		break;
	case 4:
		ShowIncomingRequestDialog(state, s_queuedDialogArg);
		break;
	case 5:
		ShowScreenshotConfirmDialog();
		break;
	case 6:
		ShowScreenshotSavingDialog();
		break;
	case 7:
		ShowScreenshotErrorDialog(state, s_queuedDialogError);
		break;
	case 8:
		ShowDisconnectingDialog(s_queuedDialogArg);
		break;
	case 10:
		ShowErrorCodeDialog(state, s_queuedDialogError);
		break;
	default:
		break;
	}
}

/* ============================================================================
 * Screen / Background Mode PopupListView (0x8100751A..0x810084C4)
 * ============================================================================ */

/* 0x81007864 */
static __attribute__((noinline)) SceUInt32 GetCurrentScreenMode(void)
{
	return g_pocsMenuParam.screenMode;
}

/* 0x81007870 */
static void OnBgModePopupBind(ui::Widget *item, int32_t index, void *userData)
{
	(void)userData;
	PocketStationMenuState *state = GetMenuState(false);
	if (item == NULL)
		return;

	ui::Widget *checkWidget = g_pocketStationPlugin->CreateWidget(
		item->m_parent, ui::Plane::TypeName(),
		IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
	if (checkWidget != NULL) {
		checkWidget->SetAlign(1, 0, 0, NULL);
		intrusive_ptr<graph::Surface> tex = g_pocketStationPlugin->GetTexture(
			IDParam(kTexCheckMark));
		if (tex.get() != NULL) {
			math::v4 texSize((float)tex->GetWidth(), (float)tex->GetHeight(), 0.0f, 0.0f);
			checkWidget->SetSize(texSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		}
		checkWidget->SetTexture(tex, 0, 0);
		math::v4 pos(-180.0f, 0.0f, 0.0f, 0.0f);
		checkWidget->SetPos(pos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

		bool isCurrent = (s_bgModes[index].mode == GetCurrentScreenMode());
		if (isCurrent)
			item->SetFocus(NULL);
		checkWidget->SetShowAlpha(isCurrent ? 1.0f : 0.0f, NULL,
			ui::Widget::ANIM_SHOW_ALPHA, 2, 0.0f, NULL);
	}

	if (s_bgModes[index].mode == 5) {
		Plugin::TemplateOpenParam openParam;
		g_pocketStationPlugin->TemplateOpen(item, IDParam("bg_change_template"), openParam);

		ui::Button *bgBtn = FindChildTyped<ui::Button>(item, "bg_change_btn");
		state->bgChangeBtn = bgBtn;
		if (bgBtn != NULL)
			bgBtn->SetName("bg_change_btn");

		ui::Text *bgText = FindChildTyped<ui::Text>(item, "bg_change_text");
		if (bgText != NULL) {
			const wchar_t *str = GetPluginString(IDParam(kStrBgChangeText));
			wstring ws(str != NULL ? str : L"");
			bgText->SetString(ws, 0);
		}

		if (bgBtn != NULL) {
			bgBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnTopMenuEvent, NULL), false);

			ui::WidgetSoundParam::Sound *sounds = NULL;
			uint32_t soundNum = 0;
			ScePafToplevel_DA3D4AF0(g_pocketStationPlugin, IDParam(kSndButtonClick),
				&sounds, &soundNum);
			bgBtn->m_sounds = sounds;
			bgBtn->m_sound_num = (uint8_t)soundNum;

			if (g_pocsMenuParam.canChangeBg == 0)
				bgBtn->Hide(0xff, NULL, NULL, 0.0f);
		}
	}
}

/* 0x81008158 */
static void OnBgModePopupSelect(int32_t index, const PopupListItemData *itemData, void *userData)
{
	(void)itemData;
	(void)userData;
	ui::ListView *lv = PopupListViewGetListView(0);
	if (s_bgModes[index].mode == g_pocsMenuParam.screenMode || lv == NULL)
		return;

	for (SceInt32 i = 0; i < kBgModeCount; ++i) {
		ui::ListItem *row = lv->GetListItem(0, i);
		if (row != NULL) {
			ui::Widget *chk = row->FindChild(IDParam("checkmark_image"), 0);
			if (chk != NULL) {
				chk->SetShowAlpha(0.0f, NULL, ui::Widget::ANIM_SHOW_ALPHA, 2,
					0.0f, NULL);
			}
		}
	}

	ui::ListItem *selRow = lv->GetListItem(0, index);
	if (selRow != NULL) {
		ui::Widget *chk = selRow->FindChild(IDParam("checkmark_image"), 0);
		if (chk != NULL) {
			chk->SetShowAlpha(1.0f, NULL, ui::Widget::ANIM_SHOW_ALPHA, 2,
				0.0f, NULL);
		}
	}

	DispatchPageEvent(12, 6, index);
}

/* 0x8100832A */
static __attribute__((noinline)) void UpdateBgModeItemText(ui::Widget *itemWidget)
{
	ui::Widget *textWidget = itemWidget->FindChild(IDParam("list_item_2nd_text"), 0);
	if (textWidget == NULL)
		return;

	for (SceInt32 i = 0; i < kBgModeCount; ++i) {
		if (s_bgModes[i].mode == g_pocsMenuParam.screenMode) {
			const wchar_t *str = GetPluginString(s_bgModes[i].labelId);
			wstring ws(str != NULL ? str : L"");
			textWidget->SetString(ws, 0);
			return;
		}
	}
}

/* 0x81008456 */
static void OnBgModePopupClose(int32_t selectedIndex, void *userData)
{
	(void)selectedIndex;
	(void)userData;
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	ui::ListView *lv = static_cast<ui::ListView *>(topEntry->listView);
	PocketStationMenuState *state = GetMenuState(false);

	SceInt32 cellIdx = 0;
	for (SceInt32 i = 0; i < 5; ++i) {
		if (state->topMenuItemIds[i] == 2) {
			cellIdx = i;
			break;
		}
	}

	ui::ListItem *item = lv->GetListItem(0, cellIdx);
	UpdateBgModeItemText(item);
	DispatchPageEvent(12, 5, 0);
}

/* 0x8100751A */
static __attribute__((noinline)) void OpenBgModePopup(void)
{
	PopupListViewConfig cfg;
	cfg.plugin = g_pocketStationPlugin;
	PopupListViewSetBindCallback(&cfg, OnBgModePopupBind, NULL);
	PopupListViewSetCloseCallback(&cfg, OnBgModePopupClose, NULL);
	PopupListViewSetSelectCallback(&cfg, OnBgModePopupSelect, NULL);

	cfg.topPad = 0.0f;
	cfg.leftPad = 100.0f;
	cfg.style = 0;
	cfg.minSize = math::v4(400.0f, 300.0f, 0.0f, 0.0f);
	cfg.maxSize = math::v4(400.0f, 540.0f, 0.0f, 0.0f);

	const wchar_t *title = GetPluginString(IDParam(kStrTopItemScreenMode));
	cfg.titleText = (title != NULL) ? wstring(title) : wstring();
	cfg.autoClose = false;
	cfg.alignY = 2;
	cfg.position = math::v4(280.0f, 250.0f, 0.0f, 0.0f);

	vector<wstring> labels;
	for (SceInt32 i = 0; i < kBgModeCount; ++i) {
		const wchar_t *str = GetPluginString(s_bgModes[i].labelId);
		labels.push_back(str != NULL ? wstring(str) : wstring());
	}
	cfg.legacyLabels = labels;
	cfg.itemCount = (int32_t)cfg.legacyLabels.size();

	PopupListViewOpen(cfg, 0, 0);

	ui::ListView *lv = PopupListViewGetListView(0);
	if (lv != NULL && lv->m_parent != NULL && lv->m_parent->m_parent != NULL) {
		math::v4 clear(0.0f, 0.0f, 0.0f, 0.0f);
		lv->m_parent->m_parent->SetColor_core(clear);
	}
}

/* 0x810084C4 */
static __attribute__((noinline)) void UpdateCorrespondentItemText(ui::Widget *itemWidget)
{
	PocketStationMenuState *state = GetMenuState(false);
	ui::Text *statusOffText = FindChildTyped<ui::Text>(itemWidget, "list_item_2nd_text");
	ui::Text *statusOnText = FindChildTyped<ui::Text>(itemWidget, "list_item_3rd_text");
	ui::Text *peerNameText = FindChildTyped<ui::Text>(itemWidget, "list_item_4th_text");
	if (statusOffText == NULL || statusOnText == NULL || peerNameText == NULL)
		return;

	sceClibMemset(&state->currentPeer, 0, sizeof(state->currentPeer));
	SceInt32 ret = g_pocsMenuParam.cbGetCurrentCorrespondent(&state->currentPeer);
	state->currentPeerStatus = ret;

	if (ret == -5) {
		const wchar_t *str = GetPluginString(IDParam(kStrStatusDisconnected));
		wstring ws(str != NULL ? str : L"");
		statusOffText->SetString(ws, 0);
		statusOnText->SetString(wstring(L""), 0);
		peerNameText->SetString(wstring(L""), 0);
	} else {
		sceClibMemcpy_safe(&state->lastConnectedPeer, &state->currentPeer,
			sizeof(state->lastConnectedPeer));
		statusOffText->SetString(wstring(L""), 0);

		const wchar_t *str = GetPluginString(IDParam(kStrStatusConnected));
		wstring ws(str != NULL ? str : L"");
		statusOnText->SetString(ws, 0);

		string wrapped = string("(") + string(state->currentPeer.name) + string(")");
		wstring wpeer;
		common::Utf8ToUtf16(wrapped, &wpeer, 0);
		peerNameText->SetString(wpeer, 0);
	}
}

/* ============================================================================
 * Page Stack Open Helpers (0x81008E32 & 0x8100926E)
 * ============================================================================ */

/* 0x81008E32 */
static __attribute__((noinline)) void OpenPageReuseRoot(PocketStationMenuState *state, SceInt32 pageIdx)
{
	if (GetPageStack() == NULL)
		return;

	state->currentPageIdx = pageIdx;
	PageHistoryEntry *rootEntry = state->rootEntry;
	ui::Widget *rootWidget = rootEntry->widget;
	if (rootWidget == NULL)
		return;

	state->currentPageIdx = pageIdx;
	s_pages[pageIdx].onCreate(rootWidget, rootEntry);

	ui::PlaneButton *closeBtn = FindChildTyped<ui::PlaneButton>(rootWidget, "button_close_menu");
	if (closeBtn != NULL) {
		closeBtn->Hide(0xff, NULL, NULL, 0.0f);
		closeBtn->EnableLongPressTextAutoScroll(2000);
		closeBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new ui::EventCBListener(s_pages[state->currentPageIdx].onCloseBtn, NULL), true);
		closeBtn->Show(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
		rootEntry->closeButton = closeBtn;
	}

	rootWidget->AddEventListener(ui::Handler::CB_STATE_TERM,
		new ui::EventCBListener(s_pages[state->currentPageIdx].onDestroy, NULL), false);

	if (s_pages[state->currentPageIdx].onAfterCreate != NULL)
		s_pages[state->currentPageIdx].onAfterCreate(rootWidget, rootEntry);
}

/* 0x8100926E */
static __attribute__((noinline)) void OpenPagePushNew(PocketStationMenuState *state, SceInt32 pageIdx)
{
	if (pageIdx >= kPageCount || GetPageStack() == NULL)
		return;

	state->currentPageIdx = pageIdx;
	string pageId = s_pages[pageIdx].id;

	ui::Widget *group = GetMenuRoot()->CreatePageGroup(IDParam(pageId));
	if (group == NULL)
		return;

	math::v4 rootSize = *PocketStationMenuGetRootScene()->GetSize(0);
	group->SetSize(rootSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);

	PageHistoryEntry *prevEntry = GetPageStack()->GetFromTop(0);
	PageHistoryEntry *newEntry = new PageHistoryEntry(group, pageId.c_str());
	GetPageStack()->m_entries->push_back(newEntry);

	s_pages[state->currentPageIdx].onCreate(group, newEntry);

	ui::Plane *hdr = FindChildTyped<ui::Plane>(group, "plane_top_menu_header");
	newEntry->headerPlane = hdr;

	ui::PlaneButton *closeBtn = FindChildTyped<ui::PlaneButton>(group, "button_close_menu");
	newEntry->closeButton = closeBtn;
	if (closeBtn != NULL) {
		closeBtn->Hide(0xff, NULL, NULL, 0.0f);
		closeBtn->EnableLongPressTextAutoScroll(2000);
		closeBtn->Show(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
		if (s_pages[state->currentPageIdx].onCloseBtn != NULL) {
			closeBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(s_pages[state->currentPageIdx].onCloseBtn, NULL),
				true);
		} else {
			closeBtn->Hide(0xff, NULL, NULL, 0.0f);
			newEntry->closeButton = NULL;
		}
	}

	ui::CornerButton *backBtn = FindChildTyped<ui::CornerButton>(group, "corner_button_back");
	newEntry->backButton = backBtn;
	if (backBtn != NULL) {
		if (s_pages[state->currentPageIdx].onBackBtn != NULL) {
			backBtn->EnableLongPressTextAutoScroll(2000);
			backBtn->SetParent(backBtn->m_parent, NULL, 6);
			ScePafWidget_44B22ACA(backBtn, (common::transition::Type)0xff, 0.0f, NULL, NULL);
			backBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(s_pages[state->currentPageIdx].onBackBtn,
					reinterpret_cast<void *>(static_cast<intptr_t>(pageIdx))),
				false);
		} else {
			backBtn->Hide(0xff, NULL, NULL, 0.0f);
			newEntry->backButton = NULL;
		}
		newEntry->prevListView = FindChildTyped<ui::ListView>(
			prevEntry->widget, "list_view_top_menu");
	}

	group->AddEventListener(ui::Handler::CB_STATE_TERM,
		new ui::EventCBListener(s_pages[state->currentPageIdx].onDestroy, NULL), false);

	if (s_pages[state->currentPageIdx].onAfterCreate != NULL)
		s_pages[state->currentPageIdx].onAfterCreate(group, newEntry);

	s_menuRoot->PushFurlChild(group, IDParam("list_view_top_menu"));

	if (hdr != NULL) {
		hdr->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		if (PocketStationMenuIsFurlAnimEnabled()) {
			math::v4 pos = hdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			math::v4 start(400.0f, pos.extract_y(), pos.extract_z(), pos.extract_w());
			hdr->SetPos(start, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		}
		hdr->SetMetaAlpha(1.0f, new Timer(200.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		if (PocketStationMenuIsFurlAnimEnabled()) {
			math::v4 pos = hdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			math::v4 dst(0.0f, pos.extract_y(), pos.extract_z(), pos.extract_w());
			hdr->SetPos(dst, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		}
	}

	if (prevEntry != NULL) {
		ui::Plane *prevHdr = FindChildTyped<ui::Plane>(
			prevEntry->widget, "plane_top_menu_header");
		if (prevHdr != NULL) {
			prevHdr->SetMetaAlpha(0.0f, new Timer(200.0f, 0, 0, -1, NULL),
				ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
			if (PocketStationMenuIsFurlAnimEnabled()) {
				math::v4 pos = prevHdr->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
				math::v4 dst(-400.0f, pos.extract_y(), pos.extract_z(), pos.extract_w());
				prevHdr->SetPos(dst, new Timer(200.0f, 0, 0, -1, NULL),
					ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			}
		}

		if (prevEntry->closeButton != NULL)
			prevEntry->closeButton->Hide(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);
		if (prevEntry->backButton != NULL)
			prevEntry->backButton->Hide(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);

		ui::ListView *prevLv = FindChildTyped<ui::ListView>(
			prevEntry->widget, "list_view_top_menu");
		if (prevLv != NULL) {
			prevLv->m_hit_detect_b_mode = 3;
			prevLv->m_hit_detect_mode = 3;
		}
	}
}

/* ============================================================================
 * Top Menu Page (Page 0) & Async Callbacks (0x8100A626..0x8100BBF2)
 * ============================================================================ */

/* 0x8100A626 */
static __attribute__((noinline)) void ConfigureTopMenuItemIds(PocketStationMenuState *state)
{
	sceClibMemset(state->topMenuItemIds, -1, sizeof(state->topMenuItemIds));
	SceInt32 idx = 0;
	if (g_pocsMenuParam.screenshotState != 2)
		state->topMenuItemIds[idx++] = 0;
	if (g_pocsMenuParam.hasCorrespondent > 0)
		state->topMenuItemIds[idx++] = 1;
	state->topMenuItemIds[idx++] = 2;
	state->topMenuItemIds[idx++] = 3;
	state->topMenuItemIds[idx++] = 4;
}

/* 0x8100A686 */
static __attribute__((noinline)) void ResetManualMinViewSize(ui::Widget *w)
{
	if (w != NULL && w->IsInherit(ui::Plane::TypeName())) {
		if (w->m_parent != NULL && w->m_parent->m_parent != NULL &&
		    w->m_parent->m_parent->IsInherit(ui::ScrollView::TypeName())) {
			ui::ScrollView *sv = static_cast<ui::ScrollView *>(w->m_parent->m_parent);
			math::v2 minSize(s_screenSize.extract_x(), s_screenSize.extract_y());
			sv->SetMinViewSize(minSize);
		}
	}
}

/* 0x8100A702 */
static void OnManualZoomAnimFinish(Timer *timer, ui::AnimListener *listener,
	void *widget, void *userDataA, void *userDataB)
{
	(void)timer;
	(void)listener;
	(void)userDataA;
	(void)userDataB;
	ResetManualMinViewSize(static_cast<ui::Widget *>(widget));
}

/* 0x8100A714 */
static void OnMainThreadNoticeDisconnected(void *userData)
{
	(void)userData;
	s_disconnectNotified = true;
	if (s_menuState != NULL && s_menuState->currentPageIdx >= 0 &&
	    s_menuState->currentPageIdx < kPageCount) {
		DispatchPageEvent(14, 10, 0);
	}
}

/* 0x8100A75C */
static void OnMainThreadPeerListChanged(void *userData)
{
	(void)userData;
	if (s_menuState != NULL && s_menuState->currentPageIdx >= 0 &&
	    s_menuState->currentPageIdx < kPageCount) {
		DispatchPageEvent(15, 10, 0);
	}
}

/* 0x8100A798 */
static void OnMainThreadScreenshotSaved(void *userData)
{
	SceInt32 result = static_cast<SceInt32>(reinterpret_cast<intptr_t>(userData));
	PocketStationMenuState *state = GetMenuState(false);
	if (state == NULL || GetMenuRoot() == NULL)
		return;

	DispatchPageEvent(16, 10, 0);
	if (result < 0)
		QueueDialog(7, string(""), result);
}

/* 0x8100A8CE */
static void OnTopMenuCreate(ui::Widget *pageWidget, PageHistoryEntry *entry)
{
	PocketStationMenuState *state = GetMenuState(false);
	ConfigureTopMenuItemIds(state);

	ui::Text *title = FindChildTyped<ui::Text>(pageWidget, "text_top_menu_title");
	if (title != NULL) {
		const wchar_t *str = GetPluginString(IDParam(kStrTopMenuTitle));
		wstring ws(str != NULL ? str : L"");
		title->SetString(ws, 0);
	}

	SceInt32 itemCount = 5 - (g_pocsMenuParam.screenshotState == 2 ? 1 : 0)
		- (g_pocsMenuParam.hasCorrespondent == 0 ? 1 : 0);

	ui::ListView *lv = static_cast<ui::ListView *>(entry->listView);
	lv->Clear();
	lv->SetScrollType((ui::ListView::ScrollType)0);
	math::v2 genMargin(250.0f, 250.0f);
	lv->SetGenerateMargin(genMargin);

	TopMenuItemFactory *factory = new TopMenuItemFactory(state);
	lv->SetItemFactory(factory);
	lv->InsertSegment(0, 1);
	lv->SetSegmentLayoutType(0, (ui::ListView::LayoutType)2);
	math::v4 cellSize(0.0f, 80.0f, 0.0f, 0.0f);
	lv->SetCellSizeDefault(0, cellSize);
	lv->BlockSync();
	lv->InsertCell(0, 0, (uint32_t)itemCount);
	lv->UnblockSync();
}

/* 0x8100AC48 */
static void OnTopMenuDestroy(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	GetPageStack();
}

/* 0x8100B00C */
static SceInt32 OnScreenshotSavedFromCompat(SceInt32 result)
{
	thread::CallQueue::main_thread_callqueue.Enqueue(
		"ScePocsHaveJustSavedScreenshotFromCompatSelf",
		OnMainThreadScreenshotSaved,
		reinterpret_cast<void *>(static_cast<intptr_t>(result)));
	return SCE_OK;
}

/* 0x8100B032 */
static void OnTopMenuEvent(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	PocketStationMenuState *state = GetMenuState(false);
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);

	if (eventId == kInternalEventTag) {
		SceInt32 code = static_cast<SceInt32>(reinterpret_cast<intptr_t>(handler));
		SceInt32 sub = static_cast<SceInt32>(reinterpret_cast<intptr_t>(event));
		SceInt32 extra = static_cast<SceInt32>(reinterpret_cast<intptr_t>(userData));
		ui::ListView *lv = static_cast<ui::ListView *>(topEntry->listView);

		switch (code) {
		case 5:
			if (sub == 1) {
				if (GetMenuState(false) != NULL && GetMenuRoot() != NULL)
					DispatchPageEvent(17, 4, 0);
				QueueDialog(6, string(""), 0);
			} else {
				RefreshTopMenuItemsAlpha(lv);
				lv->m_hit_detect_mode = 0;
				lv->m_hit_detect_b_mode = 0;
			}
			break;
		case 12:
			if (sub == 5) {
				if (state->bgChangeTriggered == 0) {
					RefreshTopMenuItemsAlpha(lv);
					s_menuRoot->SetTopPageWidgetsVisible(true, false);
					s_menuRoot->SetBackgroundDimmed(true);
				}
				PocketStationOffscreenStartMerge(OnBgMergeComplete,
					g_pocsMenuParam.screenMode == 3);
			} else if (sub == 6) {
				SceUInt32 mode = s_bgModes[extra].mode;
				if (mode == 5 && g_pocsMenuParam.canChangeBg == 0) {
					GetMenuState(false)->bgChangeTriggered = 1;
					PopupListViewPopTo(0);
					s_isClosing = true;
					g_pocsMenuParam.selectedAction = 2;
					s_menuRoot->FadeAllPagesAndClose(0);
					mode = s_bgModes[extra].mode;
				}
				g_pocsMenuParam.screenMode = mode;
				g_pocsMenuParam.cbBgModeChanged();
			}
			break;
		case 14:
			if (sub == 10) {
				string peerName(state->lastConnectedPeer.name);
				ShowDisconnectedNotice(peerName, 0, NULL);
				SceInt32 cellIdx = 0;
				for (SceInt32 i = 0; i < 5; ++i) {
					if (state->topMenuItemIds[i] == 1) {
						cellIdx = i;
						break;
					}
				}
				ui::ListItem *item = lv->GetListItem(0, cellIdx);
				UpdateCorrespondentItemText(item);
			}
			break;
		case 16:
			if (sub == 10) {
				CloseActiveDialogResetType();
				RefreshTopMenuItemsAlpha(lv);
				lv->m_hit_detect_mode = 0;
				lv->m_hit_detect_b_mode = 0;
			}
			break;
		case 17:
			if (sub == 4) {
				SceInt32 saveRet = g_pocsMenuParam.cbSaveScreenshot(
					OnScreenshotSavedFromCompat);
				if (saveRet < 0) {
					thread::CallQueue::main_thread_callqueue.Enqueue(
						"ScePocsHaveJustSavedScreenshotFromCompatSelf",
						OnMainThreadScreenshotSaved,
						reinterpret_cast<void *>(static_cast<intptr_t>(saveRet)));
				}
			}
			break;
		case 18:
			if (sub == 4) {
				lv->m_hit_detect_mode = 0;
				lv->m_hit_detect_b_mode = 0;
			}
			break;
		default:
			break;
		}
		return;
	}

	if (handler == NULL)
		return;
	ui::Widget *w = static_cast<ui::Widget *>(handler);
	if (!w->IsInherit(ui::Button::TypeName()))
		return;

	if (sceClibStrcmp(w->m_name.m_id.c_str(), "list_item_button") == 0) {
		ui::ListItem *item = static_cast<ui::ListItem *>(w->m_parent);
		ui::ListView *lv = item->GetListView();
		SceInt32 cellIdx = item->GetCellIndex();
		SceInt32 itemType = state->topMenuItemIds[cellIdx];

		lv->m_hit_detect_b_mode = 3;
		lv->m_hit_detect_mode = 3;
		DimOtherListViewItems(lv, cellIdx);

		if (itemType == 0) {
			ShowScreenshotConfirmDialog();
		} else if (itemType == 1) {
			GetMenuState(false)->lastCorrespondentOp = 0;
			g_pocsMenuParam.cbCorrespondentOp(0, 0);
			g_pocsMenuParam.selectedAction = 1;
			s_isClosing = true;
			s_menuRoot->FadeAllPagesAndClose(0);
		} else if (itemType == 2) {
			s_menuRoot->SetTopPageWidgetsVisible(false, false);
			s_menuRoot->SetBackgroundDimmed(false);
			OpenBgModePopup();
		} else if (itemType == 3) {
			PocketStationMenuState *cur = GetMenuState(false);
			if (s_pages[4].reuseRoot)
				OpenPageReuseRoot(cur, 4);
			else
				OpenPagePushNew(cur, 4);
		} else {
			lv->m_hit_detect_mode = 0;
			lv->m_hit_detect_b_mode = 0;
			RefreshTopMenuItemsAlpha(lv);
		}
	} else if (sceClibStrcmp(w->m_name.m_id.c_str(), "bg_change_btn") == 0) {
		GetMenuState(false)->bgChangeTriggered = 1;
		PopupListViewPopTo(0);
		s_isClosing = true;
		g_pocsMenuParam.selectedAction = 2;
		s_menuRoot->FadeAllPagesAndClose(0);
	}
}

/* 0x8100B7D2 */
static void OnTopMenuAfterCreate(ui::Widget *pageWidget, PageHistoryEntry *entry)
{
	(void)pageWidget;
	ui::Button *buttons[5] = { NULL, NULL, NULL, NULL, NULL };
	ui::ListView *lv = static_cast<ui::ListView *>(entry->listView);

	SceInt32 itemCount = 5 - (g_pocsMenuParam.screenshotState == 2 ? 1 : 0)
		- (g_pocsMenuParam.hasCorrespondent == 0 ? 1 : 0);

	for (SceInt32 i = 0; i < itemCount; ++i) {
		ui::ListItem *item = lv->GetListItem(0, i);
		ui::Button *btn = FindChildTyped<ui::Button>(item, "list_item_button");
		buttons[i] = btn;
		if (btn != NULL) {
			if (entry->backButton != NULL)
				btn->SetFocusDirection(2, IDParam("corner_button_back"));
			else if (entry->closeButton != NULL)
				btn->SetFocusDirection(2, IDParam("button_close_menu"));
		}
	}

	for (SceInt32 i = 0; i < itemCount - 1; ++i) {
		if (buttons[i] != NULL && buttons[i + 1] != NULL) {
			buttons[i]->SetFocusDirectionWidget(1, buttons[i + 1]);
			buttons[i + 1]->SetFocusDirectionWidget(0, buttons[i]);
		}
	}

	ui::Widget *navBtn = (entry->backButton != NULL) ? entry->backButton : entry->closeButton;
	if (navBtn != NULL)
		navBtn->SetFocusDirectionWidget(3, buttons[0]);
}

/* ============================================================================
 * Correspondent List Pages (Pages 1, 2, 3) (0x8100BBF2..0x8100D90E)
 * ============================================================================ */

/* 0x8100BBF2 */
static void OnCorrespondentPage1Create(ui::Widget *pageWidget, PageHistoryEntry *entry)
{
	Plugin::TemplateOpenParam openParam;
	g_pocketStationPlugin->TemplateOpen(pageWidget,
		IDParam("correspondent_list_page_header_template"), openParam);

	ui::Text *title = FindChildTyped<ui::Text>(pageWidget, "text_top_menu_title");
	if (title != NULL) {
		const wchar_t *str = GetPluginString(IDParam(kStrCorrespondentListTitle));
		wstring ws(str != NULL ? str : L"");
		title->SetString(ws, 0);
	}

	g_pocketStationPlugin->TemplateOpen(pageWidget,
		IDParam("plane_page_footer_template"), openParam);
	g_pocketStationPlugin->TemplateOpen(pageWidget,
		IDParam("list_view_top_menu_template"), openParam);

	ui::ListView *lv = FindChildTyped<ui::ListView>(pageWidget, "list_view_top_menu");
	entry->listView = lv;
	if (lv != NULL)
		lv->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	GetMenuState(false)->lastCorrespondentOp = 0;
	g_pocsMenuParam.cbCorrespondentOp(0, 0);

	s_deferredCloseMode = 2;
	pageWidget->SetTimerListener(kTimerDeferredClose, 13.3f,
		new ui::EventCBListener(OnDeferredCloseTimer, NULL));
}

/* 0x8100C24E */
static void OnCorrespondentPage1Destroy(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
}

/* 0x8100C250 */
static void OnCorrespondentPage1Event(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
}

/* 0x8100C252 */
static __attribute__((noinline)) void FinishDisconnectAndResume(PageHistoryEntry *entry)
{
	PocketStationMenuState *state = GetMenuState(false);
	if (s_connectAfterDisconnect) {
		if (g_pocsMenuParam.cbCanConnect(0) == 0) {
			string peerName(state->pendingConnectPeer.name);
			state->lastCorrespondentOp = 2;
			g_pocsMenuParam.cbCorrespondentOp(2, (SceInt32)state->pendingConnectPeer.id);

			PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
			topEntry->widget->SetTimerListener(kTimerConnectPoll, 1000.0f,
				new ui::EventCBListener(
					s_pages[s_menuState->currentPageIdx].onEvent, NULL));

			ShowConnectingDialog(state, peerName);
			s_connectAfterDisconnect = false;
		}
		return;
	}

	ui::ListView *lv = static_cast<ui::ListView *>(entry->listView);
	CloseActiveDialogResetType();
	StartCorrespondentRefresh(state, entry);
	ResetListViewItemsAlpha(lv);
	lv->m_hit_detect_mode = 0;
	lv->m_hit_detect_b_mode = 0;
}

/* 0x8100F0DE */
static SceInt32 OnPeerListChangedFromCompat(void)
{
	SceInt32 ret = SCE_OK;
	if ((s_activeDialogId & s_noticeDialogId) == -1) {
		thread::CallQueue::main_thread_callqueue.Enqueue(
			"ScePocsForNoticeDisconnected", OnMainThreadPeerListChanged, NULL);
	} else {
		ret = -6;
	}
	return ret;
}

/* 0x8100C45A */
static void OnCorrespondentDirectCreate(ui::Widget *pageWidget, PageHistoryEntry *entry)
{
	PocketStationMenuState *state = GetMenuState(false);

	Plugin::TemplateOpenParam openParam;
	g_pocketStationPlugin->TemplateOpen(pageWidget,
		IDParam("correspondent_list_page_header_template"), openParam);

	ui::Text *title = FindChildTyped<ui::Text>(pageWidget, "text_top_menu_title");
	if (title != NULL) {
		const wchar_t *str = GetPluginString(IDParam(kStrCorrespondentListTitle));
		wstring ws(str != NULL ? str : L"");
		title->SetString(ws, 0);
	}

	g_pocketStationPlugin->TemplateOpen(pageWidget,
		IDParam("plane_page_footer_template"), openParam);
	g_pocketStationPlugin->TemplateOpen(pageWidget,
		IDParam("list_view_correspondent_list_template"), openParam);

	entry->listView = FindChildTyped<ui::ListView>(pageWidget, "list_view_top_menu");
	StartCorrespondentRefresh(state, entry);

	ui::BusyIndicator *busy = FindChildTyped<ui::BusyIndicator>(
		pageWidget, "correspondent_list_busyindicator");
	if (busy != NULL)
		busy->Start();

	g_pocsMenuParam.cbSetDisconnectNotifier(OnPeerListChangedFromCompat);
	state->listRefreshState = 0;
}

/* 0x8100CBF8 */
static void OnCorrespondentDirectDestroy(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;

	PocketStationMenuState *state = GetMenuState(false);
	if (GetPageStack() == NULL)
		return;

	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	if (state == NULL)
		return;

	state->listRefreshState = 0;
	g_pocsMenuParam.cbSetDisconnectNotifier(NULL);
	state->lastCorrespondentOp = 1;
	g_pocsMenuParam.cbCorrespondentOp(1, 0);

	PageHistoryEntry *curTop = GetPageStack()->GetFromTop(0);
	curTop->widget->KillTimer(kTimerConnectPoll);

	if (topEntry != NULL) {
		ui::ListView *lv = static_cast<ui::ListView *>(topEntry->listView);
		SceInt32 cellIdx = 0;
		for (SceInt32 i = 0; i < 5; ++i) {
			if (state->topMenuItemIds[i] == 1) {
				cellIdx = i;
				break;
			}
		}
		ui::ListItem *item = lv->GetListItem(0, cellIdx);
		UpdateCorrespondentItemText(item);
	}
}

/* 0x8100CC8A */
static void OnCorrespondentDirectEvent(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	PocketStationMenuState *state = GetMenuState(false);
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	ui::ListView *lv = static_cast<ui::ListView *>(topEntry->listView);

	if (eventId == kInternalEventTag) {
		SceInt32 code = static_cast<SceInt32>(reinterpret_cast<intptr_t>(handler));
		SceInt32 sub = static_cast<SceInt32>(reinterpret_cast<intptr_t>(event));

		switch (code) {
		case 1:
			GetMenuState(false)->lastCorrespondentOp = 3;
			g_pocsMenuParam.cbCorrespondentOp(3, 0);
			StartCorrespondentRefresh(state, topEntry);
			ResetListViewItemsAlpha(lv);
			lv->m_hit_detect_mode = 0;
			lv->m_hit_detect_b_mode = 0;
			break;
		case 2:
		case 11:
		case 13:
			StartCorrespondentRefresh(state, topEntry);
			ResetListViewItemsAlpha(lv);
			lv->m_hit_detect_mode = 0;
			lv->m_hit_detect_b_mode = 0;
			break;
		case 3:
			s_isClosing = true;
			s_menuRoot->CloseToRootAndFinish();
			break;
		case 4: {
			SceInt32 opRet = 0;
			if (sub == 1) {
				GetMenuState(false)->lastCorrespondentOp = 4;
				opRet = g_pocsMenuParam.cbCorrespondentOp(4, 0);
			} else if (sub == 2) {
				GetMenuState(false)->lastCorrespondentOp = 5;
				opRet = g_pocsMenuParam.cbCorrespondentOp(5, 0);
			}
			if (opRet == 0) {
				StartCorrespondentRefresh(state, topEntry);
				ResetListViewItemsAlpha(lv);
				lv->m_hit_detect_mode = 0;
				lv->m_hit_detect_b_mode = 0;
			} else {
				string peerName(state->incomingPeer.name);
				QueueDialog(2, peerName, 0);
			}
			break;
		}
		case 7:
			if (s_disconnectNotified)
				FinishDisconnectAndResume(topEntry);
			break;
		case 9: {
			string peerName(state->lastConnectedPeer.name);
			ShowDisconnectedNotice(peerName, 0, NULL);
			break;
		}
		case 10: {
			PocketStationCorrespondentInfo peerInfo;
			g_pocsMenuParam.cbGetPeerInfo(&peerInfo);
			sceClibMemcpy_safe(&state->incomingPeer, &peerInfo, sizeof(state->incomingPeer));
			string peerName(peerInfo.name);
			ShowIncomingRequestDialog(state, peerName);
			break;
		}
		case 14:
			if (sub == 10) {
				switch (s_activeDialogType) {
				case 1: {
					CloseActiveDialogResetType();
					string peerName(state->lastConnectedPeer.name);
					ShowDisconnectedNotice(peerName, 11, NULL);
					break;
				}
				case 4: {
					CloseActiveDialogResetType();
					string peerName(state->incomingPeer.name);
					ShowDisconnectedNotice(peerName, 12, NULL);
					break;
				}
				case 8:
					if (s_disconnectTimerFired)
						FinishDisconnectAndResume(topEntry);
					break;
				default:
					TriggerQuickRefresh(state, topEntry);
					break;
				}
			}
			break;
		case 15:
			if (sub == 10)
				TriggerQuickRefresh(state, topEntry);
			break;
		default:
			break;
		}
		return;
	}

	if (handler == NULL)
		return;
	ui::Widget *w = static_cast<ui::Widget *>(handler);

	if (w->IsInherit(ui::Group::TypeName())) {
		SceInt32 checkArg = static_cast<SceInt32>(reinterpret_cast<intptr_t>(userData));
		state->lastConnectCheckId = checkArg;
		SceInt32 status = g_pocsMenuParam.cbGetConnectStatus(checkArg);
		if (status == 2) {
			PageHistoryEntry *curTop = GetPageStack()->GetFromTop(0);
			curTop->widget->SetTimerListener(kTimerConnectPoll, 1000.0f,
				new ui::EventCBListener(
					s_pages[s_menuState->currentPageIdx].onEvent, userData));
		} else if (status == 1 || status == -3) {
			string peerName(state->selectedPeer.name);
			ShowConnectFailedDialog(state, peerName);
		} else if (status == 0) {
			StartCorrespondentRefresh(state, topEntry);
			CloseActiveDialogResetType();
			ResetListViewItemsAlpha(lv);
			lv->m_hit_detect_mode = 0;
			lv->m_hit_detect_b_mode = 0;
		} else {
			ShowGeneralErrorDialog();
		}
	}

	if (w->IsInherit(ui::Button::TypeName()) &&
	    sceClibStrcmp(w->m_name.m_id.c_str(), "list_item_button") == 0) {
		ui::ListItem *item = static_cast<ui::ListItem *>(w->m_parent);
		ui::ListView *itemLv = item->GetListView();
		SceInt32 cellIdx = item->GetCellIndex();

		itemLv->m_hit_detect_b_mode = 3;
		itemLv->m_hit_detect_mode = 3;
		DimOtherListViewItems(itemLv, cellIdx);

		state->selectedPeer = state->correspondentList[cellIdx];
		string peerName(state->selectedPeer.name);

		if (state->selectedPeer.id == state->currentPeer.id) {
			s_disconnectNotified = false;
			state->lastCorrespondentOp = 6;
			g_pocsMenuParam.cbCorrespondentOp(6, 0);
			ShowDisconnectingDialog(peerName);
			s_connectAfterDisconnect = false;
			s_suppressDisconnectNotice = true;
		} else if (g_pocsMenuParam.cbCanConnect(0) == 0) {
			itemLv->KillTimer(kTimerCorrespondentRefresh);
			if (state->currentPeerStatus == -5) {
				state->lastCorrespondentOp = 2;
				g_pocsMenuParam.cbCorrespondentOp(2, (SceInt32)state->selectedPeer.id);
				PageHistoryEntry *curTop = GetPageStack()->GetFromTop(0);
				curTop->widget->SetTimerListener(kTimerConnectPoll, 1000.0f,
					new ui::EventCBListener(
						s_pages[s_menuState->currentPageIdx].onEvent, NULL));
				ShowConnectingDialog(state, peerName);
				s_connectAfterDisconnect = false;
			} else {
				s_disconnectNotified = false;
				state->lastCorrespondentOp = 6;
				g_pocsMenuParam.cbCorrespondentOp(6, (SceInt32)state->selectedPeer.id);
				ShowDisconnectingDialog(peerName);
				s_connectAfterDisconnect = true;
				s_suppressDisconnectNotice = true;
				sceClibMemcpy_safe(&state->pendingConnectPeer, &state->selectedPeer,
					sizeof(state->pendingConnectPeer));
			}
		}
	}
}

/* 0x8100D84A */
static void OnCorrespondentDirectAfterCreate(ui::Widget *pageWidget, PageHistoryEntry *entry)
{
	(void)pageWidget;
	if (entry->backButton != NULL) {
		entry->backButton->SetFocus(NULL);
		entry->backButton->SetFocusDirection(2, IDParam("button_close_menu"));
	} else if (entry->closeButton != NULL) {
		entry->closeButton->SetFocus(NULL);
	}
}

/* ============================================================================
 * Manual Viewer Page (Page 4) (0x8100D90E..0x8100ECD4)
 * ============================================================================ */

/* 0x8100DFC0: clamp manual view focus within content rect */
static __attribute__((noinline)) void ClampFocusToRect(math::v2 &focus, const math::rect &viewRect,
	const math::rect &contentRect)
{
	if (viewRect.width() > contentRect.width()) {
		focus = math::v2(0.0f, focus.extract_y());
	} else if (viewRect.right() > contentRect.right()) {
		focus = math::v2(focus.extract_x() - (viewRect.right() - contentRect.right()),
			focus.extract_y());
	} else if (viewRect.left() < contentRect.left()) {
		focus = math::v2(focus.extract_x() - (viewRect.left() - contentRect.left()),
			focus.extract_y());
	}

	if (viewRect.height() > contentRect.height()) {
		focus = math::v2(focus.extract_x(), 0.0f);
	} else if (viewRect.top() > contentRect.top()) {
		focus = math::v2(focus.extract_x(),
			focus.extract_y() - (viewRect.top() - contentRect.top()));
	} else if (viewRect.bottom() < contentRect.bottom()) {
		focus = math::v2(focus.extract_x(),
			focus.extract_y() - (viewRect.bottom() - contentRect.bottom()));
	}
}

/* 0x8100D90E */
static void OnManualCreate(ui::Widget *pageWidget, PageHistoryEntry *entry)
{
	(void)entry;
	Plugin::TemplateOpenParam openParam;
	g_pocketStationPlugin->TemplateOpen(pageWidget,
		IDParam("read_manual_page_template"), openParam);

	ui::Plane *manualArea = FindChildTyped<ui::Plane>(pageWidget, "manual_area");
	if (manualArea == NULL)
		return;

	manualArea->SetName("manual_area");
	manualArea->SetGestureMask(manualArea->m_touch_gesture_mask | 0x32u, true);
	manualArea->EnableEvent(0xFFF0u);
	manualArea->m_hit_check = 1;
	manualArea->SetPinchMode(512);
	manualArea->SetPinchLimitMin(math::v4(960.0f, 697.333374f, 0.0f, 0.0f));
	manualArea->SetPinchLimitMax(math::v4(3000.0f, 2179.1665f, 0.0f, 0.0f));

	PageEventFn onEv = s_pages[s_menuState->currentPageIdx].onEvent;
	manualArea->AddEventListener(0x20004,
		new ui::EventCBListener(onEv, reinterpret_cast<void *>(0x20004)), true);
	manualArea->AddEventListener(0x20005,
		new ui::EventCBListener(onEv, reinterpret_cast<void *>(0x20005)), true);

	math::v4 minSize(0.0f, 0.0f, 0.0f, 0.0f);
	if (manualArea->m_pinch_limit != NULL) {
		minSize = math::v4(manualArea->m_pinch_limit[0].x,
			manualArea->m_pinch_limit[0].y,
			manualArea->m_pinch_limit[0].z, 0.0f);
	}
	manualArea->SetSize(minSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	math::v4 areaSize = *manualArea->GetSize(0);

	ui::ScrollView *sv = FindChildTyped<ui::ScrollView>(pageWidget, "manual_scrollview");
	if (sv != NULL) {
		math::v4 svSize = *sv->GetSize(0);
		math::v2 svMin(svSize.extract_x(), svSize.extract_y());
		sv->SetMinViewSize(svMin);

		math::v2 topFocus(-areaSize.extract_x() * 0.5f, areaSize.extract_y() * 0.5f);
		sv->SetViewFocus(topFocus, NULL, true, true);
		sv->SetViewPadding(math::v4(0.0f, 0.0f, 0.0f, 86.0f));
	}
	manualArea->EnableFocusEvent(false);
}

/* 0x8100DF60 */
static void OnManualDestroy(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	if (GetPageStack() == NULL)
		return;
	PocketStationMenuState *state = GetMenuState(false);
	if (state == NULL)
		return;
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	if (topEntry == NULL || g_pocsMenuParam.hasCorrespondent == 0)
		return;

	ui::ListView *lv = static_cast<ui::ListView *>(topEntry->listView);
	SceInt32 cellIdx = 0;
	for (SceInt32 i = 0; i < 5; ++i) {
		if (state->topMenuItemIds[i] == 1) {
			cellIdx = i;
			break;
		}
	}
	ui::ListItem *item = lv->GetListItem(0, cellIdx);
	UpdateCorrespondentItemText(item);
}

/* 0x8100E14C */
static void OnManualEvent(int32_t eventId, ui::Handler *handler,
	ui::Event *event, void *userData)
{
	PocketStationMenuState *state = GetMenuState(false);
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);

	if (eventId == kInternalEventTag) {
		SceInt32 code = static_cast<SceInt32>(reinterpret_cast<intptr_t>(handler));
		SceInt32 sub = static_cast<SceInt32>(reinterpret_cast<intptr_t>(event));
		if (code == 14 && sub == 10) {
			string peerName(state->lastConnectedPeer.name);
			ShowDisconnectedNotice(peerName, 0, NULL);
		}
		return;
	}

	if (handler == NULL)
		return;
	ui::Widget *w = static_cast<ui::Widget *>(handler);
	if (!w->IsInherit(ui::Plane::TypeName()))
		return;
	if (event != NULL && (event->m_dotype & 0xFF) == 27)
		return;

	ui::ScrollView *sv = FindChildTyped<ui::ScrollView>(topEntry->widget, "manual_scrollview");
	SceInt32 evCode = static_cast<SceInt32>(reinterpret_cast<intptr_t>(userData));
	if (sceClibStrcmp(w->m_name.m_id.c_str(), "manual_area") != 0 || evCode != 0x20005)
		return;

	math::v4 minSize(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 maxSize(0.0f, 0.0f, 0.0f, 0.0f);
	if (w->m_pinch_limit != NULL) {
		minSize = math::v4(w->m_pinch_limit[0].x, w->m_pinch_limit[0].y,
			w->m_pinch_limit[0].z, 0.0f);
		maxSize = math::v4(w->m_pinch_limit[1].x, w->m_pinch_limit[1].y,
			w->m_pinch_limit[1].z, 0.0f);
	}

	math::v4 curSize = *w->GetSize(0);
	if (curSize.extract_x() == minSize.extract_x()) {
		float scale = maxSize.extract_x() / curSize.extract_x();
		math::v2 curFocus = sv->GetViewFocus();
		math::v2 touchPos(0.0f, 0.0f);
		if (w->m_env != NULL) {
			ui::HitInfo *hit = &w->m_env->m_touch_hit[0][0];
			ui::Widget *hitPlane = NULL;
			if (hit->m_widget != NULL && hit->m_widget->IsInherit(ui::Plane::TypeName()))
				hitPlane = hit->m_widget;
			if (w == hitPlane)
				touchPos = hit->m_touch_pos;
		}

		math::v2 targetFocus(
			(curFocus.extract_x() + touchPos.extract_x()) * scale - touchPos.extract_x(),
			(curFocus.extract_y() + touchPos.extract_y()) * scale - touchPos.extract_y());

		math::v4 svSize = *sv->GetSize(0);
		math::rect viewRect(targetFocus, math::v2(svSize.extract_x(), svSize.extract_y()));
		math::rect contentRect(math::v2(0.0f, 0.0f),
			math::v2(maxSize.extract_x(), maxSize.extract_y()));
		ClampFocusToRect(targetFocus, viewRect, contentRect);

		sv->SetMinViewSize(math::v2(maxSize.extract_x(), maxSize.extract_y()));
		w->SetSize(maxSize, new Timer(300.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_SIZE, 1, 0.0f, OnManualZoomAnimFinish, state);
		sv->SetViewFocus(targetFocus, new Timer(300.0f, 0, 0, -1, NULL), false, false);
	} else {
		math::v2 zeroFocus(0.0f, 0.0f);
		sv->SetViewFocus(zeroFocus, new Timer(300.0f, 0, 0, -1, NULL), false, false);
		sv->SetMinViewSize(math::v2(maxSize.extract_x(), maxSize.extract_y()));
		w->SetSize(minSize, new Timer(300.0f, 0, 0, -1, NULL),
			ui::Widget::ANIM_SIZE, 1, 0.0f, OnManualZoomAnimFinish, state);
	}
	ScePafMisc_CAABF0B0(127, 300.0f);
}

/* 0x8100E7B4 */
static void OnManualRightStick(const math::v2 &stick)
{
	PageHistoryEntry *topEntry = GetPageStack()->GetFromTop(0);
	if (topEntry == NULL || topEntry->widget == NULL)
		return;

	ui::Plane *manualArea = FindChildTyped<ui::Plane>(topEntry->widget, "manual_area");
	ui::ScrollView *sv = FindChildTyped<ui::ScrollView>(topEntry->widget, "manual_scrollview");
	if (manualArea == NULL || sv == NULL)
		return;

	math::v2 curFocus = sv->GetViewFocus();
	math::v4 curSize = *manualArea->GetSize(0);
	math::v4 newSize = curSize;
	float scale = 0.0f;
	float ry = stick.extract_y();

	if (ry < -64.0f) {
		scale = 1.02f;
		newSize = math::v4(curSize.extract_x() * 1.02f, curSize.extract_y() * 1.02f,
			curSize.extract_z() * 1.02f, curSize.extract_w() * 1.02f);
		math::v4 maxLim(0.0f, 0.0f, 0.0f, 0.0f);
		if (manualArea->m_pinch_limit != NULL) {
			maxLim = math::v4(manualArea->m_pinch_limit[1].x,
				manualArea->m_pinch_limit[1].y,
				manualArea->m_pinch_limit[1].z, 0.0f);
		}
		if (newSize.extract_x() > maxLim.extract_x()) {
			newSize = maxLim;
			scale = maxLim.extract_x() / curSize.extract_x();
		}
	} else if (ry > 64.0f) {
		scale = 0.98f;
		newSize = math::v4(curSize.extract_x() * 0.98f, curSize.extract_y() * 0.98f,
			curSize.extract_z() * 0.98f, curSize.extract_w() * 0.98f);
		math::v4 minLim(0.0f, 0.0f, 0.0f, 0.0f);
		if (manualArea->m_pinch_limit != NULL) {
			minLim = math::v4(manualArea->m_pinch_limit[0].x,
				manualArea->m_pinch_limit[0].y,
				manualArea->m_pinch_limit[0].z, 0.0f);
		}
		if (newSize.extract_x() < minLim.extract_x()) {
			newSize = minLim;
			scale = minLim.extract_x() / curSize.extract_x();
		}
	}

	if (newSize.extract_x() != curSize.extract_x() ||
	    newSize.extract_y() != curSize.extract_y() ||
	    newSize.extract_z() != curSize.extract_z() ||
	    newSize.extract_w() != curSize.extract_w()) {
		manualArea->SetSize(newSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		math::v2 nextFocus(curFocus.extract_x() * scale, curFocus.extract_y() * scale);
		sv->SetViewFocus(nextFocus, NULL, true, true);
		sv->m_focus_wrap = true;
	}
}

/* ============================================================================
 * Mode 5 Prompt, State Lifecycle, and Notifiers (0x8100ED18..0x8100F474)
 * ============================================================================ */

/* 0x8100ED18 */
static __attribute__((noinline)) void ShowMode5Prompt(void (*onResult)(SceInt32))
{
	s_mode5PromptCb = onResult;
	CloseActiveDialog();
	s_activeDialogType = 9;

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_pocketStationPlugin;

	wstring msg = LoadPluginWString(kStrDlgMode5Part1);
	wstring nl;
	common::Utf8ToUtf16(string("\n"), &nl, 0);
	msg.append(nl);
	msg.append(nl);
	const wchar_t *part2 = g_pocketStationPlugin->GetString(IDParam(kStrDlgMode5Part2));
	if (part2 != NULL)
		msg.append(part2);
	param.text = msg;

	param.layout = SceCommonGuiDialog_92752DE2;
	param.image = g_pocsMergedBgSurface;
	param.handler = new Mode5PromptDialogHandler();

	s_activeDialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8100F060 */
static __attribute__((noinline)) void CloseMode5Prompt(void)
{
	if (s_mode5PromptCb != NULL)
		s_mode5PromptCb(4);
	s_mode5PromptCb = NULL;
	CloseActiveDialogResetType();
}

/* 0x8100F0BA */
static SceInt32 OnPeerDisconnectedFromCompat(void)
{
	thread::CallQueue::main_thread_callqueue.Enqueue(
		"ScePocsForNoticeDisconnected", OnMainThreadNoticeDisconnected, NULL);
	return SCE_OK;
}

/* 0x8100F126 */
static __attribute__((noinline)) SceInt32 InitMenuState(void)
{
	if (s_menuState != NULL)
		return SCE_OK;

	s_isClosing = false;
	PocketStationMenuState *state = new PocketStationMenuState;
	if (state != NULL) {
		state->currentPageIdx = -1;
		state->rootEntry = NULL;
		state->currentPeerStatus = 0;
		state->listRefreshState = 0;
		state->lastCorrespondentOp = -1;
		state->lastConnectCheckId = -1;
		state->bgChangeBtn = NULL;
		state->bgChangeTriggered = 0;
		sceClibMemset(&state->currentPeer, 0, sizeof(state->currentPeer));
		sceClibMemset(&state->lastConnectedPeer, 0, sizeof(state->lastConnectedPeer));
		state->extraStateA = 0;
		state->extraStateB = 0;
	}
	s_menuState = state;
	g_pocsMenuParam.cbSetPeerDisconnectNotifier(OnPeerDisconnectedFromCompat);
	return SCE_OK;
}

/* 0x8100F1B6 */
static __attribute__((noinline)) SceInt32 TermMenuState(void)
{
	if (s_menuState != NULL) {
		g_pocsMenuParam.cbSetPeerDisconnectNotifier(NULL);
		delete s_menuState;
		s_menuState = NULL;
	}
	return SCE_OK;
}

/* 0x8100F1E8 */
static __attribute__((noinline)) wstring GetGameIdString(void)
{
	wstring id(L"Z99999999");
	if (g_pocsMenuParam.gameId != NULL)
		id = g_pocsMenuParam.gameId;
	return id;
}

/* 0x8100F230 */
static __attribute__((noinline)) void InitRootMenuPage(PageHistoryEntry *rootEntry)
{
	PocketStationMenuState *state = s_menuState;
	state->rootEntry = rootEntry;

	switch (g_pocsMenuParam.openMode) {
	case 0:
		if (s_pages[0].reuseRoot)
			OpenPageReuseRoot(state, 0);
		else
			OpenPagePushNew(state, 0);
		break;
	case 1:
		if (s_pages[0].reuseRoot)
			OpenPageReuseRoot(state, 0);
		else
			OpenPagePushNew(state, 0);
		if (s_pages[2].reuseRoot)
			OpenPageReuseRoot(state, 2);
		else
			OpenPagePushNew(state, 2);
		break;
	case 2:
		if (s_pages[0].reuseRoot)
			OpenPageReuseRoot(state, 0);
		else
			OpenPagePushNew(state, 0);
		if (s_pages[3].reuseRoot)
			OpenPageReuseRoot(state, 3);
		else
			OpenPagePushNew(state, 3);
		break;
	case 6:
		if (s_pages[0].reuseRoot)
			OpenPageReuseRoot(state, 0);
		else
			OpenPagePushNew(state, 0);
		s_menuRoot->SetTopPageWidgetsVisible(false, true);
		s_menuRoot->SetBackgroundDimmed(false);
		OpenBgModePopup();
		break;
	default:
		break;
	}
}

/* 0x8100F338 */
static void OnBgMergeComplete(void)
{
	if (GetMenuState(false) != NULL && GetMenuRoot() != NULL)
		DispatchPageEvent(18, 4, 0);
}

/* 0x8100F386 */
static __attribute__((noinline)) SceInt32 OnMenuCancelOrResume(void)
{
	if (s_menuState == NULL || s_menuState->currentPageIdx < 0 ||
	    s_menuState->currentPageIdx >= kPageCount || s_isClosing) {
		return SCE_OK;
	}

	SceInt32 idx = s_menuState->currentPageIdx;
	switch (idx) {
	case 1:
	case 2:
	case 4:
		if (s_pages[idx].onBackBtn != NULL) {
			s_pages[idx].onBackBtn(0, NULL, NULL,
				reinterpret_cast<void *>(static_cast<intptr_t>(idx)));
			CloseActiveDialogResetType();
		}
		break;
	case 3:
		if (s_pages[idx].onCloseBtn != NULL) {
			s_pages[idx].onCloseBtn(0, NULL, NULL, NULL);
			CloseActiveDialogResetType();
		}
		break;
	default:
		break;
	}
	return SCE_OK;
}
