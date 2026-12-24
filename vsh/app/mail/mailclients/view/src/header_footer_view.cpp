/*
 * HeaderFooterView (0x810276B0..0x81029C44).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <common/transition.h>
#include <graphics/drawobj/draw_obj.h>
#include <std/stdio.h>
#include <widget/w_scene.h>
#include "view/include/header_footer_view.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

static const math::v4 s_cornerButtonColor(0.373f, 0.008f, 0.788f, 0.8f);

HeaderFooterView::HeaderFooterView()
	: m_cornerButtons()
	, m_sidebar(NULL)
	, m_writeMessageBg(NULL)
	, m_footer(NULL)
	, m_headers()
	, m_updateState(UPDATE_STATE_NONE)
	, m_isUpdating(false)
	, m_updateTimerId(0)
	, m_updateText()
{
	m_viewFlags |= 0x10000000;
}

HeaderFooterView::~HeaderFooterView()
{
}

int32_t HeaderFooterView::OnEvent(intrusive_ptr<MailEvent>)
{
	return 0;
}

int32_t HeaderFooterView::Do(int32_t, ui::Handler *, ui::Event *)
{
	return 0;
}

static inline void ShowCornerButton(ui::Widget *button)
{
	ScePafWidget_44B22ACA(button, transition::Type_Reset, 0.0f, NULL, NULL);
	ScePafCommon_6CF3A3C8(1.0f, button, transition::Type_Popup5, false, false);
}

static inline void HideCornerButton(ui::Widget *button)
{
	ScePafWidget_F1176ACC(button, transition::Type_Reset, 0.0f, NULL, NULL);
	ScePafCommon_B48C9BDC(1.0f, button, transition::Type_Popup5, false, false);
}

ui::Widget *HeaderFooterView::OpenCornerButton(int32_t side, const IDParam &templateId,
					       const IDParam &buttonId,
					       ui::EventListener *listener)
{
	map<int32_t, CornerButtonEntry>::iterator it = m_cornerButtons.find(side);

	if (it != m_cornerButtons.end()) {
		if (it->second.button != NULL)
			ShowCornerButton(it->second.button);
		it->second.button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, listener, true);
		return it->second.button;
	}

	ui::Widget *button = NULL;
	switch (side) {
	case 0:
	case 1:
		if (OpenTemplate(m_sidebar, templateId) != 0)
			return NULL;
		button = m_sidebar->FindChild(buttonId, 0);
		if (button == NULL || !button->IsInherit(ui::CornerButton::TypeName()))
			return NULL;

		graph::DrawObj *drawObj = button->GetDrawObj(0);
		if (drawObj != NULL)
			drawObj->SetColor(s_cornerButtonColor);
		if (button != NULL) {
			ShowCornerButton(button);

			CornerButtonEntry entry;
			entry.templateId = templateId;
			entry.buttonId = buttonId;
			entry.button = button;
			m_cornerButtons[side] = entry;
			button->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, listener, true);
		}
		break;
	}
	return button;
}

void HeaderFooterView::SetCornerButtonsVisible(bool visible)
{
	if (visible) {
		for (map<int32_t, CornerButtonEntry>::iterator it = m_cornerButtons.begin();
		     it != m_cornerButtons.end(); ++it) {
			if (it->second.button != NULL)
				ShowCornerButton(it->second.button);
		}
	} else {
		for (map<int32_t, CornerButtonEntry>::iterator it = m_cornerButtons.begin();
		     it != m_cornerButtons.end(); ++it) {
			if (it->second.button != NULL)
				HideCornerButton(it->second.button);
		}
	}
}

void HeaderFooterView::SetCornerButtonVisible(int32_t side, bool visible)
{
	map<int32_t, CornerButtonEntry>::iterator it = m_cornerButtons.find(side);

	if (it != m_cornerButtons.end()) {
		ui::Widget *button = it->second.button;
		if (visible) {
			if (button != NULL)
				ShowCornerButton(button);
		} else {
			if (button != NULL)
				HideCornerButton(button);
		}
	}
}

void HeaderFooterView::SetCornerButtonGlow(int32_t side, bool glow)
{
	map<int32_t, CornerButtonEntry>::iterator it = m_cornerButtons.find(side);

	if (it != m_cornerButtons.end()) {
		ui::ButtonBase *button = static_cast<ui::ButtonBase *>(it->second.button);
		if (glow)
			button->SetGlowAnim(ui::ButtonBase::GLOW_PULSE, true);
		else
			button->SetGlowAnim(ui::ButtonBase::GLOW_OFF, true);
	}
}

void HeaderFooterView::LockInput()
{
	ScePafWidget_A96A0B4A(m_sidebar, 1);
}

void HeaderFooterView::UnlockInput()
{
	ScePafWidget_A96A0B4A(m_sidebar, -1);
}

void HeaderFooterView::DisableInput()
{
	SetWidgetInputEnabled(m_sidebar, false);
}

void HeaderFooterView::EnableInput()
{
	SetWidgetInputEnabled(m_sidebar, true);
}

ui::Widget *HeaderFooterView::OpenFloatingHeader(const IDParam &templateId, const IDParam &id,
						 const char *name)
{
	if (m_sidebar == NULL || OpenTemplate(m_sidebar, templateId) != 0)
		return NULL;

	ui::Plane *header = FindWidget<ui::Plane>(m_sidebar, id);
	header->SetAnchor(header->m_anchor_x, 2, header->m_anchor_z, NULL);

	math::v4 pos = header->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	pos.set_y(pos.extract_y() - 32.0f);
	SetWidgetPos(m_sidebar, id, pos);
	header->m_name.SetID(name);
	return header;
}

ui::Widget *HeaderFooterView::GetHeader(int32_t viewId)
{
	map<int32_t, HeaderEntry>::iterator it = m_headers.find(viewId);

	if (it == m_headers.end())
		return NULL;
	return it->second.header;
}

ui::Widget *HeaderFooterView::OpenWriteMessageBg()
{
	if (m_sidebar == NULL)
		return NULL;

	if (m_writeMessageBg == NULL) {
		OpenTemplate(m_sidebar, IDParam(rco::template_write_message));
		m_writeMessageBg =
			FindWidget<ui::Plane>(m_sidebar, IDParam(rco::plane_write_message_bg));
	}
	return m_writeMessageBg;
}

ui::Widget *HeaderFooterView::OpenFooter()
{
	if (m_sidebar == NULL)
		return NULL;

	if (m_footer == NULL) {
		Plugin *plugin = PsnMailPlugin::GetInstance()->m_plugin;

		OpenTemplate(m_sidebar, IDParam(rco::template_mail_footer));
		m_footer = FindWidget<ui::Plane>(m_sidebar, IDParam(rco::mail_footer));

		ui::Button *cancel = FindWidget<ui::Button>(m_footer, IDParam(rco::button_footer_left));
		if (cancel == NULL)
			return NULL;
		cancel->SetString(plugin->GetString(IDParam(rco::msg_cancel_vb)));

		ui::Button *selectAll = FindWidget<ui::Button>(m_footer, IDParam(0x2FFB9B42u));
		if (selectAll == NULL)
			return NULL;
		selectAll->SetString(plugin->GetString(IDParam(rco::msg_select_all)));

		ui::Button *remove =
			FindWidget<ui::Button>(m_footer, IDParam(rco::button_footer_right));
		if (remove == NULL)
			return NULL;
		remove->SetString(plugin->GetString(IDParam(rco::msg_delete)));
	}
	return m_footer;
}

/* The notice that the update failed, in place of the header's title for a while */
void HeaderFooterView::ShowUpdateResult(ui::Widget *header, ui::Widget *title)
{
	if (header == NULL)
		return;

	ui::Widget *notice = header->FindChild(IDParam(0xC98E2C3Cu), 0);
	if (notice != NULL) {
		Timer *timer = new Timer(200.0f);
		if (timer != NULL)
			notice->Show(transition::Type_Reset, timer, NULL, 0.0f);
	}
	if (title != NULL) {
		Timer *timer = new Timer(200.0f);
		if (timer != NULL)
			title->Hide(transition::Type_Reset, timer, NULL, 0.0f);
	}
}

void HeaderFooterView::HideUpdateResult(ui::Widget *header, ui::Widget *title)
{
	if (header == NULL)
		return;

	ui::Widget *notice = header->FindChild(IDParam(0xC98E2C3Cu), 0);
	if (notice != NULL) {
		Timer *timer = new Timer(200.0f);
		if (timer != NULL)
			notice->Hide(transition::Type_Reset, timer, NULL, 0.0f);
	}
	if (title != NULL) {
		Timer *timer = new Timer(200.0f);
		if (timer != NULL)
			title->Show(transition::Type_Reset, timer, NULL, 0.0f);
	}
}

void HeaderFooterView::EndUpdate(bool succeeded, const wstring &text)
{
	if (PsnMailPlugin::GetInstance()->m_receiveTaskMgr->HasBlockingTask())
		return;

	for (map<int32_t, HeaderEntry>::iterator it = m_headers.begin(); it != m_headers.end();
	     ++it) {
		ui::Widget *header = it->second.header;

		if (header == NULL)
			continue;
		StopUpdateIndicator(header, IDParam(rco::plane_update_indicator),
				    IDParam(rco::button_update_indicator_base));
		if (succeeded) {
			HideUpdateResult(header, it->second.title);

			wstring info(text);
			if (text.size() == 0)
				info = m_updateText;
			if (info.size() != 0) {
				SetWidgetText(header, IDParam(rco::header_info), info);
				ShowWidget(header, IDParam(rco::header_info), true);
			}
			ShowWidget(header, IDParam(0x78E3218Au), true);
			ShowWidget(header, IDParam(0x0C2BB91Fu), true);
			m_updateState = UPDATE_STATE_NONE;
		} else {
			m_updateText = L"";
			HideWidget(header, IDParam(rco::header_info), true);
			HideWidget(header, IDParam(0x78E3218Au), true);
			HideWidget(header, IDParam(0x0C2BB91Fu), true);
			ShowUpdateResult(header, it->second.title);
			m_updateState = UPDATE_STATE_RESULT;
		}
	}

	if (m_updateState == UPDATE_STATE_RESULT) {
		m_updateTimerId = reinterpret_cast<int32_t>(m_page);
		m_page->SetTimeoutEvent(m_updateTimerId, 3000.0f, OnUpdateResultTimeout, this);
	}
	if (succeeded && text.size() != 0)
		m_updateText = text;
}

void HeaderFooterView::HideUpdateResults()
{
	if (m_updateState != UPDATE_STATE_RUNNING)
		m_updateState = UPDATE_STATE_DONE;

	for (map<int32_t, HeaderEntry>::iterator it = m_headers.begin(); it != m_headers.end(); ++it)
		HideUpdateResult(it->second.header, it->second.title);
}

void HeaderFooterView::BeginUpdate()
{
	for (map<int32_t, HeaderEntry>::iterator it = m_headers.begin(); it != m_headers.end();
	     ++it) {
		ui::Widget *header = it->second.header;

		if (header != NULL) {
			StartUpdateIndicator(header, IDParam(rco::plane_update_indicator),
					     IDParam(rco::button_update_indicator_base));
			HideWidget(header, IDParam(rco::header_info), true);
			HideWidget(header, IDParam(0x78E3218Au), true);
			HideWidget(header, IDParam(0x0C2BB91Fu), true);
			m_updateState = UPDATE_STATE_RUNNING;
		}
	}

	if (m_updateTimerId != 0) {
		m_page->KillTimeoutEvent(m_updateTimerId);
		m_updateTimerId = 0;
		HideUpdateResults();
	}
}

void HeaderFooterView::RegisterHeader(int32_t viewId, ui::Widget *header, ui::Widget *title,
				      bool hasMemberCount)
{
	if (header == NULL)
		return;

	OpenTemplate(header, IDParam(0x7CC97E44u));
	OpenTemplate(header, IDParam(rco::template_header_info));
	if (viewId == 3 || !hasMemberCount)
		DestroyChildWidget(header, IDParam(0xA3087B5Bu));
	OpenTemplate(header, IDParam(rco::template_update_indicator));

	SetWidgetVisible(header, IDParam(rco::header_info), false);
	SetWidgetVisible(header, IDParam(0x78E3218Au), false);
	SetWidgetVisible(header, IDParam(0x0C2BB91Fu), false);
	SetWidgetVisible(header, IDParam(0xC98E2C3Cu), false);

	ui::Plane *indicator = FindWidget<ui::Plane>(header, IDParam(rco::plane_update_indicator));
	if (indicator == NULL)
		return;
	indicator->m_hit_detect_mode = 2;
	indicator->m_hit_detect_b_mode = 2;

	/* the message list and the message itself share one header */
	if (viewId == 7 || viewId == 8) {
		HeaderEntry &listEntry = m_headers[7];
		listEntry.header = header;
		listEntry.title = title;
		HeaderEntry &readEntry = m_headers[8];
		readEntry.header = header;
		readEntry.title = title;
	} else {
		HeaderEntry &entry = m_headers[viewId];
		entry.header = header;
		entry.title = title;
	}

	switch (m_updateState) {
	case UPDATE_STATE_NONE:
		EndUpdate(true, m_updateText);
		break;
	case UPDATE_STATE_RUNNING:
		BeginUpdate();
		break;
	case UPDATE_STATE_RESULT:
		EndUpdate(false, L"");
		break;
	case UPDATE_STATE_DONE:
		EndUpdate(true, L"");
		break;
	}
}

const wstring &HeaderFooterView::GetUpdateText() const
{
	return m_updateText;
}

void HeaderFooterView::SetMemberCount(int32_t count)
{
	char text[0x80];

	sce_paf_snprintf(text, sizeof(text), "%d", count);
	for (map<int32_t, HeaderEntry>::iterator it = m_headers.begin(); it != m_headers.end(); ++it)
		SetWidgetText(it->second.header, IDParam(0x0C2BB91Fu), string(text));
}

ui::Button *HeaderFooterView::GetUpdateButton(int32_t viewId)
{
	map<int32_t, HeaderEntry>::iterator it = m_headers.find(viewId);

	if (it == m_headers.end())
		return NULL;
	return FindWidget<ui::Button>(it->second.header, IDParam(rco::button_update_indicator_base));
}

/* The keys move the focus between the update button and the option button beside it */
void HeaderFooterView::LinkUpdateButtonFocus(int32_t viewId)
{
	ui::Button *update = GetUpdateButton(viewId);
	ui::Button *option = FindWidget<ui::Button>(m_sidebar, IDParam(rco::button_Email_Option));

	if (update != NULL && option != NULL) {
		update->SetFocusDirectionWidget(3, option);
		option->SetFocusDirectionWidget(2, update);
	}

	ui::Widget *back = m_sidebar->FindChild(IDParam(rco::button_Email_Back), 0);
	if (back != NULL && back->IsInherit(ui::Button::TypeName()))
		ScePafWidget_EC6175D6(back, true);
}

int32_t HeaderFooterView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	{
		IDParam pageId(rco::page_sidebar);
		Plugin::PageOpenParam param;

		param.overwrite_draw_priority = 145;
		m_sidebar = PsnMailPlugin::GetInstance()->m_plugin->PageOpen(pageId, param);
	}
	m_page = m_sidebar;
	OpenFooter();
	if (m_footer != NULL)
		m_footer->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	OpenWriteMessageBg();
	if (m_writeMessageBg != NULL)
		m_writeMessageBg->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	return 1;
}

void HeaderFooterView::OnCloseDone()
{
	if (m_sidebar != NULL) {
		m_sidebar->DestroyWidget();
		m_sidebar = NULL;
	}
	m_cornerButtons.clear();
}

void HeaderFooterView::ShowHeaderInfo()
{
	for (map<int32_t, HeaderEntry>::iterator it = m_headers.begin(); it != m_headers.end();
	     ++it) {
		ui::Widget *icon = it->second.header->FindChild(IDParam(0x78E3218Au), 0);
		ui::Widget *count = it->second.header->FindChild(IDParam(0x0C2BB91Fu), 0);

		if (icon != NULL) {
			icon->Show(transition::Type_Reset, new Timer(200.0f), NULL, 0.0f);
			count->Show(transition::Type_Reset, new Timer(200.0f), NULL, 0.0f);
		}
	}
}

void HeaderFooterView::OnUpdateResultTimeout(int32_t, ui::Handler *, ui::Event *, void *userdata)
{
	HeaderFooterView *view = static_cast<HeaderFooterView *>(userdata);

	if (view != NULL) {
		view->HideUpdateResults();
		view->ShowHeaderInfo();
	}
}

} /* namespace mail */
