/*
 * MessageGetPage (Page 5, 0xC922E3B3): headless sync -> get/latest ->
 * NP ID lookup -> fetch detail -> extract data -> mark read/used flow
 * for SCE_NP_MESSAGE_DIALOG_MODE_MESSAGE_GET.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

MessageGetPage::MessageGetPage()
	: m_canceled(false),
	  m_lookupSeq(0)
{
}

MessageGetPage::~MessageGetPage()
{
}

__attribute__((always_inline)) void MessageGetPage::PostTrackedTask(
	SceInt32 eventId, SceInt64 valueA, SceInt64 valueB,
	const msg_api::IntrusivePtr<msg_api::RefObj> &obj)
{
	m_pendingEvent.Reset(new DialogEvent(eventId, valueA, valueB, obj));
	GetApp()->GetEventBus().PostSub(m_pendingEvent);
}

SceInt32 MessageGetPage::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	NpMessageDialogApp *app = GetApp();

	switch (ev->m_id) {
	case EV_GET_CANCEL_WAIT:
		m_canceled = true;
		app->GetEventBus().PostSub(
			EV_TASK_CANCEL, 0, 0,
			msg_api::IntrusivePtr<msg_api::RefObj>(m_pendingEvent.Get()));
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(), 5, 1, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
		break;

	case EV_GET_FINISH: {
		app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
		SceInt32 action = (ev->m_valueA == 0) ? 4 : 5;
		app->SetResult(m_msg, action, 0, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
		break;
	}

	case EV_TASK_SYNC_DONE:
		if (!m_canceled && ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			if (ev->m_valueA != 0) {
				app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
			} else if ((app->GetParam().options & 0x10u) != 0) {
				PostTrackedTask(EV_TASK_GET_LATEST);
			} else {
				paf::string msgIdStr;
				const SceNpMessageDialogMessageGetParam *gp = app->GetParam().getParam;
				if (gp != NULL) {
					const char *idPtr =
						reinterpret_cast<const char *>(gp->messageId.uid);
					msgIdStr.assign(idPtr, sce_paf_strlen(idPtr));
				}
				msg_api::IntrusivePtr<StringPayload> payload(
					new StringPayload(msgIdStr));
				PostTrackedTask(
					EV_TASK_GET_MSG, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
			}
		}
		break;

	case EV_TASK_GET_LATEST_DONE:
		if (!m_canceled && ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			paf::string latestId;
			if (ev->m_obj) {
				StringPayload *sp = static_cast<StringPayload *>(ev->m_obj.Get());
				latestId = sp->m_str;
			}
			if (latestId.empty()) {
				app->GetDialogMgr()->CloseDialog(DIALOG_TYPE_MSG);
				app->SetResult(msg_api::IntrusivePtr<MessageItem>(), 6, 0, 1);
				app->GetEventBus().PostMain(EV_APP_FINISH);
			} else {
				msg_api::IntrusivePtr<StringPayload> payload(
					new StringPayload(latestId));
				PostTrackedTask(
					EV_TASK_GET_MSG, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
			}
		}
		break;

	case EV_TASK_GET_MSG_DONE:
		if (!m_canceled && ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			m_pendingEvent.Reset(NULL);
			msg_api::IntrusivePtr<MessageItem> msg;
			if (ev->m_obj)
				msg = msg_api::IntrusivePtr<MessageItem>(
					static_cast<MessageItem *>(ev->m_obj.Get()));

			if (ev->m_valueA != 0 || !msg) {
				app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
			} else {
				m_msg = msg;
				if (m_msg->m_sender && m_msg->m_sender->HasResolvedNpId()) {
					msg_api::IntrusivePtr<StringPayload> payload(
						new StringPayload(m_msg->m_messageId));
					PostTrackedTask(
						EV_TASK_FETCH_DETAIL, 0, 0,
						msg_api::IntrusivePtr<msg_api::RefObj>(
							payload.Get()));
				} else {
					paf::vector<msg_api::IntrusivePtr<UserItem> > users;
					if (m_msg->m_sender)
						users.push_back(m_msg->m_sender);
					++m_lookupSeq;
					msg_api::IntrusivePtr<UserItemListPayload> payload(
						new UserItemListPayload(users));
					PostTrackedTask(
						EV_NET_LOOKUP_NPIDS, m_lookupSeq, 0,
						msg_api::IntrusivePtr<msg_api::RefObj>(
							payload.Get()));
				}
			}
		}
		break;

	case EV_NET_LOOKUP_NPIDS_DONE:
		if (ev->m_valueB == m_lookupSeq) {
			if (ev->m_valueA != 0) {
				app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
			} else if (m_msg) {
				msg_api::IntrusivePtr<StringPayload> payload(
					new StringPayload(m_msg->m_messageId));
				PostTrackedTask(
					EV_TASK_FETCH_DETAIL, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
			}
		}
		break;

	case EV_TASK_FETCH_DETAIL_DONE:
		if (!m_canceled && ev->m_valueB == reinterpret_cast<SceIntPtr>(m_pendingEvent.Get())) {
			msg_api::IntrusivePtr<MessageItem> detailMsg;
			if (ev->m_obj)
				detailMsg = msg_api::IntrusivePtr<MessageItem>(
					static_cast<MessageItem *>(ev->m_obj.Get()));

			if (ev->m_valueA != 0 || !detailMsg) {
				app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
			} else {
				m_msg = detailMsg;
				PostTrackedTask(
					EV_TASK_EXTRACT_GET, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get()));
			}
		}
		break;

	case EV_TASK_EXTRACT_GET_DONE:
		if (!m_canceled) {
			if (ev->m_valueA != 0) {
				app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
			} else if ((app->GetParam().options & 3u) == 3u) {
				PostTrackedTask(
					EV_TASK_MARK_USED, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get()));
			} else if (m_msg && (m_msg->m_flags & 1u) != 0) {
				app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
			} else {
				PostTrackedTask(
					EV_TASK_MARK_READ, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(m_msg.Get()));
			}
		}
		break;

	case EV_TASK_MARK_READ_DONE:
		if (!m_canceled)
			app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
		break;

	case EV_TASK_MARK_USED_DONE:
		if (!m_canceled) {
			if (ev->m_valueA == 0 && m_msg)
				m_msg->MarkUsedFlag();
			app->GetEventBus().PostMain(EV_GET_FINISH, ev->m_valueA, ev->m_valueB);
		}
		break;

	case EV_FATAL_ERROR: {
		paf::Plugin *plugin = app->GetPlugin();
		const wchar_t *msgText = plugin->GetString(paf::IDParam(0x611188EBu));
		paf::wstring body(msgText != NULL ? msgText : L"");
		msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
			new ErrorDialogCtrl(static_cast<SceInt32>(ev->m_valueA), body,
					    EV_FATAL_ERROR_OK, 0));
		app->GetDialogMgr()->OpenDialog(ctrl, msg_api::IntrusivePtr<PageBase>(this));
		return 1;
	}

	case EV_FATAL_ERROR_OK:
		app->SetResult(msg_api::IntrusivePtr<MessageItem>(), 5, 1, 1);
		app->GetEventBus().PostMain(EV_APP_FINISH);
		return 1;

	default:
		break;
	}
	return 0;
}

int32_t MessageGetPage::Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;
	return 0;
}

SceInt32 MessageGetPage::OnActivate(SceInt32 fromPageId,
				    msg_api::IntrusivePtr<msg_api::RefObj> param)
{
	(void)fromPageId;

	if (param)
		m_msg = msg_api::IntrusivePtr<MessageItem>(static_cast<MessageItem *>(param.Get()));
	else
		m_msg = msg_api::IntrusivePtr<MessageItem>();

	NpMessageDialogApp *app = GetApp();
	paf::Plugin *plugin = app->GetPlugin();

	paf::Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = -1;
	openParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
	plugin->PageOpen(GetPageResId(), openParam);

	PostTrackedTask(EV_TASK_SYNC);

	msg_api::IntrusivePtr<DialogCtrlBase> ctrl(
		new MsgDialogCtrl(0x632B6733u, SceCommonGuiDialog_F8B2D7E1, 0,
				  EV_GET_CANCEL_WAIT));
	app->GetDialogMgr()->OpenDialog(ctrl, msg_api::IntrusivePtr<PageBase>(this));
	return 1;
}

SceInt32 MessageGetPage::OnDeactivate(SceInt32 toPageId)
{
	(void)toPageId;

	if (m_pendingEvent) {
		GetApp()->GetEventBus().PostSub(
			EV_TASK_CANCEL, 0, 0,
			msg_api::IntrusivePtr<msg_api::RefObj>(m_pendingEvent.Get()));
		m_pendingEvent.Reset(NULL);
	}
	m_msg = msg_api::IntrusivePtr<MessageItem>();
	return 1;
}

} /* namespace psm_proxy */
