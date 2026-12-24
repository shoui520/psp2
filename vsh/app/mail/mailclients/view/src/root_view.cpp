/*
 * RootView (0x8102422C..0x81026278).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <std/string.h>
#include <np/np_error.h>
#include <thread/thread.h>
#include <widget/w_plane.h>
#include "np/np_manager/np_manager.h"
#include "np/np_utility/np_utility_internal.h"
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "controller/include/mail_tasks.h"
#include "manager/include/account.h"
#include "view/include/header_footer_view.h"
#include "view/include/root_view.h"
#include "view/include/sign_in_view.h"
#include "view/include/widget_util.h"
#include "vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_session.h"

using namespace paf;
using namespace paf::common;

extern "C" {
int32_t SceNpManager_A775A452(void);
int32_t SceNpManager_BF8921C8(int32_t *isPlus);
int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);
}

namespace mail {

RootView::RootView()
	: m_busyDialogId("Root_BusyDialog")
	, m_progressDialogId("Root_ProgressDialog")
	, m_pendingLaunch()
{
	m_viewFlags |= FLAG_INITIALIZING | 2;
}

RootView::~RootView()
{
}

/* A group begun for a message that was never sent goes with the view that showed it */
void RootView::RemoveEmptyGroup()
{
	if (PsnMailPlugin::GetInstance()->GetAccount()->CountGroupMessages(GetCurrentGroup()) == 0)
		PsnMailPlugin::GetInstance()->GetAccount()->RemoveGroup(GetCurrentGroup());
}

void RootView::StartNewMessage(intrusive_ptr<LaunchParam> param)
{
	RemoveEmptyGroup();
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		13, 0, 0, param);
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		13, 4, 2, param);
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		11, 4, 0, param);
}

/* Nothing is launched over a dialog that cannot be closed: the request waits for it */
bool RootView::CanLaunch(intrusive_ptr<LaunchParam> param)
{
	DialogManager *dialogMgr = PsnMailPlugin::GetInstance()->m_dialogMgr;
	intrusive_ptr<MailDialogBase> dialog = dialogMgr->m_overlayDialog.get() != NULL ?
						       dialogMgr->m_overlayDialog :
						       dialogMgr->m_currentDialog;

	if (dialog.get() != NULL) {
		if (!dialog->GetFlag()) {
			CloseAllPopupsOrDispatch();
			MailDialogBase::CloseDialogById(0xFFFE);
		} else {
			intrusive_ptr<LaunchParam> pending = param;
			if (m_pendingLaunch.get() == NULL && pending.get() != NULL)
				m_pendingLaunch = pending;
			return false;
		}
	}
	return true;
}

static inline void ShowErrorDialog(int32_t errorCode, int32_t okEventId, int32_t cancelEventId,
				   vector<string> *args)
{
	ErrorDialog *dialog = new ErrorDialog(errorCode, okEventId, cancelEventId, args);

	if (dialog != NULL) {
		MailView::CloseAllPopupsOrDispatch();
		MailDialogBase::ShowDialog(intrusive_ptr<MailDialogBase>(dialog));
	}
}

int32_t RootView::ProcessLaunchParam(int32_t *command, bool isRunning)
{
	*command = MailtoParser::CMD_NONE;

	string uri = PsnMailPlugin::GetInstance()->PopAppParam();
	intrusive_ptr<LaunchParam> param(new LaunchParam);
	if (param.get() == NULL)
		return MAIL_ERROR_GENERIC;

	int32_t ret = param->m_value.Parse(uri);
	if (ret != 0) {
		ShowErrorDialog(ret, 16, 16, NULL);
		return MAIL_ERROR_GENERIC;
	}
	*command = param->m_value.m_command;
	if (!param->m_value.IsSupported()) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(16, 0, 0,
								       intrusive_ptr<RefObj>(NULL));
		return MAIL_ERROR_GENERIC;
	}

	switch (*command) {
	case MailtoParser::CMD_SEND: {
		vector<intrusive_ptr<Address> > recipients;

		param->m_value.GetAddresses(MailtoParser::PARAM_TO, recipients);
		if (recipients.size() == 0) {
			if (!CanLaunch(param))
				return 0;
			if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState != 0) {
				intrusive_ptr<LaunchParam> pending = param;
				if (m_pendingLaunch.get() == NULL)
					m_pendingLaunch = pending;
				return 0;
			}
			StartNewMessage(param);
			return 0;
		}

		vector<string> onlineIds;
		for (vector<intrusive_ptr<Address> >::iterator it = recipients.begin();
		     it != recipients.end(); ++it) {
			intrusive_ptr<Address> recipient = *it;
			onlineIds.push_back(recipient->m_onlineId);
		}

		intrusive_ptr<NetworkRequest> request =
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestCheckRecipients(onlineIds,
											  false);
		request->Wait(0);
		ret = request->m_result;
		switch (ret) {
		case MAIL_ERROR_NET_DISCONNECTED:
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				57, MAIL_ERROR_NET_DISCONNECTED, 0, intrusive_ptr<RefObj>(NULL));
			/* the message can be written without the server */
		case 0:
			if (!CanLaunch(param))
				return 0;
			if (PsnMailPlugin::GetInstance()->GetAccount()->m_sendState != 0) {
				intrusive_ptr<LaunchParam> pending = param;
				if (m_pendingLaunch.get() == NULL && pending.get() != NULL)
					m_pendingLaunch = pending;
				return 0;
			}
			while (!PsnMailPlugin::GetInstance()->m_viewStack->m_isReady)
				thread::Sleep(200);
			StartNewMessage(param);
			return 0;
		case SCE_NP_COMMUNITY_SERVER_ERROR_NO_SUCH_USER_NPID: {
			intrusive_ptr<ValueBox<vector<string> > > missingUsers(
				static_cast<ValueBox<vector<string> > *>(
					request->m_objArgs[1].get()));
			if (missingUsers.get() != NULL) {
				vector<string> names;
				for (vector<string>::iterator it = missingUsers->m_value.begin();
				     it != missingUsers->m_value.end(); ++it)
					names.push_back(*it);
				CloseAllPopupsOrDispatch();
				MailDialogBase::CloseDialogById(0xFFFE);
				ShowErrorDialog(MAIL_ERROR_WRONG_ONLINE_ID, 16, 16, &names);
			}
			return MAIL_ERROR_GENERIC;
		}
		case MAIL_ERROR_BLOCKED_USER:
			CloseAllPopupsOrDispatch();
			MailDialogBase::CloseDialogById(0xFFFE);
			ShowErrorDialog(MAIL_ERROR_BLOCKED_USER, 16, 16, NULL);
			return MAIL_ERROR_GENERIC;
		default:
			CloseAllPopupsOrDispatch();
			MailDialogBase::CloseDialogById(0xFFFE);
			ShowErrorDialog(ret, 16, 16, NULL);
			return MAIL_ERROR_GENERIC;
		}
	}
	case MailtoParser::CMD_CHATVIEW:
	case MailtoParser::CMD_RECIPIENTLIST:
		if (!CanLaunch(intrusive_ptr<LaunchParam>(NULL)))
			return 0;
		RemoveEmptyGroup();
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 3, 0,
								       intrusive_ptr<RefObj>(NULL));
		break;
	case MailtoParser::CMD_VIEW: {
		if (!CanLaunch(intrusive_ptr<LaunchParam>(NULL)))
			return 0;
		RemoveEmptyGroup();
		if (isRunning) {
			ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_wait, 0, 0, 0, 2,
					     false, m_busyDialogId.GetIDHash(), 100, 0);
			if (PsnMailPlugin::GetInstance()->m_mailRequestMgr.SearchGroups() < 0)
				return MAIL_ERROR_GENERIC;
		}

		uint64_t groupId = msg_api::GetSentGroupId();
		string messageId(param->m_value.GetParam(MailtoParser::PARAM_UID));
		intrusive_ptr<GroupInfo> group =
			PsnMailPlugin::GetInstance()->GetAccount()->FindGroup(groupId);
		if (group.get() == NULL) {
			ShowErrorDialog(MAIL_ERROR_NO_MESSAGE, 16, 16, NULL);
			return MAIL_ERROR_GENERIC;
		}

		intrusive_ptr<MessageInfo> message =
			PsnMailPlugin::GetInstance()->m_mailRequestMgr.GetLatestMessage(
				group, messageId.c_str());
		if (message.get() == NULL || (message->m_flags & 4) != 0) {
			ShowErrorDialog(MAIL_ERROR_NO_MESSAGE, 16, 16, NULL);
			return MAIL_ERROR_GENERIC;
		}

		intrusive_ptr<GroupInfo> current = GetCurrentGroup();
		PsnMailPlugin::GetInstance()->GetAccount()->ClearMessages();
		PsnMailPlugin::GetInstance()->m_mailRequestMgr.SearchMessages(group);
		message = PsnMailPlugin::GetInstance()->GetAccount()->AddOrUpdateMessage(message,
											 true);
		MailDialogBase::CloseDialogById(0x201);
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			13, 8, 2, message);
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			11, 8, 0, message);
		break;
	}
	}
	return 0;
}

int32_t RootView::OnEvent(intrusive_ptr<MailEvent> event)
{
	switch (event->m_eventId) {
	case 1: {
		if (SceNpManager_A775A452() == 1) {
			intrusive_ptr<SignInView> signIn =
				static_pointer_cast<SignInView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(SignInView::VIEW_ID));
			if ((signIn->m_viewFlags & 1) != 0) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					47, 0, 0, intrusive_ptr<RefObj>(NULL));
			} else if ((m_viewFlags & FLAG_INITIALIZED) != 0) {
				NpManagerAccountInfo info;

				sce_paf_memset(&info, 0, sizeof(info));
				if (SceNpManager_E45E4003(&info) == 0) {
					intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()
									      ->GetAccount()
									      ->m_selfAddress;
					if (self.get() != NULL) {
						int32_t isPlus = 0;

						SceNpManager_BF8921C8(&isPlus);
						self->UpdateProfile(
							info.avatarUrl.data,
							reinterpret_cast<const NpLookupPanel *>(
								&info.panelBgc),
							isPlus != 0);
					}
				}
			}
		} else {
			m_viewFlags &= ~FLAG_INITIALIZING;
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 9, 0, intrusive_ptr<RefObj>(NULL));
		}

		intrusive_ptr<MailView> view =
			PsnMailPlugin::GetInstance()->m_viewStack->m_currentView;
		if (view.get() != NULL && view->GetViewId() == 10)
			CheckNotifySettingTask::Submit();
		break;
	}
	case 2:
		if ((m_viewFlags & FLAG_INITIALIZED) != 0 &&
		    PsnMailPlugin::GetInstance()->m_appParams.size() != 0) {
			int32_t command = MailtoParser::CMD_NONE;
			ProcessLaunchParam(&command, true);
		}
		break;
	case 4: {
		intrusive_ptr<MailTask> task = static_pointer_cast<MailTask>(event->m_obj);

		if (task.get() != NULL && task->GetTaskType() == 1)
			PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
				15, event->m_valueA, 0, intrusive_ptr<RefObj>(NULL));
		break;
	}
	case 9:
		if (SceNpManager_A775A452() == 1) {
			if ((m_viewFlags & FLAG_INITIALIZED) == 0)
				InitAccountTask::Submit();
		} else {
			m_viewFlags &= ~FLAG_INITIALIZING;
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 9, 0, intrusive_ptr<RefObj>(NULL));
		}
		break;
	case 10: {
		vector<string> *args = NULL;

		if (event->m_obj.get() != NULL) {
			intrusive_ptr<ValueBox<vector<string> > > box(
				static_cast<ValueBox<vector<string> > *>(event->m_obj.get()));
			args = &box->m_value;
		}
		ShowErrorDialog(event->m_valueA, event->m_valueB, 0, args);
		break;
	}
	case 14:
		if (m_pendingLaunch.get() != NULL) {
			StartNewMessage(m_pendingLaunch);
			m_pendingLaunch = NULL;
		}
		break;
	case 15: {
		int32_t ret = event->m_valueA;

		if (ret == 0 || ret == MAIL_ERROR_PENDING) {
			int32_t command;

			m_viewFlags |= FLAG_INITIALIZED;
			if (PsnMailPlugin::GetInstance()->m_appParams.size() != 0 &&
			    (ProcessLaunchParam(&command, false),
			     command == MailtoParser::CMD_VIEW)) {
				intrusive_ptr<RefObj> time(
					new ValueBox<wstring>(FormatCurrentDateTime()));
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(57, 0, 0,
										       time);
			} else if (ret != 0) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					57, MAIL_ERROR_PENDING, 0,
					intrusive_ptr<RefObj>(NULL));
			} else {
				SyncServerTask::Submit(true, false, 31);
			}
		} else {
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				10, MAIL_ERROR_INIT_FAILED, 0, intrusive_ptr<RefObj>(NULL));
			ShowErrorDialog(MAIL_ERROR_INIT_FAILED, 0, 0, NULL);
		}
		break;
	}
	case 16: {
		intrusive_ptr<MailView> view =
			PsnMailPlugin::GetInstance()->m_viewStack->m_currentView;
		bool isRoot = view->GetViewId() == VIEW_ID;

		view = intrusive_ptr<MailView>(NULL);
		if (isRoot)
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 3, 0, intrusive_ptr<RefObj>(NULL));
		break;
	}
	case 17:
		if ((m_viewFlags & FLAG_INITIALIZED) != 0) {
			SyncServerTask::Submit(true, false, 31);
		} else {
			ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_wait, 0, 0, 0, 0,
					     false, m_busyDialogId.GetIDHash(), 100, 0);
			InitAccountTask::Submit();
		}
		break;
	case 18:
		sceAppMgrLaunchAppByName(0x70000, "NPXS10018", NULL);
		break;
	case 36:
		ProgressDialog::UpdateProgress(m_progressDialogId, event->m_valueA, true,
					       static_cast<int32_t>(event->m_valueB) ==
						       static_cast<int32_t>(event->m_valueA));
		break;
	case 38:
		PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(8);
		PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelTasksByType(9);
		break;
	case 46:
		if ((static_cast<int32_t>(event->m_valueB) & 1) == 0) {
			m_viewFlags &= ~FLAG_INITIALIZING;
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				11, 9, 0, intrusive_ptr<RefObj>(NULL));
		}
		break;
	case 55: {
		intrusive_ptr<SignInView> signIn =
			static_pointer_cast<SignInView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(SignInView::VIEW_ID));
		if ((signIn->m_viewFlags & 1) == 0)
			ShowErrorDialog(MAIL_ERROR_SIGNIN_REQUIRED, 9, 9, NULL);
		break;
	}
	case 56: {
		intrusive_ptr<HeaderFooterView> view =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		if (view.get() != NULL && !view->IsUpdating())
			view->BeginUpdate();
		break;
	}
	case 57: {
		intrusive_ptr<HeaderFooterView> view =
			static_pointer_cast<HeaderFooterView>(PsnMailPlugin::GetInstance()->m_viewStack->FindView(HeaderFooterView::VIEW_ID));
		if (view.get() != NULL) {
			wstring text(L"");
			bool isQuiet = event->m_valueB != 0;
			int32_t ret = event->m_valueA;
			bool succeeded;

			if (ret == 0) {
				succeeded = true;
				if (PsnMailPlugin::GetInstance()->m_networkMgr.IsNetConnected()) {
					if (event->m_obj.get() != NULL) {
						intrusive_ptr<ValueBox<wstring> > time(
							static_cast<ValueBox<wstring> *>(
								event->m_obj.get()));
						text = time->m_value;
					} else {
						text = view->GetUpdateText();
					}
				}
			} else {
				succeeded = false;
				if (ret == MAIL_ERROR_ABORTED || isQuiet)
					succeeded = true;
			}
			view->EndUpdate(succeeded, text);
		}
		break;
	}
	case 59:
		PsnMailPlugin::GetInstance()->m_sessionRequestMgr.AbortRequest(event->m_valueA);
		break;
	case 61:
		PsnMailPlugin::GetInstance()->m_mailRequestMgr.CancelReceiveTask(event->m_valueA);
		break;
	case 62:
		PsnMailPlugin::GetInstance()->m_mailRequestMgr.CancelSendTask(event->m_valueA);
		break;
	case 63:
		TitleSearchTask::AbortWebApiAndSession(event->m_valueA, event->m_valueB);
		break;
	case 65: {
		intrusive_ptr<ValueBox<vector<const char *> > > box(
			static_cast<ValueBox<vector<const char *> > *>(event->m_obj.get()));
		vector<const char *> messageIds(box->m_value);

		box = intrusive_ptr<ValueBox<vector<const char *> > >();
		PsnMailPlugin::GetInstance()->m_mailRequestMgr.MarkMessagesSeen(event->m_valueA,
										messageIds);
		break;
	}
	}
	return 0;
}

int32_t RootView::Do(int32_t, ui::Handler *, ui::Event *)
{
	return 0;
}

void RootView::ShowSavingDialog(bool show)
{
	if (show)
		ProgressDialog::Show(SceCommonGuiDialog_2A68B4A4, rco::msg_saving_pls_wait, 0, 0, 0,
				     0, true, m_busyDialogId.GetIDHash(), 100, 0);
	else
		MailDialogBase::CloseDialogById(0x201);
}

int32_t RootView::OnOpen(uint32_t, int64_t, intrusive_ptr<RefObj>)
{
	if (m_page != NULL)
		return 1;

	ui::Scene *base =
		PsnMailPlugin::GetInstance()->m_viewStack->GetBasePage(IDParam(rco::page_base));
	if (base == NULL)
		return 0;
	if (OpenTemplate(base, IDParam(rco::root_initialize_template)) != 0)
		return 0;

	m_page = WidgetCast<ui::Plane>(base->GetChild(base->m_children.size() - 1));
	if (m_page == NULL)
		return 0;
	if (OpenTemplate(m_page, IDParam(rco::template_mail_floating_header)) != 0)
		return 0;

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header == NULL)
		return 0;
	if (OpenTemplate(header, IDParam(rco::template_update_indicator)) != 0)
		return 0;
	StartUpdateIndicator(header, IDParam(rco::plane_update_indicator),
			     IDParam(rco::button_update_indicator_base));
	return 1;
}

void RootView::OnOpenDone()
{
	m_viewFlags &= ~FLAG_INITIALIZING;
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(11, 9, 0, intrusive_ptr<RefObj>(NULL));
}

int32_t RootView::OnClose(uint32_t)
{
	MailDialogBase::CloseDialogById(0x201);

	ui::Plane *header = FindWidget<ui::Plane>(m_page, IDParam(rco::mail_floating_header));
	if (header != NULL)
		StopUpdateIndicator(header, IDParam(rco::plane_update_indicator),
				    IDParam(rco::button_update_indicator_base));
	return 1;
}

intrusive_ptr<ViewTransition> RootView::CreateTransition(uint32_t, uint32_t toId)
{
	if (toId == GetViewId())
		return intrusive_ptr<ViewTransition>(new FadeTransition(1.0f));
	if (toId == SignInView::VIEW_ID)
		return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
	return intrusive_ptr<ViewTransition>(new FadeTransition(0.0f));
}

} /* namespace mail */
