/*
 * ScePocsDialogPlugin: PocketStation menu UI controller, root scene setup,
 * top menu actions, popup settings, correspondent list, manual page, and
 * CommonGuiDialog prompts.
 */
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <framework.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <thread/thread.h>
#include <widget/core/event.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_busyindicator.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <popup_list_view.h>
#include "pocketstation_menu.h"

using namespace paf;

static PocketStationMenu *s_menuInstance = NULL;
static SceUInt32 s_resultStorage[2] = {0, 0};

static const SceUInt32 kResMsgConnectConfirm = 0x458A21C1u;
static const SceUInt32 kResMsgDisconnectConfirm = 0x62E94417u;
static const SceUInt32 kResMsgResetConfirm = 0x79C308B2u;
static const SceUInt32 kResMsgScreenshotBusy = 0x91A4E312u;
static const SceUInt32 kResMsgDisconnectBusy = 0xA812C705u;
static const SceUInt32 kResMsgScreenshotDone = 0xB4196F23u;
static const SceUInt32 kResMsgDisconnectedNotice = 0xC1FD253Du;
static const SceUInt32 kResMsgMemoryInfo = 0xD24A871Bu;

static void ShowMenuWidget(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	if (!widget->m_transition_complete) {
		widget->m_transition = 0xFFu;
		widget->m_transition_complete = true;
		widget->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(widget, NULL, 2, 0.0f, NULL);
}

static void HideMenuWidget(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	widget->m_transition_complete = false;
	widget->m_transition = 0xFFu;
	widget->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(widget, NULL, 2, 0.0f, NULL);
}

class PocketStationGuiDialogHandler : public CommonGuiDialogHandler {
public:
	explicit PocketStationGuiDialogHandler(PocketStationMenu *owner)
		: m_owner(owner)
	{
	}

	virtual ~PocketStationGuiDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_owner != NULL)
			m_owner->HandleGuiDialogButton(value, button);
	}

private:
	PocketStationMenu *m_owner;
};

class PocketStationGuiDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	explicit PocketStationGuiDialogOpenHandler(PocketStationMenu *owner)
		: m_owner(owner)
	{
	}

	virtual ~PocketStationGuiDialogOpenHandler() {}

	virtual void operator()(SceInt32 dialogId)
	{
		if (m_owner != NULL)
			m_owner->HandleGuiDialogOpened(dialogId);
	}

private:
	PocketStationMenu *m_owner;
};

WaitJob::WaitJob(SceUInt32 waitMs, PocketStationWaitCallback callback, void *userData)
	: job::JobItem("WaitJob", NULL)
	, m_waitMs(waitMs)
	, m_callback(callback)
	, m_userData(userData)
{
}

WaitJob::~WaitJob()
{
}

SceInt32 WaitJob::Run(void)
{
	if (!m_canceled && m_waitMs > 0)
		thread::Sleep(m_waitMs);
	return SCE_OK;
}

void WaitJob::Finish(SceInt32 result)
{
	(void)result;
	if (!m_canceled && m_callback != NULL)
		m_callback(m_userData);
}

PocketStationMenu::PocketStationMenu()
	: m_closeCb(NULL)
	, m_rootScene(NULL)
	, m_bgForDialogPage(NULL)
	, m_pageStack()
	, m_topMenuItems()
	, m_correspondents()
	, m_topItemFactory(NULL)
	, m_peerItemFactory(NULL)
	, m_inputListener()
	, m_furlStack(true)
	, m_offscreenRenderer()
	, m_bgSelector()
	, m_manualViewer()
	, m_guiDialogId(-1)
	, m_activeDialogKind(POCS_DLG_NONE)
	, m_activePopupGroup(-1)
	, m_selectedAction(0)
	, m_selectedIndex(0)
	, m_screenMode(0)
	, m_audioMute(0)
	, m_irMode(0)
	, m_isOpen(false)
	, m_screenshotSavedNotice(false)
	, m_disconnectedNotice(false)
	, m_correspondentScanning(false)
{
	sce_paf_memset(&m_param, 0, sizeof(m_param));
	m_furlStack.SetNotifyCallback(OnFurlOverlayDismissedStatic, this);
}

PocketStationMenu::~PocketStationMenu()
{
	CloseGuiDialog();
	PopupListViewPopTo(0);
	m_manualViewer.Detach();
	m_bgSelector.Close();
	m_offscreenRenderer.Destroy();
	m_furlStack.Clear();
	m_pageStack.clear();
	CloseRootScene();
	if (m_topItemFactory != NULL) {
		delete m_topItemFactory;
		m_topItemFactory = NULL;
	}
	if (m_peerItemFactory != NULL) {
		delete m_peerItemFactory;
		m_peerItemFactory = NULL;
	}
}

void PocketStationMenu::CloseGuiDialog(void)
{
	if (m_guiDialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_guiDialogId);
		m_guiDialogId = -1;
	}
	PocketStationUpdateDialogBackdrop(m_bgForDialogPage, false, 150.0f);
	m_activeDialogKind = POCS_DLG_NONE;
}

void PocketStationMenu::SetupRootScene(void)
{
	if (g_pocketStationPlugin == NULL || m_rootScene != NULL)
		return;

	if (Framework::Instance() != NULL)
		Framework::Instance()->SetCommonResourceLocale(Locale_Default);

	Plugin::PageOpenParam openParam;
	openParam.option = Plugin::PageOption_Create;
	m_rootScene = g_pocketStationPlugin->PageOpen(IDParam("root_scene"), openParam);
	m_bgForDialogPage = g_pocketStationPlugin->PageOpen(
		IDParam("back_ground_page_for_dialog_id"), openParam);

	if (m_rootScene != NULL) {
		Plugin::TemplateOpenParam tplParam;
		g_pocketStationPlugin->TemplateOpen(m_rootScene,
			IDParam("plane_back_ground_template"), tplParam);
		ui::Widget *bgPlane = m_rootScene->FindChild(IDParam("plane_back_ground"), 0);
		if (bgPlane != NULL) {
			intrusive_ptr<graph::Surface> bgTex =
				g_pocketStationPlugin->GetTexture(IDParam("tex_back_ground"));
			bgPlane->SetTexture(bgTex);
			bgPlane->SetMetaAlpha(0.0f);
			Timer *fadeIn = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
			bgPlane->SetMetaAlpha(1.0f, fadeIn);
		}
		m_offscreenRenderer.Create(g_pocketStationPlugin, m_rootScene);
		if (m_inputListener.get() == NULL) {
			m_inputListener = common::SharedPtr<inputdevice::InputListener>(
				new PocketStationInputListener(this));
			inputdevice::AddInputListener(m_inputListener);
		}
		m_rootScene->SetTimerListener(0x1000445, 250.0f,
			new ui::EventCBListener(OnNotificationPollTimerStatic, this));
	}
}

void PocketStationMenu::CloseRootScene(void)
{
	if (m_inputListener.get() != NULL) {
		inputdevice::DelInputListener(m_inputListener);
		m_inputListener = common::SharedPtr<inputdevice::InputListener>();
	}
	if (g_pocketStationPlugin == NULL)
		return;
	Plugin::PageCloseParam closeParam;

	if (m_bgForDialogPage != NULL) {
		g_pocketStationPlugin->PageClose(
			IDParam("back_ground_page_for_dialog_id"), closeParam);
		m_bgForDialogPage = NULL;
	}
	if (m_rootScene != NULL) {
		m_rootScene->KillTimer(0x1000445);
		g_pocketStationPlugin->PageClose(IDParam("root_scene"), closeParam);
		m_rootScene = NULL;
	}
}

ui::Widget *PocketStationMenu::OpenPageTemplate(const char *pageId, const char *templateId)
{
	if (g_pocketStationPlugin == NULL || pageId == NULL)
		return NULL;
	Plugin::PageOpenParam openParam;
	openParam.option = Plugin::PageOption_Create;
	ui::Widget *page = g_pocketStationPlugin->PageOpen(IDParam(pageId), openParam);
	if (page != NULL && templateId != NULL) {
		Plugin::TemplateOpenParam tplParam;
		g_pocketStationPlugin->TemplateOpen(page, IDParam(templateId), tplParam);
	}
	return page;
}

void PocketStationMenu::AnimatePageEnter(ui::Widget *pageWidget, float durationMs)
{
	if (pageWidget == NULL)
		return;
	pageWidget->SetMetaAlpha(0.0f);
	Timer *timer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
	pageWidget->SetMetaAlpha(1.0f, timer);
	ShowMenuWidget(pageWidget);
}

void PocketStationMenu::AnimatePageLeave(ui::Widget *pageWidget, float durationMs)
{
	if (pageWidget == NULL)
		return;
	Timer *timer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
	pageWidget->SetMetaAlpha(0.0f, timer);
	HideMenuWidget(pageWidget);
}

void PocketStationMenu::BuildTopMenuItemSpecs(void)
{
	PocketStationPopulateFullTopMenuSpecs(g_pocketStationPlugin, m_topMenuItems,
		m_screenMode, m_audioMute, m_param.backgroundIndex, m_irMode,
		m_correspondents,
		m_activeDialogKind == POCS_DLG_SCREENSHOT_BUSY,
		m_activeDialogKind == POCS_DLG_DISCONNECT_BUSY);
}

void PocketStationMenu::PopulateTopMenuItems(ui::Widget *listWidget)
{
	if (g_pocketStationPlugin == NULL || listWidget == NULL)
		return;

	BuildTopMenuItemSpecs();
	if (m_topItemFactory != NULL) {
		delete m_topItemFactory;
		m_topItemFactory = NULL;
	}
	m_topItemFactory = CreatePocketStationTopMenuFactory(g_pocketStationPlugin, this);

	ui::ListView *listView = (ui::ListView *)listWidget;
	listView->SetItemFactory(m_topItemFactory);
	listView->InsertSegment(0, 1);
	listView->InsertCell(0, 0, (uint32_t)m_topMenuItems.size());
}

void PocketStationMenu::PopulateCorrespondentItems(ui::Widget *listWidget)
{
	if (g_pocketStationPlugin == NULL || listWidget == NULL)
		return;

	if (m_peerItemFactory != NULL) {
		delete m_peerItemFactory;
		m_peerItemFactory = NULL;
	}
	m_peerItemFactory = CreatePocketStationCorrespondentFactory(g_pocketStationPlugin, this);

	ui::ListView *listView = (ui::ListView *)listWidget;
	listView->SetItemFactory(m_peerItemFactory);
	listView->InsertSegment(0, 1);
	if (m_correspondents.size() > 0)
		listView->InsertCell(0, 0, (uint32_t)m_correspondents.size());
}

void PocketStationMenu::UpdateTopMenuSubTexts(void)
{
	if (m_pageStack.size() == 0)
		return;
	ui::Widget *root = m_pageStack[0].rootWidget;
	if (root == NULL)
		return;
	ui::Widget *listWidget = root->FindChild(IDParam("list_view_top_menu"), 0);
	if (listWidget == NULL)
		return;

	ui::ListView *listView = (ui::ListView *)listWidget;
	int32_t genNum = listView->GetGeneratedNum();
	for (int32_t idx = 0; idx < genNum; ++idx) {
		ui::listview::ListPos pos = listView->GetGeneratedPos(idx);
		ui::ListItem *item = listView->GetListItem(pos.m_segment, pos.m_cell);
		if (item == NULL)
			continue;
		SceInt32 cellIdx = item->GetCellIndex();
		if (cellIdx < 0 || (size_t)cellIdx >= m_topMenuItems.size())
			continue;
		const PocketStationMenuItemSpec &spec = m_topMenuItems[cellIdx];
		ui::Widget *subText = item->FindChild(IDParam("list_item_2nd_text"), 0);
		if (subText != NULL && !spec.subText.empty())
			subText->SetString(spec.subText);
		ui::Widget *ind = item->FindChild(IDParam("list_indicator_on"), 0);
		if (ind != NULL) {
			if (spec.indicatorOn)
				ShowMenuWidget(ind);
			else
				HideMenuWidget(ind);
		}
	}
}

void PocketStationMenu::OnCloseMenuClickedStatic(SceInt32 eventId, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL) {
		menu->m_selectedAction = POCS_ACTION_CLOSE_MENU;
		menu->CloseAllPages(SCE_COMMON_DIALOG_RESULT_OK);
	}
}

void PocketStationMenu::OnBackButtonClickedStatic(SceInt32 eventId, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu == NULL)
		return;
	if (menu->m_pageStack.size() > 1)
		menu->PopCurrentPageAnimated();
	else
		menu->CloseAllPages(SCE_COMMON_DIALOG_RESULT_OK);
}

void PocketStationMenu::OnFurlOverlayDismissedStatic(FurlStack *stack, void *userData)
{
	(void)stack;
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL && menu->m_pageStack.size() > 1)
		menu->CloseTopPage();
}

void PocketStationMenu::OnPopupSelectStatic(SceInt32 selectedIndex,
	const PopupListItemData *item, void *userData)
{
	(void)item;
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL)
		menu->HandlePopupSettingSelected(menu->m_activePopupGroup, selectedIndex);
}

void PocketStationMenu::OnCorrespondentScanTimerStatic(void *userData)
{
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL && menu->m_correspondentScanning)
		menu->RefreshCorrespondentPeers();
}

void PocketStationMenu::OpenSettingPopupMenu(SceInt32 settingGroup, ui::Widget *anchorWidget)
{
	if (g_pocketStationPlugin == NULL)
		return;

	m_activePopupGroup = settingGroup;
	PopupListViewConfig cfg;
	PocketStationBuildSettingPopupConfig(g_pocketStationPlugin, settingGroup,
		m_screenMode, m_audioMute, m_irMode, m_param.backgroundIndex,
		anchorWidget, cfg);
	PopupListViewSetSelectCallback(&cfg, OnPopupSelectStatic, this);
	PopupListViewOpen(cfg, 1, -1);
}

void PocketStationMenu::HandlePopupSettingSelected(SceInt32 settingGroup,
	SceInt32 selectedIndex)
{
	if (selectedIndex < 0)
		return;
	if (settingGroup == 0) {
		m_screenMode = (SceUInt32)selectedIndex;
		m_selectedAction = POCS_ACTION_SCREEN_MODE;
		m_selectedIndex = m_screenMode;
	} else if (settingGroup == 1) {
		m_irMode = (SceUInt32)selectedIndex;
		m_selectedAction = POCS_ACTION_CORRESPONDENT;
		m_selectedIndex = m_irMode;
	} else {
		m_param.backgroundIndex = (SceUInt32)selectedIndex;
		m_bgSelector.SelectBackground(m_param.backgroundIndex);
		PocketStationApplyRootSceneBackground(g_pocketStationPlugin, m_rootScene,
			m_param.backgroundIndex, true);
		m_selectedAction = POCS_ACTION_BACKGROUND;
		m_selectedIndex = m_param.backgroundIndex;
	}
	BuildTopMenuItemSpecs();
	UpdateTopMenuSubTexts();
	if (m_pageStack.size() > 0) {
		PocketStationRefreshTopMenuWidgets(g_pocketStationPlugin,
			m_pageStack[0].rootWidget, m_topMenuItems, m_correspondents.size() > 0);
	}
}

void PocketStationMenu::HandleTopMenuAction(PocketStationTopMenuAction action,
	ui::Widget *anchorWidget)
{
	m_selectedAction = (SceUInt32)action;
	switch (action) {
	case POCS_ACTION_SCREEN_MODE:
		OpenSettingPopupMenu(0, anchorWidget);
		break;
	case POCS_ACTION_AUDIO_MUTE:
		m_audioMute = (m_audioMute == 0) ? 1u : 0u;
		m_selectedIndex = m_audioMute;
		BuildTopMenuItemSpecs();
		UpdateTopMenuSubTexts();
		break;
	case POCS_ACTION_BACKGROUND:
		OpenBackgroundSelector();
		OpenSettingPopupMenu(2, anchorWidget);
		break;
	case POCS_ACTION_CORRESPONDENT:
		OpenCorrespondentList(false, false);
		break;
	case POCS_ACTION_SCREENSHOT:
		ShowBusyGuiDialog(POCS_DLG_SCREENSHOT_BUSY, kResMsgScreenshotBusy);
		ShowScreenshotBusy(true);
		m_screenshotSavedNotice = true;
		break;
	case POCS_ACTION_DISCONNECT:
		ShowDisconnectConfirmDialog(wstring(L"PocketStation"));
		break;
	case POCS_ACTION_READ_MANUAL:
		OpenReadManual();
		break;
	case POCS_ACTION_HINT_LIST:
		ShowHintListDialog();
		break;
	case POCS_ACTION_RESET_DEVICE:
		ShowResetConfirmDialog(wstring(L"PocketStation"));
		break;
	case POCS_ACTION_MEMORY_INFO:
		ShowMemoryInfoDialog();
		break;
	case POCS_ACTION_CLOSE_MENU:
		CloseAllPages(SCE_COMMON_DIALOG_RESULT_OK);
		break;
	default:
		break;
	}
}

void PocketStationMenu::HandleCorrespondentSelected(SceUInt32 index)
{
	if (index >= m_correspondents.size()) {
		ShowCorrespondentErrorDialog(-1, wstring(L"PocketStation"));
		return;
	}
	m_selectedAction = POCS_ACTION_CORRESPONDENT;
	m_selectedIndex = index;
	ShowConnectConfirmDialog(m_correspondents[index].peerName);
}

void PocketStationMenu::RefreshCorrespondentPeers(void)
{
	if (m_pageStack.size() == 0)
		return;
	ui::Widget *topRoot = m_pageStack[m_pageStack.size() - 1].rootWidget;
	if (topRoot == NULL)
		return;

	if (m_correspondents.size() == 0 && (m_param.activeFlags & 0x04u) != 0) {
		PocketStationCorrespondentEntry defaultPeer;
		defaultPeer.peerId = 1u;
		defaultPeer.peerName = wstring(L"PocketStation");
		defaultPeer.signalLevel = 3;
		PocketStationMergeDiscoveredPeer(m_correspondents, defaultPeer);
	}
	PocketStationSortCorrespondentPeers(m_correspondents);
	PocketStationSyncCorrespondentList(g_pocketStationPlugin, topRoot, m_correspondents,
		m_correspondentScanning, 0);
	SetCorrespondentBusyVisible(m_correspondentScanning,
		m_correspondentScanning ? wstring(L"Searching...") : wstring(L"PocketStation"));
	if (!m_correspondentScanning) {
		PocketStationOnCorrespondentScanStopped(topRoot,
			m_pageStack[m_pageStack.size() - 1].listWidget,
			(SceUInt32)m_correspondents.size(), wstring(L"No devices found"));
		PocketStationOnCorrespondentScanComplete(topRoot, m_correspondents,
			wstring(L"PocketStation"));
	}

	ui::Widget *listWidget = topRoot->FindChild(
		IDParam("list_view_correspondent_list_template"), 0);
	if (listWidget != NULL) {
		ui::ListView *listView = (ui::ListView *)listWidget;
		SceInt32 cur = listView->GetCellNum(0);
		SceInt32 target = (SceInt32)m_correspondents.size();
		if (cur < target)
			listView->InsertCell(0, cur, (uint32_t)(target - cur));
		else if (cur > target)
			listView->DeleteCell(0, target, (uint32_t)(cur - target));
	}
}

SceInt32 PocketStationMenu::OpenTopMenu(const PocketStationDialogParam *param,
	PocketStationCloseCallback closeCb)
{
	PocketStationValidateDialogParam(param, &m_param);
	m_closeCb = closeCb;
	m_isOpen = true;

	SetupRootScene();
	PocketStationApplyRootSceneBackground(g_pocketStationPlugin, m_rootScene,
		m_param.backgroundIndex, false);
	if (PushRegisteredPage(POCS_PAGE_TOP_MENU) < 0)
		return -1;
	PocketStationMenuPageEntry &entry = m_pageStack[m_pageStack.size() - 1];
	PocketStationSetupTopMenuPageChrome(g_pocketStationPlugin, entry.rootWidget,
		new ui::EventCBListener(OnCloseMenuClickedStatic, this),
		new ui::EventCBListener(OnBackButtonClickedStatic, this));
	PopulateTopMenuItems(entry.listWidget);
	UpdateTopMenuListItemStates();
	PocketStationAnimateMultiWidgetVisibility(entry.rootWidget, true, true, 200.0f);
	m_furlStack.Push(entry.rootWidget);

	if (m_param.openMode == 1)
		OpenCorrespondentList(true, false);
	else if (m_param.openMode == 2)
		OpenCorrespondentList(true, true);
	else if (m_param.openMode == 3)
		OpenReadManual();

	CheckSystemNotifications();
	return SCE_OK;
}

SceInt32 PocketStationMenu::OpenCorrespondentList(bool directOpen, bool withShortcut)
{
	PocketStationPageKind kind = POCS_PAGE_CORRESPONDENT_LIST;
	if (directOpen) {
		kind = withShortcut ? POCS_PAGE_CORRESPONDENT_SHORTCUT
				    : POCS_PAGE_CORRESPONDENT_DIRECT;
	}
	ui::Widget *prevPage = (m_pageStack.size() > 0)
		? m_pageStack[m_pageStack.size() - 1].rootWidget : NULL;
	if (PushRegisteredPage(kind) < 0)
		return -1;

	PocketStationMenuPageEntry &entry = m_pageStack[m_pageStack.size() - 1];
	PocketStationSetupCorrespondentPageChrome(g_pocketStationPlugin, entry.rootWidget,
		directOpen, withShortcut,
		new ui::EventCBListener(OnCloseMenuClickedStatic, this),
		new ui::EventCBListener(OnBackButtonClickedStatic, this));
	PopulateCorrespondentItems(entry.rootWidget);
	m_correspondentScanning = true;
	SetCorrespondentBusyVisible(true, wstring(L"Searching..."));
	PocketStationOnCorrespondentScanStarted(entry.rootWidget, entry.listWidget,
		wstring(L"Searching..."));
	PocketStationAnimateHeaderAndListPush(prevPage, entry.rootWidget, 250.0f);
	ScheduleWait(1000, OnCorrespondentScanTimerStatic, this);
	m_furlStack.Push(entry.rootWidget);
	return SCE_OK;
}

__attribute__((noinline)) SceInt32 PocketStationMenu::OpenReadManual(void)
{
	ui::Widget *prevPage = (m_pageStack.size() > 0)
		? m_pageStack[m_pageStack.size() - 1].rootWidget : NULL;
	if (PushRegisteredPage(POCS_PAGE_READ_MANUAL) < 0)
		return -1;

	PocketStationMenuPageEntry &entry = m_pageStack[m_pageStack.size() - 1];
	PocketStationSetupManualPageChrome(g_pocketStationPlugin, entry.rootWidget,
		new ui::EventCBListener(OnBackButtonClickedStatic, this));
	PocketStationConfigureManualPageWidgets(g_pocketStationPlugin, entry.rootWidget,
		&m_manualViewer);
	PocketStationUpdateCloseButtonState(entry.rootWidget, false, false, 150.0f);
	PocketStationAnimateHeaderAndListPush(prevPage, entry.rootWidget, 250.0f);
	m_furlStack.Push(entry.rootWidget);
	return SCE_OK;
}

SceInt32 PocketStationMenu::OpenBackgroundSelector(void)
{
	if (g_pocketStationPlugin == NULL || m_pageStack.size() == 0)
		return -1;

	ui::Widget *root = m_pageStack[m_pageStack.size() - 1].rootWidget;
	if (root == NULL)
		return -1;

	vector<ui::Widget *> previewBtns;
	ui::Widget *previewCheck = NULL;
	PocketStationBuildBackgroundPreviewGrid(g_pocketStationPlugin, root,
		m_param.backgroundIndex, &m_offscreenRenderer, previewBtns, &previewCheck);
	return m_bgSelector.Open(g_pocketStationPlugin, root,
		m_param.backgroundIndex, &m_offscreenRenderer);
}

void PocketStationMenu::CloseTopPage(void)
{
	if (m_pageStack.size() == 0)
		return;
	PocketStationMenuPageEntry &top = m_pageStack[m_pageStack.size() - 1];
	if (top.pageName == "psi_read_manual")
		m_manualViewer.Detach();
	if (top.pageName == "psi_correspondent_list" ||
	    top.pageName == "psi_correspondent_list_direct_open" ||
	    top.pageName == "psi_correspondent_list_direct_open_with_short_cut")
		m_correspondentScanning = false;

	if (top.footerWidget != NULL) {
		top.footerWidget->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
			OnBackButtonClickedStatic, this);
	}
	if (top.rootWidget != NULL) {
		ui::Widget *closeBtn = top.rootWidget->FindChild(IDParam("button_close_menu"), 0);
		if (closeBtn != NULL) {
			closeBtn->DeleteEventCallback(ui::ButtonBase::CB_BTN_DECIDE,
				OnCloseMenuClickedStatic, this);
		}
		AnimatePageLeave(top.rootWidget, 150.0f);
	}

	m_furlStack.Pop();
	if (g_pocketStationPlugin != NULL && !top.pageName.empty()) {
		Plugin::PageCloseParam closeParam;
		g_pocketStationPlugin->PageClose(IDParam(top.pageName.c_str()), closeParam);
	}
	m_pageStack.pop_back();
}

void PocketStationMenu::CloseAllPages(SceInt32 result)
{
	CloseGuiDialog();
	PopupListViewPopTo(0);
	m_bgSelector.Close();
	m_manualViewer.Detach();
	m_correspondentScanning = false;

	while (m_pageStack.size() > 0)
		CloseTopPage();
	CloseRootScene();
	m_isOpen = false;
	s_resultStorage[0] = m_selectedAction;
	s_resultStorage[1] = m_selectedIndex;
	if (m_closeCb != NULL) {
		PocketStationCloseCallback cb = m_closeCb;
		m_closeCb = NULL;
		cb(result);
	}
}

void PocketStationMenu::ShowScreenshotBusy(bool visible)
{
	if (m_pageStack.size() == 0)
		return;
	ui::Widget *root = m_pageStack[0].rootWidget;
	if (root == NULL)
		return;
	ui::Widget *busy = root->FindChild(IDParam("screenshot_busy_indicator"), 0);
	if (busy != NULL) {
		if (visible) {
			ShowMenuWidget(busy);
			((ui::BusyIndicator *)busy)->Start();
		} else {
			((ui::BusyIndicator *)busy)->Stop();
			HideMenuWidget(busy);
		}
	}
}

void PocketStationMenu::ShowDisconnectBusy(bool visible)
{
	if (m_pageStack.size() == 0)
		return;
	ui::Widget *root = m_pageStack[0].rootWidget;
	if (root == NULL)
		return;
	ui::Widget *busy = root->FindChild(IDParam("disconnect_busy_indicator"), 0);
	if (busy != NULL) {
		if (visible) {
			ShowMenuWidget(busy);
			((ui::BusyIndicator *)busy)->Start();
		} else {
			((ui::BusyIndicator *)busy)->Stop();
			HideMenuWidget(busy);
		}
	}
}

void PocketStationMenu::ShowErrorDialog(SceInt32 errorCode)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_ERROR;
	CommonGuiMessageDialogParam dlgParam;
	dlgParam.type = errorCode;
	dlgParam.resourcePlugin = g_pocketStationPlugin;
	dlgParam.handler = new PocketStationGuiDialogHandler(this);
	m_guiDialogId = SceCommonGuiDialog_20B141F1(&dlgParam);
}

void PocketStationMenu::ShowConfirmDialog(const wstring &message, bool yesNo)
{
	CloseGuiDialog();
	m_activeDialogKind = yesNo ? POCS_DLG_CONFIRM_YESNO : POCS_DLG_CONFIRM_OK;
	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = message;
	dlgParam.layout = yesNo ? SceCommonGuiDialog_6CD802FC : SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = new PocketStationGuiDialogHandler(this);
	m_guiDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

void PocketStationMenu::ShowFormattedDialog(SceUInt32 resHash, const wstring &argText,
	bool yesNo, PocketStationDialogKind kind)
{
	CloseGuiDialog();
	m_activeDialogKind = kind;
	wstring msgText;
	if (g_pocketStationPlugin != NULL) {
		const wchar_t *fmt = g_pocketStationPlugin->GetString(IDParam(resHash));
		if (fmt != NULL)
			msgText = PocketStationFormatPercent1(fmt, argText);
	}
	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = msgText;
	dlgParam.layout = yesNo ? SceCommonGuiDialog_6CD802FC : SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = new PocketStationGuiDialogHandler(this);
	m_guiDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

void PocketStationMenu::ShowHintListDialog(void)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_HINT_LIST;
	PocketStationUpdateDialogBackdrop(m_bgForDialogPage, true, 150.0f);
	if ((m_param.activeFlags & 0x02u) != 0) {
		m_guiDialogId = PocketStationShowDetailedHintDialog(g_pocketStationPlugin,
			new PocketStationGuiDialogHandler(this), true, true);
	} else {
		m_guiDialogId = PocketStationShowHintDialog(g_pocketStationPlugin,
			new PocketStationGuiDialogHandler(this));
	}
}

void PocketStationMenu::ShowResetConfirmDialog(const wstring &deviceLabel)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_RESET_CONFIRM;
	m_guiDialogId = PocketStationShowResetDevicePrompt(g_pocketStationPlugin,
		kResMsgResetConfirm, deviceLabel,
		new PocketStationGuiDialogHandler(this));
}

void PocketStationMenu::ShowDisconnectConfirmDialog(const wstring &peerName)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_DISCONNECT_CONFIRM;
	m_guiDialogId = PocketStationShowPeerDisconnectPrompt(g_pocketStationPlugin,
		kResMsgDisconnectConfirm, peerName,
		new PocketStationGuiDialogHandler(this));
}

void PocketStationMenu::ShowConnectConfirmDialog(const wstring &peerName)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_CONNECT_CONFIRM;
	wstring gameTitle;
	if (m_selectedIndex < m_correspondents.size())
		gameTitle = m_correspondents[m_selectedIndex].gameTitle;
	m_guiDialogId = PocketStationShowPeerConnectPrompt(g_pocketStationPlugin,
		kResMsgConnectConfirm, peerName, gameTitle,
		new PocketStationGuiDialogHandler(this));
}

void PocketStationMenu::ShowScreenshotSavedDialog(const wstring &filePath)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_SCREENSHOT_SAVED;
	m_guiDialogId = PocketStationShowScreenshotNoticeDialog(g_pocketStationPlugin,
		kResMsgScreenshotDone, filePath,
		new PocketStationGuiDialogHandler(this));
}

void PocketStationMenu::ShowDisconnectedNoticeDialog(const wstring &peerName)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_DISCONNECTED_NOTICE;
	m_guiDialogId = PocketStationShowIrTimeoutDialog(g_pocketStationPlugin,
		kResMsgDisconnectedNotice, peerName,
		new PocketStationGuiDialogHandler(this));
}

void PocketStationMenu::ShowCorrespondentErrorDialog(SceInt32 errorCode,
	const wstring &peerName)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_CORRESPONDENT_ERROR;
	if (peerName.size() == 0) {
		m_guiDialogId = PocketStationShowErrorWithPluginRes(g_pocketStationPlugin,
			errorCode, new PocketStationGuiDialogHandler(this));
	} else if (errorCode == -2) {
		m_guiDialogId = PocketStationShowPluginErrorDialog(g_pocketStationPlugin,
			errorCode, kResMsgDisconnectedNotice,
			new PocketStationGuiDialogHandler(this));
	} else {
		char codeBuf[32];
		sce_paf_snprintf(codeBuf, sizeof(codeBuf), "0x%08X", (SceUInt32)errorCode);
		wstring codeText;
		common::Utf8ToUtf16(string(codeBuf), &codeText, 8);
		wstring combined = PocketStationFormatParenthesized(peerName, codeText);
		m_guiDialogId = PocketStationShowMultilineMessageDialog(g_pocketStationPlugin,
			kResMsgDisconnectedNotice, combined, false,
			new PocketStationGuiDialogHandler(this));
	}
}

void PocketStationMenu::ShowMemoryInfoDialog(void)
{
	CloseGuiDialog();
	m_activeDialogKind = POCS_DLG_MEMORY_ERROR;
	if (m_param.backgroundIndex == 2) {
		m_guiDialogId = PocketStationShowMemoryFullDialog(g_pocketStationPlugin,
			kResMsgMemoryInfo, 15u, new PocketStationGuiDialogHandler(this));
	} else {
		m_guiDialogId = PocketStationShowIconConfirmDialog(g_pocketStationPlugin,
			kResMsgMemoryInfo, "tex_ps1symbol", false,
			new PocketStationGuiDialogHandler(this));
	}
}

void PocketStationMenu::OnNotificationPollTimerStatic(SceInt32 eventId,
	ui::Handler *handler, ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL)
		menu->CheckSystemNotifications();
}

void PocketStationMenu::OnPageSlideDoneStatic(Timer *timer, ui::AnimListener *listener,
	void *w, void *p, void *userData)
{
	(void)timer;
	(void)listener;
	(void)w;
	(void)p;
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL)
		menu->SetPageInteractionLocked(false);
}

void PocketStationMenu::SetPageInteractionLocked(bool locked)
{
	if (m_pageStack.size() == 0)
		return;
	PocketStationMenuPageEntry &top = m_pageStack[m_pageStack.size() - 1];
	top.interactionLocked = locked;
	top.animActive = locked;

	if (top.listWidget != NULL && top.listWidget->IsInherit(ui::ListView::TypeName())) {
		ui::ListView *lv = (ui::ListView *)top.listWidget;
		SceInt32 count = lv->GetCellNum(0);
		for (SceInt32 idx = 0; idx < count; ++idx) {
			ui::ListItem *item = lv->GetListItem(0, idx);
			if (item != NULL) {
				ui::Widget *btn = item->FindChild(IDParam("list_item_button"), 0);
				if (btn != NULL)
					btn->SetGestureMask(locked ? 0u : 0xFFFFFFFFu, true);
			}
		}
	}
	if (top.closeButton != NULL)
		top.closeButton->SetGestureMask(locked ? 0u : 0xFFFFFFFFu, true);
	if (top.backButton != NULL)
		top.backButton->SetGestureMask(locked ? 0u : 0xFFFFFFFFu, true);
}

void PocketStationMenu::UpdateHeaderAndFooterChrome(PocketStationMenuPageEntry *entry)
{
	if (entry == NULL || entry->rootWidget == NULL || g_pocketStationPlugin == NULL)
		return;
	const PocketStationPageDescriptor *desc = PocketStationGetPageDescriptor(entry->kind);
	if (desc == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	if (desc->headerTemplate != NULL) {
		g_pocketStationPlugin->TemplateOpen(entry->rootWidget,
			IDParam(desc->headerTemplate), tplParam);
		entry->headerWidget = entry->rootWidget->FindChild(
			IDParam("plane_top_menu_header"), 0);
	}
	if (desc->footerTemplate != NULL) {
		g_pocketStationPlugin->TemplateOpen(entry->rootWidget,
			IDParam(desc->footerTemplate), tplParam);
		entry->footerWidget = entry->rootWidget->FindChild(
			IDParam("corner_button_back"), 0);
	}

	ui::Widget *titleWidget = entry->rootWidget->FindChild(
		IDParam("text_top_menu_title"), 0);
	if (titleWidget != NULL && titleWidget->IsInherit(ui::Text::TypeName())) {
		const wchar_t *titleStr = g_pocketStationPlugin->GetString(
			IDParam(desc->titleResHash));
		if (titleStr != NULL)
			titleWidget->SetString(wstring(titleStr));
	}

	entry->closeButton = entry->rootWidget->FindChild(IDParam("button_close_menu"), 0);
	if (entry->closeButton != NULL) {
		if (desc->showCloseButton) {
			ShowMenuWidget(entry->closeButton);
			entry->closeButton->SetGestureMask(0xFFFFFFFFu, false);
			entry->closeButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnCloseMenuClickedStatic, this), false);
		} else {
			HideMenuWidget(entry->closeButton);
		}
	}

	entry->backButton = entry->rootWidget->FindChild(IDParam("corner_button_back"), 0);
	if (entry->backButton != NULL) {
		if (desc->showBackButton) {
			ShowMenuWidget(entry->backButton);
			entry->backButton->SetGestureMask(0xFFFFFFFFu, false);
			entry->backButton->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(OnBackButtonClickedStatic, this), false);
		} else {
			HideMenuWidget(entry->backButton);
		}
	}

	if (desc->hasBusyIndicator) {
		entry->busyWidget = entry->rootWidget->FindChild(
			IDParam("correspondent_list_busyindicator"), 0);
		if (entry->busyWidget != NULL &&
		    entry->busyWidget->IsInherit(ui::BusyIndicator::TypeName())) {
			((ui::BusyIndicator *)entry->busyWidget)->Start();
		}
	}
}

void PocketStationMenu::SetCorrespondentBusyVisible(bool visible,
	const wstring &statusTitle)
{
	if (m_pageStack.size() == 0)
		return;
	PocketStationMenuPageEntry &top = m_pageStack[m_pageStack.size() - 1];
	if (top.rootWidget == NULL)
		return;

	ui::Widget *busyW = top.rootWidget->FindChild(
		IDParam("correspondent_list_busyindicator"), 0);
	if (busyW != NULL && busyW->IsInherit(ui::BusyIndicator::TypeName())) {
		ui::BusyIndicator *ind = (ui::BusyIndicator *)busyW;
		if (visible) {
			ShowMenuWidget(ind);
			ind->Start();
		} else {
			ind->Stop();
			HideMenuWidget(ind);
		}
	}

	ui::Widget *statusW = top.rootWidget->FindChild(
		IDParam("text_list_view_correspondent_list_title"), 0);
	if (statusW != NULL && statusW->IsInherit(ui::Text::TypeName()) &&
	    statusTitle.size() != 0) {
		statusW->SetString(statusTitle);
	}
}

SceInt32 PocketStationMenu::PushRegisteredPage(PocketStationPageKind kind)
{
	const PocketStationPageDescriptor *desc = PocketStationGetPageDescriptor(kind);
	if (desc == NULL || g_pocketStationPlugin == NULL)
		return -1;

	ui::Widget *page = OpenPageTemplate(desc->pageId, desc->bodyTemplate);
	if (page == NULL)
		return -1;

	if (m_rootScene != NULL) {
		math::v4 rootSize = *m_rootScene->GetSize(0);
		page->SetSize(rootSize);
	}

	PocketStationMenuPageEntry entry;
	entry.kind = kind;
	entry.rootWidget = page;
	entry.pageName = desc->pageId;
	entry.headerWidget = NULL;
	entry.footerWidget = NULL;
	entry.listWidget = page->FindChild(IDParam("list_view_top_menu"), 0);
	entry.busyWidget = NULL;
	entry.closeButton = NULL;
	entry.backButton = NULL;
	entry.interactionLocked = true;
	entry.animActive = true;

	UpdateHeaderAndFooterChrome(&entry);

	if (m_pageStack.size() > 0) {
		PocketStationMenuPageEntry &prev = m_pageStack[m_pageStack.size() - 1];
		if (prev.rootWidget != NULL) {
			Timer *slideOut = new Timer(250.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
			prev.rootWidget->SetPos(math::v4(-400.0f, 0.0f, 0.0f, 0.0f), slideOut);
			Timer *fadeOut = new Timer(250.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
			prev.rootWidget->SetMetaAlpha(0.0f, fadeOut);
		}
	}

	page->SetPos(math::v4(400.0f, 0.0f, 0.0f, 0.0f));
	page->SetMetaAlpha(0.0f);
	ShowMenuWidget(page);
	Timer *slideIn = new Timer(250.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	page->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), slideIn, 0x10004, 1, 0.0f,
		OnPageSlideDoneStatic, this);
	Timer *fadeIn = new Timer(250.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
	page->SetMetaAlpha(1.0f, fadeIn);

	m_pageStack.push_back(entry);
	return SCE_OK;
}

void PocketStationMenu::PopCurrentPageAnimated(void)
{
	if (m_pageStack.size() <= 1) {
		CloseTopPage();
		return;
	}
	PocketStationMenuPageEntry current = m_pageStack[m_pageStack.size() - 1];
	m_pageStack.pop_back();

	if (current.kind == POCS_PAGE_READ_MANUAL)
		m_manualViewer.Detach();

	if (current.rootWidget != NULL) {
		Timer *slideOut = new Timer(250.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		current.rootWidget->SetPos(math::v4(400.0f, 0.0f, 0.0f, 0.0f), slideOut);
		AnimatePageLeave(current.rootWidget, 250.0f);
	}
	if (g_pocketStationPlugin != NULL && current.pageName.size() != 0) {
		Plugin::PageCloseParam closeParam;
		g_pocketStationPlugin->PageClose(IDParam(current.pageName.c_str()), closeParam);
	}

	PocketStationMenuPageEntry &restored = m_pageStack[m_pageStack.size() - 1];
	PocketStationAnimateHeaderAndListPop(current.rootWidget, restored.rootWidget,
		restored.pageName.c_str(), 250.0f);
	PocketStationUpdateCornerBackAndItems(restored.rootWidget, restored.listWidget,
		m_pageStack.size() > 1, false);
	PocketStationRestorePageFocus(g_pocketStationPlugin, &restored, m_pageStack.size() > 1);
	if (restored.rootWidget != NULL) {
		ShowMenuWidget(restored.rootWidget);
		Timer *slideBack = new Timer(250.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		restored.rootWidget->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), slideBack,
			0x10004, 1, 0.0f, OnPageSlideDoneStatic, this);
		Timer *fadeBack = new Timer(250.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		restored.rootWidget->SetMetaAlpha(1.0f, fadeBack);
	}
}

void PocketStationMenu::UpdateTopMenuListItemStates(void)
{
	if (m_pageStack.size() == 0)
		return;
	PocketStationMenuPageEntry &top = m_pageStack[m_pageStack.size() - 1];
	if (top.listWidget == NULL || !top.listWidget->IsInherit(ui::ListView::TypeName()))
		return;
	ui::ListView *lv = (ui::ListView *)top.listWidget;
	SceInt32 cellCount = lv->GetCellNum(0);
	for (SceInt32 idx = 0; idx < cellCount && (size_t)idx < m_topMenuItems.size(); ++idx) {
		ui::ListItem *item = lv->GetListItem(0, idx);
		if (item != NULL) {
			PocketStationUpdateMultiLineText(item, m_topMenuItems[idx]);
			PocketStationUpdateListItemVisuals(item, m_topMenuItems[idx],
				m_topMenuItems[idx].enabled);
		}
	}
}

void PocketStationMenu::OnScreenshotSavedEvent(void)
{
	ShowScreenshotBusy(false);
	SetPageInteractionLocked(false);
	ShowScreenshotSavedDialog(wstring(L"ux0:picture/SCREENSHOT"));
}

void PocketStationMenu::OnDisconnectedEvent(void)
{
	ShowDisconnectBusy(false);
	BuildTopMenuItemSpecs();
	PocketStationFinishCorrespondentSession(g_pocketStationPlugin, m_pageStack,
		m_correspondents, m_topMenuItems);
	UpdateTopMenuListItemStates();
	ShowDisconnectedNoticeDialog(wstring(L"PocketStation"));
}

void PocketStationMenu::OnPadInput(SceUInt32 pressedButtons, SceUInt32 heldButtons,
	float lx, float ly)
{
	if (!m_isOpen)
		return;
	if (m_pageStack.size() > 0) {
		PocketStationMenuPageEntry &top = m_pageStack[m_pageStack.size() - 1];
		if (top.kind == POCS_PAGE_READ_MANUAL) {
			m_manualViewer.HandlePadScroll(heldButtons, lx, ly);
			if ((pressedButtons & 0x0800u) != 0)
				PocketStationApplyManualZoomStep(top.rootWidget, &m_manualViewer, 1);
			else if ((pressedButtons & 0x0400u) != 0)
				PocketStationApplyManualZoomStep(top.rootWidget, &m_manualViewer, -1);
		}
	}
	/* Circle/Cancel button pops sub-pages or dismisses popup list */
	if ((pressedButtons & 0x2000u) != 0) {
		if (m_activePopupGroup >= 0) {
			PopupListViewPopTo(0);
			m_activePopupGroup = -1;
		} else if (m_pageStack.size() > 1) {
			PopCurrentPageAnimated();
		} else {
			CloseAllPages(SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
		}
	}
}

void PocketStationMenu::ShowBusyGuiDialog(PocketStationDialogKind kind, SceUInt32 msgHash)
{
	CloseGuiDialog();
	m_activeDialogKind = kind;
	CommonGuiLayoutDialogParam dlgParam;
	if (g_pocketStationPlugin != NULL) {
		const wchar_t *msg = g_pocketStationPlugin->GetString(IDParam(msgHash));
		if (msg != NULL)
			dlgParam.text = msg;
	}
	dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
	dlgParam.openHandler = new PocketStationGuiDialogOpenHandler(this);
	dlgParam.handler = new PocketStationGuiDialogHandler(this);
	m_guiDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

void PocketStationMenu::HandleGuiDialogOpened(SceInt32 dialogId)
{
	if (m_activeDialogKind == POCS_DLG_SCREENSHOT_BUSY ||
	    m_activeDialogKind == POCS_DLG_DISCONNECT_BUSY) {
		PocketStationDecorateBusyDialog(dialogId, m_activeDialogKind,
			g_pocketStationPlugin);
	}
}

static void OnScreenshotSavedNotice(void *userData)
{
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL)
		PocketStationDispatchMenuEvent(menu, POCS_EVT_SCREENSHOT_SAVED, 0, NULL);
}

static void OnDisconnectedNotice(void *userData)
{
	PocketStationMenu *menu = (PocketStationMenu *)userData;
	if (menu != NULL)
		PocketStationDispatchMenuEvent(menu, POCS_EVT_DISCONNECTED, 0, NULL);
}

void PocketStationMenu::CheckSystemNotifications(void)
{
	if (m_screenshotSavedNotice) {
		thread::CallQueue::main_thread_callqueue.Enqueue(
			"ScePocsHaveJustSavedScreenshotFromCompatSelf",
			OnScreenshotSavedNotice, this);
		m_screenshotSavedNotice = false;
	}
	if (m_disconnectedNotice) {
		thread::CallQueue::main_thread_callqueue.Enqueue(
			"ScePocsForNoticeDisconnected",
			OnDisconnectedNotice, this);
		m_disconnectedNotice = false;
	}
}

void PocketStationMenu::HandleGuiDialogButton(SceInt32 dialogValue, SceInt32 button)
{
	(void)dialogValue;
	PocketStationDialogKind kind = m_activeDialogKind;
	m_guiDialogId = -1;
	m_activeDialogKind = POCS_DLG_NONE;

	if (button == 1) {
		if (kind == POCS_DLG_DISCONNECT_CONFIRM) {
			ShowBusyGuiDialog(POCS_DLG_DISCONNECT_BUSY, kResMsgDisconnectBusy);
			ShowDisconnectBusy(true);
			m_disconnectedNotice = true;
		} else if (kind == POCS_DLG_RESET_CONFIRM) {
			m_selectedAction = POCS_ACTION_RESET_DEVICE;
			CloseAllPages(SCE_COMMON_DIALOG_RESULT_OK);
		} else if (kind == POCS_DLG_CONNECT_CONFIRM) {
			CloseAllPages(SCE_COMMON_DIALOG_RESULT_OK);
		}
	}
}

void PocketStationMenu::ScheduleWait(SceUInt32 waitMs, PocketStationWaitCallback cb,
	void *userData)
{
	if (job::JobQueue::default_queue == NULL)
		return;
	common::SharedPtr<job::JobItem> job(new WaitJob(waitMs, cb, userData));
	job::JobQueue::default_queue->Enqueue(job);
}

SceInt32 PocketStationMenu::Initialize(void)
{
	if (s_menuInstance == NULL)
		s_menuInstance = new PocketStationMenu();
	return SCE_OK;
}

SceInt32 PocketStationMenu::Stop(void)
{
	if (s_menuInstance != NULL) {
		PopupListViewPopTo(0);
		if (s_menuInstance->m_pageStack.size() > 0) {
			PocketStationSuspendActivePage(
				s_menuInstance->m_pageStack[
					s_menuInstance->m_pageStack.size() - 1].rootWidget,
				true);
		}
	}
	return SCE_OK;
}

SceInt32 PocketStationMenu::Finalize(void)
{
	if (s_menuInstance != NULL) {
		delete s_menuInstance;
		s_menuInstance = NULL;
	}
	return SCE_OK;
}

SceInt32 PocketStationMenu::Open(const PocketStationDialogParam *param,
	PocketStationCloseCallback closeCb)
{
	if (s_menuInstance == NULL)
		Initialize();
	if (s_menuInstance == NULL)
		return -1;
	return s_menuInstance->OpenTopMenu(param, closeCb);
}

SceInt32 PocketStationMenu::Close(bool isAborted)
{
	if (s_menuInstance != NULL)
		s_menuInstance->CloseAllPages(isAborted ? SCE_COMMON_DIALOG_RESULT_ABORTED
							: SCE_COMMON_DIALOG_RESULT_OK);
	return SCE_OK;
}

SceInt32 PocketStationMenu::Resume(void)
{
	if (s_menuInstance != NULL) {
		PocketStationApplyLocaleResources(g_pocketStationPlugin,
			s_menuInstance->m_pageStack, s_menuInstance->m_topMenuItems);
		if (s_menuInstance->m_pageStack.size() > 0) {
			PocketStationSuspendActivePage(
				s_menuInstance->m_pageStack[
					s_menuInstance->m_pageStack.size() - 1].rootWidget,
				false);
		}
		s_menuInstance->CheckSystemNotifications();
	}
	return SCE_OK;
}

SceInt32 PocketStationMenu::CopyResultData(void *outBuffer)
{
	if (outBuffer != NULL)
		sceClibMemcpy_safe(outBuffer, s_resultStorage, sizeof(s_resultStorage));
	return SCE_OK;
}
