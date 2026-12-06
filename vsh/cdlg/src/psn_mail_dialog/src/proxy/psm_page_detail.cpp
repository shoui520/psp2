/*
 * MessageDetailPage (Page 3, 0x8733AFAE): displays full NP message details,
 * sender avatar/balloon, body, attachment card (AppData / Invitation / StoreLink),
 * expiration state, and launches the attached application or store URI.
 */
#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <widget/w_plane.h>
#include <widget/w_plane_button.h>
#include <widget/w_button.h>
#include <widget/w_corner_button.h>
#include <widget/w_box.h>
#include <widget/w_text.h>
#include <widget/w_appicon_simple.h>
#include <msg_dialog_util.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

static const float kSpinnerFullTurnRad = -6.2831855f;

MessageDetailPage::MessageDetailPage()
	: m_rootPlane(NULL),
	  m_backBtn(NULL),
	  m_refreshBtn(NULL),
	  m_spinnerPlane(NULL),
	  m_updatedTimeText(NULL),
	  m_footerBtn(NULL),
	  m_senderText(NULL),
	  m_balloonWidget(NULL),
	  m_avatarPlane(NULL),
	  m_dateText(NULL),
	  m_bodyText(NULL),
	  m_attachCardPlane(NULL),
	  m_attachIconPlane(NULL),
	  m_appIcon(NULL),
	  m_attachTitleText(NULL),
	  m_attachExpireText(NULL),
	  m_actionBtn(NULL)
{
}

MessageDetailPage::~MessageDetailPage()
{
}

inline void MessageDetailPage::StartBusy()
{
	if (m_refreshBtn != NULL)
		m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
	if (m_updatedTimeText != NULL)
		m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);
	if (m_spinnerPlane != NULL) {
		paf::Timer *timer = new paf::Timer();
		if (timer != NULL)
			timer->InitTimer(0.0f, 0, 0, -1, NULL);
		m_spinnerPlane->SetRot(paf::math::v4(0.0f, 0.0f, kSpinnerFullTurnRad, 0.0f),
				       0, timer, 0x10010006, 0, 0.0f, NULL, NULL);
	}
	StartBusySpinner(m_busyHideWidget, m_spinnerPlane, m_refreshBtn);
}

void MessageDetailPage::StopBusy()
{
	if (m_spinnerPlane != NULL) {
		m_spinnerPlane->SetRot(paf::math::v4(0.0f, 0.0f, kSpinnerFullTurnRad, 0.0f),
				       0, NULL, 0x10006, 0, 0.0f, NULL, NULL);
	}
	StopBusySpinner(m_busyHideWidget, m_spinnerPlane, m_refreshBtn);
	if (m_updatedTimeText != NULL) {
		paf::wstring ts = FormatCurrentLocalDateTime();
		static_cast<paf::ui::Text *>(m_updatedTimeText)->SetString(ts);
		m_updatedTimeText->Show(0xff, NULL, NULL, 0.0f);
	}
	if (m_refreshBtn != NULL)
		m_refreshBtn->Show(0xff, NULL, NULL, 0.0f);
}

void MessageDetailPage::PostFetchDetail()
{
	if (!m_msg)
		return;
	StartBusy();
	SceInt32 evId = ((m_msg->m_flags & 1u) != 0) ? EV_TASK_FETCH_DETAIL : EV_TASK_MARK_READ;
	msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
		evId, 0, 0, msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get())));
	m_pendingEvent = req;
	GetApp()->GetEventBus().PostSub(req);
}

void MessageDetailPage::LaunchAttachment()
{
	NpMessageDialogApp *app = GetApp();
	SceNpMessageType msgType = app->GetParam().type;

	if (msgType == SCE_NP_MESSAGE_TYPE_APP_DATA_ATTACHMENT ||
	    msgType == SCE_NP_MESSAGE_TYPE_INVITATION_ATTACHMENT) {
		const char *typeStr = (msgType == SCE_NP_MESSAGE_TYPE_APP_DATA_ATTACHMENT) ?
			"APP_DATA_MESSAGE" : "INVITATION_MESSAGE";
		const paf::string &titleId = app->GetTitleIdStr();
		const char *scheme = (titleId == "NPXS10001") ? "pspy" : "psgm";

		char uri[512];
		sce_paf_memset(uri, 0, sizeof(uri));
		sce_paf_snprintf(uri, sizeof(uri),
				 "%s:play?npcommid=%s&titleid=%s&type=%s&uid=%s",
				 scheme,
				 app->GetCommIdStr().c_str(),
				 titleId.c_str(),
				 typeStr,
				 m_msg ? m_msg->m_messageId.c_str() : "");

		sceAppMgrLaunchAppByUri(0x00120000, uri);
		app->SetResult(m_msg, SCE_NP_MESSAGE_DIALOG_USER_ACTION_OPEN_ATTACHED_DATA, 0, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
	} else if (msgType == SCE_NP_MESSAGE_TYPE_STORE_LINK_ATTACHMENT) {
		msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
			EV_TASK_GET_URI, 0, 0,
			msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get())));
		m_pendingEvent = req;
		app->GetEventBus().PostSub(req);
	}
}

void MessageDetailPage::RefreshUI()
{
	if (!m_msg)
		return;

	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();
	msg_api::IntrusivePtr<UserItem> sender = m_msg->m_sender;

	if (m_senderText != NULL && sender)
		static_cast<paf::ui::Text *>(m_senderText)->SetString(sender->GetOnlineIdWide());

	if (m_dateText != NULL) {
		paf::wstring dateStr = FormatUtcDateTime(m_msg->m_recvDate, L"%x %X");
		static_cast<paf::ui::Text *>(m_dateText)->SetString(dateStr);
	}

	if (m_bodyText != NULL) {
		paf::ui::Text *bodyWidget = static_cast<paf::ui::Text *>(m_bodyText);
		bodyWidget->SetString(m_msg->m_body);
		bodyWidget->SetLayoutAttribute(paf::graph::TextLayoutAttribute_MaxLineCount,
					       static_cast<int32_t>(512));
	}

	/* Position avatar and balloon depending on whether sender is self */
	msg_api::IntrusivePtr<UserItem> selfUser = app->GetTaskMgr()->GetSelfUser();
	bool isSelf = (sender && selfUser && sender.Get() == selfUser.Get());
	if (m_balloonWidget != NULL && m_avatarPlane != NULL) {
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 avatarSize = *m_avatarPlane->GetSize(0);
		paf::math::v4 balloonSize = *m_balloonWidget->GetSize(0);
		paf::math::v4 avatarPos = m_avatarPlane->GetPos(0, NULL, zero);
		paf::math::v4 balloonPos = m_balloonWidget->GetPos(0, NULL, zero);

		if (isSelf) {
			balloonPos.set_x(0.0f);
			avatarPos.set_x(balloonSize.extract_x() + 14.0f);
			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(0x7662DD43u));
			if (tex.get() != NULL)
				m_balloonWidget->SetTexture(tex, 0, 0);
		} else {
			avatarPos.set_x(0.0f);
			balloonPos.set_x(avatarSize.extract_x() + 14.0f);
			paf::intrusive_ptr<paf::graph::Surface> tex =
				plugin->GetTexture(paf::IDParam(0xC90D4C70u));
			if (tex.get() != NULL)
				m_balloonWidget->SetTexture(tex, 0, 0);
		}
		m_avatarPlane->SetPos(avatarPos, NULL, paf::ui::Widget::ANIM_MOVE,
				      0, 0.0f, NULL, NULL);
		m_balloonWidget->SetPos(balloonPos, NULL, paf::ui::Widget::ANIM_MOVE,
					0, 0.0f, NULL, NULL);
	}

	if (sender)
		sender->ApplyToWidgets(plugin, m_avatarPlane, m_balloonWidget, NULL, NULL);

	if (m_attachIconPlane != NULL)
		m_msg->ApplyIndexIcon(plugin, m_attachIconPlane);

	if (m_attachTitleText != NULL) {
		paf::wstring titleWide;
		if (!m_msg->m_titleName.empty()) {
			titleWide = m_msg->m_titleName;
		} else {
			const paf::string &fallback = app->GetTitleNameStr();
			paf::common::Utf8ToUtf16(fallback, &titleWide, 0);
		}
		static_cast<paf::ui::Text *>(m_attachTitleText)->SetString(titleWide);
	}

	if (m_attachExpireText != NULL) {
		paf::wstring expireStr;
		if ((m_msg->m_flags & 2u) != 0) {
			const wchar_t *usedStr = plugin->GetString(paf::IDParam(0x5BD535D1u));
			if (usedStr != NULL)
				expireStr = usedStr;
		} else if (m_msg->m_expireDate != 0) {
			SceRtcTick nowTick;
			nowTick.tick = 0;
			sceRtcGetCurrentNetworkTick(&nowTick);
			if (nowTick.tick > m_msg->m_expireDate) {
				const wchar_t *expStr =
					plugin->GetString(paf::IDParam(0x7B505BD4u));
				if (expStr != NULL)
					expireStr = expStr;
			} else {
				const wchar_t *fmt =
					plugin->GetString(paf::IDParam(0xE2C01FF5u));
				paf::wstring dt = FormatUtcDateTime(m_msg->m_expireDate, L"%x %X");
				if (fmt != NULL)
					expireStr = MsgDialogFormat(fmt, dt.c_str());
			}
		}
		static_cast<paf::ui::Text *>(m_attachExpireText)->SetString(expireStr);
	}

	if (m_actionBtn != NULL) {
		paf::ui::ButtonBase *btn = static_cast<paf::ui::ButtonBase *>(m_actionBtn);
		if (m_msg->m_hasDetail)
			btn->Enable(false);
		else
			btn->Disable(false);
	}
}

SceInt32 MessageDetailPage::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	switch (ev->m_id) {
	case EV_TASK_INIT_DONE:
		if (m_backBtn != NULL)
			static_cast<paf::ui::ButtonBase *>(m_backBtn)->Enable(false);
		break;

	case EV_TASK_SYNC_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			if (ev->m_valueA != 0) {
				StopBusy();
			} else {
				paf::string uidStr;
				const SceNpMessageDialogMessageDetailParam *dp =
					app->GetParam().detailParam;
				if (dp != NULL) {
					const char *idPtr =
						reinterpret_cast<const char *>(dp->messageId.uid);
					uidStr.assign(idPtr, sce_paf_strlen(idPtr));
				}
				msg_api::IntrusivePtr<StringPayload> payload(
					new StringPayload(uidStr));
				msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
					EV_TASK_GET_MSG, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get())));
				m_pendingEvent = req;
				app->GetEventBus().PostSub(req);
			}
		}
		break;

	case EV_TASK_GET_MSG_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			if (ev->m_valueA != 0 || !ev->m_obj) {
				StopBusy();
			} else {
				m_msg = static_cast<MessageItem *>(ev->m_obj.Get());
				if (m_msg->m_sender && m_msg->m_sender->HasResolvedNpId()) {
					RefreshUI();
					PostFetchDetail();
				} else if (m_msg->m_sender) {
					msg_api::IntrusivePtr<UserItemListPayload> payload(
						new UserItemListPayload());
					payload->m_items.push_back(m_msg->m_sender);
					msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
						EV_NET_LOOKUP_NPIDS, 0, 0,
						msg_api::IntrusivePtr<msg_api::RefObj>(
							payload.Get())));
					m_pendingEvent = req;
					app->GetEventBus().PostSub(req);
				} else {
					RefreshUI();
					PostFetchDetail();
				}
			}
		}
		break;

	case EV_NET_LOOKUP_NPIDS_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			if (ev->m_valueA != 0) {
				StopBusy();
				m_msg = msg_api::IntrusivePtr<MessageItem>();
			} else {
				RefreshUI();
				PostFetchDetail();
			}
		}
		break;

	case EV_TASK_MARK_READ_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			if (m_msg) {
				m_msg->m_flags |= 1u;
				msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
					EV_TASK_FETCH_DETAIL, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get())));
				m_pendingEvent = req;
				app->GetEventBus().PostSub(req);
			} else {
				StopBusy();
			}
		}
		break;

	case EV_TASK_FETCH_DETAIL_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			if (ev->m_valueA == 0 && ev->m_obj)
				m_msg = static_cast<MessageItem *>(ev->m_obj.Get());
			StopBusy();
			if (m_msg) {
				app->GetEventBus().PostSub(EV_NET_FETCH_TITLE_ICON);
				app->GetEventBus().PostSub(
					EV_NET_LOAD_IMAGE, 2, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get()));
				RefreshUI();
			}
		}
		break;

	case EV_TASK_MARK_USED_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
			if (ev->m_valueA != 0) {
				const wchar_t *errStr =
					plugin->GetString(paf::IDParam(0x59D5975Fu));
				paf::wstring body(errStr != NULL ? errStr : L"");
				msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
					new ErrorDialogCtrl(ev->m_valueA, body, EV_NONE, EV_NONE));
				app->GetDialogMgr()->OpenDialog(
					ctrl, msg_api::IntrusivePtr<PageBase>(this));
			} else {
				if (m_msg)
					m_msg->m_flags |= 2u;
				LaunchAttachment();
			}
		}
		break;

	case EV_TASK_GET_URI_DONE:
		if (ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset();
			if (ev->m_valueA == 0 && ev->m_obj) {
				StringPayload *uriPayload =
					static_cast<StringPayload *>(ev->m_obj.Get());
				app->SetLaunchUri(uriPayload->m_str.c_str());
				app->SetResult(m_msg,
					       SCE_NP_MESSAGE_DIALOG_USER_ACTION_OPEN_ATTACHED_DATA,
					       0, 1);
				app->GetEventBus().PostMain(EV_APP_FINISH);
			} else {
				const wchar_t *errStr =
					plugin->GetString(paf::IDParam(0x59D5975Fu));
				paf::wstring body(errStr != NULL ? errStr : L"");
				msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
					new ErrorDialogCtrl(ev->m_valueA, body, EV_NONE, EV_NONE));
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
			       SCE_NP_MESSAGE_DIALOG_USER_ACTION_CANCEL, 0, 1);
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
		if ((ev->m_valueB & 2) != 0 && m_msg && ev->m_obj.Get() == m_msg.Get() &&
		    m_attachIconPlane != NULL) {
			m_msg->ApplyIndexIcon(plugin, m_attachIconPlane);
		}
		break;

	case EV_NET_FETCH_PROFILE_DONE:
		if (m_msg && m_msg->m_sender && ev->m_obj.Get() == m_msg->m_sender.Get()) {
			m_msg->m_sender->ApplyToWidgets(plugin, m_avatarPlane, m_balloonWidget,
							NULL, NULL);
		}
		break;

	default:
		break;
	}

	return 0;
}

void MessageDetailPage::OnClose()
{
	if (m_pageWidget != NULL) {
		paf::ui::Widget *box = m_pageWidget->FindChild(paf::IDParam(0x77040831u), 0);
		if (box != NULL && box->IsInherit(paf::ui::Box::TypeName()))
			box->DeleteEventListener(0x00100004, this);
		paf::ui::Widget *resizeBox = m_pageWidget->FindChild(paf::IDParam(0x89F80BE6u), 0);
		if (resizeBox != NULL && resizeBox->IsInherit(paf::ui::Box::TypeName()))
			resizeBox->DeleteEventListener(0x00100004, this);
	}
}

SceInt32 MessageDetailPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;
	if (m_pendingEvent) {
		GetApp()->GetEventBus().PostSub(
			EV_TASK_CANCEL, 0, 0,
			msg_api::IntrusivePtr<msg_api::RefObj>(m_pendingEvent.Get()));
		m_pendingEvent.Reset();
	}
	m_msg = msg_api::IntrusivePtr<MessageItem>();
	return 1;
}

SceInt32 MessageDetailPage::OnActivate(SceInt32 fromPageId,
				       msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	(void)fromPageId;
	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	if (m_pageWidget == NULL) {
		paf::Plugin::PageOpenParam openParam;
		openParam.overwrite_draw_priority = -1;
		openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
		paf::ui::Widget *scene = plugin->PageOpen(GetPageResId(), openParam);
		m_pageWidget = scene;

		if (scene != NULL) {
			paf::Plugin::TemplateOpenParam tplParam;
			plugin->TemplateOpen(scene, paf::IDParam(0xA6F0544Cu), tplParam);

			paf::ui::Widget *root = scene->FindChild(paf::IDParam(0xF01C46A3u), 0);
			if (root != NULL && root->IsInherit(paf::ui::Plane::TypeName()))
				m_rootPlane = root;

			if (m_rootPlane != NULL) {
				paf::ui::Widget *w = NULL;
				w = m_rootPlane->FindChild(paf::IDParam(0xBD9AF01Bu), 0);
				if (w != NULL && w->IsInherit(paf::ui::Text::TypeName()))
					m_senderText = w;

				m_balloonWidget =
					m_rootPlane->FindChild(paf::IDParam(0xDB179989u), 0);

				w = m_rootPlane->FindChild(paf::IDParam(0x433B87D2u), 0);
				if (w != NULL && w->IsInherit(paf::ui::Plane::TypeName()))
					m_avatarPlane = w;

				w = m_rootPlane->FindChild(paf::IDParam(0xC954FCA6u), 0);
				if (w != NULL) {
					paf::ui::Widget *dt =
						w->FindChild(paf::IDParam(0x254E35BFu), 0);
					if (dt != NULL && dt->IsInherit(paf::ui::Text::TypeName()))
						m_dateText = dt;
				}

				w = m_rootPlane->FindChild(paf::IDParam(0xC768B959u), 0);
				if (w != NULL && w->IsInherit(paf::ui::Text::TypeName()))
					m_bodyText = w;

				paf::ui::Widget *attachBox =
					m_rootPlane->FindChild(paf::IDParam(0x70EEA66Au), 0);
				if (attachBox != NULL &&
				    attachBox->IsInherit(paf::ui::Box::TypeName())) {
					SceNpMessageType msgType = app->GetParam().type;
					if (msgType == SCE_NP_MESSAGE_TYPE_STORE_LINK_ATTACHMENT) {
						plugin->TemplateOpen(
							attachBox, paf::IDParam(0xA9EE8ABEu),
							tplParam);
						m_attachCardPlane = attachBox->FindChild(
							paf::IDParam(0xFDE63EA4u), 0);
						m_attachIconPlane = attachBox->FindChild(
							paf::IDParam(0xF78C6787u), 0);
						m_attachTitleText = attachBox->FindChild(
							paf::IDParam(0x0ACA1FFCu), 0);
						m_actionBtn = attachBox->FindChild(
							paf::IDParam(0xF1795498u), 0);
						if (m_actionBtn != NULL &&
						    m_actionBtn->IsInherit(
							    paf::ui::Button::TypeName())) {
							m_actionBtn->AddEventListener(
								paf::ui::ButtonBase::CB_BTN_DECIDE,
								this, true);
						}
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
						m_actionBtn = attachBox->FindChild(
							paf::IDParam(0x1B2E71E6u), 0);
						if (m_actionBtn != NULL &&
						    m_actionBtn->IsInherit(
							    paf::ui::Button::TypeName())) {
							m_actionBtn->AddEventListener(
								paf::ui::ButtonBase::CB_BTN_DECIDE,
								this, true);
						}

						paf::ui::Widget *resizeBox = attachBox->FindChild(
							paf::IDParam(0x89F80BE6u), 0);
						if (resizeBox != NULL &&
						    resizeBox->IsInherit(
							    paf::ui::Box::TypeName())) {
							resizeBox->AddEventListener(0x00100004,
										    this, true);
						}
					}
				}
			}

			/* Header */
			plugin->TemplateOpen(scene, paf::IDParam(0x51057E17u), tplParam);
			paf::ui::Widget *hdrPlane = scene->FindChild(paf::IDParam(0xF801F00Eu), 0);
			if (hdrPlane != NULL) {
				plugin->TemplateOpen(hdrPlane, paf::IDParam(0x37DD78B9u), tplParam);

				m_backBtn = hdrPlane->FindChild(paf::IDParam(0x0505EB40u), 0);
				if (m_backBtn != NULL &&
				    m_backBtn->IsInherit(paf::ui::PlaneButton::TypeName())) {
					if (!app->GetTaskMgr()->IsSignedIn())
						static_cast<paf::ui::ButtonBase *>(m_backBtn)
							->Disable(false);
					m_backBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
				}

				m_busyShowWidget =
					hdrPlane->FindChild(paf::IDParam(0xE9FAA7B3u), 0);

				m_refreshBtn = hdrPlane->FindChild(paf::IDParam(0x5A25B92Bu), 0);
				if (m_refreshBtn != NULL &&
				    m_refreshBtn->IsInherit(paf::ui::Button::TypeName())) {
					m_refreshBtn->AddEventListener(
						paf::ui::ButtonBase::CB_BTN_DECIDE, this, true);
					m_refreshBtn->Hide(0xff, NULL, NULL, 0.0f);
				}

				m_spinnerPlane = hdrPlane->FindChild(paf::IDParam(0x4DF4C6B3u), 0);
				if (m_spinnerPlane != NULL)
					m_spinnerPlane->Hide(0xff, NULL, NULL, 0.0f);

				paf::ui::Widget *hiddenTitle =
					hdrPlane->FindChild(paf::IDParam(0x22F505E8u), 0);
				if (hiddenTitle != NULL)
					hiddenTitle->Hide(0xff, NULL, NULL, 0.0f);

				m_updatedTimeText =
					hdrPlane->FindChild(paf::IDParam(0x5F63DDFEu), 0);
				if (m_updatedTimeText != NULL)
					m_updatedTimeText->Hide(0xff, NULL, NULL, 0.0f);

				m_busyHideWidget =
					hdrPlane->FindChild(paf::IDParam(0x5EB2A082u), 0);
				if (m_busyHideWidget != NULL &&
				    m_busyHideWidget->IsInherit(paf::ui::Text::TypeName())) {
					const wchar_t *st =
						plugin->GetString(paf::IDParam(0x5514BA2Du));
					static_cast<paf::ui::Text *>(m_busyHideWidget)
						->SetString(paf::wstring(st != NULL ? st : L""));
					m_busyHideWidget->Hide(0xff, NULL, NULL, 0.0f);
				}
			}

			/* Footer corner button */
			plugin->TemplateOpen(scene, paf::IDParam(0x834C912Bu), tplParam);
			m_footerBtn = scene->FindChild(paf::IDParam(0x8A2D16CDu), 0);
			if (m_footerBtn != NULL &&
			    m_footerBtn->IsInherit(paf::ui::CornerButton::TypeName())) {
				m_footerBtn->Show(0xff, NULL, NULL, 0.0f);
				m_footerBtn->AddEventListener(paf::ui::ButtonBase::CB_BTN_DECIDE,
							      this, true);
			}
		}
	}

	if (param) {
		m_msg = static_cast<MessageItem *>(param.Get());
		RefreshUI();
		PostFetchDetail();
	} else {
		StartBusy();
		msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
			EV_TASK_SYNC, 0, 0, msg_api::IntrusivePtr<msg_api::RefObj>()));
		m_pendingEvent = req;
		app->GetEventBus().PostSub(req);
	}
	return 1;
}

int32_t MessageDetailPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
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

	if (type != paf::ui::ButtonBase::CB_BTN_DECIDE)
		return 0;

	if (hash == 0x1B2E71E6u || hash == 0xF1795498u) {
		bool expired = false;
		if (m_msg && m_msg->m_expireDate != 0) {
			SceRtcTick nowTick;
			nowTick.tick = 0;
			sceRtcGetCurrentNetworkTick(&nowTick);
			if (nowTick.tick > m_msg->m_expireDate)
				expired = true;
		}

		if (!m_msg || !m_msg->m_hasDetail || (m_msg->m_flags & 2u) != 0 || expired) {
			msg_api::IntrusivePtr<DialogCtrlBase> ctrl(new MsgDialogCtrl(
				0xD248462Cu, SceCommonGuiDialog_AF75CA6D, EV_NONE, EV_NONE));
			app->GetDialogMgr()->OpenDialog(
				ctrl, msg_api::IntrusivePtr<PageBase>(this));
		} else {
			msg_api::IntrusivePtr<DialogCtrlBase> waitCtrl(new MsgDialogCtrl(
				0x632B6733u, SceCommonGuiDialog_2A68B4A4, EV_NONE, EV_NONE));
			app->GetDialogMgr()->OpenDialog(
				waitCtrl, msg_api::IntrusivePtr<PageBase>(this));

			msg_api::IntrusivePtr<DialogEvent> req(new DialogEvent(
				EV_TASK_MARK_USED, 0, 0,
				msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get())));
			m_pendingEvent = req;
			app->GetEventBus().PostSub(req);
		}
	} else if (hash == 0x5A25B92Bu) {
		if (m_msg)
			PostFetchDetail();
	} else if (hash == 0x8A2D16CDu) {
		if (app->GetParam().mode == SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_DETAIL) {
			app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
				       SCE_NP_MESSAGE_DIALOG_USER_ACTION_CANCEL, 1, 1);
			app->GetEventBus().PostMain(EV_APP_FINISH);
		} else {
			app->GetEventBus().PostMain(EV_PAGE_ACTIVATE, PAGE_ID_MESSAGE_LIST);
		}
	} else if (hash == 0x0505EB40u) {
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(),
			       SCE_NP_MESSAGE_DIALOG_USER_ACTION_CANCEL, 1, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
	}

	return 0;
}

} /* namespace psm_proxy */
