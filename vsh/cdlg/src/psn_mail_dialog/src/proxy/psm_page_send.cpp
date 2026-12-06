/*
 * MessageSendPage (Page 4, 0x4B62DE31): compose & send screen for
 * SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_SEND. Manages recipient chips (up to 6 +
 * overflow badge), attachment preview card, fixed/editable message body with
 * IME keyboard shifting & caret auto-scroll, NP ID lookup, progress dialog,
 * and auto-send mode (SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND).
 */
#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <system/system.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_button.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_appicon_simple.h>
#include <msg_dialog_util.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

MessageSendPage::MessageSendPage()
	: m_rootPlane(NULL),
	  m_scrollView(NULL),
	  m_selfBalloon(NULL),
	  m_selfAvatar(NULL),
	  m_editRecipientsBtn(NULL),
	  m_recipientsPlane(NULL),
	  m_overflowPlane(NULL),
	  m_attachCardPlane(NULL),
	  m_attachIconPlane(NULL),
	  m_appIcon(NULL),
	  m_attachTitleText(NULL),
	  m_attachExpireText(NULL),
	  m_fixedTextBox(NULL),
	  m_editTextBox(NULL),
	  m_backBtn(NULL),
	  m_sendBtn(NULL),
	  m_lookupSeq(0),
	  m_imeShifted(false),
	  m_initialized(false)
{
	for (SceUInt32 i = 0; i < kMaxRecipientChips; ++i) {
		m_chipBoxes[i] = NULL;
		m_chipBtns[i] = NULL;
	}
}

MessageSendPage::~MessageSendPage()
{
}

void MessageSendPage::RefreshRecipientsUI()
{
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	for (SceUInt32 i = 0; i < kMaxRecipientChips; ++i) {
		if (m_chipBoxes[i] == NULL)
			continue;
		if (i < m_recipients.size()) {
			msg_api::IntrusivePtr<UserItem> u = m_recipients[i];
			paf::ui::Widget *nameText =
				m_chipBoxes[i]->FindChild(paf::IDParam(0xC89E7ECAu), 0);
			if (nameText != NULL && nameText->IsInherit(paf::ui::Text::TypeName()))
				static_cast<paf::ui::Text *>(nameText)
					->SetString(u->GetOnlineIdWide());

			paf::ui::Widget *avatar =
				m_chipBoxes[i]->FindChild(paf::IDParam(0xEF0BD861u), 0);
			u->ApplyToWidgets(plugin, avatar, NULL, NULL, NULL);
			m_chipBoxes[i]->Show(0xff, NULL, NULL, 0.0f);
		} else {
			m_chipBoxes[i]->Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	LayoutRecipientChips();

	if (m_sendBtn != NULL) {
		paf::ui::ButtonBase *btn = static_cast<paf::ui::ButtonBase *>(m_sendBtn);
		if (!m_recipients.empty())
			btn->Enable(false);
		else
			btn->Disable(false);
	}
}

__attribute__((always_inline)) void MessageSendPage::LayoutRecipientChips()
{
	if (m_recipientsPlane == NULL)
		return;

	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 planeSize = *m_recipientsPlane->GetSize(0);
	float maxWidth = planeSize.extract_x();
	float curX = 0.0f;
	bool overflow = (m_recipients.size() > kMaxRecipientChips);

	for (SceUInt32 i = 0; i < kMaxRecipientChips; ++i) {
		if (m_chipBoxes[i] == NULL)
			continue;
		if (i >= m_recipients.size()) {
			m_chipBoxes[i]->Hide(0xff, NULL, NULL, 0.0f);
			continue;
		}
		paf::math::v4 boxSize = *m_chipBoxes[i]->GetSize(0);
		if (maxWidth > 0.0f && curX + boxSize.extract_x() > maxWidth) {
			m_chipBoxes[i]->Hide(0xff, NULL, NULL, 0.0f);
			overflow = true;
			continue;
		}
		paf::math::v4 pos = m_chipBoxes[i]->GetPos(0, NULL, zero);
		pos.set_x(curX);
		m_chipBoxes[i]->SetPos(pos, NULL, paf::ui::Widget::ANIM_MOVE,
				       0, 0.0f, NULL, NULL);
		m_chipBoxes[i]->Show(0xff, NULL, NULL, 0.0f);
		curX += boxSize.extract_x() + 8.0f;
	}

	if (m_overflowPlane != NULL) {
		if (overflow)
			m_overflowPlane->Show(0xff, NULL, NULL, 0.0f);
		else
			m_overflowPlane->Hide(0xff, NULL, NULL, 0.0f);
	}
}

void MessageSendPage::SyncSendStateToApp()
{
	NpMessageDialogApp *app = GetApp();
	SendStatePayload &state = app->GetSendState();
	state.m_recipients = m_recipients;

	if (m_editTextBox != NULL)
		m_editTextBox->GetString(m_editText);

	paf::wstring combined;
	if (!m_fixedText.empty()) {
		combined = m_fixedText;
		if (!m_editText.empty()) {
			combined.append(L"\n");
			combined.append(m_editText);
		}
	} else {
		combined = m_editText;
	}
	state.m_body = combined;
	app->UpdateSendState(state);
}

void MessageSendPage::StartSendLookup()
{
	NpMessageDialogApp *app = GetApp();
	msg_api::IntrusivePtr<DialogCtrlBase> waitCtrl(new MsgDialogCtrl(
		0x632B6733u, SceCommonGuiDialog_2A68B4A4, EV_NONE, EV_NONE));
	app->GetDialogMgr()->OpenDialog(waitCtrl, msg_api::IntrusivePtr<PageBase>(this));

	++m_lookupSeq;
	msg_api::IntrusivePtr<UserItemListPayload> payload(new UserItemListPayload());
	payload->m_items = m_recipients;
	app->GetEventBus().PostSub(
		EV_NET_LOOKUP_NPIDS, static_cast<SceInt32>(m_lookupSeq), 0,
		msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
}

void MessageSendPage::BeginSend()
{
	NpMessageDialogApp *app = GetApp();
	SyncSendStateToApp();

	msg_api::IntrusivePtr<DialogCtrlBase> progCtrl(new MsgDialogCtrl(
		0xB608AFF2u, SceCommonGuiDialog_446F8B49, EV_NONE, EV_SEND_CANCEL_PROGRESS));
	app->GetDialogMgr()->OpenDialog(progCtrl, msg_api::IntrusivePtr<PageBase>(this));

	msg_api::IntrusivePtr<SendStatePayload> payload(
		new SendStatePayload(app->GetSendState()));
	msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
		EV_TASK_SEND, 0, 0,
		msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get())));
	m_pendingEvent = req;
	app->GetEventBus().PostSub(req);
}

inline void MessageSendPage::ShiftForIme(bool open)
{
	if (open == m_imeShifted)
		return;
	m_imeShifted = open;

	float rootDeltaY = open ? 256.0f : -256.0f;
	float sendDeltaY = open ? 60.0f : -60.0f;
	float scrollDeltaY = open ? -193.0f : 193.0f;
	float scrollHeight = open ? 193.0f : 448.0f;
	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);

	if (m_rootPlane != NULL) {
		paf::math::v4 pos = m_rootPlane->GetPos(0, NULL, zero);
		pos.set_y(pos.extract_y() + rootDeltaY);
		m_rootPlane->SetPos(pos, NULL, paf::ui::Widget::ANIM_MOVE,
				    0, 0.0f, NULL, NULL);
	}
	if (m_sendBtn != NULL) {
		paf::math::v4 pos = m_sendBtn->GetPos(0, NULL, zero);
		pos.set_y(pos.extract_y() + sendDeltaY);
		m_sendBtn->SetPos(pos, NULL, paf::ui::Widget::ANIM_MOVE,
				  0, 0.0f, NULL, NULL);
	}
	if (m_scrollView != NULL) {
		paf::math::v4 pos = m_scrollView->GetPos(0, NULL, zero);
		pos.set_y(pos.extract_y() + scrollDeltaY);
		m_scrollView->SetPos(pos, NULL, paf::ui::Widget::ANIM_MOVE,
				     0, 0.0f, NULL, NULL);

		paf::math::v4 sz = *m_scrollView->GetSize(0);
		sz.set_y(scrollHeight);
		m_scrollView->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE,
				      0, 0.0f, NULL, NULL);
	}
}

inline void MessageSendPage::ScrollToCaret(SceInt32 eventType)
{
	if (m_editTextBox == NULL || m_scrollView == NULL)
		return;

	uint32_t caretIdx = 0;
	if (m_editTextBox->GetCaretIndex(caretIdx) != 0)
		return;

	paf::graph::TextLayoutCharInfo charInfo;
	if (m_editTextBox->GetCharInfo(caretIdx, charInfo) != 0)
		return;

	paf::graph::TextLayoutLineInfo lineInfo;
	if (m_editTextBox->GetLineInfo(charInfo.line, lineInfo) != 0)
		return;

	paf::math::v2 focus = m_scrollView->GetViewFocus();
	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 editPos = m_editTextBox->GetPos(0, NULL, zero);

	float lineTop = (editPos.extract_y() - lineInfo.frame.extract_y()) - 122.0f;
	float curFocusY = focus.extract_y();
	bool needScroll = false;

	if (lineTop + 8.0f > curFocusY) {
		focus.set_y(lineTop + 8.0f);
		needScroll = true;
	} else {
		float maxY = (lineTop + 198.0f) - 16.0f;
		if (curFocusY > maxY) {
			float pad = ((ScePafMisc_C51EF81D() & 1) != 0) ? 10.0f : 0.0f;
			focus.set_y(maxY - pad);
			needScroll = true;
		} else if (eventType == paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN &&
			   (ScePafMisc_C51EF81D() & 1) != 0) {
			focus.set_y(curFocusY - 10.0f);
			needScroll = true;
		}
	}

	if (needScroll) {
		paf::Timer *timer = new paf::Timer();
		if (timer != NULL)
			timer->InitTimer(0.0f, 0, 0, -1, NULL);
		m_scrollView->SetViewFocus(focus, timer, false, false);
	}
}

SceInt32 MessageSendPage::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	switch (ev->m_id) {
	case EV_SEND_CANCEL_PROGRESS:
		if (m_pendingEvent) {
			app->GetEventBus().PostSub(
				EV_TASK_CANCEL, 0,
				reinterpret_cast<SceIntPtr>(m_pendingEvent.Get()));
		}
		break;

	case EV_SEND_DISCARD_CONFIRM:
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
			       SCE_NP_MESSAGE_DIALOG_USER_ACTION_MESSAGE_SEND_NG, 1, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
		break;

	case EV_SEND_ERROR_OK:
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
			       SCE_NP_MESSAGE_DIALOG_USER_ACTION_MESSAGE_SEND_NG, 0, 1);
		if ((app->GetParam().options & SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND) != 0)
			app->GetEventBus().PostMain(EV_APP_FINISH);
		break;

	case EV_TASK_INIT_DONE:
		if (m_backBtn != NULL)
			static_cast<paf::ui::ButtonBase *>(m_backBtn)->Enable(false);
		break;

	case EV_NET_LOOKUP_NPIDS_DONE:
		if (static_cast<SceUInt32>(ev->m_valueB) == m_lookupSeq) {
			app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
			if (ev->m_valueA != 0) {
				const wchar_t *errStr =
					plugin->GetString(paf::IDParam(0x2C7000CBu));
				paf::wstring body(errStr != NULL ? errStr : L"");
				msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
					new ErrorDialogCtrl(ev->m_valueA, body,
							    EV_SEND_ERROR_OK, EV_NONE));
				app->GetDialogMgr()->OpenDialog(
					ctrl, msg_api::IntrusivePtr<PageBase>(this));
				app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
					       SCE_NP_MESSAGE_DIALOG_USER_ACTION_MESSAGE_SEND_NG,
					       0, 1);
			} else {
				BeginSend();
			}
		}
		break;

	case EV_TASK_SEND_PROGRESS:
		app->GetEventBus().PostMain(EV_DIALOG_PROGRESS, ev->m_valueA, 0);
		break;

	case EV_TASK_SEND_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
			SceInt32 err = ev->m_valueA;

			if (err == 0) {
				app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
					       SCE_NP_MESSAGE_DIALOG_USER_ACTION_MESSAGE_SEND_OK,
					       0, 1);
				app->GetEventBus().PostMain(EV_APP_FINISH);
			} else if (err == static_cast<SceInt32>(0x80686216u)) {
				if ((app->GetParam().options &
				     SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND) != 0) {
					app->SetResult(
						msg_api::IntrusivePtr<MessageItem>(),
						SCE_NP_MESSAGE_DIALOG_USER_ACTION_MESSAGE_SEND_NG,
						1, 1);
					app->GetEventBus().PostMain(EV_APP_FINISH);
				}
			} else {
				SceUInt32 msgHash = 0x2C7000CBu;
				if (err == static_cast<SceInt32>(0x80686227u))
					msgHash = 0x57F1E4C6u;
				else if (err == static_cast<SceInt32>(0x80686220u))
					msgHash = 0x77DF1981u;
				else if (err == static_cast<SceInt32>(0x8068621Du))
					msgHash = 0xD679B275u;
				else if (err == static_cast<SceInt32>(0x80686215u))
					msgHash = 0x42D4C19Bu;

				const wchar_t *errStr = plugin->GetString(paf::IDParam(msgHash));
				paf::wstring body(errStr != NULL ? errStr : L"");
				msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
					new ErrorDialogCtrl(err, body, EV_SEND_ERROR_OK, EV_NONE));
				app->GetDialogMgr()->OpenDialog(
					ctrl, msg_api::IntrusivePtr<PageBase>(this));
			}
		}
		break;

	case EV_FATAL_ERROR: {
		const wchar_t *errStr = plugin->GetString(paf::IDParam(0x611188EBu));
		paf::wstring body(errStr != NULL ? errStr : L"");
		msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
			new ErrorDialogCtrl(ev->m_valueA, body, EV_FATAL_ERROR_OK, EV_NONE));
		app->GetDialogMgr()->OpenDialog(ctrl, msg_api::IntrusivePtr<PageBase>(this));
		break;
	}

	case EV_FATAL_ERROR_OK:
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
			       SCE_NP_MESSAGE_DIALOG_USER_ACTION_MESSAGE_SEND_NG, 0, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
		break;

	case EV_NET_FETCH_TITLE_ICON_DONE:
		if (ev->m_valueA == 0 && ev->m_obj && m_appIcon != NULL) {
			ImagePayload *img = static_cast<ImagePayload *>(ev->m_obj.Get());
			if (img->m_surface.get() != NULL)
				m_appIcon->SetTexture(img->m_surface, 0, 0);
		}
		break;

	case EV_NET_LOAD_IMAGE_DONE:
		if (ev->m_valueA == 0 && ev->m_obj && m_attachIconPlane != NULL) {
			ImagePayload *img = static_cast<ImagePayload *>(ev->m_obj.Get());
			if (img->m_surface.get() != NULL)
				m_attachIconPlane->SetTexture(img->m_surface, 0, 0);
		}
		break;

	case EV_NET_FETCH_PROFILE_DONE: {
		UserItem *target = static_cast<UserItem *>(ev->m_obj.Get());
		if (target == NULL)
			break;

		msg_api::IntrusivePtr<UserItem> selfUser = app->GetTaskMgr()->GetSelfUser();
		if (selfUser && selfUser.Get() == target) {
			target->ApplyToWidgets(plugin, m_selfAvatar, m_selfBalloon, NULL, NULL);
		}

		for (SceUInt32 i = 0; i < kMaxRecipientChips && i < m_recipients.size(); ++i) {
			if (m_chipBoxes[i] != NULL && m_recipients[i].Get() == target) {
				paf::ui::Widget *avatar =
					m_chipBoxes[i]->FindChild(paf::IDParam(0xEF0BD861u), 0);
				target->ApplyToWidgets(plugin, avatar, NULL, NULL, NULL);
			}
		}
		break;
	}

	default:
		break;
	}

	return 0;
}

void MessageSendPage::OnClose()
{
	if (m_pageWidget != NULL) {
		paf::ui::Widget *resizeBox = m_pageWidget->FindChild(paf::IDParam(0x89F80BE6u), 0);
		if (resizeBox != NULL && resizeBox->IsInherit(paf::ui::Box::TypeName()))
			resizeBox->DeleteEventListener(0x00100004, this);
	}
	if (m_recipientsPlane != NULL)
		m_recipientsPlane->DeleteEventListener(0x00100008, this);
	if (m_editTextBox != NULL) {
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN, this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_EDIT_END, this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN, this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_IME_CHANGE_SIZE,
						   this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED,
						   this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED,
						   this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_STRING_REPLACED,
						   this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_LEFT, this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_RIGHT, this);
		m_editTextBox->DeleteEventListener(paf::ui::TextBox::CB_TEXT_BOX_CARET_POS_CHANGED,
						   this);
	}
}

SceInt32 MessageSendPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	return 1;
}

SceInt32 MessageSendPage::OnActivate(SceInt32 fromPageId,
				     msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	(void)fromPageId;
	(void)param;
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();
	const SceNpMessageDialogParam &dlgParam = app->GetParam();
	const SceNpMessageDialogMessageSendParam *sp = dlgParam.sendParam;

	if (m_pageWidget == NULL) {
		paf::Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = -1;
		openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
		paf::ui::Widget *scene = plugin->PageOpen(GetPageResId(), openParam);
		m_pageWidget = scene;

		if (scene != NULL) {
			paf::Plugin::TemplateOpenParam tplParam;
			plugin->TemplateOpen(scene, paf::IDParam(0x6E699303u), tplParam);

			paf::ui::Widget *root = scene->FindChild(paf::IDParam(0xCF739A3Bu), 0);
			if (root != NULL && root->IsInherit(paf::ui::Plane::TypeName()))
				m_rootPlane = root;

			if (m_rootPlane != NULL) {
				paf::ui::Widget *sv =
					m_rootPlane->FindChild(paf::IDParam(0x79E9415Au), 0);
				if (sv != NULL && sv->IsInherit(paf::ui::ScrollView::TypeName()))
					m_scrollView = static_cast<paf::ui::ScrollViewBase *>(sv);

				m_selfBalloon =
					m_rootPlane->FindChild(paf::IDParam(0x302500B3u), 0);
				m_selfAvatar =
					m_rootPlane->FindChild(paf::IDParam(0x581B75A7u), 0);

				if (m_selfBalloon != NULL && m_selfAvatar != NULL) {
					paf::intrusive_ptr<paf::graph::Surface> tex =
						plugin->GetTexture(paf::IDParam(0x7662DD43u));
					if (tex.get() != NULL)
						m_selfBalloon->SetTexture(tex, 0, 0);
					msg_api::IntrusivePtr<UserItem> selfUser =
						app->GetTaskMgr()->GetSelfUser();
					if (selfUser) {
						selfUser->ApplyToWidgets(plugin, m_selfAvatar,
									 m_selfBalloon, NULL, NULL);
					}
				}

				m_editRecipientsBtn =
					m_rootPlane->FindChild(paf::IDParam(0xE0CDA85Eu), 0);
				if (m_editRecipientsBtn != NULL &&
				    m_editRecipientsBtn->IsInherit(paf::ui::Button::TypeName())) {
					m_editRecipientsBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
					paf::ui::AdjustParam adj =
						(m_editRecipientsBtn->m_adjust_param != NULL) ?
							*m_editRecipientsBtn->m_adjust_param :
							ScePafWidget_BE1CEA2E;
					adj.m_max_size.set_x(280.0f);
					ScePafWidget_B1C23134(m_editRecipientsBtn, adj);
				}

				m_recipientsPlane =
					m_rootPlane->FindChild(paf::IDParam(0x5DDC3D13u), 0);
				if (m_recipientsPlane != NULL &&
				    m_recipientsPlane->IsInherit(paf::ui::Plane::TypeName())) {
					for (SceUInt32 i = 0; i < kMaxRecipientChips; ++i) {
						plugin->TemplateOpen(m_recipientsPlane,
								     paf::IDParam(0x8D9AC876u),
								     tplParam);
						paf::ui::Widget *box =
							m_recipientsPlane->FindChild(
								paf::IDParam(0xD7D8EAA3u), 0);
						if (box != NULL &&
						    box->IsInherit(paf::ui::Box::TypeName())) {
							char boxName[24];
							sce_paf_snprintf(boxName, sizeof(boxName),
									 "address%u", i);
							paf::string bn(boxName);
							box->m_name.SetID(bn);
							box->Hide(0xff, NULL, NULL, 0.0f);
							m_chipBoxes[i] = box;

							paf::ui::Widget *btn = box->FindChild(
								paf::IDParam(0xE68FCD7Eu), 0);
							if (btn != NULL) {
								char btnName[24];
								sce_paf_snprintf(btnName,
										 sizeof(btnName),
										 "button%u", i);
								paf::string btnStr(btnName);
								btn->m_name.SetID(btnStr);
								m_chipBtns[i] = btn;
							}
						}
					}
					m_recipientsPlane->AddEventListener(0x00100008, this, true);
				}

				m_overflowPlane =
					m_rootPlane->FindChild(paf::IDParam(0xE3C5439Eu), 0);
				if (m_overflowPlane != NULL)
					m_overflowPlane->Hide(0xff, NULL, NULL, 0.0f);

				/* Attachment preview card */
				paf::ui::Widget *attachBox =
					m_rootPlane->FindChild(paf::IDParam(0x59699070u), 0);
				if (attachBox != NULL &&
				    attachBox->IsInherit(paf::ui::Box::TypeName())) {
					SceNpMessageType msgType = dlgParam.type;
					if (msgType == SCE_NP_MESSAGE_TYPE_STORE_LINK_ATTACHMENT) {
						plugin->TemplateOpen(
							attachBox, paf::IDParam(0xA9EE8ABEu),
							tplParam);
						m_attachCardPlane = attachBox->FindChild(
							paf::IDParam(0xFDE63EA4u), 0);
						m_attachIconPlane = attachBox->FindChild(
							paf::IDParam(0xF78C6787u), 0);
						if (m_attachIconPlane != NULL) {
							paf::intrusive_ptr<paf::graph::Surface>
								defTex = plugin->GetTexture(
									paf::IDParam(0xFD11F0BFu));
							if (defTex.get() != NULL)
								m_attachIconPlane->SetTexture(
									defTex, 0, 0);
						}
						m_attachTitleText = attachBox->FindChild(
							paf::IDParam(0x0ACA1FFCu), 0);
						paf::ui::Widget *actBtn = attachBox->FindChild(
							paf::IDParam(0xF1795498u), 0);
						if (actBtn != NULL &&
						    actBtn->IsInherit(paf::ui::Button::TypeName()))
							static_cast<paf::ui::ButtonBase *>(actBtn)
								->Disable(false);
					} else if (msgType ==
							   SCE_NP_MESSAGE_TYPE_APP_DATA_ATTACHMENT ||
						   msgType ==
							   SCE_NP_MESSAGE_TYPE_INVITATION_ATTACHMENT) {
						plugin->TemplateOpen(
							attachBox, paf::IDParam(0x333FD70Au),
							tplParam);
						m_attachCardPlane = attachBox->FindChild(
							paf::IDParam(0xB4EA9B54u), 0);
						m_attachIconPlane = attachBox->FindChild(
							paf::IDParam(0x8E8F2EFAu), 0);
						if (m_attachIconPlane != NULL) {
							paf::intrusive_ptr<paf::graph::Surface>
								defTex = plugin->GetTexture(
									paf::IDParam(0x00852E0Fu));
							if (defTex.get() != NULL)
								m_attachIconPlane->SetTexture(
									defTex, 0, 0);
						}

						paf::ui::Widget *label = attachBox->FindChild(
							paf::IDParam(0x850F2167u), 0);
						if (label != NULL &&
						    label->IsInherit(paf::ui::Text::TypeName())) {
							SceUInt32 lblHash =
								(msgType ==
								 SCE_NP_MESSAGE_TYPE_APP_DATA_ATTACHMENT) ?
									0xF61D18D6u :
									0x8B86CCB8u;
							const wchar_t *ls = plugin->GetString(
								paf::IDParam(lblHash));
							static_cast<paf::ui::Text *>(label)
								->SetString(paf::wstring(
									ls != NULL ? ls : L""));
						}

						paf::ui::Widget *bg = attachBox->FindChild(
							paf::IDParam(0x29EA02A1u), 0);
						if (bg != NULL &&
						    bg->IsInherit(paf::ui::Plane::TypeName())) {
							paf::intrusive_ptr<paf::graph::Surface>
								bgTex = plugin->GetTexture(
									paf::IDParam(0xB5DBD07Fu));
							if (bgTex.get() != NULL)
								bg->SetTexture(bgTex, 0, 0);
							paf::math::v4 col(1.0f, 1.0f, 1.0f, 1.0f);
							bg->SetColor(col, NULL, 0x10001, 0, 0.0f,
								     NULL, NULL);
						}

						paf::ui::Widget *iconHost = attachBox->FindChild(
							paf::IDParam(0x40912F8Eu), 0);
						if (iconHost != NULL &&
						    iconHost->IsInherit(
							    paf::ui::Plane::TypeName())) {
							m_appIcon = new paf::ui::AppIconSimple(
								iconHost, NULL);
							if (m_appIcon != NULL) {
								paf::intrusive_ptr<
									paf::graph::Surface>
									defTex = plugin->GetTexture(
										paf::IDParam(
											0xB8B2468Du));
								if (defTex.get() != NULL)
									m_appIcon->SetTexture(
										defTex, 0, 0);
								paf::math::v4 hostSize =
									*iconHost->GetSize(0);
								m_appIcon->SetSize(
									hostSize, NULL,
									paf::ui::Widget::ANIM_SIZE,
									0, 0.0f, NULL, NULL);
							}
						}

						m_attachTitleText = attachBox->FindChild(
							paf::IDParam(0x0ACA1FFCu), 0);
						m_attachExpireText = attachBox->FindChild(
							paf::IDParam(0x79B2CAA6u), 0);

						paf::ui::Widget *actBtn = attachBox->FindChild(
							paf::IDParam(0x1B2E71E6u), 0);
						if (actBtn != NULL &&
						    actBtn->IsInherit(paf::ui::Button::TypeName()))
							static_cast<paf::ui::ButtonBase *>(actBtn)
								->Disable(false);

						paf::ui::Widget *resizeBox = attachBox->FindChild(
							paf::IDParam(0x89F80BE6u), 0);
						if (resizeBox != NULL &&
						    resizeBox->IsInherit(
							    paf::ui::Box::TypeName())) {
							resizeBox->AddEventListener(0x00100004,
										    this, true);
						}
					}

					app->GetEventBus().PostSub(EV_NET_FETCH_TITLE_ICON);
					if (sp != NULL && sp->indexIconPath != NULL &&
					    sp->indexIconPath[0] != '\0') {
						msg_api::IntrusivePtr<LocalImageRequestPayload>
							reqPayload(new LocalImageRequestPayload(
								app->GetCommIdStr().c_str(),
								reinterpret_cast<const char *>(
									sp->indexIconPath)));
						app->GetEventBus().PostSub(
							EV_NET_LOAD_IMAGE, 1, 0,
							msg_api::IntrusivePtr<msg_api::RefObj>(
								reqPayload.Get()));
					}
				}

				if (m_attachTitleText != NULL) {
					paf::wstring titleWide;
					paf::common::Utf8ToUtf16(app->GetTitleNameStr(),
								 &titleWide, 0);
					static_cast<paf::ui::Text *>(m_attachTitleText)
						->SetString(titleWide);
				}

				if (m_attachExpireText != NULL) {
					paf::wstring expireStr;
					if (sp != NULL && sp->expireMinutes != 0) {
						SceRtcTick nowTick;
						nowTick.tick = 0;
						sceRtcGetCurrentNetworkTick(&nowTick);
						SceUInt64 expTick =
							nowTick.tick +
							static_cast<SceUInt64>(sp->expireMinutes) *
								60000000ULL;
						const wchar_t *fmt = plugin->GetString(
							paf::IDParam(0xE2C01FF5u));
						paf::wstring dt =
							FormatUtcDateTime(expTick, L"%x %X");
						if (fmt != NULL)
							expireStr =
								MsgDialogFormat(fmt, dt.c_str());
					}
					static_cast<paf::ui::Text *>(m_attachExpireText)
						->SetString(expireStr);
				}

				/* Fixed and editable body TextBoxes */
				paf::ui::Widget *fixedW =
					m_rootPlane->FindChild(paf::IDParam(0xCE67817Cu), 0);
				if (fixedW != NULL && fixedW->IsInherit(paf::ui::TextBox::TypeName()))
					m_fixedTextBox = static_cast<paf::ui::TextBox *>(fixedW);

				paf::ui::Widget *editW =
					m_rootPlane->FindChild(paf::IDParam(0xDED6E980u), 0);
				if (editW != NULL && editW->IsInherit(paf::ui::TextBox::TypeName()))
					m_editTextBox = static_cast<paf::ui::TextBox *>(editW);

				/* Populate predefined text according to dialog options */
				paf::wstring initBody;
				if (sp != NULL && sp->body != NULL && sp->body[0] != '\0') {
					paf::string bodyUtf8(
						reinterpret_cast<const char *>(sp->body));
					paf::common::Utf8ToUtf16(bodyUtf8, &initBody, 0);
				}

				bool forbidEdit =
					(dlgParam.options &
					 SCE_NP_MESSAGE_DIALOG_OPTION_FORBID_EDIT_MESSAGE) != 0;
				bool permitEditPredef =
					(dlgParam.options &
					 SCE_NP_MESSAGE_DIALOG_OPTION_PERMIT_EDIT_PREDEFINED_MESSAGE) !=
					0;

				if (forbidEdit || (!initBody.empty() && !permitEditPredef)) {
					m_fixedText = initBody;
					m_editText.clear();
				} else {
					m_fixedText.clear();
					m_editText = initBody;
				}

				if (m_fixedTextBox != NULL) {
					if (!m_fixedText.empty()) {
						m_fixedTextBox->SetString(m_fixedText);
						m_fixedTextBox->Show(0xff, NULL, NULL, 0.0f);
					} else {
						m_fixedTextBox->Hide(0xff, NULL, NULL, 0.0f);
					}
				}

				if (m_editTextBox != NULL) {
					if (forbidEdit) {
						m_editTextBox->Hide(0xff, NULL, NULL, 0.0f);
					} else {
						paf::ui::TextBox::ImeParam imeParam;
						imeParam.option = 1;
						m_editTextBox->SetImeParam(imeParam);
						m_editTextBox->SetEditAutoTransitionMode(false);
						m_editTextBox->SetEditMode(true);
						SceUInt32 usedLen =
							m_fixedText.empty() ?
								0 :
								static_cast<SceUInt32>(
									m_fixedText.size() + 2);
						SceUInt32 maxLen =
							(usedLen < 512) ? (512 - usedLen) : 0;
						m_editTextBox->SetMaxLength(maxLen);
						m_editTextBox->SetString(m_editText);
						m_editTextBox->Show(0xff, NULL, NULL, 0.0f);

						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_EDIT_END,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_IME_CHANGE_SIZE,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_STRING_REPLACED,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_CARET_LEFT,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_CARET_RIGHT,
							this, true);
						m_editTextBox->AddEventListener(
							paf::ui::TextBox::CB_TEXT_BOX_CARET_POS_CHANGED,
							this, true);
					}
				}
			}

			/* Header */
			plugin->TemplateOpen(scene, paf::IDParam(0x51057E17u), tplParam);
			paf::ui::Widget *hdrPlane = scene->FindChild(paf::IDParam(0xF801F00Eu), 0);
			if (hdrPlane != NULL) {
				m_backBtn = hdrPlane->FindChild(paf::IDParam(0x0505EB40u), 0);
				if (m_backBtn != NULL &&
				    m_backBtn->IsInherit(paf::ui::PlaneButton::TypeName())) {
					if (!app->GetTaskMgr()->IsSignedIn())
						static_cast<paf::ui::ButtonBase *>(m_backBtn)
							->Disable(false);
					m_backBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
				}
			}

			/* Send footer */
			plugin->TemplateOpen(scene, paf::IDParam(0x53A40D41u), tplParam);
			m_sendBtn = scene->FindChild(paf::IDParam(0xEA9829A6u), 0);
			if (m_sendBtn != NULL && m_sendBtn->IsInherit(paf::ui::Button::TypeName())) {
				m_sendBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
							    this, true);
			}
		}
	}

	/* Load recipients from SendStatePayload (initial or returning from AddressListPage) */
	if (!m_initialized) {
		m_initialized = true;
		if (sp != NULL && sp->npIds != NULL && sp->npIdsCount > 0) {
			for (SceSize i = 0; i < sp->npIdsCount; ++i) {
				char idBuf[20];
				sce_paf_memset(idBuf, 0, sizeof(idBuf));
				sce_paf_memcpy(idBuf, sp->npIds[i].handle.data, 16);
				msg_api::IntrusivePtr<UserItem> u =
					app->GetTaskMgr()->GetOrCreateUser(idBuf);
				if (u) {
					u->SetNpId(sp->npIds[i]);
					m_recipients.push_back(u);
				}
			}
			app->SetAddedRecipients(m_recipients);
		}
	} else {
		m_recipients = app->GetSendState().m_recipients;
	}

	RefreshRecipientsUI();

	/* Auto-send without confirmation UI when ASSUME_SEND option is set */
	if ((dlgParam.options & SCE_NP_MESSAGE_DIALOG_OPTION_ASSUME_SEND) != 0)
		StartSendLookup();
	return 1;
}

int32_t MessageSendPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)e;
	if (self == NULL)
		return 0;

	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(self);
	SceUInt32 hash = widget->m_name.m_idhash;
	NpMessageDialogApp *app = GetApp();

	if (type == 0x00100004 && hash == 0x89F80BE6u) {
		if (m_attachCardPlane != NULL) {
			paf::math::v4 sz = *widget->GetSize(0);
			m_attachCardPlane->SetSize(sz, NULL, paf::ui::Widget::ANIM_SIZE,
						   0, 0.0f, NULL, NULL);
		}
		return 0;
	}

	if (type == 0x00100008 && hash == 0x5DDC3D13u) {
		LayoutRecipientChips();
		return 0;
	}

	if (widget == m_editTextBox) {
		if (type == paf::ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN) {
			ShiftForIme(true);
			return 0;
		}
		if (type == paf::ui::TextBox::CB_TEXT_BOX_EDIT_END) {
			ShiftForIme(false);
			return 0;
		}
		if (type == paf::ui::TextBox::CB_TEXT_BOX_IME_OPEN ||
		    type == paf::ui::TextBox::CB_TEXT_BOX_IME_CHANGE_SIZE ||
		    type == paf::ui::TextBox::CB_TEXT_BOX_ENTER_PRESSED ||
		    type == paf::ui::TextBox::CB_TEXT_BOX_STRING_CHANGED ||
		    type == paf::ui::TextBox::CB_TEXT_BOX_STRING_REPLACED ||
		    type == paf::ui::TextBox::CB_TEXT_BOX_CARET_LEFT ||
		    type == paf::ui::TextBox::CB_TEXT_BOX_CARET_RIGHT ||
		    type == paf::ui::TextBox::CB_TEXT_BOX_CARET_POS_CHANGED) {
			ScrollToCaret(type);
			return 0;
		}
		return 0;
	}

	if (type != paf::ui::ButtonBase::CB_BTN_DECIDE)
		return 0;

	if (hash == 0xEA9829A6u) {
		if (m_editTextBox != NULL)
			m_editTextBox->EndEdit();
		StartSendLookup();
	} else if (hash == 0x0505EB40u) {
		if (m_editTextBox != NULL)
			m_editTextBox->EndEdit();
		msg_api::IntrusivePtr<DialogCtrlBase> ctrl(new MsgDialogCtrl(
			0x08502E93u, SceCommonGuiDialog_6CD802FC, EV_SEND_DISCARD_CONFIRM,
			EV_NONE));
		app->GetDialogMgr()->OpenDialog(ctrl, msg_api::IntrusivePtr<PageBase>(this));
	} else if (hash == 0xE0CDA85Eu) {
		if (m_editTextBox != NULL)
			m_editTextBox->EndEdit();
		SyncSendStateToApp();
		app->GetEventBus().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_ADDRESS_LIST);
	}

	return 0;
}

} /* namespace psm_proxy */
