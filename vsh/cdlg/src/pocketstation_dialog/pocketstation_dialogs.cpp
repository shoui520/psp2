/*
 * ScePocsDialogPlugin: Page-specific layout/chrome setup (top menu, correspondent
 * list, direct/shortcut correspondent list, manual viewer), header/list push & pop
 * animations, multi-widget visibility transitions, correspondent scan state
 * transitions, corner-button sync, and all Sony CommonGuiDialog prompt builders.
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
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include "pocketstation_menu.h"

using namespace paf;

static const float kSlideOffsetX = 400.0f;
static const float kHeaderSlideOffsetY = 64.0f;
static const SceInt32 kScanTimerId = 0x1000446;

static void ApplyWidgetShowTransition(ui::Widget *widget, float durationMs)
{
	if (widget == NULL)
		return;
	if (durationMs > 0.0f) {
		Timer *timer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
		ScePafWidget_FF5BC957(widget, timer, 2, 0.0f, NULL);
	} else {
		ScePafWidget_FF5BC957(widget, NULL, 2, 0.0f, NULL);
	}
}

static void ApplyWidgetHideTransition(ui::Widget *widget, float durationMs)
{
	if (widget == NULL)
		return;
	if (durationMs > 0.0f) {
		Timer *timer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
		ScePafWidget_4588699E(widget, timer, 2, 0.0f, NULL);
	} else {
		ScePafWidget_4588699E(widget, NULL, 2, 0.0f, NULL);
	}
}

static void OnScanWatchdogTimer(SceInt32 eventId, ui::Handler *handler,
	ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)ev;
	(void)userData;
	if (handler != NULL)
		handler->KillTimer(kScanTimerId);
}

/*
 * Top menu chrome builder matching Sony 0x8100048A:
 * opens plane_back_ground_template, plane_page_header_template,
 * list_view_top_menu_template, binds tex_back_ground, msg_settings,
 * button_close_menu, and corner_button_back.
 */
void PocketStationSetupTopMenuPageChrome(Plugin *plugin, ui::Widget *page,
	ui::EventListener *closeListener, ui::EventListener *backListener)
{
	if (plugin == NULL || page == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(page, IDParam("plane_back_ground_template"), tplParam);
	ui::Widget *bgPlane = page->FindChild(IDParam("plane_back_ground"), 0);
	if (bgPlane != NULL && bgPlane->IsInherit(ui::Plane::TypeName())) {
		intrusive_ptr<graph::Surface> bgTex =
			plugin->GetTexture(IDParam("tex_back_ground"));
		bgPlane->SetTexture(bgTex);
		bgPlane->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(bgPlane, 0.0f);
	}

	plugin->TemplateOpen(page, IDParam("plane_page_header_template"), tplParam);
	ui::Widget *headerPlane = page->FindChild(IDParam("plane_top_menu_header"), 0);
	if (headerPlane != NULL && headerPlane->IsInherit(ui::Plane::TypeName())) {
		headerPlane->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(headerPlane, 0.0f);
	}

	ui::Widget *titleText = page->FindChild(IDParam("text_top_menu_title"), 0);
	if (titleText != NULL && titleText->IsInherit(ui::Text::TypeName())) {
		const wchar_t *settingsStr = plugin->GetString(IDParam("msg_settings"));
		if (settingsStr != NULL) {
			wstring label(settingsStr, sce_paf_wcslen(settingsStr));
			titleText->SetString(label);
		}
		titleText->SetMetaAlpha(1.0f);
	}

	ui::Widget *closeBtn = page->FindChild(IDParam("button_close_menu"), 0);
	if (closeBtn != NULL && closeBtn->IsInherit(ui::PlaneButton::TypeName())) {
		closeBtn->SetGestureMask(0xFFFFFFFFu, true);
		closeBtn->SetMetaAlpha(1.0f);
		if (closeListener != NULL)
			closeBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				closeListener, false);
		ApplyWidgetShowTransition(closeBtn, 0.0f);
	}

	ui::Widget *backBtn = page->FindChild(IDParam("corner_button_back"), 0);
	if (backBtn != NULL && backBtn->IsInherit(ui::CornerButton::TypeName())) {
		if (backListener != NULL) {
			backBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				backListener, false);
		}
		ApplyWidgetHideTransition(backBtn, 0.0f);
	}

	ui::Widget *listWidget = page->FindChild(IDParam("list_view_top_menu"), 0);
	if (listWidget != NULL && listWidget->IsInherit(ui::ListView::TypeName())) {
		listWidget->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(listWidget, 0.0f);
	}
}

/*
 * Correspondent list chrome builder matching Sony 0x8100BBF2 / 0x8100C45A:
 * attaches correspondent_list_page_header_template, plane_page_footer_template,
 * list_view_correspondent_list_template, starts correspondent_list_busyindicator,
 * and configures close vs back buttons according to direct/shortcut open mode.
 */
void PocketStationSetupCorrespondentPageChrome(Plugin *plugin, ui::Widget *page,
	bool directOpen, bool withShortcut, ui::EventListener *closeListener,
	ui::EventListener *backListener)
{
	if (plugin == NULL || page == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(page, IDParam("correspondent_list_page_header_template"), tplParam);
	plugin->TemplateOpen(page, IDParam("plane_page_footer_template"), tplParam);

	ui::Widget *titleText = page->FindChild(IDParam("text_top_menu_title"), 0);
	if (titleText != NULL && titleText->IsInherit(ui::Text::TypeName())) {
		SceUInt32 titleHash = withShortcut ? 0x59037C82u : 0x59037C81u;
		const wchar_t *titleStr = plugin->GetString(IDParam(titleHash));
		if (titleStr != NULL)
			titleText->SetString(wstring(titleStr, sce_paf_wcslen(titleStr)));
	}

	ui::Widget *subTitle = page->FindChild(
		IDParam("text_list_view_correspondent_list_title"), 0);
	if (subTitle != NULL && subTitle->IsInherit(ui::Text::TypeName())) {
		subTitle->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(subTitle, 150.0f);
	}

	ui::Widget *closeBtn = page->FindChild(IDParam("button_close_menu"), 0);
	if (closeBtn != NULL) {
		if (directOpen) {
			closeBtn->SetGestureMask(0xFFFFFFFFu, true);
			if (closeListener != NULL)
				closeBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					closeListener, false);
			ApplyWidgetShowTransition(closeBtn, 150.0f);
		} else {
			closeBtn->SetGestureMask(0u, true);
			ApplyWidgetHideTransition(closeBtn, 0.0f);
		}
	}

	ui::Widget *backBtn = page->FindChild(IDParam("corner_button_back"), 0);
	if (backBtn != NULL) {
		if (!directOpen) {
			backBtn->SetGestureMask(0xFFFFFFFFu, true);
			if (backListener != NULL)
				backBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
					backListener, false);
			ScePafWidget_F1176ACC(backBtn, common::transition::Type_Popup4,
				0.0f, NULL, NULL);
		} else {
			backBtn->SetGestureMask(0u, true);
			ApplyWidgetHideTransition(backBtn, 0.0f);
		}
	}

	ui::Widget *busyW = page->FindChild(IDParam("correspondent_list_busyindicator"), 0);
	if (busyW != NULL && busyW->IsInherit(ui::BusyIndicator::TypeName())) {
		ui::BusyIndicator *busy = (ui::BusyIndicator *)busyW;
		busy->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(busy, 150.0f);
		busy->Start();
	}

	ui::Widget *listW = page->FindChild(IDParam("list_view_top_menu"), 0);
	if (listW != NULL && listW->IsInherit(ui::ListView::TypeName())) {
		listW->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(listW, 150.0f);
	}
}

/*
 * Manual viewer page chrome builder matching Sony 0x8100E14C / 0x8100E7B4:
 * opens header/footer templates, configures corner_button_back, and prepares
 * manual_scrollview + manual_area bounds and gesture masks.
 */
void PocketStationSetupManualPageChrome(Plugin *plugin, ui::Widget *page,
	ui::EventListener *backListener)
{
	if (plugin == NULL || page == NULL)
		return;

	Plugin::TemplateOpenParam tplParam;
	plugin->TemplateOpen(page, IDParam("plane_page_header_template"), tplParam);
	plugin->TemplateOpen(page, IDParam("plane_page_footer_template"), tplParam);

	ui::Widget *titleText = page->FindChild(IDParam("text_top_menu_title"), 0);
	if (titleText != NULL && titleText->IsInherit(ui::Text::TypeName())) {
		const wchar_t *manualStr = plugin->GetString(IDParam(0xA9E83F11u));
		if (manualStr != NULL)
			titleText->SetString(wstring(manualStr, sce_paf_wcslen(manualStr)));
	}

	ui::Widget *closeBtn = page->FindChild(IDParam("button_close_menu"), 0);
	if (closeBtn != NULL)
		ApplyWidgetHideTransition(closeBtn, 0.0f);

	ui::Widget *backBtn = page->FindChild(IDParam("corner_button_back"), 0);
	if (backBtn != NULL) {
		backBtn->SetGestureMask(0xFFFFFFFFu, true);
		if (backListener != NULL)
			backBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				backListener, false);
		ScePafWidget_F1176ACC(backBtn, common::transition::Type_Popup4,
			0.0f, NULL, NULL);
	}

	ui::Widget *scrollW = page->FindChild(IDParam("manual_scrollview"), 0);
	if (scrollW != NULL && scrollW->IsInherit(ui::ScrollView::TypeName())) {
		ui::ScrollView *sv = (ui::ScrollView *)scrollW;
		math::v4 svSize = *sv->GetSize(0);
		if (svSize.extract_x() > 0.0f && svSize.extract_y() > 0.0f)
			sv->SetMinViewSize(math::v2(svSize.extract_x(), svSize.extract_y()));
		sv->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(sv, 200.0f);
	}

	ui::Widget *areaW = page->FindChild(IDParam("manual_area"), 0);
	if (areaW != NULL && areaW->IsInherit(ui::Plane::TypeName())) {
		areaW->SetGestureMask(0xFFFFFFFFu, true);
		areaW->SetMetaAlpha(1.0f);
		ApplyWidgetShowTransition(areaW, 200.0f);
	}
}

/*
 * Animated header & list push transition matching Sony 0x8100126E:
 * slides outPage header + list_view_top_menu left and fades in inPage header + list.
 */
void PocketStationAnimateHeaderAndListPush(ui::Widget *outPage, ui::Widget *inPage,
	float durationMs)
{
	if (outPage != NULL) {
		ScePafWidget_A96A0B4A(outPage, 1);
		ui::Widget *outHeader = outPage->FindChild(IDParam("plane_top_menu_header"), 0);
		if (outHeader != NULL && outHeader->IsInherit(ui::Plane::TypeName())) {
			math::v4 curPos = outHeader->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			outHeader->SetPos(math::v4(curPos.extract_x() - kSlideOffsetX,
				curPos.extract_y(), 0.0f, 0.0f), posTimer);
			Timer *alphaTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			outHeader->SetMetaAlpha(0.0f, alphaTimer);
		}
		ui::Widget *outList = outPage->FindChild(IDParam("list_view_top_menu"), 0);
		if (outList != NULL && outList->IsInherit(ui::ListView::TypeName())) {
			math::v4 curPos = outList->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			outList->SetPos(math::v4(curPos.extract_x() - kSlideOffsetX,
				curPos.extract_y(), 0.0f, 0.0f), posTimer);
			Timer *alphaTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			outList->SetMetaAlpha(0.0f, alphaTimer);
		}
	}

	if (inPage != NULL) {
		ui::Widget *inHeader = inPage->FindChild(IDParam("plane_top_menu_header"), 0);
		if (inHeader != NULL && inHeader->IsInherit(ui::Plane::TypeName())) {
			math::v4 targetPos = inHeader->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			inHeader->SetPos(math::v4(targetPos.extract_x() + kSlideOffsetX,
				targetPos.extract_y(), 0.0f, 0.0f));
			inHeader->SetMetaAlpha(0.0f);
			Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inHeader->SetPos(targetPos, posTimer);
			Timer *alphaTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inHeader->SetMetaAlpha(1.0f, alphaTimer);
			ApplyWidgetShowTransition(inHeader, durationMs);
		}
		ui::Widget *inList = inPage->FindChild(IDParam("list_view_top_menu"), 0);
		if (inList != NULL && inList->IsInherit(ui::ListView::TypeName())) {
			math::v4 targetPos = inList->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			inList->SetPos(math::v4(targetPos.extract_x() + kSlideOffsetX,
				targetPos.extract_y(), 0.0f, 0.0f));
			inList->SetMetaAlpha(0.0f);
			Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inList->SetPos(targetPos, posTimer);
			Timer *alphaTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inList->SetMetaAlpha(1.0f, alphaTimer);
			ApplyWidgetShowTransition(inList, durationMs);
		}
		ScePafWidget_A96A0B4A(inPage, -1);
	}
}

/*
 * Animated header & list pop transition matching Sony 0x81001E58:
 * restores back_ground_page_id header & list back into viewport and unlocks input.
 */
void PocketStationAnimateHeaderAndListPop(ui::Widget *outPage, ui::Widget *inPage,
	const char *pageId, float durationMs)
{
	if (outPage != NULL) {
		ScePafWidget_A96A0B4A(outPage, 1);
		ui::Widget *outHeader = outPage->FindChild(IDParam("plane_top_menu_header"), 0);
		if (outHeader != NULL && outHeader->IsInherit(ui::Plane::TypeName())) {
			math::v4 curPos = outHeader->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			outHeader->SetPos(math::v4(curPos.extract_x() + kSlideOffsetX,
				curPos.extract_y(), 0.0f, 0.0f), posTimer);
			Timer *alphaTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			outHeader->SetMetaAlpha(0.0f, alphaTimer);
		}
		ApplyWidgetHideTransition(outPage, durationMs);
	}

	if (inPage != NULL) {
		bool isRootPage = (pageId != NULL &&
			sce_paf_strcmp(pageId, "back_ground_page_id") == 0);
		ui::Widget *inHeader = inPage->FindChild(IDParam("plane_top_menu_header"), 0);
		if (inHeader != NULL && inHeader->IsInherit(ui::Plane::TypeName())) {
			Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inHeader->SetPos(math::v4(0.0f, isRootPage ? 0.0f : kHeaderSlideOffsetY,
				0.0f, 0.0f), posTimer);
			Timer *alphaTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inHeader->SetMetaAlpha(1.0f, alphaTimer);
		}
		ui::Widget *inList = inPage->FindChild(IDParam("list_view_top_menu"), 0);
		if (inList != NULL && inList->IsInherit(ui::ListView::TypeName())) {
			Timer *posTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inList->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), posTimer);
			Timer *alphaTimer = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			inList->SetMetaAlpha(1.0f, alphaTimer);
		}
		ApplyWidgetShowTransition(inPage, durationMs);
		ScePafWidget_A96A0B4A(inPage, -1);
	}
}

/*
 * Simultaneous multi-widget show/hide animation matching Sony 0x810024DE.
 */
void PocketStationAnimateMultiWidgetVisibility(ui::Widget *page, bool show,
	bool includeBackground, float durationMs)
{
	if (page == NULL)
		return;

	static const char *const kChildNames[] = {
		"plane_top_menu_header",
		"text_top_menu_title",
		"button_close_menu",
		"corner_button_back",
		"list_view_top_menu",
		"correspondent_list_busyindicator",
		"text_list_view_correspondent_list_title",
		"manual_scrollview",
		"manual_area"
	};

	if (includeBackground) {
		ui::Widget *bg = page->FindChild(IDParam("plane_back_ground"), 0);
		if (bg != NULL) {
			if (show)
				ApplyWidgetShowTransition(bg, durationMs);
			else
				ApplyWidgetHideTransition(bg, durationMs);
		}
	}

	for (size_t idx = 0; idx < sizeof(kChildNames) / sizeof(kChildNames[0]); ++idx) {
		ui::Widget *child = page->FindChild(IDParam(kChildNames[idx]), 0);
		if (child == NULL)
			continue;
		if (show) {
			ApplyWidgetShowTransition(child, durationMs);
			Timer *t = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			child->SetMetaAlpha(1.0f, t);
		} else {
			Timer *t = new Timer(durationMs, Timer::FUNC_LINEAR, 0, -1, NULL);
			child->SetMetaAlpha(0.0f, t);
			ApplyWidgetHideTransition(child, durationMs);
		}
	}
}

/*
 * Correspondent scan state transitions matching Sony 0x81004BE4 / 0x81005444 / 0x8100572E.
 */
void PocketStationOnCorrespondentScanStarted(ui::Widget *page, ui::Widget *listWidget,
	const wstring &statusText)
{
	if (page == NULL)
		return;
	ScePafWidget_A96A0B4A(page, 1);

	ui::Widget *busyW = page->FindChild(IDParam("correspondent_list_busyindicator"), 0);
	if (busyW != NULL && busyW->IsInherit(ui::BusyIndicator::TypeName())) {
		ui::BusyIndicator *busy = (ui::BusyIndicator *)busyW;
		Timer *fadeIn = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		busy->SetMetaAlpha(1.0f, fadeIn);
		ApplyWidgetShowTransition(busy, 150.0f);
		busy->Start();
	}

	ui::Widget *titleW = page->FindChild(
		IDParam("text_list_view_correspondent_list_title"), 0);
	if (titleW != NULL && titleW->IsInherit(ui::Text::TypeName()) && statusText.size() != 0)
		titleW->SetString(statusText);

	if (listWidget != NULL && listWidget->IsInherit(ui::ListView::TypeName())) {
		Timer *dimTimer = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		listWidget->SetMetaAlpha(0.5f, dimTimer);
	}

	page->SetTimerListener(kScanTimerId, 10000.0f,
		new ui::EventCBListener(OnScanWatchdogTimer, NULL));
	ScePafWidget_A96A0B4A(page, -1);
}

void PocketStationOnCorrespondentScanStopped(ui::Widget *page, ui::Widget *listWidget,
	SceUInt32 peerCount, const wstring &emptyText)
{
	if (page == NULL)
		return;
	ScePafWidget_A96A0B4A(page, 1);
	page->KillTimer(kScanTimerId);

	ui::Widget *busyW = page->FindChild(IDParam("correspondent_list_busyindicator"), 0);
	if (busyW != NULL && busyW->IsInherit(ui::BusyIndicator::TypeName())) {
		ui::BusyIndicator *busy = (ui::BusyIndicator *)busyW;
		busy->Stop();
		Timer *fadeOut = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		busy->SetMetaAlpha(0.0f, fadeOut);
		ApplyWidgetHideTransition(busy, 150.0f);
	}

	ui::Widget *titleW = page->FindChild(
		IDParam("text_list_view_correspondent_list_title"), 0);
	if (titleW != NULL && titleW->IsInherit(ui::Text::TypeName())) {
		if (peerCount == 0 && emptyText.size() != 0)
			titleW->SetString(emptyText);
	}

	if (listWidget != NULL && listWidget->IsInherit(ui::ListView::TypeName())) {
		Timer *restoreTimer = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		listWidget->SetMetaAlpha(1.0f, restoreTimer);
	}
	ScePafWidget_A96A0B4A(page, -1);
}

void PocketStationOnCorrespondentScanComplete(ui::Widget *page,
	const vector<PocketStationCorrespondentEntry> &peers, const wstring &headerText)
{
	if (page == NULL)
		return;
	ScePafWidget_A96A0B4A(page, 1);
	page->KillTimer(kScanTimerId);

	ui::Widget *busyW = page->FindChild(IDParam("correspondent_list_busyindicator"), 0);
	if (busyW != NULL && busyW->IsInherit(ui::BusyIndicator::TypeName())) {
		ui::BusyIndicator *busy = (ui::BusyIndicator *)busyW;
		busy->Stop();
		Timer *fadeOut = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		busy->SetMetaAlpha(0.0f, fadeOut);
	}

	ui::Widget *titleW = page->FindChild(
		IDParam("text_list_view_correspondent_list_title"), 0);
	if (titleW != NULL && titleW->IsInherit(ui::Text::TypeName()) && headerText.size() != 0)
		titleW->SetString(headerText);

	ui::Widget *listW = page->FindChild(IDParam("list_view_top_menu"), 0);
	if (listW != NULL && listW->IsInherit(ui::ListView::TypeName())) {
		ui::ListView *lv = (ui::ListView *)listW;
		SceInt32 curCount = lv->GetCellNum(0);
		SceInt32 targetCount = (SceInt32)peers.size();
		if (curCount < targetCount)
			lv->InsertCell(0, curCount, (uint32_t)(targetCount - curCount));
		else if (curCount > targetCount)
			lv->DeleteCell(0, targetCount, (uint32_t)(curCount - targetCount));
		Timer *fadeIn = new Timer(150.0f, Timer::FUNC_LINEAR, 0, -1, NULL);
		lv->SetMetaAlpha(1.0f, fadeIn);
	}
	ScePafWidget_A96A0B4A(page, -1);
}

/*
 * Corner back button and ListView item dimming sync matching Sony 0x81005B22 / 0x8100B7D2.
 */
void PocketStationUpdateCornerBackAndItems(ui::Widget *page, ui::Widget *listWidget,
	bool enableBack, bool dimItems)
{
	if (page == NULL)
		return;

	ui::Widget *backW = page->FindChild(IDParam("corner_button_back"), 0);
	if (backW != NULL && backW->IsInherit(ui::CornerButton::TypeName())) {
		backW->SetGestureMask(enableBack ? 0xFFFFFFFFu : 0u, true);
		if (enableBack) {
			ScePafWidget_F1176ACC(backW, common::transition::Type_Popup4,
				0.0f, NULL, NULL);
		} else {
			ApplyWidgetHideTransition(backW, 150.0f);
		}
	}

	ui::Widget *closeW = page->FindChild(IDParam("button_close_menu"), 0);
	if (closeW != NULL) {
		closeW->SetGestureMask(dimItems ? 0u : 0xFFFFFFFFu, true);
		closeW->SetMetaAlpha(dimItems ? 0.35f : 1.0f);
	}

	if (listWidget != NULL && listWidget->IsInherit(ui::ListView::TypeName())) {
		ui::ListView *lv = (ui::ListView *)listWidget;
		SceInt32 cellCount = lv->GetCellNum(0);
		float itemAlpha = dimItems ? 0.35f : 1.0f;
		for (SceInt32 idx = 0; idx < cellCount; ++idx) {
			ui::ListItem *item = lv->GetListItem(0, idx);
			if (item == NULL)
				continue;
			item->SetMetaAlpha(itemAlpha);
			ui::Widget *btn = item->FindChild(IDParam("list_item_button"), 0);
			if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
				btn->SetGestureMask(dimItems ? 0u : 0xFFFFFFFFu, true);
		}
	}
}

/*
 * Dedicated Sony CommonGuiDialog prompt builders matching 0x81005E10..0x8100702E,
 * 0x8100AC50, and 0x8100ED18.
 */
SceInt32 PocketStationShowPluginErrorDialog(Plugin *plugin, SceInt32 errorCode,
	SceUInt32 customMsgHash, CommonGuiDialogHandler *handler)
{
	CommonGuiMessageDialogParam dlgParam;
	dlgParam.type = errorCode;
	dlgParam.resourcePlugin = plugin;
	if (plugin != NULL && customMsgHash != 0) {
		const wchar_t *msgStr = plugin->GetString(IDParam(customMsgHash));
		if (msgStr != NULL)
			dlgParam.message.assign(msgStr, sce_paf_wcslen(msgStr));
	}
	dlgParam.handler = handler;
	return SceCommonGuiDialog_20B141F1(&dlgParam);
}

SceInt32 PocketStationShowErrorWithPluginRes(Plugin *plugin, SceInt32 errorCode,
	CommonGuiDialogHandler *handler)
{
	CommonGuiMessageDialogParam dlgParam;
	dlgParam.type = errorCode;
	dlgParam.resourcePlugin = plugin;
	return SceCommonGuiDialog_A6422883(plugin, &dlgParam, handler, NULL);
}

SceInt32 PocketStationShowIconConfirmDialog(Plugin *plugin, SceUInt32 msgResHash,
	const char *iconTexName, bool yesNo, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	CommonGuiLayoutDialogParam dlgParam;
	const wchar_t *msgStr = plugin->GetString(IDParam(msgResHash));
	if (msgStr != NULL)
		dlgParam.text.assign(msgStr, sce_paf_wcslen(msgStr));
	if (iconTexName != NULL) {
		intrusive_ptr<graph::Surface> iconTex =
			plugin->GetTexture(IDParam(iconTexName));
		dlgParam.image = iconTex;
	}
	dlgParam.layout = yesNo ? SceCommonGuiDialog_6CD802FC : SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PocketStationShowPeerConnectPrompt(Plugin *plugin, SceUInt32 msgResHash,
	const wstring &peerName, const wstring &gameTitle, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	wstring displayPeer = PocketStationFormatParenthesized(peerName, gameTitle);
	const wchar_t *fmtStr = plugin->GetString(IDParam(msgResHash));
	wstring formatted = (fmtStr != NULL)
		? PocketStationFormatPercent1(fmtStr, displayPeer) : displayPeer;

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = formatted;
	dlgParam.layout = SceCommonGuiDialog_6CD802FC;
	dlgParam.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PocketStationShowPeerDisconnectPrompt(Plugin *plugin, SceUInt32 msgResHash,
	const wstring &peerName, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	const wchar_t *fmtStr = plugin->GetString(IDParam(msgResHash));
	wstring formatted = (fmtStr != NULL)
		? PocketStationFormatPercent1(fmtStr, peerName) : peerName;

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = formatted;
	dlgParam.layout = SceCommonGuiDialog_6CD802FC;
	dlgParam.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PocketStationShowResetDevicePrompt(Plugin *plugin, SceUInt32 msgResHash,
	const wstring &deviceName, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	const wchar_t *fmtStr = plugin->GetString(IDParam(msgResHash));
	wstring formatted = (fmtStr != NULL)
		? PocketStationFormatPercent1(fmtStr, deviceName) : deviceName;

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = formatted;
	dlgParam.layout = SceCommonGuiDialog_6CD802FC;
	dlgParam.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PocketStationShowScreenshotNoticeDialog(Plugin *plugin, SceUInt32 msgResHash,
	const wstring &filePath, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	const wchar_t *fmtStr = plugin->GetString(IDParam(msgResHash));
	wstring formatted = (fmtStr != NULL)
		? PocketStationFormatPercent1(fmtStr, filePath) : filePath;

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = formatted;
	dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PocketStationShowMemoryFullDialog(Plugin *plugin, SceUInt32 msgResHash,
	SceUInt32 freeBlocks, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	char blocksAscii[32];
	sce_paf_snprintf(blocksAscii, sizeof(blocksAscii), "%u", freeBlocks);
	const wchar_t *fmtStr = plugin->GetString(IDParam(msgResHash));
	wstring formatted = (fmtStr != NULL)
		? PocketStationFormatPercent1Ascii(fmtStr, blocksAscii) : wstring();

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = formatted;
	dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}

SceInt32 PocketStationShowIrTimeoutDialog(Plugin *plugin, SceUInt32 msgResHash,
	const wstring &peerName, CommonGuiDialogHandler *handler)
{
	if (plugin == NULL)
		return -1;
	const wchar_t *fmtStr = plugin->GetString(IDParam(msgResHash));
	wstring formatted = (fmtStr != NULL)
		? PocketStationFormatPercent1(fmtStr, peerName) : peerName;

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.text = formatted;
	dlgParam.layout = SceCommonGuiDialog_AF75CA6D;
	dlgParam.handler = handler;
	return SceCommonGuiDialog_CCFCD9A6(&dlgParam);
}
