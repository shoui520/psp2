/*
 * ScePocsDialogPlugin: PocketStation menu UI controller, jobs, sub-pages,
 * offscreen font/background compositor, manual viewer, and dialog prompts.
 */
#ifndef POCKETSTATION_MENU_H
#define POCKETSTATION_MENU_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/memory>
#include <job/job.h>
#include <plugin.h>
#include <inputdevice/inputlistener.h>
#include <math/ngp/v2.h>
#include <math/ngp/v4.h>
#include <math/rect.h>
#include <graphics/surface/surface.h>
#include <graphics/surface/surface_screen.h>
#include <widget/core/widget.h>
#include <widget/w_list_view.h>
#include <widget/w_scene.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <popup_list_view.h>
#include "../companion_dialog/src/furl_stack.h"
#include "pocketstation_dialog_plugin.h"

typedef void (*PocketStationWaitCallback)(void *userData);

enum PocketStationTopMenuAction {
	POCS_ACTION_NONE = 0,
	POCS_ACTION_SCREEN_MODE = 1,
	POCS_ACTION_AUDIO_MUTE = 2,
	POCS_ACTION_BACKGROUND = 3,
	POCS_ACTION_CORRESPONDENT = 4,
	POCS_ACTION_SCREENSHOT = 5,
	POCS_ACTION_DISCONNECT = 6,
	POCS_ACTION_READ_MANUAL = 7,
	POCS_ACTION_HINT_LIST = 8,
	POCS_ACTION_RESET_DEVICE = 9,
	POCS_ACTION_MEMORY_INFO = 10,
	POCS_ACTION_CLOSE_MENU = 11
};

enum PocketStationPageKind {
	POCS_PAGE_TOP_MENU = 0,
	POCS_PAGE_CORRESPONDENT_LIST = 1,
	POCS_PAGE_CORRESPONDENT_DIRECT = 2,
	POCS_PAGE_CORRESPONDENT_SHORTCUT = 3,
	POCS_PAGE_READ_MANUAL = 4,
	POCS_PAGE_COUNT = 5
};

enum PocketStationDialogKind {
	POCS_DLG_NONE = 0,
	POCS_DLG_ERROR = 1,
	POCS_DLG_CONFIRM_YESNO = 2,
	POCS_DLG_CONFIRM_OK = 3,
	POCS_DLG_HINT_LIST = 4,
	POCS_DLG_SCREENSHOT_BUSY = 5,
	POCS_DLG_DISCONNECT_BUSY = 6,
	POCS_DLG_RESET_CONFIRM = 7,
	POCS_DLG_CONNECT_CONFIRM = 8,
	POCS_DLG_DISCONNECT_CONFIRM = 9,
	POCS_DLG_SCREENSHOT_SAVED = 10,
	POCS_DLG_CORRESPONDENT_ERROR = 11,
	POCS_DLG_MEMORY_ERROR = 12,
	POCS_DLG_DISCONNECTED_NOTICE = 13
};

enum PocketStationCellStyle {
	POCS_CELL_STYLE_SINGLE = 0,
	POCS_CELL_STYLE_TWO_LINE = 1,
	POCS_CELL_STYLE_INDICATOR = 2,
	POCS_CELL_STYLE_FOUR_LINE = 3,
	POCS_CELL_STYLE_HEADER_LABEL = 4
};

struct PocketStationMenuItemSpec {
	PocketStationMenuItemSpec()
		: action(POCS_ACTION_NONE)
		, style(POCS_CELL_STYLE_SINGLE)
		, titleResHash(0)
		, subResHash(0)
		, indicatorOn(false)
		, enabled(true)
	{
	}

	PocketStationTopMenuAction action;
	PocketStationCellStyle style;
	SceUInt32 titleResHash;
	SceUInt32 subResHash;
	paf::wstring titleText;
	paf::wstring subText;
	paf::wstring detailText;
	paf::wstring extraText;
	bool indicatorOn;
	bool enabled;
};

struct PocketStationCorrespondentEntry {
	PocketStationCorrespondentEntry()
		: peerId(0)
		, signalLevel(0)
		, connected(false)
	{
	}

	SceUInt32 peerId;
	paf::wstring peerName;
	paf::wstring gameTitle;
	SceInt32 signalLevel;
	bool connected;
};

class WaitJob : public paf::job::JobItem {
public:
	WaitJob(SceUInt32 waitMs, PocketStationWaitCallback callback, void *userData);
	virtual ~WaitJob();

	virtual SceInt32 Run(void);
	virtual void Finish(SceInt32 result);

private:
	SceUInt32 m_waitMs;
	PocketStationWaitCallback m_callback;
	void *m_userData;
};

class MargeFontAndBgJob : public paf::job::JobItem {
public:
	MargeFontAndBgJob(paf::ui::Widget *targetWidget,
		const paf::intrusive_ptr<paf::graph::Surface> &bgSurface,
		const paf::intrusive_ptr<paf::graph::Surface> &fontSurface);
	virtual ~MargeFontAndBgJob();

	virtual SceInt32 Run(void);
	virtual void Finish(SceInt32 result);

private:
	paf::ui::Widget *m_targetWidget;
	paf::intrusive_ptr<paf::graph::Surface> m_bgSurface;
	paf::intrusive_ptr<paf::graph::Surface> m_fontSurface;
	paf::intrusive_ptr<paf::graph::Surface> m_mergedSurface;
};

/* Offscreen text rasterizer using sharedfb_a_OffScreen / tx_offscreen_text (0x8100F62C / FA20) */
class PocketStationOffscreenTextRenderer {
public:
	PocketStationOffscreenTextRenderer();
	~PocketStationOffscreenTextRenderer();

	SceInt32 Create(paf::Plugin *plugin, paf::ui::Widget *hostWidget);
	void Destroy(void);
	paf::intrusive_ptr<paf::graph::Surface> RenderLabel(const paf::wstring &labelText);

private:
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_hostWidget;
	void *m_osMem;
	paf::intrusive_ptr<paf::graph::Surface> m_screenSurface;
	paf::ui::Scene *m_offscreenScene;
	paf::ui::Widget *m_textWidget;
};

struct PocketStationMenuPageEntry {
	PocketStationPageKind kind;
	paf::ui::Widget *rootWidget;
	paf::string pageName;
	paf::ui::Widget *headerWidget;
	paf::ui::Widget *footerWidget;
	paf::ui::Widget *listWidget;
	paf::ui::Widget *busyWidget;
	paf::ui::Widget *closeButton;
	paf::ui::Widget *backButton;
	bool interactionLocked;
	bool animActive;
};

struct PocketStationPageDescriptor {
	PocketStationPageKind kind;
	const char *pageId;
	const char *headerTemplate;
	const char *footerTemplate;
	const char *bodyTemplate;
	SceUInt32 titleResHash;
	bool showCloseButton;
	bool showBackButton;
	bool hasBusyIndicator;
};

class PocketStationMenu;

/* Pad/touch input listener registered on root scene (0x81003CEA / 4008) */
class PocketStationInputListener : public paf::inputdevice::InputListener {
public:
	PocketStationInputListener(PocketStationMenu *menu);
	virtual ~PocketStationInputListener();

	virtual void OnUpdate(const paf::inputdevice::Data *data);
	virtual void OnUpdateGesture(const paf::inputdevice::Data *data, bool event);

private:
	PocketStationMenu *m_menu;
	SceUInt32 m_prevButtons;
};

/* Manual viewer zoom/pan controller (0x8100DFC0 / E14C / E7B4 / 10188) */
class PocketStationManualViewer {
public:
	PocketStationManualViewer();
	~PocketStationManualViewer();

	SceInt32 Attach(paf::Plugin *plugin, paf::ui::Widget *manualPage);
	void Detach(void);
	void ApplyZoom(float nextScale, const paf::math::v2 &focalPoint);
	void ApplyZoomAnimated(float nextScale, const paf::math::v2 &focalPoint, float durationMs);
	void ApplyPan(const paf::math::v2 &delta);
	void HandlePinchGesture(float scaleFactor, const paf::math::v2 &center);
	void HandleDoubleTap(const paf::math::v2 &tapPos);
	void HandlePadScroll(SceUInt32 buttons, float stickX, float stickY);
	void ResetView(void);
	paf::math::rect ComputeClampedViewport(const paf::math::rect &desired,
		const paf::math::rect &bounds) const;
	bool IsZoomed(void) const { return m_scale > 1.02f; }

private:
	static void OnZoomResetStatic(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnManualTouchStatic(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnZoomAnimFinishStatic(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *w, void *p, void *userData);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_page;
	paf::ui::Widget *m_manualArea;
	paf::ui::Widget *m_scrollView;
	float m_scale;
	float m_minScale;
	float m_maxScale;
	paf::math::v2 m_offset;
	paf::math::v2 m_contentSize;
	paf::math::v2 m_viewSize;
	bool m_zoomAnimating;
};

/* Background theme picker controller (0x81007870 / 8158) */
class PocketStationBackgroundSelector {
public:
	PocketStationBackgroundSelector();
	~PocketStationBackgroundSelector();

	SceInt32 Open(paf::Plugin *plugin, paf::ui::Widget *parentRoot, SceUInt32 currentIndex,
		PocketStationOffscreenTextRenderer *offscreenRenderer);
	void Close(void);
	void SelectBackground(SceUInt32 index);
	SceUInt32 GetSelectedIndex(void) const { return m_selectedIndex; }

private:
	static void OnThemeButtonClickedStatic(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);

	void UpdateCheckmarkPosition(SceUInt32 index, bool animate);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_container;
	paf::ui::Widget *m_checkmark;
	paf::vector<paf::ui::Widget *> m_themeButtons;
	SceUInt32 m_selectedIndex;
	PocketStationOffscreenTextRenderer *m_offscreenRenderer;
};

class PocketStationMenu {
public:
	static SceInt32 Initialize(void);
	static SceInt32 Stop(void);
	static SceInt32 Finalize(void);
	static SceInt32 Open(const PocketStationDialogParam *param,
		PocketStationCloseCallback closeCb);
	static SceInt32 Close(bool isAborted);
	static SceInt32 Resume(void);
	static SceInt32 CopyResultData(void *outBuffer);

	PocketStationMenu();
	~PocketStationMenu();

	SceInt32 OpenTopMenu(const PocketStationDialogParam *param,
		PocketStationCloseCallback closeCb);
	SceInt32 OpenCorrespondentList(bool directOpen, bool withShortcut);
	SceInt32 OpenReadManual(void);
	SceInt32 OpenBackgroundSelector(void);
	void CloseTopPage(void);
	void CloseAllPages(SceInt32 result);
	void ShowScreenshotBusy(bool visible);
	void ShowDisconnectBusy(bool visible);
	void ShowErrorDialog(SceInt32 errorCode);
	void ShowConfirmDialog(const paf::wstring &message, bool yesNo);
	void ShowFormattedDialog(SceUInt32 resHash, const paf::wstring &argText, bool yesNo,
		PocketStationDialogKind kind);
	void ShowResetConfirmDialog(const paf::wstring &deviceLabel);
	void ShowDisconnectConfirmDialog(const paf::wstring &peerName);
	void ShowConnectConfirmDialog(const paf::wstring &peerName);
	void ShowScreenshotSavedDialog(const paf::wstring &filePath);
	void ShowDisconnectedNoticeDialog(const paf::wstring &peerName);
	void ShowCorrespondentErrorDialog(SceInt32 errorCode, const paf::wstring &peerName);
	void ShowMemoryInfoDialog(void);
	void ShowHintListDialog(void);
	void ShowBusyGuiDialog(PocketStationDialogKind kind, SceUInt32 msgHash);
	void CheckSystemNotifications(void);
	void OnScreenshotSavedEvent(void);
	void OnDisconnectedEvent(void);
	void OnPadInput(SceUInt32 pressedButtons, SceUInt32 heldButtons, float lx, float ly);
	void SetPageInteractionLocked(bool locked);
	void UpdateHeaderAndFooterChrome(PocketStationMenuPageEntry *entry);
	void SetCorrespondentBusyVisible(bool visible, const paf::wstring &statusTitle);
	SceInt32 PushRegisteredPage(PocketStationPageKind kind);
	void PopCurrentPageAnimated(void);
	void UpdateTopMenuListItemStates(void);
	void HandleGuiDialogButton(SceInt32 dialogValue, SceInt32 button);
	void HandleGuiDialogOpened(SceInt32 dialogId);
	void HandleTopMenuAction(PocketStationTopMenuAction action, paf::ui::Widget *anchorWidget);
	void HandleCorrespondentSelected(SceUInt32 index);
	void HandlePopupSettingSelected(SceInt32 settingGroup, SceInt32 selectedIndex);
	void RefreshCorrespondentPeers(void);
	void ScheduleWait(SceUInt32 waitMs, PocketStationWaitCallback cb, void *userData);

	const paf::vector<PocketStationMenuItemSpec> &GetTopMenuItems(void) const
	{
		return m_topMenuItems;
	}
	const paf::vector<PocketStationCorrespondentEntry> &GetCorrespondents(void) const
	{
		return m_correspondents;
	}

private:
	paf::ui::Widget *OpenPageTemplate(const char *pageId, const char *templateId);
	void SetupRootScene(void);
	void CloseRootScene(void);
	void BuildTopMenuItemSpecs(void);
	void PopulateTopMenuItems(paf::ui::Widget *listWidget);
	void PopulateCorrespondentItems(paf::ui::Widget *listWidget);
	void OpenSettingPopupMenu(SceInt32 settingGroup, paf::ui::Widget *anchorWidget);
	void UpdateTopMenuSubTexts(void);
	void CloseGuiDialog(void);
	void AnimatePageEnter(paf::ui::Widget *pageWidget, float durationMs);
	void AnimatePageLeave(paf::ui::Widget *pageWidget, float durationMs);

	static void OnCloseMenuClickedStatic(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnBackButtonClickedStatic(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnFurlOverlayDismissedStatic(FurlStack *stack, void *userData);
	static void OnPopupSelectStatic(SceInt32 selectedIndex, const PopupListItemData *item,
		void *userData);
	static void OnCorrespondentScanTimerStatic(void *userData);
	static void OnNotificationPollTimerStatic(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnPageSlideDoneStatic(paf::Timer *timer, paf::ui::AnimListener *listener,
		void *w, void *p, void *userData);

	PocketStationCloseCallback m_closeCb;
	PocketStationDialogParam m_param;
	paf::ui::Widget *m_rootScene;
	paf::ui::Widget *m_bgForDialogPage;
	paf::vector<PocketStationMenuPageEntry> m_pageStack;
	paf::vector<PocketStationMenuItemSpec> m_topMenuItems;
	paf::vector<PocketStationCorrespondentEntry> m_correspondents;
	paf::ui::listview::ItemFactory *m_topItemFactory;
	paf::ui::listview::ItemFactory *m_peerItemFactory;
	paf::common::SharedPtr<paf::inputdevice::InputListener> m_inputListener;
	FurlStack m_furlStack;
	PocketStationOffscreenTextRenderer m_offscreenRenderer;
	PocketStationBackgroundSelector m_bgSelector;
	PocketStationManualViewer m_manualViewer;
	SceInt32 m_guiDialogId;
	PocketStationDialogKind m_activeDialogKind;
	SceInt32 m_activePopupGroup;
	SceUInt32 m_selectedAction;
	SceUInt32 m_selectedIndex;
	SceUInt32 m_screenMode;
	SceUInt32 m_audioMute;
	SceUInt32 m_irMode;
	bool m_isOpen;
	bool m_screenshotSavedNotice;
	bool m_disconnectedNotice;
	bool m_correspondentScanning;
};

/* Helper formatting & page utilities implemented in pocketstation_pages.cpp and pocketstation_list_items.cpp */
const PocketStationPageDescriptor *PocketStationGetPageDescriptor(PocketStationPageKind kind);
paf::wstring PocketStationFormatPercent1(const wchar_t *fmt, const paf::wstring &replacement);
paf::wstring PocketStationFormatPercent1Ascii(const wchar_t *fmt, const char *replacementUtf8);
paf::wstring PocketStationFormatParenthesized(const paf::wstring &primary,
	const paf::wstring &secondary);
paf::ui::listview::ItemFactory *CreatePocketStationTopMenuFactory(paf::Plugin *plugin,
	PocketStationMenu *menu);
paf::ui::listview::ItemFactory *CreatePocketStationCorrespondentFactory(paf::Plugin *plugin,
	PocketStationMenu *menu);
void PocketStationUpdateListItemVisuals(paf::ui::Widget *itemWidget,
	const PocketStationMenuItemSpec &spec, bool enabled);
void PocketStationUpdateMultiLineText(paf::ui::Widget *itemWidget,
	const PocketStationMenuItemSpec &spec);
void PocketStationDecorateBusyDialog(SceInt32 dialogId, PocketStationDialogKind kind,
	paf::Plugin *plugin);
SceInt32 PocketStationShowHintDialog(paf::Plugin *plugin, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowFormattedMessageDialog(paf::Plugin *plugin, SceUInt32 msgResHash,
	const paf::wstring &argText, bool yesNo, bool okOnly, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowMultilineMessageDialog(paf::Plugin *plugin, SceUInt32 msgResHash,
	const paf::wstring &extraLine, bool yesNo, CommonGuiDialogHandler *handler);

/* Dedicated page transition, correspondent scan, and Sony dialog controllers (pocketstation_dialogs.cpp) */
void PocketStationAnimateHeaderAndListPush(paf::ui::Widget *outPage, paf::ui::Widget *inPage,
	float durationMs);
void PocketStationAnimateHeaderAndListPop(paf::ui::Widget *outPage, paf::ui::Widget *inPage,
	const char *pageId, float durationMs);
void PocketStationAnimateMultiWidgetVisibility(paf::ui::Widget *page, bool show,
	bool includeBackground, float durationMs);
void PocketStationOnCorrespondentScanStarted(paf::ui::Widget *page, paf::ui::Widget *listWidget,
	const paf::wstring &statusText);
void PocketStationOnCorrespondentScanStopped(paf::ui::Widget *page, paf::ui::Widget *listWidget,
	SceUInt32 peerCount, const paf::wstring &emptyText);
void PocketStationOnCorrespondentScanComplete(paf::ui::Widget *page,
	const paf::vector<PocketStationCorrespondentEntry> &peers,
	const paf::wstring &headerText);
void PocketStationUpdateCornerBackAndItems(paf::ui::Widget *page, paf::ui::Widget *listWidget,
	bool enableBack, bool dimItems);
SceInt32 PocketStationShowPluginErrorDialog(paf::Plugin *plugin, SceInt32 errorCode,
	SceUInt32 customMsgHash, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowErrorWithPluginRes(paf::Plugin *plugin, SceInt32 errorCode,
	CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowIconConfirmDialog(paf::Plugin *plugin, SceUInt32 msgResHash,
	const char *iconTexName, bool yesNo, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowPeerConnectPrompt(paf::Plugin *plugin, SceUInt32 msgResHash,
	const paf::wstring &peerName, const paf::wstring &gameTitle,
	CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowPeerDisconnectPrompt(paf::Plugin *plugin, SceUInt32 msgResHash,
	const paf::wstring &peerName, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowResetDevicePrompt(paf::Plugin *plugin, SceUInt32 msgResHash,
	const paf::wstring &deviceName, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowScreenshotNoticeDialog(paf::Plugin *plugin, SceUInt32 msgResHash,
	const paf::wstring &filePath, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowMemoryFullDialog(paf::Plugin *plugin, SceUInt32 msgResHash,
	SceUInt32 freeBlocks, CommonGuiDialogHandler *handler);
SceInt32 PocketStationShowIrTimeoutDialog(paf::Plugin *plugin, SceUInt32 msgResHash,
	const paf::wstring &peerName, CommonGuiDialogHandler *handler);
void PocketStationSetupTopMenuPageChrome(paf::Plugin *plugin, paf::ui::Widget *page,
	paf::ui::EventListener *closeListener, paf::ui::EventListener *backListener);
void PocketStationSetupCorrespondentPageChrome(paf::Plugin *plugin, paf::ui::Widget *page,
	bool directOpen, bool withShortcut, paf::ui::EventListener *closeListener,
	paf::ui::EventListener *backListener);
void PocketStationSetupManualPageChrome(paf::Plugin *plugin, paf::ui::Widget *page,
	paf::ui::EventListener *backListener);

/* Dedicated 5-template ListView item builders (pocketstation_list_items.cpp) */
paf::ui::ListItem *PocketStationBuildSingleLineItem(paf::Plugin *plugin, paf::ui::Widget *parent,
	paf::ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu);
paf::ui::ListItem *PocketStationBuildTwoLineItem(paf::Plugin *plugin, paf::ui::Widget *parent,
	paf::ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu);
paf::ui::ListItem *PocketStationBuildIndicatorItem(paf::Plugin *plugin, paf::ui::Widget *parent,
	paf::ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu);
paf::ui::ListItem *PocketStationBuildFourLineItem(paf::Plugin *plugin, paf::ui::Widget *parent,
	paf::ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec, PocketStationMenu *menu);
paf::ui::ListItem *PocketStationBuildHeaderLabelItem(paf::Plugin *plugin, paf::ui::Widget *parent,
	paf::ui::ListView *listView, SceInt32 segment, SceInt32 cell,
	const PocketStationMenuItemSpec &spec);

/* Full state machine, settings sync, correspondent session, and manual gesture helpers (pocketstation_state.cpp) */
enum PocketStationEventCode {
	POCS_EVT_NONE = 0,
	POCS_EVT_OPEN_TOP_MENU = 1,
	POCS_EVT_OPEN_CORRESPONDENT = 2,
	POCS_EVT_OPEN_CORRESPONDENT_DIRECT = 3,
	POCS_EVT_OPEN_CORRESPONDENT_SHORTCUT = 4,
	POCS_EVT_OPEN_MANUAL = 5,
	POCS_EVT_OPEN_BG_SELECTOR = 6,
	POCS_EVT_SCREENSHOT_SAVED = 7,
	POCS_EVT_DISCONNECTED = 8,
	POCS_EVT_PEER_FOUND = 9,
	POCS_EVT_PEER_LOST = 10,
	POCS_EVT_CONNECT_SUCCESS = 11,
	POCS_EVT_CONNECT_FAILED = 12,
	POCS_EVT_RESET_COMPLETE = 13,
	POCS_EVT_CLOSE_REQUEST = 14
};

void PocketStationPopulateFullTopMenuSpecs(paf::Plugin *plugin,
	paf::vector<PocketStationMenuItemSpec> &outSpecs,
	SceUInt32 screenMode, SceUInt32 audioMute, SceUInt32 bgIndex,
	SceUInt32 irMode, const paf::vector<PocketStationCorrespondentEntry> &peers,
	bool screenshotBusy, bool disconnectBusy);
void PocketStationRefreshTopMenuWidgets(paf::Plugin *plugin, paf::ui::Widget *pageRoot,
	const paf::vector<PocketStationMenuItemSpec> &specs, bool isConnected);
void PocketStationBuildSettingPopupConfig(paf::Plugin *plugin, SceInt32 settingGroup,
	SceUInt32 screenMode, SceUInt32 audioMute, SceUInt32 irMode, SceUInt32 bgIndex,
	paf::ui::Widget *anchorWidget, PopupListViewConfig &outConfig);
void PocketStationSyncCorrespondentList(paf::Plugin *plugin, paf::ui::Widget *pageRoot,
	paf::vector<PocketStationCorrespondentEntry> &peers, bool scanning,
	SceUInt32 connectedPeerId);
void PocketStationDispatchMenuEvent(PocketStationMenu *menu, PocketStationEventCode eventCode,
	SceInt32 eventArg, paf::ui::Widget *sourceWidget);
void PocketStationConfigureManualPageWidgets(paf::Plugin *plugin, paf::ui::Widget *manualPage,
	PocketStationManualViewer *viewer);
void PocketStationApplyRootSceneBackground(paf::Plugin *plugin, paf::ui::Widget *rootScene,
	SceUInt32 bgIndex, bool animate);
void PocketStationUpdateCloseButtonState(paf::ui::Widget *pageRoot, bool visible,
	bool interactive, float animDurationMs);
void PocketStationUpdateDialogBackdrop(paf::ui::Widget *bgForDialogPage, bool dialogOpen,
	float durationMs);
void PocketStationSuspendActivePage(paf::ui::Widget *pageRoot, bool suspend);
void PocketStationApplyManualZoomStep(paf::ui::Widget *manualPage,
	PocketStationManualViewer *viewer, SceInt32 stepDelta);
void PocketStationBuildBackgroundPreviewGrid(paf::Plugin *plugin, paf::ui::Widget *parentRoot,
	SceUInt32 selectedIndex, PocketStationOffscreenTextRenderer *renderer,
	paf::vector<paf::ui::Widget *> &outButtons, paf::ui::Widget **outCheckmark);
SceInt32 PocketStationShowDetailedHintDialog(paf::Plugin *plugin,
	CommonGuiDialogHandler *handler, bool includeIrHints, bool includeTouchHints);
bool PocketStationValidateDialogParam(const PocketStationDialogParam *param,
	PocketStationDialogParam *sanitizedOut);
void PocketStationMergeDiscoveredPeer(paf::vector<PocketStationCorrespondentEntry> &peers,
	const PocketStationCorrespondentEntry &candidate);
void PocketStationSortCorrespondentPeers(paf::vector<PocketStationCorrespondentEntry> &peers);
paf::intrusive_ptr<paf::graph::Surface> PocketStationRenderFittedOffscreenLabel(
	PocketStationOffscreenTextRenderer *renderer, paf::ui::Widget *textWidget,
	const paf::wstring &labelText, float maxWidth);
void PocketStationApplyLocaleResources(paf::Plugin *plugin,
	const paf::vector<PocketStationMenuPageEntry> &pageStack,
	paf::vector<PocketStationMenuItemSpec> &topMenuSpecs);
void PocketStationRestorePageFocus(paf::Plugin *plugin, PocketStationMenuPageEntry *entry,
	bool hasParentPage);
void PocketStationFinishCorrespondentSession(paf::Plugin *plugin,
	const paf::vector<PocketStationMenuPageEntry> &pageStack,
	paf::vector<PocketStationCorrespondentEntry> &peers,
	paf::vector<PocketStationMenuItemSpec> &topMenuSpecs);

#endif /* POCKETSTATION_MENU_H */
