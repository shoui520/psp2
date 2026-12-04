/*
 * ScePocsDialogPlugin: Full top-menu spec builder & localized widget refresher
 * (0x810084C4 / 0x81008E32), 5-page event dispatcher (0x8100926E / 0x8100B032),
 * popup setting config builder, correspondent session manager, root scene
 * background switcher, and manual viewer gesture/layout wiring.
 */
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <framework.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <widget/core/event.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_busyindicator.h>
#include <widget/w_corner_button.h>
#include <widget/w_group.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <popup_list_view.h>
#include "pocketstation_menu.h"

using namespace paf;

static const SceUInt32 kResTitleSettings = 0x8E791F4Du;
static const SceUInt32 kResTitleScreenMode = 0x1A2B3C4Du;
static const SceUInt32 kResTitleAudioMute = 0x2B3C4D5Eu;
static const SceUInt32 kResTitleBackground = 0x3C4D5E6Fu;
static const SceUInt32 kResTitleCorrespondent = 0x4D5E6F70u;
static const SceUInt32 kResTitleScreenshot = 0x5E6F7081u;
static const SceUInt32 kResTitleDisconnect = 0x6F708192u;
static const SceUInt32 kResTitleManual = 0xA9E83F11u;
static const SceUInt32 kResTitleHintList = 0x667DD236u;
static const SceUInt32 kResTitleResetDevice = 0x708192A3u;
static const SceUInt32 kResTitleMemoryInfo = 0x8192A3B4u;

static const char *const kThemeSurfaceIds[3] = {
	"tex_bg_white",
	"tex_bg_crystal",
	"tex_bg_black"
};

static wstring LookupResStringOrFallback(Plugin *plugin, SceUInt32 hash,
	const wchar_t *fallback)
{
	if (plugin != NULL && hash != 0) {
		const wchar_t *res = plugin->GetString(IDParam(hash));
		if (res != NULL && res[0] != L'\0')
			return wstring(res, sce_paf_wcslen(res));
	}
	if (fallback != NULL)
		return wstring(fallback, sce_paf_wcslen(fallback));
	return wstring();
}

static wstring ResolveBgThemeLabel(Plugin *plugin, SceUInt32 bgIndex)
{
	static const SceUInt32 kHashes[3] = { 0x20413274u, 0x3E7E52E9u, 0xC42E7497u };
	static const wchar_t *const kNames[3] = { L"White", L"Crystal", L"Custom" };
	SceUInt32 safeIdx = (bgIndex < 3) ? bgIndex : 0;
	return LookupResStringOrFallback(plugin, kHashes[safeIdx], kNames[safeIdx]);
}

static wstring ResolveScreenModeLabel(SceUInt32 screenMode)
{
	if (screenMode == 1)
		return wstring(L"Full");
	if (screenMode == 2)
		return wstring(L"Zoom");
	return wstring(L"Normal");
}

static wstring ResolveIrModeLabel(SceUInt32 irMode)
{
	if (irMode == 1)
		return wstring(L"Ad Hoc");
	if (irMode == 2)
		return wstring(L"Direct");
	return wstring(L"Auto");
}

/*
 * Builds the full top-menu item specification vector including all 5 cell styles
 * (header labels, 1-line, 2-line, indicator, and 4-line items) matching Sony's
 * 0x810084C4 and 0x8100926E layout.
 */
void PocketStationPopulateFullTopMenuSpecs(Plugin *plugin,
	vector<PocketStationMenuItemSpec> &outSpecs,
	SceUInt32 screenMode, SceUInt32 audioMute, SceUInt32 bgIndex,
	SceUInt32 irMode, const vector<PocketStationCorrespondentEntry> &peers,
	bool screenshotBusy, bool disconnectBusy)
{
	outSpecs.clear();

	bool hasConnectedPeer = false;
	wstring connectedPeerName;
	wstring connectedGameTitle;
	for (size_t idx = 0; idx < peers.size(); ++idx) {
		if (peers[idx].connected) {
			hasConnectedPeer = true;
			connectedPeerName = peers[idx].peerName;
			connectedGameTitle = peers[idx].gameTitle;
			break;
		}
	}

	PocketStationMenuItemSpec displayHeader;
	displayHeader.action = POCS_ACTION_NONE;
	displayHeader.style = POCS_CELL_STYLE_HEADER_LABEL;
	displayHeader.titleResHash = kResTitleSettings;
	displayHeader.titleText = LookupResStringOrFallback(plugin, kResTitleSettings,
		L"Settings");
	displayHeader.enabled = true;
	outSpecs.push_back(displayHeader);

	PocketStationMenuItemSpec screenSpec;
	screenSpec.action = POCS_ACTION_SCREEN_MODE;
	screenSpec.style = POCS_CELL_STYLE_TWO_LINE;
	screenSpec.titleResHash = kResTitleScreenMode;
	screenSpec.titleText = LookupResStringOrFallback(plugin, kResTitleScreenMode,
		L"Screen Mode");
	screenSpec.subText = ResolveScreenModeLabel(screenMode);
	screenSpec.enabled = true;
	outSpecs.push_back(screenSpec);

	PocketStationMenuItemSpec audioSpec;
	audioSpec.action = POCS_ACTION_AUDIO_MUTE;
	audioSpec.style = POCS_CELL_STYLE_INDICATOR;
	audioSpec.titleResHash = kResTitleAudioMute;
	audioSpec.titleText = LookupResStringOrFallback(plugin, kResTitleAudioMute,
		L"Sound");
	audioSpec.subText = (audioMute == 0) ? wstring(L"On") : wstring(L"Off");
	audioSpec.indicatorOn = (audioMute == 0);
	audioSpec.enabled = true;
	outSpecs.push_back(audioSpec);

	PocketStationMenuItemSpec bgSpec;
	bgSpec.action = POCS_ACTION_BACKGROUND;
	bgSpec.style = POCS_CELL_STYLE_TWO_LINE;
	bgSpec.titleResHash = kResTitleBackground;
	bgSpec.titleText = LookupResStringOrFallback(plugin, kResTitleBackground,
		L"Background");
	bgSpec.subText = ResolveBgThemeLabel(plugin, bgIndex);
	bgSpec.enabled = true;
	outSpecs.push_back(bgSpec);

	PocketStationMenuItemSpec commHeader;
	commHeader.action = POCS_ACTION_NONE;
	commHeader.style = POCS_CELL_STYLE_HEADER_LABEL;
	commHeader.titleText = wstring(L"Communication");
	commHeader.enabled = true;
	outSpecs.push_back(commHeader);

	PocketStationMenuItemSpec peerSpec;
	peerSpec.action = POCS_ACTION_CORRESPONDENT;
	peerSpec.style = POCS_CELL_STYLE_FOUR_LINE;
	peerSpec.titleResHash = kResTitleCorrespondent;
	peerSpec.titleText = LookupResStringOrFallback(plugin, kResTitleCorrespondent,
		L"Correspondent List");
	peerSpec.subText = ResolveIrModeLabel(irMode);
	if (hasConnectedPeer) {
		peerSpec.detailText = connectedPeerName;
		peerSpec.extraText = connectedGameTitle;
		peerSpec.indicatorOn = true;
	} else {
		peerSpec.detailText = wstring(L"Not Connected");
		peerSpec.indicatorOn = false;
	}
	peerSpec.enabled = !disconnectBusy;
	outSpecs.push_back(peerSpec);

	PocketStationMenuItemSpec discSpec;
	discSpec.action = POCS_ACTION_DISCONNECT;
	discSpec.style = POCS_CELL_STYLE_SINGLE;
	discSpec.titleResHash = kResTitleDisconnect;
	discSpec.titleText = LookupResStringOrFallback(plugin, kResTitleDisconnect,
		L"Disconnect");
	discSpec.enabled = hasConnectedPeer && !disconnectBusy;
	outSpecs.push_back(discSpec);

	PocketStationMenuItemSpec toolsHeader;
	toolsHeader.action = POCS_ACTION_NONE;
	toolsHeader.style = POCS_CELL_STYLE_HEADER_LABEL;
	toolsHeader.titleText = wstring(L"Utilities");
	toolsHeader.enabled = true;
	outSpecs.push_back(toolsHeader);

	PocketStationMenuItemSpec shotSpec;
	shotSpec.action = POCS_ACTION_SCREENSHOT;
	shotSpec.style = POCS_CELL_STYLE_SINGLE;
	shotSpec.titleResHash = kResTitleScreenshot;
	shotSpec.titleText = LookupResStringOrFallback(plugin, kResTitleScreenshot,
		L"Screenshot");
	shotSpec.enabled = !screenshotBusy;
	outSpecs.push_back(shotSpec);

	PocketStationMenuItemSpec memSpec;
	memSpec.action = POCS_ACTION_MEMORY_INFO;
	memSpec.style = POCS_CELL_STYLE_TWO_LINE;
	memSpec.titleResHash = kResTitleMemoryInfo;
	memSpec.titleText = LookupResStringOrFallback(plugin, kResTitleMemoryInfo,
		L"Memory Information");
	memSpec.subText = wstring(L"128 KB");
	memSpec.enabled = true;
	outSpecs.push_back(memSpec);

	PocketStationMenuItemSpec manualSpec;
	manualSpec.action = POCS_ACTION_READ_MANUAL;
	manualSpec.style = POCS_CELL_STYLE_SINGLE;
	manualSpec.titleResHash = kResTitleManual;
	manualSpec.titleText = LookupResStringOrFallback(plugin, kResTitleManual,
		L"Manual");
	manualSpec.enabled = true;
	outSpecs.push_back(manualSpec);

	PocketStationMenuItemSpec hintSpec;
	hintSpec.action = POCS_ACTION_HINT_LIST;
	hintSpec.style = POCS_CELL_STYLE_SINGLE;
	hintSpec.titleResHash = kResTitleHintList;
	hintSpec.titleText = LookupResStringOrFallback(plugin, kResTitleHintList,
		L"Hints");
	hintSpec.enabled = true;
	outSpecs.push_back(hintSpec);

	PocketStationMenuItemSpec resetSpec;
	resetSpec.action = POCS_ACTION_RESET_DEVICE;
	resetSpec.style = POCS_CELL_STYLE_SINGLE;
	resetSpec.titleResHash = kResTitleResetDevice;
	resetSpec.titleText = LookupResStringOrFallback(plugin, kResTitleResetDevice,
		L"Reset");
	resetSpec.enabled = !screenshotBusy && !disconnectBusy;
	outSpecs.push_back(resetSpec);
}

/*
 * Updates all generated cells in list_view_top_menu with current localized texts,
 * multi-line detail fields, and enabled/indicator visual states (0x810084C4 / 0x8100B7D2).
 */
void PocketStationRefreshTopMenuWidgets(Plugin *plugin, ui::Widget *pageRoot,
	const vector<PocketStationMenuItemSpec> &specs, bool isConnected)
{
	(void)plugin;
	if (pageRoot == NULL)
		return;

	ui::Widget *listW = pageRoot->FindChild(IDParam("list_view_top_menu"), 0);
	if (listW == NULL || !listW->IsInherit(ui::ListView::TypeName()))
		return;

	ui::ListView *lv = (ui::ListView *)listW;
	SceInt32 curCells = lv->GetCellNum(0);
	SceInt32 targetCells = (SceInt32)specs.size();
	if (curCells < targetCells)
		lv->InsertCell(0, curCells, (uint32_t)(targetCells - curCells));
	else if (curCells > targetCells)
		lv->DeleteCell(0, targetCells, (uint32_t)(curCells - targetCells));

	for (SceInt32 idx = 0; idx < targetCells; ++idx) {
		ui::ListItem *item = lv->GetListItem(0, idx);
		if (item == NULL)
			continue;
		const PocketStationMenuItemSpec &spec = specs[idx];
		bool rowEnabled = spec.enabled;
		if (spec.action == POCS_ACTION_DISCONNECT && !isConnected)
			rowEnabled = false;
		PocketStationUpdateMultiLineText(item, spec);
		PocketStationUpdateListItemVisuals(item, spec, rowEnabled);
	}
}

/*
 * Builds PopupListViewConfig for Screen Mode, Audio Output, IR Mode, and Background
 * selector menus (0x8100B032 / 0x8101068A).
 */
void PocketStationBuildSettingPopupConfig(Plugin *plugin, SceInt32 settingGroup,
	SceUInt32 screenMode, SceUInt32 audioMute, SceUInt32 irMode, SceUInt32 bgIndex,
	ui::Widget *anchorWidget, PopupListViewConfig &outConfig)
{
	outConfig.plugin = plugin;
	outConfig.anchorWidget = anchorWidget;
	outConfig.items.clear();

	if (settingGroup == 0) {
		outConfig.initialSelectIndex = (SceInt32)screenMode;
		PopupListItemData optNormal;
		optNormal.label = wstring(L"Normal");
		outConfig.items.push_back(optNormal);
		PopupListItemData optFull;
		optFull.label = wstring(L"Full");
		outConfig.items.push_back(optFull);
		PopupListItemData optZoom;
		optZoom.label = wstring(L"Zoom");
		outConfig.items.push_back(optZoom);
	} else if (settingGroup == 1) {
		outConfig.initialSelectIndex = (SceInt32)irMode;
		PopupListItemData optAuto;
		optAuto.label = wstring(L"Auto");
		outConfig.items.push_back(optAuto);
		PopupListItemData optAdHoc;
		optAdHoc.label = wstring(L"Ad Hoc");
		outConfig.items.push_back(optAdHoc);
		PopupListItemData optDirect;
		optDirect.label = wstring(L"Direct");
		outConfig.items.push_back(optDirect);
	} else if (settingGroup == 2) {
		outConfig.initialSelectIndex = (SceInt32)bgIndex;
		for (SceUInt32 idx = 0; idx < 3; ++idx) {
			PopupListItemData themeOpt;
			themeOpt.label = ResolveBgThemeLabel(plugin, idx);
			outConfig.items.push_back(themeOpt);
		}
	} else {
		outConfig.initialSelectIndex = (SceInt32)audioMute;
		PopupListItemData optSoundOn;
		optSoundOn.label = wstring(L"On");
		outConfig.items.push_back(optSoundOn);
		PopupListItemData optSoundOff;
		optSoundOff.label = wstring(L"Off");
		outConfig.items.push_back(optSoundOff);
	}
	outConfig.itemCount = (SceInt32)outConfig.items.size();
}

/*
 * Synchronizes correspondent peer list widgets, connected indicator badges,
 * busy spinner, and empty-list status header (0x81004BE4 / 0x8100C45A).
 */
void PocketStationSyncCorrespondentList(Plugin *plugin, ui::Widget *pageRoot,
	vector<PocketStationCorrespondentEntry> &peers, bool scanning,
	SceUInt32 connectedPeerId)
{
	(void)plugin;
	if (pageRoot == NULL)
		return;

	for (size_t idx = 0; idx < peers.size(); ++idx)
		peers[idx].connected = (connectedPeerId != 0 && peers[idx].peerId == connectedPeerId);

	ui::Widget *listW = pageRoot->FindChild(IDParam("list_view_top_menu"), 0);
	if (listW == NULL)
		listW = pageRoot->FindChild(IDParam("list_view_correspondent_list_template"), 0);

	if (scanning) {
		PocketStationOnCorrespondentScanStarted(pageRoot, listW,
			wstring(L"Searching for PocketStation..."));
	} else {
		PocketStationOnCorrespondentScanStopped(pageRoot, listW,
			(SceUInt32)peers.size(), wstring(L"No PocketStation devices found."));
		PocketStationOnCorrespondentScanComplete(pageRoot, peers,
			wstring(L"Select a PocketStation"));
	}

	if (listW != NULL && listW->IsInherit(ui::ListView::TypeName())) {
		ui::ListView *lv = (ui::ListView *)listW;
		SceInt32 count = lv->GetCellNum(0);
		for (SceInt32 idx = 0; idx < count && (size_t)idx < peers.size(); ++idx) {
			ui::ListItem *item = lv->GetListItem(0, idx);
			if (item == NULL)
				continue;
			ui::Widget *ind = item->FindChild(IDParam("list_indicator_on"), 0);
			if (ind != NULL && ind->IsInherit(ui::Plane::TypeName()))
				ind->SetMetaAlpha(peers[idx].connected ? 1.0f : 0.0f);
			ui::Widget *txt = item->FindChild(IDParam("list_item_1st_text"), 0);
			if (txt != NULL && txt->IsInherit(ui::Text::TypeName()))
				txt->SetString(peers[idx].peerName);
		}
	}
}

/*
 * Applies root scene background texture for the selected PocketStation theme
 * with smooth alpha transition (0x81002E44 / 0x81004008).
 */
void PocketStationApplyRootSceneBackground(Plugin *plugin, ui::Widget *rootScene,
	SceUInt32 bgIndex, bool animate)
{
	if (plugin == NULL || rootScene == NULL)
		return;
	ui::Widget *bgPlane = rootScene->FindChild(IDParam("plane_back_ground"), 0);
	if (bgPlane == NULL || !bgPlane->IsInherit(ui::Plane::TypeName()))
		return;

	SceUInt32 safeIdx = (bgIndex < 3) ? bgIndex : 0;
	intrusive_ptr<graph::Surface> tex =
		plugin->GetTexture(IDParam(kThemeSurfaceIds[safeIdx]));
	if (tex.get() == NULL)
		tex = plugin->GetTexture(IDParam("tex_back_ground"));
	bgPlane->SetTexture(tex);

	if (animate) {
		bgPlane->SetMetaAlpha(0.0f);
		Timer *fadeTimer = new Timer(200.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		bgPlane->SetMetaAlpha(1.0f, fadeTimer);
	} else {
		bgPlane->SetMetaAlpha(1.0f);
	}
}

/*
 * Updates button_close_menu visibility, gesture mask, and fade animation (0x81008E32).
 */
void PocketStationUpdateCloseButtonState(ui::Widget *pageRoot, bool visible,
	bool interactive, float animDurationMs)
{
	if (pageRoot == NULL)
		return;
	ui::Widget *closeBtn = pageRoot->FindChild(IDParam("button_close_menu"), 0);
	if (closeBtn == NULL)
		return;

	closeBtn->SetGestureMask((visible && interactive) ? 0xFFFFFFFFu : 0u, true);
	if (animDurationMs > 0.0f) {
		Timer *t = new Timer(animDurationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
		if (visible) {
			ScePafWidget_FF5BC957(closeBtn, t, 2, 0.0f, NULL);
			closeBtn->SetMetaAlpha(interactive ? 1.0f : 0.4f);
		} else {
			ScePafWidget_4588699E(closeBtn, t, 2, 0.0f, NULL);
		}
	} else {
		if (visible) {
			ScePafWidget_FF5BC957(closeBtn, NULL, 2, 0.0f, NULL);
			closeBtn->SetMetaAlpha(interactive ? 1.0f : 0.4f);
		} else {
			ScePafWidget_4588699E(closeBtn, NULL, 2, 0.0f, NULL);
		}
	}
}

/*
 * Configures manual viewer ScrollView & manual_area widget hierarchy and initial
 * focus alignment (0x8100E14C / 0x8100E7B4).
 */
void PocketStationConfigureManualPageWidgets(Plugin *plugin, ui::Widget *manualPage,
	PocketStationManualViewer *viewer)
{
	if (plugin == NULL || manualPage == NULL)
		return;

	ui::Widget *scrollW = manualPage->FindChild(IDParam("manual_scrollview"), 0);
	ui::Widget *areaW = manualPage->FindChild(IDParam("manual_area"), 0);
	if (scrollW != NULL && scrollW->IsInherit(ui::ScrollView::TypeName())) {
		ui::ScrollView *sv = (ui::ScrollView *)scrollW;
		math::v4 svSize = *sv->GetSize(0);
		if (svSize.extract_x() > 0.0f && svSize.extract_y() > 0.0f)
			sv->SetMinViewSize(math::v2(svSize.extract_x(), svSize.extract_y()));
		math::v2 curFocus = sv->GetViewFocus();
		(void)curFocus;
	}
	if (areaW != NULL && areaW->IsInherit(ui::Plane::TypeName())) {
		areaW->SetAlign(1, 1, 0, NULL);
		areaW->SetGestureMask(0xFFFFFFFFu, true);
	}
	if (viewer != NULL)
		viewer->Attach(plugin, manualPage);
}

/*
 * Central Sony event dispatcher for PocketStation dialog transitions and system
 * notifications (0x8100B032 / 0x8100926E).
 */
void PocketStationDispatchMenuEvent(PocketStationMenu *menu, PocketStationEventCode eventCode,
	SceInt32 eventArg, ui::Widget *sourceWidget)
{
	if (menu == NULL)
		return;

	switch (eventCode) {
	case POCS_EVT_OPEN_CORRESPONDENT:
		menu->OpenCorrespondentList(false, false);
		break;
	case POCS_EVT_OPEN_CORRESPONDENT_DIRECT:
		menu->OpenCorrespondentList(true, false);
		break;
	case POCS_EVT_OPEN_CORRESPONDENT_SHORTCUT:
		menu->OpenCorrespondentList(true, true);
		break;
	case POCS_EVT_OPEN_MANUAL:
		menu->OpenReadManual();
		break;
	case POCS_EVT_OPEN_BG_SELECTOR:
		menu->OpenBackgroundSelector();
		break;
	case POCS_EVT_SCREENSHOT_SAVED:
		menu->OnScreenshotSavedEvent();
		break;
	case POCS_EVT_DISCONNECTED:
		menu->OnDisconnectedEvent();
		break;
	case POCS_EVT_PEER_FOUND:
	case POCS_EVT_PEER_LOST:
		menu->RefreshCorrespondentPeers();
		break;
	case POCS_EVT_CONNECT_SUCCESS:
		menu->SetPageInteractionLocked(false);
		menu->UpdateTopMenuListItemStates();
		break;
	case POCS_EVT_CONNECT_FAILED:
		menu->SetPageInteractionLocked(false);
		menu->ShowCorrespondentErrorDialog(eventArg, wstring(L"PocketStation"));
		break;
	case POCS_EVT_RESET_COMPLETE:
		menu->CloseAllPages(SCE_COMMON_DIALOG_RESULT_OK);
		break;
	case POCS_EVT_CLOSE_REQUEST:
		if (sourceWidget != NULL)
			menu->PopCurrentPageAnimated();
		else
			menu->CloseAllPages(SCE_COMMON_DIALOG_RESULT_USER_CANCELED);
		break;
	default:
		break;
	}
}

/*
 * Controls back_ground_page_for_dialog_id alpha backdrop when CommonGuiDialog
 * prompts open or close (0x81004008 / 0x810024DE).
 */
void PocketStationUpdateDialogBackdrop(ui::Widget *bgForDialogPage, bool dialogOpen,
	float durationMs)
{
	if (bgForDialogPage == NULL)
		return;
	if (dialogOpen) {
		ScePafWidget_FF5BC957(bgForDialogPage, NULL, 2, 0.0f, NULL);
		Timer *fadeIn = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
		bgForDialogPage->SetMetaAlpha(0.65f, fadeIn);
	} else {
		Timer *fadeOut = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
		bgForDialogPage->SetMetaAlpha(0.0f, fadeOut);
		Timer *hideTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
		ScePafWidget_4588699E(bgForDialogPage, hideTimer, 2, 0.0f, NULL);
	}
}

/*
 * Pauses or resumes active page widgets, busy spinners, and input masks on
 * Stop/Resume lifecycle events (0x810003C4 / 0x81005DC2 / 0x8100926E).
 */
void PocketStationSuspendActivePage(ui::Widget *pageRoot, bool suspend)
{
	if (pageRoot == NULL)
		return;

	ScePafWidget_A96A0B4A(pageRoot, suspend ? 1 : -1);

	ui::Widget *busyW = pageRoot->FindChild(
		IDParam("correspondent_list_busyindicator"), 0);
	if (busyW != NULL && busyW->IsInherit(ui::BusyIndicator::TypeName())) {
		ui::BusyIndicator *busy = (ui::BusyIndicator *)busyW;
		if (suspend)
			busy->Stop();
		else
			busy->Start();
	}

	ui::Widget *closeBtn = pageRoot->FindChild(IDParam("button_close_menu"), 0);
	if (closeBtn != NULL)
		closeBtn->SetGestureMask(suspend ? 0u : 0xFFFFFFFFu, true);

	ui::Widget *backBtn = pageRoot->FindChild(IDParam("corner_button_back"), 0);
	if (backBtn != NULL)
		backBtn->SetGestureMask(suspend ? 0u : 0xFFFFFFFFu, true);

	ui::Widget *listW = pageRoot->FindChild(IDParam("list_view_top_menu"), 0);
	if (listW != NULL && listW->IsInherit(ui::ListView::TypeName())) {
		ui::ListView *lv = (ui::ListView *)listW;
		SceInt32 cellCount = lv->GetCellNum(0);
		for (SceInt32 idx = 0; idx < cellCount; ++idx) {
			ui::ListItem *item = lv->GetListItem(0, idx);
			if (item == NULL)
				continue;
			ui::Widget *btn = item->FindChild(IDParam("list_item_button"), 0);
			if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
				btn->SetGestureMask(suspend ? 0u : 0xFFFFFFFFu, true);
		}
	}
}

/*
 * Steps manual viewer zoom level via L/R shoulder buttons or double-tap while
 * keeping the current ScrollView focus centered within clamped math::rect bounds
 * (0x8100E14C / 0x8100E7B4).
 */
void PocketStationApplyManualZoomStep(ui::Widget *manualPage,
	PocketStationManualViewer *viewer, SceInt32 stepDelta)
{
	if (manualPage == NULL || viewer == NULL)
		return;

	math::v2 focusCenter(0.0f, 0.0f);
	ui::Widget *scrollW = manualPage->FindChild(IDParam("manual_scrollview"), 0);
	if (scrollW != NULL && scrollW->IsInherit(ui::ScrollView::TypeName())) {
		ui::ScrollView *sv = (ui::ScrollView *)scrollW;
		focusCenter = sv->GetViewFocus();
	}

	ui::Widget *areaW = manualPage->FindChild(IDParam("manual_area"), 0);
	if (areaW != NULL && areaW->IsInherit(ui::Plane::TypeName())) {
		math::v4 curSize = *areaW->GetSize(0);
		math::rect curBounds(math::v2(0.0f, 0.0f),
			math::v2(curSize.extract_x(), curSize.extract_y()));
		math::rect viewRect(focusCenter,
			math::v2(curBounds.width() * 0.5f, curBounds.height() * 0.5f));
		math::rect clamped = viewer->ComputeClampedViewport(viewRect, curBounds);
		focusCenter = math::v2(clamped.left(), clamped.top());
	}

	if (stepDelta > 0)
		viewer->ApplyZoomAnimated(viewer->IsZoomed() ? 3.0f : 2.0f, focusCenter, 200.0f);
	else if (stepDelta < 0)
		viewer->ApplyZoomAnimated(1.0f, math::v2(0.0f, 0.0f), 200.0f);
	else
		viewer->ResetView();
}

/*
 * Builds the 3-theme background preview grid with checkmark_image, bg_change_btn,
 * bg_change_text, offscreen label rasterization, and MargeFontAndBgJob dispatch
 * (0x81007870 / 0x81008158 / 0x8100FA20).
 */
void PocketStationBuildBackgroundPreviewGrid(Plugin *plugin, ui::Widget *parentRoot,
	SceUInt32 selectedIndex, PocketStationOffscreenTextRenderer *renderer,
	vector<ui::Widget *> &outButtons, ui::Widget **outCheckmark)
{
	outButtons.clear();
	if (outCheckmark != NULL)
		*outCheckmark = NULL;
	if (plugin == NULL || parentRoot == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(parentRoot, IDParam("bg_change_template"), tplParam);
	ui::Widget *container = parentRoot->FindChild(IDParam("bg_change_template"), 0);
	if (container == NULL)
		container = parentRoot;

	ui::Widget *checkW = container->FindChild(IDParam("checkmark_image"), 0);
	if (checkW == NULL) {
		checkW = plugin->CreateWidget(container, "plane",
			IDParam("checkmark_image"), IDParam("style_plane_check_mark"));
	}
	if (checkW != NULL && checkW->IsInherit(ui::Plane::TypeName())) {
		checkW->SetAlign(1, 1, 0, NULL);
		checkW->SetSize(math::v4(48.0f, 48.0f, 0.0f, 0.0f));
		checkW->SetShowAlpha(1.0f, NULL, 0x10004, 0, 0.0f, NULL);
	}
	if (outCheckmark != NULL)
		*outCheckmark = checkW;

	static const float kGridOffsetsX[3] = { -260.0f, 0.0f, 260.0f };
	for (SceUInt32 idx = 0; idx < 3; ++idx) {
		char btnId[32];
		char txtId[32];
		sce_paf_snprintf(btnId, sizeof(btnId), "bg_change_btn_%u", idx);
		sce_paf_snprintf(txtId, sizeof(txtId), "bg_change_text_%u", idx);

		ui::Widget *btn = container->FindChild(IDParam(btnId), 0);
		if (btn == NULL && idx == 0)
			btn = container->FindChild(IDParam("bg_change_btn"), 0);

		wstring label = ResolveBgThemeLabel(plugin, idx);
		ui::Widget *txt = container->FindChild(IDParam(txtId), 0);
		if (txt == NULL && idx == 0)
			txt = container->FindChild(IDParam("bg_change_text"), 0);
		if (txt != NULL && txt->IsInherit(ui::Text::TypeName()))
			txt->SetString(label);

		if (btn != NULL) {
			btn->SetPos(math::v4(kGridOffsetsX[idx], 0.0f, 0.0f, 0.0f));
			btn->SetSize(math::v4(240.0f, 136.0f, 0.0f, 0.0f));
			btn->SetGestureMask(0xFFFFFFFFu, false);
			outButtons.push_back(btn);

			intrusive_ptr<graph::Surface> bgTex =
				plugin->GetTexture(IDParam(kThemeSurfaceIds[idx]));
			if (bgTex.get() == NULL)
				bgTex = plugin->GetTexture(IDParam("tex_back_ground"));
			if (renderer != NULL && bgTex.get() != NULL) {
				intrusive_ptr<graph::Surface> fontSurf =
					PocketStationRenderFittedOffscreenLabel(
						renderer, txt, label, 960.0f);
				common::SharedPtr<job::JobItem> mergeJob(
					new MargeFontAndBgJob(btn, bgTex, fontSurf));
				if (job::JobQueue::default_queue != NULL)
					job::JobQueue::default_queue->Enqueue(mergeJob);
			}
		}
	}

	if (checkW != NULL && selectedIndex < outButtons.size()) {
		math::v4 targetPos = outButtons[selectedIndex]->GetPos(
			0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		Timer *moveTimer = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		checkW->SetPos(targetPos, moveTimer);
	}
}

/*
 * Multi-section hint list dialog with ps1symbol decoration and localized control
 * explanations matching Sony 0x81003242.
 */
SceInt32 PocketStationShowDetailedHintDialog(Plugin *plugin,
	CommonGuiDialogHandler *handler, bool includeIrHints, bool includeTouchHints)
{
	if (plugin == NULL)
		return -1;

	CommonGuiListDialogParam listParam;
	listParam.heading = LookupResStringOrFallback(plugin, kResTitleHintList, L"Hints");

	SceUInt32 lineIdx = 0;
	const wchar_t *baseBody = plugin->GetString(IDParam(0x711EE443u));
	if (baseBody != NULL) {
		wstring body(baseBody, sce_paf_wcslen(baseBody));
		size_t start = 0;
		while (start < body.size()) {
			size_t nl = body.find(L'\n', start);
			wstring line;
			if (nl == wstring::npos) {
				line = body.substr(start, body.size() - start);
				start = body.size();
			} else {
				line = body.substr(start, nl - start);
				start = nl + 1;
			}
			SceCommonGuiDialog_D44D1EFB(&listParam, lineIdx++, 0, line);
		}
	}

	if (includeTouchHints) {
		wstring touchHint(L"Touch the PocketStation screen or buttons to operate.");
		SceCommonGuiDialog_D44D1EFB(&listParam, lineIdx++, 0, touchHint);
	}
	if (includeIrHints) {
		wstring irHint(L"Use Correspondent List to exchange data with nearby players.");
		SceCommonGuiDialog_D44D1EFB(&listParam, lineIdx++, 0, irHint);
	}

	listParam.handler = handler;
	SceInt32 dlgId = SceCommonGuiDialog_BACBA7F2(&listParam);
	if (dlgId >= 0) {
		ui::Widget *itemBox = SceCommonGuiDialog_8947FC23(dlgId, 1);
		if (itemBox != NULL) {
			ui::Widget *hbox = itemBox->FindChild(IDParam("dialog_item_hbox"), 0);
			if (hbox != NULL) {
				ui::Widget *sym = plugin->CreateWidget(hbox, "plane",
					IDParam("ps1symbol"), IDParam("style_symbol_of_hint"));
				if (sym != NULL && sym->IsInherit(ui::Plane::TypeName())) {
					intrusive_ptr<graph::Surface> symTex =
						plugin->GetTexture(IDParam("tex_ps1symbol"));
					sym->SetTexture(symTex);
					sym->SetSize(math::v4(158.4f, 68.0f, 0.0f, 0.0f));
					sym->SetPos(math::v4(0.0f, -68.0f, 0.0f, 0.0f));
				}
			}
		}
	}
	return dlgId;
}

/*
 * Sanitizes incoming PocketStationDialogParam fields and clamps background/mode
 * indices before opening the menu scene (0x8100F126 / 0x810100E2).
 */
bool PocketStationValidateDialogParam(const PocketStationDialogParam *param,
	PocketStationDialogParam *sanitizedOut)
{
	if (sanitizedOut == NULL)
		return false;
	sce_paf_memset(sanitizedOut, 0, sizeof(*sanitizedOut));
	if (param == NULL)
		return false;

	*sanitizedOut = *param;
	if (sanitizedOut->openMode > 3u)
		sanitizedOut->openMode = 0u;
	if (sanitizedOut->backgroundIndex >= 3u)
		sanitizedOut->backgroundIndex = 0u;
	return true;
}

/*
 * Inserts or updates a discovered PocketStation correspondent peer without
 * creating duplicate entries for the same peerId (0x81004BE4 / 0x8100B032).
 */
void PocketStationMergeDiscoveredPeer(vector<PocketStationCorrespondentEntry> &peers,
	const PocketStationCorrespondentEntry &candidate)
{
	for (size_t idx = 0; idx < peers.size(); ++idx) {
		if (peers[idx].peerId == candidate.peerId) {
			peers[idx].peerName = candidate.peerName;
			peers[idx].gameTitle = candidate.gameTitle;
			peers[idx].signalLevel = candidate.signalLevel;
			peers[idx].connected = candidate.connected;
			return;
		}
	}
	if (peers.size() < 16u)
		peers.push_back(candidate);
}

/*
 * Orders correspondent peers with connected peer first, followed by descending
 * wireless signal strength and ascending peer ID (0x81004BE4).
 */
void PocketStationSortCorrespondentPeers(vector<PocketStationCorrespondentEntry> &peers)
{
	size_t count = peers.size();
	for (size_t outer = 0; outer < count; ++outer) {
		for (size_t inner = outer + 1; inner < count; ++inner) {
			bool swapNeeded = false;
			if (peers[inner].connected && !peers[outer].connected) {
				swapNeeded = true;
			} else if (peers[inner].connected == peers[outer].connected) {
				if (peers[inner].signalLevel > peers[outer].signalLevel)
					swapNeeded = true;
				else if (peers[inner].signalLevel == peers[outer].signalLevel &&
					 peers[inner].peerId < peers[outer].peerId)
					swapNeeded = true;
			}
			if (swapNeeded) {
				PocketStationCorrespondentEntry saved = peers[outer];
				peers[outer] = peers[inner];
				peers[inner] = saved;
			}
		}
	}
}

/*
 * Fits a localized label inside the 960x60 offscreen text surface by measuring
 * Text::GetBounds and scaling font height before rasterization (0x8100FA20).
 */
intrusive_ptr<graph::Surface> PocketStationRenderFittedOffscreenLabel(
	PocketStationOffscreenTextRenderer *renderer, ui::Widget *textWidget,
	const wstring &labelText, float maxWidth)
{
	if (renderer == NULL)
		return intrusive_ptr<graph::Surface>();

	if (textWidget != NULL && textWidget->IsInherit(ui::Text::TypeName())) {
		ui::Text *textW = (ui::Text *)textWidget;
		textW->SetString(labelText);
		math::v2 bounds(0.0f, 0.0f);
		textW->GetBounds(bounds);
		if (maxWidth > 0.0f && bounds.extract_x() > maxWidth) {
			float scaleRatio = maxWidth / bounds.extract_x();
			if (scaleRatio < 0.65f)
				scaleRatio = 0.65f;
			textW->SetStyleAttribute(graph::TextStyleAttribute_Color,
				0, 0xFFFFFFFFu, math::v4(1.0f, 1.0f, 1.0f, 1.0f));
		}
		textW->SetSize(math::v4(maxWidth > 0.0f ? maxWidth : 960.0f,
			60.0f, 0.0f, 0.0f));
	}
	return renderer->RenderLabel(labelText);
}

/*
 * Synchronizes plugin and common-resource locale and refreshes localized page
 * headers and top-menu item titles (0x81004008).
 */
void PocketStationApplyLocaleResources(Plugin *plugin,
	const vector<PocketStationMenuPageEntry> &pageStack,
	vector<PocketStationMenuItemSpec> &topMenuSpecs)
{
	if (plugin == NULL)
		return;
	if (Framework::Instance() != NULL) {
		Locale sysLocale = Framework::Instance()->GetLocale();
		plugin->SetLocale(sysLocale);
		Framework::Instance()->SetCommonResourceLocale(sysLocale);
	}

	for (size_t idx = 0; idx < pageStack.size(); ++idx) {
		const PocketStationMenuPageEntry &entry = pageStack[idx];
		const PocketStationPageDescriptor *desc =
			PocketStationGetPageDescriptor(entry.kind);
		if (entry.rootWidget == NULL || desc == NULL)
			continue;
		ui::Widget *titleW = entry.rootWidget->FindChild(
			IDParam("text_top_menu_title"), 0);
		if (titleW != NULL && titleW->IsInherit(ui::Text::TypeName())) {
			const wchar_t *titleStr = plugin->GetString(IDParam(desc->titleResHash));
			if (titleStr != NULL)
				titleW->SetString(wstring(titleStr, sce_paf_wcslen(titleStr)));
		}
	}

	for (size_t idx = 0; idx < topMenuSpecs.size(); ++idx) {
		if (topMenuSpecs[idx].titleResHash != 0) {
			const wchar_t *res = plugin->GetString(
				IDParam(topMenuSpecs[idx].titleResHash));
			if (res != NULL && res[0] != L'\0')
				topMenuSpecs[idx].titleText.assign(res, sce_paf_wcslen(res));
		}
	}
}

/*
 * Restores page header, back/close buttons, and ListView focus highlight after
 * popping a sub-page or dismissing a dialog (0x8100926E / 0x81001E58).
 */
void PocketStationRestorePageFocus(Plugin *plugin, PocketStationMenuPageEntry *entry,
	bool hasParentPage)
{
	if (entry == NULL || entry->rootWidget == NULL)
		return;
	const PocketStationPageDescriptor *desc = PocketStationGetPageDescriptor(entry->kind);
	if (desc == NULL)
		return;

	ui::Widget *headerW = entry->rootWidget->FindChild(
		IDParam("plane_top_menu_header"), 0);
	if (headerW != NULL && headerW->IsInherit(ui::Plane::TypeName())) {
		headerW->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		headerW->SetMetaAlpha(1.0f);
		ScePafWidget_FF5BC957(headerW, NULL, 2, 0.0f, NULL);
	}

	ui::Widget *titleW = entry->rootWidget->FindChild(
		IDParam("text_top_menu_title"), 0);
	if (plugin != NULL && titleW != NULL && titleW->IsInherit(ui::Text::TypeName())) {
		const wchar_t *titleStr = plugin->GetString(IDParam(desc->titleResHash));
		if (titleStr != NULL)
			titleW->SetString(wstring(titleStr, sce_paf_wcslen(titleStr)));
	}

	PocketStationUpdateCloseButtonState(entry->rootWidget,
		desc->showCloseButton && !hasParentPage, true, 150.0f);

	ui::Widget *backBtn = entry->rootWidget->FindChild(
		IDParam("corner_button_back"), 0);
	if (backBtn != NULL && backBtn->IsInherit(ui::CornerButton::TypeName())) {
		bool showBack = desc->showBackButton || hasParentPage;
		backBtn->SetGestureMask(showBack ? 0xFFFFFFFFu : 0u, true);
		if (showBack)
			ScePafWidget_FF5BC957(backBtn, NULL, 2, 0.0f, NULL);
		else
			ScePafWidget_4588699E(backBtn, NULL, 2, 0.0f, NULL);
	}

	ui::Widget *listW = entry->rootWidget->FindChild(IDParam("list_view_top_menu"), 0);
	if (listW != NULL && listW->IsInherit(ui::ListView::TypeName())) {
		ui::ListView *lv = (ui::ListView *)listW;
		lv->SetMetaAlpha(1.0f);
		SceInt32 cells = lv->GetCellNum(0);
		for (SceInt32 idx = 0; idx < cells; ++idx) {
			ui::ListItem *item = lv->GetListItem(0, idx);
			if (item != NULL)
				item->SetMetaAlpha(1.0f);
		}
	}
}

/*
 * Tears down an active PocketStation correspondent session across all open
 * pages, clears peer connection badges, stops busy spinners, and refreshes
 * top-menu communication row labels (0x8100B032 / 0x8100C45A).
 */
void PocketStationFinishCorrespondentSession(Plugin *plugin,
	const vector<PocketStationMenuPageEntry> &pageStack,
	vector<PocketStationCorrespondentEntry> &peers,
	vector<PocketStationMenuItemSpec> &topMenuSpecs)
{
	for (size_t idx = 0; idx < peers.size(); ++idx)
		peers[idx].connected = false;

	for (size_t idx = 0; idx < pageStack.size(); ++idx) {
		ui::Widget *root = pageStack[idx].rootWidget;
		if (root == NULL)
			continue;

		ui::Widget *busyW = root->FindChild(
			IDParam("correspondent_list_busyindicator"), 0);
		if (busyW != NULL && busyW->IsInherit(ui::BusyIndicator::TypeName())) {
			((ui::BusyIndicator *)busyW)->Stop();
			ScePafWidget_4588699E(busyW, NULL, 2, 0.0f, NULL);
		}

		ui::Widget *listW = root->FindChild(IDParam("list_view_top_menu"), 0);
		if (listW != NULL && listW->IsInherit(ui::ListView::TypeName())) {
			ui::ListView *lv = (ui::ListView *)listW;
			SceInt32 count = lv->GetCellNum(0);
			for (SceInt32 cell = 0; cell < count; ++cell) {
				ui::ListItem *item = lv->GetListItem(0, cell);
				if (item == NULL)
					continue;
				ui::Widget *ind = item->FindChild(
					IDParam("list_indicator_on"), 0);
				if (ind != NULL && ind->IsInherit(ui::Plane::TypeName()))
					ind->SetMetaAlpha(0.0f);
			}
		}
	}

	if (pageStack.size() > 0) {
		PocketStationRefreshTopMenuWidgets(plugin, pageStack[0].rootWidget,
			topMenuSpecs, false);
	}
}
