/*
 * MailTask subclasses Batch C (0x81047FCE..0x8104A66C):
 *   FriendSelectTask, LeaveGroupsTask, DeleteMessagesTask,
 *   ExtractAttachmentTask, SendMessageTask, SyncServerTask, UpdateReadStateTask.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmodule_ids.h>
#include <std/stdlib.h>
#include "sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.h"
#include "party_member_list_plugin/party_member_list_internal.h"
#include <std/string.h>
#include <plugin.h>
#include <file/localfile.h>
#include <rtc/rtc.h>
#include "controller/include/mail_tasks.h"
#include "vsh/cdlg/src/friendlist_dialog/fl_common.h"
#include "psn_mail_main/psn_mail_plugin.h"
#include "common/include/mail_types.h"
#include "common/include/mail_dialogs_ext.h"
#include "common/include/util.h"
#include "data/include/message_info.h"
#include "manager/include/account.h"
#include "manager/include/address_map.h"
#include "manager/include/group_info.h"
#include "manager/include/mail_request_mgr.h"
#include "manager/include/network_mgr.h"
#include "manager/include/voice_message_mgr.h"
#include "view/include/view_stack.h"
#include "view/include/message_view.h"
#include "vsh/cdlg/src/friend_select/friend_select_interface.h"

using namespace paf;
using namespace paf::common;

namespace mail {

bool g_friendsDbReady;
static paf::vector<intrusive_ptr<Address> > s_selectedAddresses;
static FriendSelectMultiExternalParam s_friendSelectParam;

void LoadPartyMemberList();
void LoadContactsList();
void LoadFriendSelect();
void OnFriendsSelected(int32_t result, void *userData);
void OnContactsListLoaded(Plugin *plugin);
void OnContactSelected(int32_t result, int32_t status, const SceNpId *npId);
void OnPartyMemberListLoaded(Plugin *plugin);
void OnPartyMembersSelected(int32_t result, int32_t status, const void *data, void *userData);
void OnPartyMemberListUnloaded(const char *name);

/* ============================================================================
 * FriendSelectTask (0x81047FCE..0x81048E80)
 * ============================================================================ */

int32_t FriendSelectTask::Submit(int32_t action, bool pushFront,
				 intrusive_ptr<RefObj> obj, uint32_t viewId)
{
	FriendSelectTask *task = new FriendSelectTask(action, obj, viewId);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;

	if (pushFront)
		PsnMailPlugin::GetInstance()->m_miscTaskMgr->PushFront(intrusive_ptr<MailTask>(task));
	else
		PsnMailPlugin::GetInstance()->m_miscTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

FriendSelectTask::FriendSelectTask(int32_t action,
				   const paf::vector<intrusive_ptr<Address> > &addrs)
	: MailTask()
	, m_action(action)
	, m_obj()
{
	s_selectedAddresses = addrs;
}

int32_t FriendSelectTask::SubmitWithAddresses(int32_t action,
					      const paf::vector<intrusive_ptr<Address> > &addrs,
					      bool pushFront)
{
	FriendSelectTask *task = new FriendSelectTask(action, addrs);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;

	if (pushFront)
		PsnMailPlugin::GetInstance()->m_miscTaskMgr->PushFront(intrusive_ptr<MailTask>(task));
	else
		PsnMailPlugin::GetInstance()->m_miscTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

void LoadPartyMemberList()
{
	if (sceSysmoduleLoadModuleInternalWithArgUser(SCE_SYSMODULE_INTERNAL_PARTY_MEMBER_LIST,
						     0, NULL, 0, NULL) < 0)
		return;
	Plugin::InitParam param;
	param.name = "party_memberlist_plugin";
	param.resource_file = "vs0:data/external/cdlg/party_member_list_plugin.rco";
	param.caller_name = PsnMailPlugin::GetInstance()->m_plugin->GetName();
	param.init_func = ScePartyMemberListPlugin_948AF6E3;
	param.start_func = ScePartyMemberListPlugin_8DA476F3;
	param.stop_func = ScePartyMemberListPlugin_CA3A2524;
	param.exit_func = ScePartyMemberListPlugin_852B695D;
	param.draw_priority = 142;
	Plugin::LoadAsync(param, OnPartyMemberListLoaded, 0);
}

void LoadContactsList()
{
	Plugin::InitParam param;
	param.name = "contacts_list_plugin";
	param.resource_file = "vs0:data/external/cdlg/contacts_list_plugin.rco";
	param.caller_name = PsnMailPlugin::GetInstance()->m_plugin->GetName();
	param.init_func = fl_dlg::ContactsListPluginInit;
	param.start_func = fl_dlg::ContactsListPluginStart;
	param.stop_func = fl_dlg::ContactsListPluginStop;
	param.exit_func = fl_dlg::ContactsListPluginExit;
	param.draw_priority = 142;
	Plugin::LoadAsync(param, OnContactsListLoaded, 0);
}

void LoadFriendSelect()
{
	int32_t count = s_selectedAddresses.size();

	s_friendSelectParam.maxTotal = 99;
	for (int32_t i = 0; i < count; ++i) {
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		sce_paf_strncpy(npId.handle.data, s_selectedAddresses[i]->m_onlineId.c_str(),
				SCE_NP_ONLINEID_MAX_LENGTH);
		s_friendSelectParam.existingList.push_back(npId);
	}

	Plugin::InitParam param;
	param.name = "friend_select_plugin";
	param.caller_name = PsnMailPlugin::GetInstance()->m_plugin->GetName();
	param.resource_file = "vs0:data/external/cdlg/friend_select_plugin.rco";
	param.set_param_func = FriendSelectSetParam;
	param.init_func = FriendSelectInit;
	param.start_func = FriendSelectStart;
	param.stop_func = FriendSelectStop;
	param.exit_func = FriendSelectExit;
	param.draw_priority = 142;
	param.notify_callback = OnFriendsSelected;
	param.arguments["mode"] = 1;
	param.arguments["multi_data"] = reinterpret_cast<int32_t>(&s_friendSelectParam);
	param.arguments["sort"] = 1;
	Plugin::LoadAsync(param, NULL, 0);
}

int32_t FriendSelectTask::Execute(intrusive_ptr<MailEvent>)
{
	switch (m_action) {
	case 0:
		if (fl_dlg::InitFriendsDcnClient() >= 0 && fl_dlg::OpenFriendsSystem() >= 0)
			g_friendsDbReady = true;
		break;
	case 1:
		LoadFriendSelect();
		break;
	case 2:
		LoadContactsList();
		break;
	case 3: {
		intrusive_ptr<NetworkRequest> request =
			PsnMailPlugin::GetInstance()->m_networkMgr.RequestLookupNpId(
				static_pointer_cast<Address>(m_obj), false);
		request->Wait(0);

		g_friendsDbReady = false;
		fl_dlg::CloseFriendsSystem();
		fl_dlg::TermFriendsDcnClient();

		ProfileDialog *dialog = new ProfileDialog(
			static_pointer_cast<Address>(m_obj));
		if (dialog != NULL)
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				5, m_viewId, 0, intrusive_ptr<RefObj>(dialog));
		break;
	}
	case 4:
		LoadPartyMemberList();
		break;
	default:
		break;
	}
	return 0;
}

void OnFriendsSelected(int32_t result, void *userData)
{
	if (result == 0) {
		paf::vector<intrusive_ptr<Address> > members;
		for (paf::list<SceNpId>::iterator it = s_friendSelectParam.selectedList.begin();
		     it != s_friendSelectParam.selectedList.end(); ++it)
			members.push_back(CreateAddressFromNpId(&*it));

		ValueBox<paf::vector<intrusive_ptr<Address> > > *payload =
			new ValueBox<paf::vector<intrusive_ptr<Address> > >(members);
		if (payload != NULL)
			PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
				39, 0, 1, intrusive_ptr<RefObj>(payload));
	} else if (result == -6) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			10, MAIL_ERROR_TOO_MANY_MEMBERS, 0, intrusive_ptr<RefObj>(NULL));
	}
	s_friendSelectParam.existingList.clear();
	s_friendSelectParam.selectedList.clear();

	Plugin *plugin = Plugin::Find("friend_select_plugin");
	if (plugin != NULL)
		Plugin::UnloadAsync(plugin, NULL, 0);

	intrusive_ptr<MailView> current = PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView();
	current->ResumeInput();
}

void OnContactsListLoaded(Plugin *plugin)
{
	if (plugin == NULL)
		return;
	fl_dlg::ContactsListInterface *iface =
		static_cast<fl_dlg::ContactsListInterface *>(plugin->GetInterface(1));
	if (iface == NULL)
		return;

	fl_dlg::ContactsListParam param;
	param.type = 3;
	param.mode = 1;
	param.listType = 4;
	param.selected = OnContactSelected;
	param.bgPlane = PsnMailPlugin::GetInstance()->m_viewStack->m_dimmerPlane;
	iface->open(&param);
}

void OnContactSelected(int32_t result, int32_t status, const SceNpId *npId)
{
	paf::vector<intrusive_ptr<Address> > members;
	if (result == 0 && status == 0 && npId != NULL) {
		SceNpId selected;
		sce_paf_memcpy(&selected, npId, sizeof(selected));
		members.push_back(CreateAddressFromNpId(&selected));
	}

	if (Plugin::Find("contacts_list_plugin") != NULL)
		Plugin::UnloadAsync("contacts_list_plugin", NULL, 0);

	ValueBox<paf::vector<intrusive_ptr<Address> > > *payload =
		new ValueBox<paf::vector<intrusive_ptr<Address> > >(members);
	if (payload == NULL)
		return;

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		39, result, 2, intrusive_ptr<RefObj>(payload));
	intrusive_ptr<MailView> current =
		PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView();
	current->ResumeInput();
}

void OnPartyMemberListLoaded(Plugin *plugin)
{
	if (plugin == NULL)
		return;
	PmlPluginInterface *iface = static_cast<PmlPluginInterface *>(plugin->GetInterface(1));
	if (iface == NULL)
		return;

	PmlSelectionData selection;
	sce_paf_memset(&selection, 0, sizeof(selection));
	selection.type = 1;
	selection.maxNum = 99;
	PmlOpenParam param;
	param.type = 1;
	param.mode = 1;
	param.selectMode = 1;
	param.callback = OnPartyMembersSelected;
	param.userArg = NULL;
	param.parentWidget = PsnMailPlugin::GetInstance()->m_viewStack->m_dimmerPlane;
	param.selection = &selection;

	PmlSelectionEntry *entries = NULL;
	int32_t count = static_cast<int32_t>(s_selectedAddresses.size());
	if (count > 0) {
		selection.num = count;
		entries = static_cast<PmlSelectionEntry *>(sce_paf_malloc(sizeof(*entries) * count));
		sce_paf_memset(entries, 0, sizeof(*entries) * count);
		for (int32_t i = 0; i < count; ++i) {
			sce_paf_strncpy(entries[i].npId.handle.data, s_selectedAddresses[i]->m_onlineId.c_str(),
					SCE_NP_ONLINEID_MAX_LENGTH);
			entries[i].reserved = 1;
		}
		selection.entries = entries;
	}
	iface->open(&param);
	if (entries != NULL)
		sce_paf_free(entries);
}

void OnPartyMembersSelected(int32_t result, int32_t status, const void *data, void *)
{
	const PmlSelectionData *selection = static_cast<const PmlSelectionData *>(data);
	paf::vector<intrusive_ptr<Address> > members;
	if (result == 0 && status == 0 && selection != NULL) {
		for (int32_t i = 0; i < static_cast<int32_t>(selection->num); ++i) {
			const PmlSelectionEntry *entry = selection->entries + i;
			if (entry != NULL)
				members.push_back(CreateAddressFromNpId(&entry->npId));
		}
	}

	if (Plugin::Find("party_memberlist_plugin") != NULL)
		Plugin::UnloadAsync("party_memberlist_plugin", OnPartyMemberListUnloaded, 0);

	ValueBox<paf::vector<intrusive_ptr<Address> > > *payload =
		new ValueBox<paf::vector<intrusive_ptr<Address> > >(members);
	if (payload == NULL)
		return;

	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
		39, result, 4, intrusive_ptr<RefObj>(payload));
	intrusive_ptr<MailView> current =
		PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView();
	current->ResumeInput();
}

void OnPartyMemberListUnloaded(const char *)
{
	sceSysmoduleUnloadModuleInternalWithArgUser(SCE_SYSMODULE_INTERNAL_PARTY_MEMBER_LIST,
						   0, NULL, 0, NULL);
}

/* ============================================================================
 * LeaveGroupsTask (0x81048E80..0x81049230)
 * ============================================================================ */

LeaveGroupsTask::LeaveGroupsTask(const paf::vector<intrusive_ptr<GroupInfo> > &groups)
	: MailTask()
{
	m_groups = groups;
}

int32_t LeaveGroupsTask::Submit(const paf::vector<intrusive_ptr<GroupInfo> > &groups)
{
	LeaveGroupsTask *task = new LeaveGroupsTask(groups);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;

	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelAllTasks();
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

LeaveGroupsTask::~LeaveGroupsTask()
{
}

int32_t LeaveGroupsTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &,
				      intrusive_ptr<MailTask>)
{
	return 0;
}

int32_t LeaveGroupsTask::Execute(intrusive_ptr<MailEvent>)
{
	size_t count = m_groups.size();
	int32_t ret = 0;

	for (size_t i = 0; i < count; ++i) {
		if (m_canceled)
			return MAIL_ERROR_ABORTED;

		intrusive_ptr<GroupInfo> group = m_groups[i];
		ret = PsnMailPlugin::GetInstance()->m_mailRequestMgr.LeaveGroup(
			&m_requestId, group->m_groupId);
		if (ret == msg_api::MSG_API_ERROR_CANCELED) {
			ret = MAIL_ERROR_ABORTED;
			break;
		} else if (ret < 0) {
			ret = MAIL_ERROR_DELETE_SOME;
			break;
		}
		PsnMailPlugin::GetInstance()->GetAccount()->RemoveGroup(group);
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			36, i + 1, count, intrusive_ptr<RefObj>(NULL));
	}
	return ret;
}

void LeaveGroupsTask::Cancel()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		61, (int64_t)m_requestId, 0, intrusive_ptr<RefObj>(NULL));
	MailTask::Cancel();
}

/* ============================================================================
 * DeleteMessagesTask (0x81049230..0x81049512)
 * ============================================================================ */

DeleteMessagesTask::DeleteMessagesTask(const paf::vector<intrusive_ptr<MessageInfo> > &messages)
	: MailTask()
{
	m_messages = messages;
}

int32_t DeleteMessagesTask::Submit(const paf::vector<intrusive_ptr<MessageInfo> > &msgs)
{
	DeleteMessagesTask *task = new DeleteMessagesTask(msgs);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;

	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->CancelAllTasks();
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

DeleteMessagesTask::~DeleteMessagesTask()
{
}

int32_t DeleteMessagesTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &,
				      intrusive_ptr<MailTask>)
{
	return 0;
}

int32_t DeleteMessagesTask::Execute(intrusive_ptr<MailEvent>)
{
	size_t count = m_messages.size();
	int32_t ret = 0;

	for (size_t i = 0; i < count; ++i) {
		if (m_canceled)
			return MAIL_ERROR_ABORTED;

		intrusive_ptr<MessageInfo> message = m_messages[i];
		ret = PsnMailPlugin::GetInstance()->m_mailRequestMgr.DeleteMessage(
			&m_requestId, message->m_groupId, message->m_messageId.c_str());
		if (ret == msg_api::MSG_API_ERROR_CANCELED) {
			ret = MAIL_ERROR_ABORTED;
			break;
		} else if (ret < 0) {
			ret = MAIL_ERROR_DELETE_SOME;
			break;
		}
		message->m_isDeleted = true;
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			36, i + 1, count, intrusive_ptr<RefObj>(NULL));
	}
	return ret;
}

void DeleteMessagesTask::Cancel()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		61, (int64_t)m_requestId, 0, intrusive_ptr<RefObj>(NULL));
	MailTask::Cancel();
}

/* ============================================================================
 * ExtractAttachmentTask (0x81049512..0x810498A4)
 * ============================================================================ */

int32_t ExtractAttachmentTask::Submit(intrusive_ptr<MessageInfo> msg,
				      uint32_t viewId, int32_t mode)
{
	ExtractAttachmentTask *task = new ExtractAttachmentTask(msg, viewId, mode);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

ExtractAttachmentTask::~ExtractAttachmentTask()
{
}

int32_t ExtractAttachmentTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &,
				      intrusive_ptr<MailTask>)
{
	return 0;
}

int32_t ExtractAttachmentTask::Execute(intrusive_ptr<MailEvent> event)
{
	paf::string currentKey = PsnMailPlugin::GetInstance()->GetAccount()->m_currentMessageKey;

	event->m_valueB = m_viewId;
	event->m_valueC = m_mode;
	if (!(currentKey == m_targetMsg->m_key))
		return MAIL_ERROR_GENERIC;

	PsnMailPlugin::GetInstance()->GetAccount()->ClearDetailAttachmentPaths();

	paf::string path;
	if (PsnMailPlugin::GetInstance()->m_mailRequestMgr.ExtractAttachment(m_targetMsg, path) < 0) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			29, 0, 0, m_targetMsg);
		return MAIL_ERROR_GENERIC;
	}

	intrusive_ptr<MessageDetail> detail =
		PsnMailPlugin::GetInstance()->GetAccount()->GetMessageDetail(currentKey, false);
	if (detail.get() != NULL)
		detail->SetAttachmentPath(path);

	if (m_mode == 0) {
		m_targetMsg->SetAttachmentState(
			CheckPhotoExportFile(path, m_targetMsg->m_messageKind != 21));
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			29, 0, 0, m_targetMsg);
	} else if (m_mode == 1 || m_mode == 2) {
		m_targetMsg->SetAttachmentState(CheckAttachFileSize(path));
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			29, 0, 0, m_targetMsg);
	}
	return 0;
}

/* ============================================================================
 * SendMessageTask (0x810498A4..0x8104A00C)
 * ============================================================================ */

SendMessageTask::SendMessageTask(paf::wstring body, intrusive_ptr<GroupInfo> group,
				 paf::string attachPath)
	: MailTask()
{
	m_group = group;
	m_body = body;
	m_attachPath = attachPath;
}

int32_t SendMessageTask::Submit(const paf::wstring &body,
				intrusive_ptr<GroupInfo> group,
				const paf::string &attachPath)
{
	SendMessageTask *task = new SendMessageTask(body, group, attachPath);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_sendTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

SendMessageTask::~SendMessageTask()
{
}

int32_t SendMessageTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t SendMessageTask::Execute(intrusive_ptr<MailEvent>)
{
	if (m_group.get() == NULL)
		return MAIL_ERROR_GENERIC;
	if (m_body.size() == 0 && m_attachPath.size() == 0)
		return MAIL_ERROR_GENERIC;
	if (m_attachPath.size() != 0 && !LocalFile::Exists(m_attachPath.c_str()))
		return MAIL_ERROR_FILE_DELETED;

	intrusive_ptr<MessageInfo> message(new MessageInfo());
	if (message.get() == NULL)
		return MAIL_ERROR_OUT_OF_MEMORY;

	intrusive_ptr<Address> self = PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
	if (self.get() == NULL)
		return MAIL_ERROR_GENERIC;
	message->SetSender(self);

	intrusive_ptr<MessageDetail> detail(new MessageDetail(message));
	if (detail.get() == NULL)
		return MAIL_ERROR_OUT_OF_MEMORY;

	message->SetBody(m_body);
	message->m_flags |= 1;
	uint64_t now;
	rtc::GetCurrentTick(&now);
	message->SetRecvDate(now);
	if (m_canceled)
		return MAIL_ERROR_ABORTED;

	MailRequestManager *requestMgr = &PsnMailPlugin::GetInstance()->m_mailRequestMgr;
	int32_t ret = 0;
	message->SetMessageKind(GetAttachmentCategory(paf::string(m_attachPath)));
	message->SetGroupId(m_group->m_groupId);
	message->SetMessageId(paf::string("grpmsg-ui-fake-message-uid"));
	message->SetIsSending(true);
	if (message->m_messageKind == 4 && m_attachPath.size() != 0) {
		int32_t duration = PsnMailPlugin::GetInstance()->m_voiceMgr.GetDuration(
			paf::string(m_attachPath.c_str()));
		message->m_voiceDuration = duration / 1000 + (duration % 1000 != 0 ? 1 : 0);
	}

	PsnMailPlugin::GetInstance()->GetAccount()->AddOrUpdateMessage(message, true);
	PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(23, 0, 0, intrusive_ptr<RefObj>(NULL));

	if (m_canceled) {
		PsnMailPlugin::GetInstance()->GetAccount()->RemoveMessage(message);
		ret = MAIL_ERROR_ABORTED;
	} else {
		int32_t result = requestMgr->SendMessage(&m_requestId, m_group, message, m_attachPath);
		if (result != 0) {
			if (result == msg_api::MSG_API_ERROR_CANCELED) {
				PsnMailPlugin::GetInstance()->GetAccount()->RemoveMessage(message);
				ret = MAIL_ERROR_ABORTED;
			} else if (result == msg_api::MSG_API_ERROR_CHAT_RESTRICTED) {
				ret = MAIL_ERROR_CHAT_RESTRICTED;
			} else {
				PsnMailPlugin::GetInstance()->GetAccount()->RemoveMessage(message);
				ret = MAIL_ERROR_SEND_MESSAGE;
			}
		}
	}
	return ret;
}

void SendMessageTask::Cancel()
{
	PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
		62, (int64_t)m_requestId, 0, intrusive_ptr<RefObj>(NULL));
	MailTask::Cancel();
}

/* ============================================================================
 * SyncServerTask (0x8104A00C..0x8104A45A)
 * ============================================================================ */

int32_t SyncServerTask::Submit(bool doServerSync, bool fullSync, uint32_t syncFlags)
{
	SyncServerTask *task = new SyncServerTask(doServerSync, fullSync, syncFlags);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;

	if (doServerSync) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
			56, 0, 0, intrusive_ptr<RefObj>(NULL));

		intrusive_ptr<MailView> current =
			PsnMailPlugin::GetInstance()->m_viewStack->GetCurrentView();
		if (current.get() != NULL && current->GetViewId() == 8)
			static_cast<MessageView *>(current.get())->RequestSessionDetail("");
	}

	PsnMailPlugin::GetInstance()->m_receiveTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

SyncServerTask::~SyncServerTask()
{
}

int32_t SyncServerTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
				       intrusive_ptr<MailTask> currentTask)
{
	paf::list<intrusive_ptr<MailTask> >::iterator it = queue.begin();
	while (it != queue.end()) {
		intrusive_ptr<MailTask> queued = *it;
		if (IsSameTask(queued)) {
			if (queued->IsBlockingTask() == IsBlockingTask())
				it = queue.erase(it);
			else
				++it;
		} else {
			++it;
		}
	}
	if (IsSameTask(currentTask)) {
		intrusive_ptr<MailTask> current = currentTask;
		if (current->IsBlockingTask() == IsBlockingTask())
			currentTask->Cancel();
	}
	return 0;
}

int32_t SyncServerTask::Execute(intrusive_ptr<MailEvent> event)
{
	intrusive_ptr<MailEvent> taskEvent = event;
	int32_t ret = 0;

	if (m_doServerSync) {
		if (m_syncFlags == 31 && PsnMailPlugin::GetInstance()->m_isChatRestricted)
			m_syncFlags = 30;
		if (PsnMailPlugin::GetInstance()->m_mailRequestMgr.Sync(
			    &m_requestId, m_fullSync, m_syncFlags) < 0)
			ret = MAIL_ERROR_GENERIC;
	}
	if (PsnMailPlugin::GetInstance()->m_mailRequestMgr.SearchGroups() < 0)
		ret = MAIL_ERROR_GENERIC;

	if (m_doServerSync) {
		RefObj *updateTime = NULL;
		if (ret == 0)
			updateTime = new ValueBox<paf::wstring>(FormatCurrentDateTime());
		PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(57, ret, 0, intrusive_ptr<RefObj>(updateTime));
	}
	return 0;
}

void SyncServerTask::Cancel()
{
	if (IsBlockingTask()) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
			61, (int64_t)m_requestId, 0, intrusive_ptr<RefObj>(NULL));
	}
	MailTask::Cancel();
}

bool SyncServerTask::IsBlockingTask() const
{
	return m_doServerSync;
}

/* ============================================================================
 * UpdateReadStateTask (0x8104A45A..0x8104A66C)
 * ============================================================================ */

int32_t UpdateReadStateTask::Submit(intrusive_ptr<GroupInfo> group)
{
	UpdateReadStateTask *task = new UpdateReadStateTask(group);
	if (task == NULL)
		return MAIL_ERROR_GENERIC;
	PsnMailPlugin::GetInstance()->m_searchTaskMgr->PushBack(intrusive_ptr<MailTask>(task));
	return 0;
}

UpdateReadStateTask::~UpdateReadStateTask()
{
}

int32_t UpdateReadStateTask::CheckDuplicate(paf::list<intrusive_ptr<MailTask> > &queue,
					    intrusive_ptr<MailTask> currentTask)
{
	return ReplaceSameTasks(this, queue, currentTask);
}

int32_t UpdateReadStateTask::Execute(intrusive_ptr<MailEvent>)
{
	if (PsnMailPlugin::GetInstance()->m_mailRequestMgr.SearchMessages(m_group) < 0)
		return MAIL_ERROR_GENERIC;
	return 0;
}

bool UpdateReadStateTask::IsBlockingTask() const
{
	return false;
}

} /* namespace mail */
