/*
 * VoiceMessageView (0x81029C44..0x8102C624).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <kernel/appmgr.h>
#include <framework.h>
#include <graphics/drawobj/plane_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <std/stdio.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include "common/include/util.h"
#include "view/include/header_footer_view.h"
#include "view/include/message_list_view.h"
#include "view/include/voice_message_view.h"
#include "view/include/widget_util.h"
#include "vsh/app/shell/shell_text_util.h"

using namespace paf;
using namespace paf::common;

namespace mail {

/* the picture of what goes on, the time and its bar, and the button that attaches the message */
static const uint32_t ID_VOICE_ICON = 0xD95F1EABu;
static const uint32_t ID_VOICE_TIME = 0x2AE9B9F7u;
static const uint32_t ID_VOICE_PROGRESS_BAR = 0x13214158u;
static const uint32_t ID_VOICE_ATTACH_BUTTON = 0x6CBFD76Au;
/* the picture's textures, frames of its animation */
static const uint32_t ID_TEX_RECORDING = 0xAD07BD6Cu;
static const uint32_t ID_TEX_PLAYING = 0x8FDF55E5u;
/* "%1 sec." */
static const uint32_t ID_MSG_SECONDS = 0xD956A0D8u;

enum {
	TIMER_PROGRESS = 1,
	/* the texture region of draw object 0 */
	ANIM_ICON_TEX = 0x20500
};

VoiceMessageView::VoiceMessageView() : m_path(""), m_duration(0), m_mode(MODE_RECORD)
{
}

VoiceMessageView::~VoiceMessageView()
{
}

void VoiceMessageView::StartIconAnim(const IDParam &textureId)
{
	ui::Plane *icon = FindWidget<ui::Plane>(m_page, IDParam(ID_VOICE_ICON));

	if (icon != NULL && icon->FindAnim(ANIM_ICON_TEX) == NULL) {
		SetWidgetTexture(m_page, IDParam(ID_VOICE_ICON),
				 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(textureId));
		icon->SetTexAnim(0, 4, 1, 3, 0, new Timer(1200.0f), 0, 0.0f, NULL, NULL);
	}
}

/* Back to the animation's first frame */
void VoiceMessageView::StopIconAnim(const IDParam &textureId)
{
	ui::Plane *icon = FindWidget<ui::Plane>(m_page, IDParam(ID_VOICE_ICON));

	if (icon != NULL) {
		if (icon->FindAnim(ANIM_ICON_TEX) != NULL)
			icon->KillAnim(ANIM_ICON_TEX);
		if (icon->GetDrawObj(0) != NULL &&
		    icon->GetDrawObj(0)->IsInherit(graph::PlaneObj::DrawObjType())) {
			graph::PlaneObj *plane = static_cast<graph::PlaneObj *>(icon->GetDrawObj(0));
			if (plane != NULL)
				plane->SetTexRegion(math::v4(0.0f, 0.0f, 0.25f, 1.0f));
		}
	}
	SetWidgetTexture(m_page, IDParam(ID_VOICE_ICON),
			 PsnMailPlugin::GetInstance()->m_plugin->GetTexture(textureId));
}

void VoiceMessageView::UpdateProgress(int32_t position, bool isPlaying, int32_t level,
				      bool isFinished)
{
	if (isFinished) {
		if (isPlaying) {
			SetWidgetString<ui::Button>(
				m_page, IDParam(rco::button_voice_play),
				wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(rco::msg_play))));
			EnableButton(m_page, IDParam(rco::button_voice_record), true);
			EnableButton(m_page, IDParam(ID_VOICE_ATTACH_BUTTON), true);
			ui::Button *attachButton = FindWidget<ui::Button>(m_page, IDParam(ID_VOICE_ATTACH_BUTTON));
			attachButton->SetFocus(NULL);
			StopIconAnim(IDParam(ID_TEX_PLAYING));
			SetProgressBarValue(m_page, IDParam(ID_VOICE_PROGRESS_BAR),
					    position * 100 / m_duration, true,
					    ui::ProgressBar::BAR_FORE);
			HideWidget(m_page, IDParam(ID_VOICE_PROGRESS_BAR), true, 0.0f, 200.0f);
			position = m_duration;
		} else {
			SetWidgetString<ui::Button>(
				m_page, IDParam(rco::button_voice_record),
				wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					IDParam(rco::msg_record))));
			if (m_duration != 0) {
				ShowWidget(m_page, IDParam(rco::button_voice_play), true);
				EnableButton(m_page, IDParam(ID_VOICE_ATTACH_BUTTON), true);
				ui::Button *attachButton = FindWidget<ui::Button>(m_page, IDParam(ID_VOICE_ATTACH_BUTTON));
				attachButton->SetFocus(NULL);
			}
			StopIconAnim(IDParam(ID_TEX_RECORDING));
			HideWidget(m_page, IDParam(ID_VOICE_PROGRESS_BAR), true);
		}
	} else {
		if (isPlaying) {
			if (level > 0)
				StartIconAnim(IDParam(ID_TEX_PLAYING));
		} else {
			if (level > 0)
				StartIconAnim(IDParam(ID_TEX_RECORDING));
		}
		ShowWidget(m_page, IDParam(ID_VOICE_PROGRESS_BAR), true);
		SetProgressBarValue(m_page, IDParam(ID_VOICE_PROGRESS_BAR),
				    position * 100 / m_duration, true, ui::ProgressBar::BAR_FORE);
	}

	wchar_t seconds[8];
	sce_paf_swprintf(seconds, 8, L"%d", CalcVoiceDurationSeconds(position));
	SetWidgetText(m_page, IDParam(ID_VOICE_TIME),
		      shellFormatText(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					      IDParam(ID_MSG_SECONDS)),
				      seconds));
}

int32_t VoiceMessageView::OnEvent(intrusive_ptr<MailEvent> event)
{
	switch (event->m_eventId) {
	case 1:
		PsnMailPlugin::GetInstance()->m_voiceMgr.Stop();
		break;
	case 37:
		if ((m_viewFlags & 1) != 0) {
			int32_t position = static_cast<int32_t>(event->m_valueA);
			int32_t isPlaying = static_cast<int32_t>(event->m_valueB);
			int32_t level = static_cast<int32_t>(event->m_valueC);

			if (position != 0 && level >= 0)
				UpdateProgress(position, isPlaying, level, false);
		}
		break;
	case 42:
		if ((m_viewFlags & 1) != 0) {
			int32_t position = static_cast<int32_t>(event->m_valueA);
			int32_t isPlaying = static_cast<int32_t>(event->m_valueB);

			if (isPlaying == 0)
				m_duration = position;
			if (PsnMailPlugin::GetInstance()->m_voiceMgr.GetPosition() < 0) {
				KillWidgetInterval(m_page, IDParam(ID_VOICE_TIME), TIMER_PROGRESS);
				UpdateProgress(position, isPlaying, 0, true);
			}
		}
		break;
	case 43:
		if ((m_viewFlags & 1) != 0) {
			m_duration = static_cast<int32_t>(event->m_valueA);
			SetWidgetInterval(m_page, IDParam(ID_VOICE_TIME), TIMER_PROGRESS, 10.0f,
					  VoiceMessageManager::OnTimerUpdate,
					  reinterpret_cast<void *>(
						  static_cast<int32_t>(event->m_valueB)));
		}
		break;
	case 44:
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 7, 0,
								       intrusive_ptr<RefObj>(NULL));
		break;
	}
	return 0;
}

int32_t VoiceMessageView::Do(int32_t type, ui::Handler *handler, ui::Event *)
{
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	switch (type) {
	case ui::ButtonBase::CB_BTN_DECIDE:
		switch (widget->m_name.GetIDHash()) {
		case rco::button_header_close:
			PsnMailPlugin::GetInstance()->m_voiceMgr.Cancel();
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 7, 0, intrusive_ptr<RefObj>(NULL));
			break;
		case rco::button_voice_record:
			if (PsnMailPlugin::GetInstance()->m_voiceMgr.StartRecord(
				    string(m_path.c_str())) == 0) {
				SetWidgetString<ui::Button>(
					m_page, IDParam(rco::button_voice_record),
					wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(rco::msg_stop))));
				HideWidget(m_page, IDParam(rco::button_voice_play), true);
				EnableButton(m_page, IDParam(ID_VOICE_ATTACH_BUTTON), false);
				SetProgressBarValue(m_page, IDParam(ID_VOICE_PROGRESS_BAR), 0, false,
						    ui::ProgressBar::BAR_FORE);
				StopIconAnim(IDParam(ID_TEX_RECORDING));
			} else {
				PsnMailPlugin::GetInstance()->m_voiceMgr.Stop();
				StopIconAnim(IDParam(ID_TEX_RECORDING));
			}
			break;
		case rco::button_voice_play:
			if (PsnMailPlugin::GetInstance()->m_voiceMgr.StartPlay(
				    string(m_path.c_str())) == 0) {
				SetWidgetString<ui::Button>(
					m_page, IDParam(rco::button_voice_play),
					wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						IDParam(rco::msg_stop))));
				EnableButton(m_page, IDParam(rco::button_voice_record), false);
				EnableButton(m_page, IDParam(ID_VOICE_ATTACH_BUTTON), false);
				SetProgressBarValue(m_page, IDParam(ID_VOICE_PROGRESS_BAR), 0, false,
						    ui::ProgressBar::BAR_FORE);
				StopIconAnim(IDParam(ID_TEX_PLAYING));
			} else {
				PsnMailPlugin::GetInstance()->m_voiceMgr.Stop();
				StopIconAnim(IDParam(ID_TEX_PLAYING));
			}
			break;
		case ID_VOICE_ATTACH_BUTTON:
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				52, 0, 0, intrusive_ptr<RefObj>(this));
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 7, 0, intrusive_ptr<RefObj>(NULL));
			break;
		}
		break;
	case EVENT_TEXT_LAYOUT:
		/* text that takes two lines is made smaller, and the other buttons' with it */
		if (widget->m_name.GetIDHash() == rco::button_voice_play) {
			graph::DrawObj *drawObj = widget->GetDrawObj(1);

			if (drawObj != NULL &&
			    drawObj->IsInherit(graph::TextObj::DrawObjType())) {
				graph::TextObj *text = static_cast<graph::TextObj *>(drawObj);
				uint32_t lineCount;
				float point;

				text->GetLineCount(lineCount);
				text->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, point);
				if (lineCount > 1 && point >= 18.0f) {
					point -= 2.0f;
					text->SetStyleAttribute(graph::TextStyleAttribute_Point, 0,
								0, point);
					SetWidgetTextPoint(m_page, IDParam(rco::button_voice_record),
							   graph::TextStyleAttribute_Point, 0, 0,
							   point);
					SetWidgetTextPoint(m_page, IDParam(ID_VOICE_ATTACH_BUTTON),
							   graph::TextStyleAttribute_Point, 0, 0,
							   point);
				}
			}
		}
		break;
	}
	return 0;
}

int32_t VoiceMessageView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));
	if (base == NULL)
		return 0;
	if (OpenTemplate(base, IDParam(0x27D892B2u)) != 0)
		return 0;

	m_page = FindWidget<ui::Plane>(base, IDParam(0x0E6A7BDDu));
	if (m_page == NULL)
		return 0;
	if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
		return 0;

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header == NULL)
		return 0;
	if (OpenHeaderTitle(header, IDParam(rco::msg_record_voice), true) != 0)
		return 0;
	if (OpenTemplate(header, IDParam(rco::template_header_close)) != 0)
		return 0;
	AddButtonListener(m_page, this, ui::ButtonBase::CB_BTN_DECIDE);
	static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID))->SetCornerButtonsVisible(
		false);

	m_path.assign(static_cast<const char *>(NULL), 0);
	intrusive_ptr<MessageListView> view =
		static_pointer_cast<MessageListView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(MessageListView::VIEW_ID));
	if (view.get() != NULL)
		m_path = view->GetAttachmentPath();
	m_duration = PsnMailPlugin::GetInstance()->m_voiceMgr.GetDuration(string(m_path.c_str()));

	wchar_t seconds[8];
	sce_paf_swprintf(seconds, 8, L"%d", CalcVoiceDurationSeconds(m_duration));
	SetWidgetText(m_page, IDParam(ID_VOICE_TIME),
		      shellFormatText(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					      IDParam(ID_MSG_SECONDS)),
				      seconds));

	ui::ProgressBar *bar =
		FindWidget<ui::ProgressBar>(m_page, IDParam(ID_VOICE_PROGRESS_BAR));
	bar->SetBarAnim(150.0f, 0);
	bar->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	AddWidgetEventListener(m_page, IDParam(rco::button_voice_play), EVENT_TEXT_LAYOUT, this);

	if (m_path.size() != 0) {
		m_mode = MODE_PLAY;
		SetWidgetString<ui::Text>(
			header, IDParam(rco::header_title),
			wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
				IDParam(rco::msg_play_voice))));
		HideWidget(m_page, IDParam(rco::button_voice_record), true);
		StopIconAnim(IDParam(ID_TEX_PLAYING));

		ui::Button *button =
			FindWidget<ui::Button>(m_page, IDParam(rco::button_voice_play));
		math::v4 pos = button->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(pos.extract_x() - 225.0f);
		button->SetPos(pos);
		button->SetFocus(NULL);
	} else {
		m_mode = MODE_RECORD;
		m_path = JoinPath(GetAttachDirPath().c_str(), string("attachment_tmp.3gpp"));
		EnableButton(m_page, IDParam(ID_VOICE_ATTACH_BUTTON), false);
		HideWidget(m_page, IDParam(rco::button_voice_play), true);
		StopIconAnim(IDParam(ID_TEX_RECORDING));
	}

	Framework *framework = Framework::Instance();
	if (framework != NULL && (framework->GetLocale() == Locale_PT ||
				  framework->GetLocale() == Locale_RU)) {
		SetWidgetTextPoint(m_page, IDParam(rco::button_voice_record),
				   graph::TextStyleAttribute_Point, 0, 0, 20.0f);
		SetWidgetTextPoint(m_page, IDParam(rco::button_voice_play),
				   graph::TextStyleAttribute_Point, 0, 0, 20.0f);
		SetWidgetTextPoint(m_page, IDParam(ID_VOICE_ATTACH_BUTTON),
				   graph::TextStyleAttribute_Point, 0, 0, 20.0f);
	}
	if (sceAppMgrAcquireBgmPortWithPriority(0x10000) != 0)
		return 0;
	return 1;
}

void VoiceMessageView::OnOpenDone()
{
	if (m_mode == MODE_PLAY &&
	    PsnMailPlugin::GetInstance()->m_voiceMgr.StartPlay(string(m_path.c_str())) == 0) {
		SetWidgetString<ui::Button>(m_page, IDParam(rco::button_voice_play),
					    wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
						    IDParam(rco::msg_stop))));
		EnableButton(m_page, IDParam(ID_VOICE_ATTACH_BUTTON), false);
	}
}

int32_t VoiceMessageView::OnClose(uint32_t)
{
	sceAppMgrReleaseBgmPort();
	return 1;
}

intrusive_ptr<ViewTransition> VoiceMessageView::CreateTransition(uint32_t, uint32_t toId)
{
	if (toId == GetViewId())
		return intrusive_ptr<ViewTransition>(new PageSlideInTransition(3));
	return intrusive_ptr<ViewTransition>(new PageSlideOutTransition(3));
}

} /* namespace mail */
