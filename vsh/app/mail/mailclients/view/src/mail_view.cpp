/*
 * MailView (0x8104E4C8..0x81051288).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <common/char_encoding.h>
#include <http/http.h>
#include <timer/timer.h>
#include <widget/w_plane.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "view/include/view_stack.h"
#include "view/include/header_footer_view.h"
#include "view/include/widget_util.h"
#include "controller/include/mail_tasks.h"
#include "common/include/mail_types.h"
#include "common/include/mail_dialog.h"
#include "common/include/mail_dialogs_ext.h"
#include "data/include/message_info.h"
#include "manager/include/network_mgr.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "manager/include/voice_message_mgr.h"
#include "controller/include/task_mgr.h"

using namespace paf;
using namespace paf::common;

extern "C" {
struct SceShellUtilLaunchAppParam {
	const char *cmd;
};
int32_t sceShellUtilLaunchAppRequestLaunchApp(const SceShellUtilLaunchAppParam *param);
int32_t sceAppMgrLaunchAppByUri(int32_t flags, const char *uri);
}

namespace mail {

static intrusive_ptr<GroupInfo> s_currentGroup(NULL);
static intrusive_ptr<MailTask> s_reportTask(NULL);

/* ============================================================================
 * MailView (0x8104E4C8..0x81051288)
 * ============================================================================ */

void MailView::CloseAllPopupsOrDispatch()
{
	if (PsnMailPlugin::GetInstance()->IsMainThread()) {
		PsnMailPlugin::GetInstance()->m_viewStack->CloseAllPopups();
	} else {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			8, 0, 0, intrusive_ptr<RefObj>(NULL));
	}
}

MailView::MailView()
	: MailViewObject()
	, EventListener()
	, m_page(NULL)
	, m_viewFlags(0)
{
}

MailView::~MailView()
{
}

int32_t MailView::OnEvent(intrusive_ptr<MailEvent> event)
{
	if (event->m_eventId == 58 && !(event->GetObj().get() == NULL) &&
	    event->m_valueA == (int64_t)GetViewId()) {
		ValueBox<string> *param = static_pointer_cast<ValueBox<string> >(event->GetObj()).get();

		if (param->m_value.substr(0, sce_paf_strlen("http:")) == "http:" ||
		    param->m_value.substr(0, sce_paf_strlen("https:")) == "https:") {
			SceShellUtilLaunchAppParam launch;
			launch.cmd = param->m_value.c_str();
			sceShellUtilLaunchAppRequestLaunchApp(&launch);
		} else {
			sceAppMgrLaunchAppByUri(0x20000, param->m_value.c_str());
		}
	}
	return 0;
}

void MailView::ResumeInput()
{
	intrusive_ptr<HeaderFooterView> header =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	if (header.get() != NULL)
		header->EnableInput();
	SetWidgetInputEnabled(m_page, true);
}

void MailView::ShowPage()
{
	m_viewFlags |= 1u;
	if ((m_viewFlags & 2u) != 0 && m_page != NULL) {
		m_page->Show(transition::Type_Reset, NULL, NULL, 0.0f);
		m_page->SetMetaAlpha(1.0f);
	}
}

void MailView::PauseInput()
{
	intrusive_ptr<HeaderFooterView> header =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	if (header.get() != NULL)
		header->DisableInput();
	SetWidgetInputEnabled(m_page, false);
}

void MailView::Open(uint32_t prevViewId, int64_t param, intrusive_ptr<RefObj> data)
{
	PauseInput();

	if (prevViewId == GetViewId()) {
		if ((m_viewFlags & 2u) != 0) {
			OnOpen(prevViewId, param, data);
			OnOpenDone();
			ResumeInput();
		} else {
			ResumeInput();
		}
		return;
	}

	if ((m_viewFlags & 2u) == 0 && m_page != NULL) {
		m_page->DestroyWidget();
		m_page = NULL;
	}

	ShowPage();
	OnOpen(prevViewId, param, data);

	intrusive_ptr<ViewTransition> tr = CreateTransition(prevViewId, GetViewId());
	if (tr.get() != NULL) {
		tr->m_mode = 0;
		tr->Start(this);
	} else {
		OnOpenDone();
		ResumeInput();
	}
}

void MailView::HideOrDestroyPage()
{
	if ((m_viewFlags & 2u) == 0) {
		if (m_page != NULL) {
			m_page->DestroyWidget();
			m_page = NULL;
		}
	} else if (m_page != NULL) {
		m_page->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
	}
}

void MailView::Close(uint32_t nextViewId)
{
	m_viewFlags &= ~1u;
	DeleteButtonListener(m_page, this, 0x10000008);
	OnClose(nextViewId);

	intrusive_ptr<ViewTransition> tr = CreateTransition(GetViewId(), nextViewId);
	if (tr.get() != NULL) {
		tr->m_mode = 1;
		tr->Start(this);
	} else {
		OnCloseDone();
		HideOrDestroyPage();
	}
}

void MailView::SetCurrentGroup(intrusive_ptr<GroupInfo> group)
{
	s_currentGroup = group;
}

intrusive_ptr<GroupInfo> MailView::GetCurrentGroup()
{
	return s_currentGroup;
}

void MailView::DisableInputWithHeader()
{
	ScePafWidget_A96A0B4A(m_page, 1);
	intrusive_ptr<HeaderFooterView> header =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	if (header.get() != NULL)
		header->LockInput();
}

void MailView::EnableInputWithHeader()
{
	intrusive_ptr<HeaderFooterView> header =
		static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
	if (header.get() != NULL)
		header->UnlockInput();
	ScePafWidget_A96A0B4A(m_page, -1);
}

int32_t MailView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	return 0;
}

void MailView::OnOpenDone()
{
}

int32_t MailView::OnClose(uint32_t)
{
	return 0;
}

void MailView::OnCloseDone()
{
}

intrusive_ptr<ViewTransition> MailView::CreateTransition(uint32_t, uint32_t)
{
	return intrusive_ptr<ViewTransition>(NULL);
}

void MailView::OnFadeInDoneCb(Timer *, ui::AnimListener *, void *userData, void *, void *)
{
	MailView *view = static_cast<MailView *>(userData);
	if (view != NULL && (view->m_viewFlags & 1u) != 0) {
		view->OnOpenDone();
		view->ResumeInput();
	}
}

void MailView::OnFadeOutDoneCb(Timer *, ui::AnimListener *, void *userData, void *, void *)
{
	MailView *view = static_cast<MailView *>(userData);
	if (view != NULL) {
		view->OnCloseDone();
		view->HideOrDestroyPage();
	}
}

void MailView::OnTimerOpenDoneCb(int32_t, ui::Handler *, ui::Event *, void *userData)
{
	MailView *view = static_cast<MailView *>(userData);
	if (view != NULL && (view->m_viewFlags & 1u) != 0) {
		view->OnOpenDone();
		view->ResumeInput();
	}
}

void MailView::OnTimerCloseDoneCb(int32_t, ui::Handler *, ui::Event *, void *userData)
{
	MailView *view = static_cast<MailView *>(userData);
	if (view != NULL) {
		view->OnCloseDone();
		view->HideOrDestroyPage();
	}
}

void MailView::ResetActionFlags()
{
	m_viewFlags &= ~0x10000u;
	m_viewFlags &= ~0x1000u;
	m_viewFlags &= ~0x20000u;
}

void MailView::ResetActionFlagsWithError(bool showError, int32_t errorCode)
{
	if (showError) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, (int64_t)errorCode, 0, intrusive_ptr<RefObj>(NULL));
	}
	m_viewFlags &= ~0x10000u;
	m_viewFlags &= ~0x1000u;
	m_viewFlags &= ~0x20000u;
}

void MailView::ReportMessage(intrusive_ptr<MessageInfo> msg, int32_t result)
{
	if ((m_viewFlags & 0x20000u) != 0) {
		CloseAllPopupsOrDispatch();
		m_viewFlags &= ~0x20000u;

		if (result == 0) {
			s_reportTask = GriefReportTask::Submit(GetCurrentGroup(), msg);
			if (s_reportTask.get() == NULL) {
				MailDialogBase::CloseDialogById(0x201);
				EnableInputWithHeader();
			}
		} else {
			MailDialogBase::CloseDialogById(0x201);
			EnableInputWithHeader();
			if (result >= msg_api::MSG_API_ERROR_SERVER_FIRST && result <= msg_api::MSG_API_ERROR_SERVER_LAST)
				ResetActionFlagsWithError(true, MAIL_ERROR_NET_DISCONNECTED);
			else if (result != msg_api::MSG_API_ERROR_CANCELED)
				ResetActionFlagsWithError(true, MAIL_ERROR_SEND_MESSAGE);
		}
	}
}

void MailView::LaunchUriDeferred(paf::string uri)
{
	ValueBox<string> *param = new ValueBox<string>(uri);
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(58, (int64_t)GetViewId(), 0, param);
}

void MailView::ShowAttachmentErrorIcon(int32_t errorCode)
{
	if (errorCode != 0) {
		uint32_t texId = 0x8398A97Cu;
		if (errorCode == MAIL_ERROR_PLAY_IMAGE)
			texId = 0xCD053860u;

		if (m_page != NULL)
			SetPlaneTexture(m_page, IDParam(0xCC2B6FC3u),
					PsnMailPlugin::GetInstance()->m_plugin->GetTexture(
						IDParam(texId)));
		DisableButton(m_page, IDParam(0x4E349230u));
	}
}

void MailView::OpenAttachment(intrusive_ptr<MessageInfo> msg, ui::Text *bodyText,
			      ui::Widget *callerWidget)
{
	bool isUserAction = (m_viewFlags & 0x1000u) != 0;

	if (msg->m_messageKind != 2 && msg->m_messageKind != 14 && msg->m_messageKind != 21 &&
	    msg->m_messageKind != 4 && msg->m_messageKind != 5)
		m_viewFlags &= ~0x1000u;

	intrusive_ptr<MessageDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(msg->m_key, false);
	if (detail.get() == NULL)
		return;

	if (detail->m_state > 2) {
		ResetActionFlagsWithError(isUserAction, MAIL_ERROR_NOT_FOUND);
		return;
	}

	int32_t err = msg->CheckExpiration(0);
	if ((msg->m_flags & 4u) != 0)
		err = MAIL_ERROR_INVALID_FILE;
	if (!msg->IsVitaSupported())
		err = MAIL_ERROR_INVALID_FILE;

	if (err != 0 && err != MAIL_ERROR_NO_EXPIRE) {
		ResetActionFlagsWithError(isUserAction, err);
		return;
	}

	switch (msg->m_messageKind) {
	case 2:
	case 14:
	case 21:
		if (msg->m_attachmentState != 0) {
			ResetActionFlagsWithError(isUserAction, MAIL_ERROR_UNSUPPORTED_FILE);
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				27, 0, 0, msg);
			ShowAttachmentErrorIcon(msg->m_attachmentState);
		} else if (detail->GetAttachmentPath().size() == 0) {
			if (ExtractAttachmentTask::Submit(msg, GetViewId(), 0) != 0)
				ResetActionFlagsWithError(isUserAction, MAIL_ERROR_NOT_FOUND);
		} else {
			CreateThumbnailTask::Submit(msg, GetViewId());
			if (isUserAction) {
				m_viewFlags &= ~0x1000u;
				PhotoReviewDialog::Show(detail->GetAttachmentPath(),
							paf::string(static_cast<const char *>(NULL)),
							false);
			}
		}
		break;

	case 4:
		CloseAllPopupsOrDispatch();
		MailDialogBase::CloseDialogById(0x201);
		if (detail->GetAttachmentPath().size() == 0) {
			if (ExtractAttachmentTask::Submit(msg, GetViewId(), 1) != 0)
				ResetActionFlagsWithError(isUserAction, MAIL_ERROR_NOT_FOUND);
		} else if (isUserAction) {
			if (PsnMailPlugin::GetInstance()->m_voiceMgr.StartPlay(
				    detail->GetAttachmentPath()) != 0)
				PsnMailPlugin::GetInstance()->m_voiceMgr.Stop();
		}
		break;

	case 5:
		CloseAllPopupsOrDispatch();
		MailDialogBase::CloseDialogById(0x201);
		if (detail->GetAttachmentPath().size() == 0) {
			if (ExtractAttachmentTask::Submit(msg, GetViewId(), 2) != 0)
				ResetActionFlagsWithError(isUserAction, MAIL_ERROR_NOT_FOUND);
		} else if (isUserAction) {
			CalendarReviewDialog::Show(detail->GetAttachmentPath(), false);
		}
		break;

	case 10:
	case 11:
	case 13:
		if (isUserAction) {
			CloseAllPopupsOrDispatch();
			MailDialogBase::CloseDialogById(0x201);

			char buf[0x400];
			sce_paf_snprintf(buf, sizeof(buf),
					 "%splay?npcommid=%s&titleid=%s&type=%s&uid=%s", "psgm:",
					 msg->m_npCommId.c_str(), msg->m_titleId.c_str(),
					 msg->m_messageKind == 11 ? "INVITATION_MESSAGE" :
								    "APP_DATA_MESSAGE",
					 msg->m_messageId.c_str());
			paf::string uri(buf);

			paf::string titleName(msg->m_titleNameUtf8);
			if (titleName.size() != 0)
				uri.append("&titlename=" + http::url::Encode(titleName.c_str()));
			paf::string contentId(msg->m_contentId);
			if (contentId.size() != 0)
				uri.append("&content=" + contentId);
			LaunchUriDeferred(uri);
		}
		break;

	case 3:
	case 15:
	case 16:
	case 17:
	case 18:
	case 22:
		if (isUserAction) {
			paf::string utf8;
			Utf16ToUtf8(paf::wstring(detail->GetBodyText()), &utf8);
			paf::string url(utf8.c_str());

			if (url.size() != 0) {
				bool valid = true;
				switch (msg->m_messageKind) {
				case 3:
				case 15:
				case 16:
				case 22:
					valid = url.find("psns:") == 0 || url.find("psts:") == 0;
					break;
				case 17:
					valid = url.find("http:") == 0 ||
						url.find("https:") == 0 ||
						url.find("pscloud:") == 0;
					break;
				default:
					break;
				}
				if (!valid) {
					ResetActionFlagsWithError(isUserAction,
								  MAIL_ERROR_INVALID_FILE);
					msg->SetAttachmentState(MAIL_ERROR_PLAY_IMAGE);
					ShowAttachmentErrorIcon(MAIL_ERROR_PLAY_IMAGE);
					return;
				}
				LaunchUriDeferred(url);
				CloseAllPopupsOrDispatch();
				MailDialogBase::CloseDialogById(0x201);
			} else {
				ResetActionFlagsWithError(true, MAIL_ERROR_NOT_FOUND);
			}
		}
		break;

	case 19: {
		uint32_t caret;
		bodyText->GetCaretIndex(caret);
		paf::wstring text = detail->m_bodyText.substr(0, 20000);
		bodyText->Hide(transition::Type_Reset, NULL, NULL, 0.0f);
		bodyText->SetAdjustY(2);
		bodyText->SetString(text);
		bodyText->SetCaretIndex(caret);
		bodyText->Show(transition::Type_Reset, NULL, NULL, 0.0f);
		DestroyChildWidget(m_page, IDParam(0x7FC9A84Eu));
		StopBusyIndicator(m_page, IDParam(0x531E99E7u));
		HideWidget(m_page, IDParam(0x531E99E7u), true);
		HideWidget(m_page, IDParam(0x02D70DB5u), true);
		callerWidget->DeleteEventCallback(0x10000001, NULL, NULL);
		break;
	}

	default:
		break;
	}
}

void MailView::RequestMessageDetail(intrusive_ptr<MessageInfo> msg)
{
	if ((m_viewFlags & 0x10000u) == 0 && GetMessageDetailTask::Submit(msg).get() != NULL) {
		m_viewFlags |= 0x10000u;
		if (msg->m_messageKind == 19) {
			ShowWidget(m_page, IDParam(0x531E99E7u), true);
			StartBusyIndicator(m_page, IDParam(0x531E99E7u));
			SetPlaneSize(m_page, IDParam(0x7FC9A84Eu),
				     math::v4(500.0f, 80.0f, 0.0f, 0.0f));
			SetWidgetText(m_page, IDParam(0x02D70DB5u),
				      paf::wstring(PsnMailPlugin::GetInstance()->m_plugin->GetString(
					      IDParam(rco::msg_wait))));
		}
	}
}

void MailView::OpenOrFetchMessageDetail(intrusive_ptr<MessageInfo> msg, ui::Text *bodyText,
					ui::Widget *callerWidget)
{
	intrusive_ptr<MessageDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(msg->m_key, false);

	if (detail.get() == NULL ||
	    PsnMailPlugin::GetInstance()->GetAccount()->m_currentMessageKey != msg->m_key ||
	    detail->m_state != 2) {
		RequestMessageDetail(msg);
	} else {
		if ((msg->m_stateFlags & 2u) != 0)
			ExtractAttachmentTask::Submit(msg, GetViewId(), 3);
		OpenAttachment(msg, bodyText, callerWidget);
	}
}

void MailView::StartReportMessage(intrusive_ptr<MessageInfo> msg, ui::Text *bodyText,
				  ui::Widget *callerWidget)
{
	if (ProgressDialog::Show(SceCommonGuiDialog_F8B2D7E1, rco::msg_wait, 0, 0, 30, 0, true, 0,
				 100, 0) == MAIL_ERROR_GENERIC)
		return;

	m_viewFlags |= 0x20000u;
	if ((m_viewFlags & 0x10000u) == 0) {
		if (msg->m_messageKind == 2 || msg->m_messageKind == 4 ||
		    msg->m_messageKind == 5 || (msg->m_stateFlags & 2u) != 0) {
			intrusive_ptr<MessageDetail> detail =
				PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(
					msg->m_key, false);
			if (detail.get() == NULL || detail->m_state != 2)
				OpenOrFetchMessageDetail(msg, bodyText, callerWidget);
			else
				ReportMessage(msg, 0);
		} else {
			ReportMessage(msg, 0);
		}
	}
}

void MailView::ClearReportTask()
{
	s_reportTask = intrusive_ptr<MailTask>(NULL);
}

int32_t MailView::CancelReportTask()
{
	if (s_reportTask.get() != NULL)
		s_reportTask->Cancel();
	s_reportTask = intrusive_ptr<MailTask>(NULL);
	m_viewFlags &= ~0x20000u;
	return 0;
}

void MailView::LaunchOfferUrl(intrusive_ptr<MessageInfo> msg)
{
	paf::string url("");

	if (PsnMailPlugin::GetInstance()->GetAccount()->GetGameDataDetail().get() != NULL)
		url = PsnMailPlugin::GetInstance()->GetAccount()->GetGameDataDetail()->m_attachmentUrl;

	if (url.size() != 0) {
		if (url.find("http:") != 0 && url.find("https:") != 0) {
			ResetActionFlagsWithError(true, MAIL_ERROR_INVALID_FILE);
			msg->SetAttachmentState(MAIL_ERROR_PLAY_IMAGE);
		} else {
			LaunchUriDeferred(url);
			CloseAllPopupsOrDispatch();
			MailDialogBase::CloseDialogById(0x201);
		}
	} else {
		ResetActionFlagsWithError(true, MAIL_ERROR_NOT_FOUND);
	}
}

void MailView::OnAttachmentAction(intrusive_ptr<MessageInfo> msg, ui::Text *bodyText,
				  ui::Widget *callerWidget, const IDParam &progressDialogId)
{
	intrusive_ptr<Account> account = PsnMailPlugin::GetInstance()->GetAccount();
	intrusive_ptr<MessageDetail> detail = account->GetMessageDetail(msg->m_key, false);

	if (msg->m_messageKind == 10 && (msg->m_stateFlags & 0x100u) != 0) {
		if (PsnMailPlugin::GetInstance()->GetAccount()->GetGameDataDetail().get() == NULL) {
			m_viewFlags |= 0x1000u;
			if (ProgressDialog::Show(SceCommonGuiDialog_F8B2D7E1, rco::msg_wait, 0, 0,
						 33, 2, true, 0, 100, 0) == MAIL_ERROR_GENERIC)
				return;
			GetGameDataDetailTask::Submit(msg);
		} else {
			LaunchOfferUrl(msg);
		}
		return;
	}

	if ((msg->m_messageKind == 11 || msg->m_messageKind == 10) &&
	    (msg->m_stateFlags & 0x80u) != 0) {
		if (ProgressDialog::Show(SceCommonGuiDialog_F8B2D7E1, rco::msg_wait, 0, 0, 32, 2,
					 true, 0, 100, 0) == MAIL_ERROR_GENERIC)
			return;
		TitleSearchTask::Submit(msg);
		return;
	}

	if (detail.get() == NULL || detail->m_state != 2 ||
	    account->m_currentMessageKey != msg->m_key) {
		CommonGuiDialogLayout layout = SceCommonGuiDialog_F8B2D7E1;
		uint32_t msgId = rco::msg_wait;
		uint32_t delaySec = 0;
		int32_t requestId = 0;

		switch (msg->m_messageKind) {
		case 2:
		case 14:
		case 21:
			layout = SceCommonGuiDialog_446F8B49;
			msgId = rco::msg_downloading;
			requestId = progressDialogId.GetIDHash();
			break;
		case 4:
		case 5:
		case 10:
		case 11:
		case 13:
			delaySec = 2;
			break;
		default:
			break;
		}

		if (ProgressDialog::Show(layout, msgId, 0, 0, 28, delaySec, true, requestId, 100,
					 0) == MAIL_ERROR_GENERIC)
			return;

		m_viewFlags |= 0x1000u;
		OpenOrFetchMessageDetail(msg, bodyText, callerWidget);
	} else {
		m_viewFlags |= 0x1000u;
		if ((m_viewFlags & 0x10000u) == 0)
			OpenAttachment(msg, bodyText, callerWidget);
	}
}

void MailView::UpdateMessageItemWidget(intrusive_ptr<MessageInfo> msg, ui::Widget *itemWidget,
				       int32_t, ui::Widget *bodyWidget)
{
	if (msg.get() != NULL && !msg->IsSpecialInviteKind()) {
		SetMessageDateText(itemWidget, IDParam(rco::mail_read_date_time), msg);
		if (bodyWidget != NULL)
			msg->ApplyAvatarBg(bodyWidget);

		intrusive_ptr<Address> sender = msg->m_sender;
		if (sender.get() != NULL) {
			ui::Widget *balloon = FindWidget<ui::Widget>(
				itemWidget, IDParam(rco::speech_balloon_panel));
			if (balloon != NULL) {
				msg->LoadAvatarTexture(balloon);
				graph::DrawObj *drawObj = balloon->GetDrawObj(0);
				if (drawObj != NULL)
					drawObj->m_color = msg->GetDisplayColor(false);
			}
		}
	}
}

void MailView::OpenSenderProfile(intrusive_ptr<MessageInfo> msg, ui::ButtonBase *button)
{
	if (GetCurrentGroup()->IsSystemGroup()) {
		LaunchAppByTitleId(msg->m_titleId);
	} else if (GetCurrentGroup()->IsNormalOrGroup() || GetCurrentGroup()->IsInvitationGroup() ||
		   GetCurrentGroup()->IsGameDataGroup()) {
		ProfileDialog::OpenForAddress(msg->m_sender, button);
	}
}

} /* namespace mail */
