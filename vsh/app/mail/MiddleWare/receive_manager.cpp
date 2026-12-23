/* The thread that brings messages from the servers to the database. */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/modulemgr.h>
#include <kernel/regmgr.h>
#include <mail_api_for_local/mail_api_for_local.h>
#include <std/list>
#include <std/map>
#include <std/string>
#include <std/string.h>
#include "app.h"
#include "config.h"
#include "directory_util.h"
#include "live_area.h"
#include "message_data.h"
#include "message_text.h"
#include "messages_db.h"
#include "mw_buffer.h"
#include "mw_util.h"
#include "process_undertaker.h"
#include "receive_manager.h"
#include "send_manager.h"
#include "sync_status.h"
#include "user_session.h"

namespace msgmw {

/* a local message as SceMailApiForLocal takes it, with the language of its texts */
struct WelcomeMessage {
	MailLocalMessage message;
	int language;			/* +0x24 */
};

/* what StoreLocalMessages gets */
struct StoreLocalMessagesArg {
	ReceiveManager *manager;
	SceUInt32 flags;
	SyncStatus *status;
};

ReceiveManager::ReceiveManager(UserSession *session) :
	paf::thread::Thread(0x10000114, 0x8000, "SceMsgMwReceiveManager", NULL), m_session(session)
{
	m_cancelMutex.Create("SceMsgMwCancel");
	m_taskMutex.Create("SceMsgMwReceiveManager");
	m_taskSemaphore.Create("SceMsgMwReceiveManager", 0, 0x7FFFFFFF);
	m_waitingMutex.Create("SceMsgMwReceiveManager");
}

ReceiveManager::~ReceiveManager()
{
}

void ReceiveManager::StoreWelcomeMessage()
{
	Config *config = m_session->m_config;
	MessageText *text = m_session->m_messageText;

	if ((config->m_flags & Config::FLAG_WELCOMED) == 0) {
		int interval = 0;

		/* the middleware was used before */
		if (sceRegMgrGetKeyInt("/CONFIG/NP2/PSNMSG/", "fetch_interval", &interval) == 0 &&
		    interval > 0) {
			config->m_flags |= Config::FLAG_WELCOMED;
			config->Save();
		} else {
			paf::string sender;
			paf::string titleId("NPXS10063");
			paf::string subject;
			paf::string body;

			text->GetText(MessageText::TEXT_WELCOME_SENDER, &sender, NULL);
			text->GetText(MessageText::TEXT_WELCOME_SUBJECT, &subject, NULL);
			text->GetText(MessageText::TEXT_WELCOME_BODY, &body, NULL);

			IntrusivePtr<Buffer> image;
			MailLocalAttachment icon = { 0 };
			MailLocalAttachment content = { SCE_FALSE, body.c_str(), body.length() };

			text->GetImage(0x266658C3, &image);

			WelcomeMessage welcome;

			welcome.message.pTitle = sender.c_str();
			welcome.message.pText = subject.c_str();
			welcome.message.pTime = NULL;
			welcome.message.pAddress = "NPXS10063";
			welcome.message.pBody = &content;
			welcome.message.pImage = NULL;
			welcome.message.pFlags = NULL;
			welcome.message.pThumbnail = NULL;
			welcome.message.pIcon = NULL;
			welcome.language = text->GetLanguage();
			if (image.Get() != NULL) {
				icon.isFile = SCE_FALSE;
				icon.pData = image->m_data;
				icon.size = image->m_size;
				welcome.message.pThumbnail = &icon;
			}

			int status;
			SceUID module = sceKernelLoadStartModule("vs0:vsh/common/mail_api_for_local.suprx",
								 0, NULL, 0, NULL, &status);

			if (module >= 0 && status == 0) {
				if (mail_api_for_local_9CF6569E(300, &welcome.message) == 0) {
					config->m_flags |= Config::FLAG_WELCOMED;
					config->Save();
				}

				int stopStatus = 0;

				sceKernelStopUnloadModule(module, 0, NULL, 0, NULL, &stopStatus);
			}
		}
	}
}

int ReceiveManager::Init()
{
	Start();
	StoreWelcomeMessage();
	return 0;
}

void ReceiveManager::Term()
{
	Cancel();
	m_taskSemaphore.Signal();
	m_webApi.Abort();
	Join();
	m_tasks.clear();
	m_webApi.Term();
}

void ReceiveManager::CancelAll()
{
	ScopedLock lock(&m_taskMutex);

	for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); it++) {
		ReceiveTask *task = it->Get();

		task->m_request->Respond(MSG_ERROR_INIT_FAILED, NULL, 0);
		for (RequestList::iterator joined = task->m_joined.begin();
		     joined != task->m_joined.end(); joined++)
			(*joined)->Respond(MSG_ERROR_INIT_FAILED, NULL, 0);
	}
}

/* whether the queued synchronization does what the wanted one is to do */
inline bool IsCovered(const IntrusivePtr<Buffer> &queuedParam, const IntrusivePtr<Buffer> &wantedParam)
{
	const SyncParam *queued = (const SyncParam *)queuedParam->m_data;
	const SyncParam *wanted = (const SyncParam *)wantedParam->m_data;

	return (queued->targets & wanted->targets) == wanted->targets &&
		((queued->flags & SYNC_FLAG_CHECK) == 0 || (wanted->flags & SYNC_FLAG_CHECK) != 0);
}

void ReceiveManager::Push(IntrusivePtr<CommandRequest> request)
{
	SceUInt32 method = request->m_method;
	bool canJoin = false;

	switch (method) {
	case COMMAND_SET_MESSAGES_FLAGS:
		/* the client does not wait for it */
		request->Respond(MSG_ERROR_PENDING, NULL, 0);
		break;
	case COMMAND_NOTIFY:
		request->Respond(0, NULL, 0);
		break;
	}
	switch (method) {
	case COMMAND_SYNC:
		canJoin = true;
	case COMMAND_ADD_MEMBERS:
	case COMMAND_LEAVE_GROUP:
	case COMMAND_SET_GROUP_NAME:
	case COMMAND_GET_ATTACHMENTS:
	case COMMAND_SET_MESSAGE_FLAGS:
	case COMMAND_SET_MESSAGES_FLAGS:
	case COMMAND_DELETE_MESSAGES:
	case COMMAND_STORE_THUMBNAIL:
	case COMMAND_RECV_LAST:
	case COMMAND_NOTIFY:
	case COMMAND_RESET: {
		ScopedLock lock(&m_taskMutex);

		if (canJoin) {
			for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
				IntrusivePtr<ReceiveTask> task = *it;

				if (!task->m_running && request->m_method == task->m_request->m_method) {
					if (method == COMMAND_SYNC &&
					    !IsCovered(task->m_request->m_param, request->m_param))
						continue;
					if (task->m_joined.size() < 10)
						task->m_joined.push_back(request);
					else
						request->Respond(MSG_ERROR_INIT_FAILED, NULL, 0);
					return;
				}
			}
		}

		IntrusivePtr<ReceiveTask> task(new ReceiveTask(request));
		Buffer *param = request->m_param.Get();

		if (param->m_data != NULL && param->m_size >= sizeof(int))
			task->m_id = *(const int *)param->m_data;
		m_tasks.push_back(task);
		m_taskSemaphore.Signal();
		break;
	}
	case COMMAND_CANCEL_RECEIVE:
		if (request->m_param->m_size == sizeof(CancelParam)) {
			const CancelParam *param = (const CancelParam *)request->m_param->m_data;
			SceUInt64 sessionId = request->m_sessionId;

			{
				ScopedLock lock(&m_taskMutex);

				for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
					ReceiveTask *task = it->Get();

					if (task->m_request->m_sessionId == sessionId &&
					    task->m_id == param->id) {
						if ((param->flags & CancelParam::FLAG_DETACH) != 0) {
							task->m_request->Respond(MSG_ERROR_CANCELED, NULL, 0);
							request->Respond(0, NULL, 0);
							if (task->m_request->m_method != COMMAND_GET_ATTACHMENTS)
								return;
						}
						task->m_canceled = true;
						if ((param->flags & CancelParam::FLAG_RESPOND_NOW) != 0) {
							task->m_request->Respond(MSG_ERROR_CANCELED, NULL, 0);
							request->Respond(0, NULL, 0);
						}
						if (task->m_running) {
							if (task->m_request->m_method != COMMAND_SYNC)
								request->Respond(m_webApi.Abort(), NULL, 0);
							else
								request->Respond(0, NULL, 0);
						} else {
							request->Respond(0, NULL, 0);
							task->m_request->Respond(MSG_ERROR_CANCELED, NULL, 0);
						}
						return;
					}
					for (RequestList::iterator joined = task->m_joined.begin();
					     joined != task->m_joined.end(); ++joined) {
						if ((*joined)->m_sessionId == sessionId &&
						    *(const int *)(*joined)->m_param->m_data == param->id) {
							(*joined)->Respond(MSG_ERROR_CANCELED, NULL, 0);
							return;
						}
					}
				}
			}

			/* the request may still come */
			ScopedLock lock(&m_cancelMutex);

			m_canceled.push_back(CancelEntry(sessionId, param->id));
		}
		break;
	case COMMAND_GET_RECEIVE_PROGRESS:
		if (request->m_param->m_size == sizeof(int)) {
			const int *id = (const int *)request->m_param->m_data;
			ProgressResult result;

			sce_paf_memset(&result, 0, sizeof(result));
			result.id = *id;

			ScopedLock lock(&m_taskMutex);
			SceUInt64 sessionId = request->m_sessionId;

			for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
				ReceiveTask *task = it->Get();

				if (task->m_request->m_sessionId == sessionId && task->m_id == *id &&
				    task->m_running) {
					result.progress = m_webApi.GetProgress(1);
					request->Respond(0, &result, sizeof(result));
				}
			}
		}
		break;
	}
}

int ReceiveManager::OnEvent(IntrusivePtr<Event> event)
{
	switch (event->m_type) {
	case Event::TYPE_SYNC_NEEDED:
		Push(new LocalCommandRequest(COMMAND_RECV_LAST, NULL, 0));
		m_session->Notify(CommandSession::NOTIFY_SYNC, 0);
		break;
	case Event::TYPE_NETWORK_RESET:
		m_webApi.Abort();
		Push(new LocalCommandRequest(COMMAND_RESET, NULL, 0));
		break;
	case Event::TYPE_UNREAD_COUNT:
		m_session->m_liveArea->Update((int)event->m_id);
		break;
	case Event::TYPE_SYNCHRONIZED: {
		SyncStatusData *data = GetEventData<SyncStatusData>(event->m_data).Get();
		LiveArea *liveArea = m_session->m_liveArea;
		const NewInvitations &invitations = data->m_status.m_invitations;

		if (invitations.isSingle)
			liveArea->NotifyMessage(invitations.invitationId, invitations.sessionId,
						invitations.onlineId.c_str(),
						IsPartyApp(invitations.npTitleId.c_str(),
							   invitations.npCommId.c_str()));
		else
			liveArea->NotifyMessages();
		break;
	}
	case Event::TYPE_SESSION_CLOSED: {
		SceUInt64 sessionId = event->m_id;
		ScopedLock lock(&m_taskMutex);

		for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
			ReceiveTask *task = it->Get();

			if (task->m_request->m_sessionId == sessionId && task->m_joined.size() == 0) {
				task->m_canceled = true;
				if (task->m_running && task->m_request->m_method != COMMAND_SYNC)
					m_webApi.Abort();
			}
		}
		break;
	}
	case Event::TYPE_RECEIVED: {
		IntrusivePtr<ReceiveTask> task = GetEventData<ReceiveTask>(event->m_data);

		if (task.Get() != NULL) {
			task->m_request->Respond(0, NULL, 0);
			for (RequestList::iterator it = task->m_joined.begin();
			     it != task->m_joined.end(); ++it)
				(*it)->Respond(0, NULL, 0);
		}
		break;
	}
	}
	return 0;
}

int ReceiveManager::StoreThumbnailFile(const ThumbnailParam *param)
{
	MessagesDb *db = m_session->m_db;
	SceUInt64 groupId = param->groupId;
	SceUInt64 serialId = param->serialId;
	const char *path = param->path;
	SceSize size = 0;

	if (!FileExists(path, &size))
		return MSG_ERROR_NOT_FOUND;
	if (size > 0x10000)
		return MSG_ERROR_FILE;
	{
		IntrusivePtr<FileStream> stream;
		const char *extension = sce_paf_strrchr(path, '.');

		if (extension != NULL)
			++extension;
		if (db->CreateThumbnail(groupId, serialId, extension, size, &stream) != 0)
			return MSG_ERROR_FILE;

		Buffer buffer(size);
		FileStream file;

		if (file.Open(path, FileStream::OPEN_READ)) {
			file.Read(buffer.m_data, buffer.m_size);
			if (stream->Write(buffer.m_data, size) < 0)
				return MSG_ERROR_FILE;
		} else {
			return MSG_ERROR_FILE;
		}
	}
	return db->CommitThumbnail(groupId, serialId);
}

int ReceiveManager::SyncSystemMessages(const paf::string &onlineId, SceUInt64 flags,
				       SyncStatus *status)
{
	SystemMessageMap oldMessages;
	SystemMessageMap newMessages;
	MessagesDb *db = m_session->m_db;
	int err = db->LoadSystemMessages(&oldMessages);

	if (err != 0)
		return err;

	const SceUInt32 masks[] = { MESSAGE_FLAG_SEEN_PENDING, MESSAGE_FLAG_OPENED_PENDING };
	int flagsErr = 0;

	for (SceUInt32 i = 0; i < 2; ++i) {
		SceUInt32 mask = masks[i];
		paf::string uids;
		SceUInt32 count = 0;

		for (SystemMessageMap::iterator it = oldMessages.begin(); it != oldMessages.end(); ++it) {
			if ((it->second.m_flags & mask) == mask) {
				uids.append(FormatString(uids.length() == 0 ? "%llu" : ",%llu",
							 it->first));
				++count;
				if (count >= 30) {
					err = m_webApi.SetSystemMessageFlags(uids, mask >> 16, onlineId);
					if (err != 0)
						flagsErr = err;
				}
			}
		}
		if (count != 0) {
			err = m_webApi.SetSystemMessageFlags(uids, mask >> 16, onlineId);
			if (err != 0)
				flagsErr = err;
		}
	}
	err = db->CommitFlags(&oldMessages);
	if (err != 0)
		return err;
	if (flagsErr != 0)
		return 0;

	SceUInt64 checkDate = 0;

	err = m_webApi.ListSystemMessages(&newMessages, &checkDate, flags, onlineId);
	if (err != 0)
		return err;
	err = m_webApi.GetSystemMessages(&oldMessages, &newMessages, status, onlineId);
	if (err != 0)
		return err;
	err = db->StoreSystemMessages(&oldMessages, &newMessages);
	if (err != 0)
		return err;

	Config *config = m_session->m_config;

	config->m_smapsCheckDate = checkDate;
	config->Save();
	return err;
}

int ReceiveManager::SyncGameData(const paf::string &onlineId, SceUInt64 flags, SyncStatus *status)
{
	GameDataMap oldItems;
	GameDataMap newItems;
	MessagesDb *db = m_session->m_db;
	int err = db->LoadGameData(&oldItems);

	if (err != 0)
		return err;

	int flagsErr = 0;

	for (GameDataMap::iterator it = oldItems.begin(); it != oldItems.end(); ++it) {
		SceUInt32 pending = it->second.m_flags &
			(MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING);

		if (pending != 0) {
			err = m_webApi.SetGameDataFlags(it->first, pending >> 16, onlineId);
			if (err != 0)
				flagsErr = err;
		}
	}
	err = db->CommitFlags(&oldItems);
	if (err != 0)
		return err;
	if (flagsErr != 0)
		return 0;

	SceUInt64 checkDate = 0;

	err = m_webApi.ListGameData(&newItems, &checkDate, flags, onlineId);
	if (err != 0)
		return err;
	err = m_webApi.GetGameData(&oldItems, &newItems, status, onlineId);
	if (err != 0)
		return err;
	err = db->StoreGameData(&oldItems, &newItems);
	if (err != 0)
		return err;

	Config *config = m_session->m_config;

	config->m_offerCheckDate = checkDate;
	config->Save();
	return err;
}

int ReceiveManager::SyncInvitations(const paf::string &onlineId, SceUInt64 flags,
				    SyncStatus *status)
{
	InvitationMap oldInvitations;
	InvitationMap newInvitations;
	MessagesDb *db = m_session->m_db;
	int err = db->LoadInvitations(&oldInvitations);

	if (err != 0)
		return err;

	int flagsErr = 0;

	for (InvitationMap::iterator it = oldInvitations.begin(); it != oldInvitations.end(); ++it) {
		SceUInt32 pending = it->second.m_flags &
			(MESSAGE_FLAG_SEEN_PENDING | MESSAGE_FLAG_USED_PENDING);

		if (pending != 0) {
			err = m_webApi.SetInvitationFlags(it->first, pending >> 16, onlineId);
			if (err != 0)
				flagsErr = err;
		}
	}
	err = db->CommitFlags(&oldInvitations);
	if (err != 0)
		return err;
	if (flagsErr != 0)
		return 0;
	err = m_webApi.ListInvitations(&newInvitations, flags, onlineId);
	if (err != 0)
		return err;
	err = m_webApi.GetInvitations(&oldInvitations, &newInvitations, status, onlineId);
	if (err != 0)
		return err;
	err = db->StoreInvitations(&oldInvitations, &newInvitations);
	if (err != 0)
		return err;
	return 0;
}

int ReceiveManager::SyncGroups(const paf::string &onlineId, SceUInt64 flags, SyncStatus *status)
{
	MessageGroupMap oldGroups;
	GroupIdMap localIds;
	MessageGroupMap newGroups;
	MessagesDb *db = m_session->m_db;
	int err = db->LoadGroups(&oldGroups, &localIds);

	if (err != 0)
		return err;

	const struct {
		SceUInt32 flag;
		SceUInt32 mask;
	} rounds[] = {
		{ MESSAGE_FLAG_SEEN, MESSAGE_FLAG_SEEN_PENDING },
		{ MESSAGE_FLAG_USED, MESSAGE_FLAG_USED_PENDING }
	};
	int flagsErr = 0;

	for (SceUInt32 i = 0; i < 2; ++i) {
		SceUInt32 flag = rounds[i].flag;
		SceUInt32 mask = rounds[i].mask;
		SceUInt64 uids[10] = { 0 };
		SceUInt32 count = 0;

		for (MessageGroupMap::iterator it = oldGroups.begin(); it != oldGroups.end(); ++it) {
			MessageMap &messages = it->second.m_messages;

			for (MessageMap::iterator message = messages.begin();
			     message != messages.end(); ++message) {
				MessageMap::iterator next = message;

				++next;
				if ((message->second.m_flags & mask) == mask)
					uids[count++] = message->first;
				if (count >= 10 || (next == messages.end() && count != 0)) {
					err = m_webApi.SetMessagesFlags(uids, count, flag,
									it->second.m_groupId, onlineId);
					if (err != 0) {
						/* these stay to be told */
						flagsErr = err;
						for (SceUInt32 j = 0; j < count; ++j) {
							Message &failed = messages[uids[j]];

							failed.m_flags -= failed.m_flags & mask;
						}
					}
					count = 0;
				}
			}
		}
	}
	err = db->CommitFlags(&oldGroups);
	if (err != 0)
		return err;
	if (flagsErr != 0)
		return flagsErr;

	SceUInt64 checkDate = 0;

	err = m_webApi.ListGroups(&oldGroups, &newGroups, &localIds, &checkDate, flags, onlineId);
	if (err != 0)
		return err;
	err = m_webApi.GetGroups(&oldGroups, &newGroups, &localIds, &status->m_messageCount, onlineId);
	if (err != 0)
		return err;
	err = db->StoreGroups(&oldGroups, &newGroups);
	if (err != 0)
		return err;

	Config *config = m_session->m_config;

	config->m_groupCheckDate = checkDate;
	config->Save();
	return err;
}

int ReceiveManager::CheckUpdates(const paf::string &onlineId, SceUInt32 *targets)
{
	int err = 0;

	if ((*targets & SYNC_TARGET_GROUPS) != 0 || (*targets & SYNC_TARGET_GAME_DATA) != 0 ||
	    (*targets & SYNC_TARGET_SYSTEM) != 0) {
		SceUInt64 groupDate = 0;
		SceUInt64 gameDataDate = 0;
		SceUInt64 systemDate = 0;

		m_session->m_config->GetCheckDates(&groupDate, &gameDataDate, &systemDate);
		err = m_webApi.CheckUpdates(groupDate, gameDataDate, systemDate, targets, onlineId);
	}
	if ((*targets & SYNC_TARGET_INVITATIONS) != 0) {
		paf::string invitationId;

		err = m_webApi.GetLastInvitation(&invitationId, onlineId);
		if (err == 0) {
			if (invitationId.length() != 0) {
				err = m_session->m_db->FindInvitation(invitationId);
				switch (err) {
				case MSG_ERROR_NOT_FOUND:
					err = 0;
					break;
				case 0:
					*targets ^= SYNC_TARGET_INVITATIONS;
					break;
				}
			} else {
				*targets ^= SYNC_TARGET_INVITATIONS;
			}
		}
	}
	return err;
}

int ReceiveManager::DeleteMessages(const MessageListParam *param, const paf::string &onlineId)
{
	MessagesDb *db = m_session->m_db;
	int err = 0;

	switch (param->groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_GAME_DATA:
		if (param->count != 1)
			return MSG_ERROR_INVALID_TEXT;
		err = m_webApi.DeleteGameData(param->uids[0], onlineId);
		break;
	case LOCAL_GROUP_INVITATIONS: {
		if (param->count != 1)
			return MSG_ERROR_INVALID_TEXT;

		paf::string invitationId;

		err = db->GetInvitationId(param->uids[0], &invitationId);
		if (err != 0)
			return err;
		err = m_webApi.DeleteInvitation(invitationId, onlineId);
		break;
	}
	case LOCAL_GROUP_LOCAL:
		break;
	case LOCAL_GROUP_ROW_IDS:
		return MSG_ERROR_INVALID_TEXT;
	case LOCAL_GROUP_SYSTEM: {
		if (param->count > 10 || param->count == 0)
			return MSG_ERROR_INVALID_TEXT;

		paf::string uids;

		for (SceUInt32 i = 0; i < param->count; ++i)
			uids.append(FormatString(uids.length() == 0 ? "%llu" : ",%llu",
						 param->uids[i]));
		err = m_webApi.DeleteSystemMessages(uids, onlineId);
		break;
	}
	default: {
		if (param->count > 10 || param->count == 0)
			return MSG_ERROR_INVALID_TEXT;

		paf::string groupId;

		err = db->GetServerGroupId(param->groupId, &groupId);
		if (err != 0)
			return err;
		err = m_webApi.DeleteMessages(param->uids, param->count, groupId, onlineId);
		break;
	}
	}
	if (err != 0)
		return err;
	return db->DeleteMessages(param->groupId, param->uids, param->count);
}

int ReceiveManager::SetMessagesFlags(const MessageListParam *param)
{
	MessagesDb *db = m_session->m_db;
	bool isPending = true;

	switch (param->groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_GAME_DATA:
		switch (param->flags) {
		case MESSAGE_FLAG_SEEN:
		case MESSAGE_FLAG_USED:
			break;
		default:
			return MSG_ERROR_INVALID_TEXT;
		}
		break;
	case LOCAL_GROUP_INVITATIONS:
		switch (param->flags) {
		case MESSAGE_FLAG_SEEN:
		case MESSAGE_FLAG_USED:
			break;
		default:
			return MSG_ERROR_INVALID_TEXT;
		}
		break;
	case LOCAL_GROUP_LOCAL:
		switch (param->flags) {
		case MESSAGE_FLAG_SEEN:
		case MESSAGE_FLAG_USED:
			isPending = false;
			break;
		default:
			return MSG_ERROR_INVALID_TEXT;
		}
		break;
	default:
		if (param->flags != MESSAGE_FLAG_SEEN)
			return MSG_ERROR_INVALID_TEXT;
		break;
	}

	int err = db->SetMessagesFlags(param, isPending);

	if (err == 0 && isPending)
		err = MSG_ERROR_PENDING;
	return err;
}

int ReceiveManager::SetMessageFlags(const MessageFlagsParam *param, const paf::string &onlineId)
{
	MessagesDb *db = m_session->m_db;
	int err = 0;

	switch (param->groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_GAME_DATA:
		err = m_webApi.SetGameDataFlags(param->uid, param->flags, onlineId);
		break;
	case LOCAL_GROUP_INVITATIONS: {
		paf::string invitationId;

		err = db->GetInvitationId(param->uid, &invitationId);
		if (err != 0)
			return err;
		err = m_webApi.SetInvitationFlags(invitationId, param->flags, onlineId);
		break;
	}
	case LOCAL_GROUP_LOCAL:
		break;
	case LOCAL_GROUP_ROW_IDS: {
		SceUInt64 groupId = 0;
		SceUInt64 uid = 0;

		err = db->GetMessageByRowId(param->uid, &groupId, &uid);
		if (err != 0)
			return err;

		paf::string serverGroupId;

		if (db->GetServerGroupId(groupId, &serverGroupId) != 0)
			return MSG_ERROR_NOT_FOUND;
		err = m_webApi.SetMessageFlags(uid, param->flags, serverGroupId, onlineId);
		break;
	}
	case LOCAL_GROUP_SYSTEM:
		err = m_webApi.SetSystemMessageFlags(FormatString("%llu", param->uid), param->flags,
						     onlineId);
		break;
	default: {
		paf::string serverGroupId;

		if (db->GetServerGroupId(param->groupId, &serverGroupId) != 0)
			return MSG_ERROR_NOT_FOUND;
		err = m_webApi.SetMessageFlags(param->uid, param->flags, serverGroupId, onlineId);
		break;
	}
	}
	/* what is used is only used once the server knows */
	if ((param->flags & MESSAGE_FLAG_USED) == 0 || err == 0) {
		if (db->SetMessageFlags(param, err != 0) != 0)
			err = MSG_ERROR_DB;
		else if (err != 0)
			err = MSG_ERROR_PENDING;
	}
	return err;
}

int ReceiveManager::GetAttachments(const AttachmentParam *param, const paf::string &onlineId)
{
	MessagesDb *db = m_session->m_db;
	int err = 0;
	AttachmentList attachments;
	SceUInt64 groupId;
	SceUInt64 uid;

	db->ListAttachments(&attachments);
	switch (param->groupId & ~0xFFFFULL) {
	default:
		groupId = param->groupId;
		uid = param->uid;
		break;
	case LOCAL_GROUP_SYSTEM:
		groupId = LOCAL_GROUP_SYSTEM + 1;
		uid = param->uid;
		break;
	case LOCAL_GROUP_ROW_IDS:
		err = db->GetMessageByRowId(param->uid, &groupId, &uid);
		if (err != 0)
			return err;
		break;
	}

	paf::string serverGroupId;
	SceUInt64 serialId;

	if ((groupId & ~0xFFFFULL) == 0) {
		if (db->GetServerGroupId(groupId, &serverGroupId) != 0)
			return MSG_ERROR_NOT_FOUND;
		/* the server does not have it yet */
		if ((uid & 0x4000000000000000ULL) != 0)
			return 0;
		err = db->GetFakeUid(groupId, uid, &serialId);
		if (err != 0)
			return err;
	} else {
		serialId = uid;
	}

	AttachmentList wanted;
	bool isNeeded = false;

	for (AttachmentList::iterator it = attachments.begin(); it != attachments.end(); ++it) {
		IntrusivePtr<AttachmentInfo> info = *it;

		if (info->m_status == ATTACHMENT_STATUS_RECEIVED) {
			if (info->m_groupId == groupId && info->m_serialId == serialId)
				wanted.push_back(info);
		} else if (info->m_groupId == groupId && info->m_serialId == serialId) {
			wanted.push_back(info);
			isNeeded = true;
		}
	}
	if (isNeeded) {
		m_webApi.SetRequestCount(wanted.size());
		for (AttachmentList::iterator it = wanted.begin(); it != wanted.end(); ++it) {
			IntrusivePtr<AttachmentInfo> info = *it;

			err = m_webApi.GetAttachment(groupId, uid, serialId, onlineId, serverGroupId,
						     info->m_serialName.c_str(), db);
			if (err != 0)
				break;
		}
	}
	return err;
}

int ReceiveManager::LeaveGroup(const GroupParam *param, const paf::string &onlineId)
{
	MessagesDb *db = m_session->m_db;

	switch (param->groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_SENDING:
		return m_session->m_sendManager->DiscardUnsent();
	case 0:
		break;
	default:
		return MSG_ERROR_INVALID_TEXT;
	}
	{
		paf::string groupId;

		if (db->GetServerGroupId(param->groupId, &groupId) != 0 || groupId.length() == 0)
			return MSG_ERROR_NOT_FOUND;

		int err = m_webApi.LeaveGroup(param, groupId, onlineId);

		if (err != 0)
			return err;
	}
	return db->DeleteGroup(param->groupId);
}

int ReceiveManager::AddMembers(const GroupMembersParam *param, const paf::string &onlineId,
			       SceUInt64 *localId)
{
	MessagesDb *db = m_session->m_db;
	paf::string groupId;

	if (db->GetServerGroupId(param->groupId, &groupId) != 0)
		return MSG_ERROR_NOT_FOUND;

	paf::string newGroupId;
	int err = m_webApi.AddMembers(param, groupId, onlineId, &newGroupId);

	if (err == 0)
		db->SetGroupMembers(param, newGroupId, localId);
	return err;
}

void ReceiveManager::EntryFunction()
{
	/* until the session has started */
	{
		ScopedLock lock(&m_session->m_startSemaphore);
	}

	IntrusivePtr<Buffer> reply(new Buffer(0xF00));
	IntrusivePtr<ReceiveTask> task;
	int err = 0;
	SceSize replySize = 0;

	for (;;) {
		if (task.Get() != NULL) {
			{
				ScopedLock lock(&m_taskMutex);
				int result = err;

				if (task->m_canceled && result != 0)
					result = MSG_ERROR_CANCELED;
				task->m_request->Respond(result, reply->m_data, replySize);
				if (task->m_joined.size() != 0) {
					for (RequestList::iterator it = task->m_joined.begin();
					     it != task->m_joined.end(); ++it)
						(*it)->Respond(result, reply->m_data, replySize);
				}
				m_webApi.ResetProgress();
				m_tasks.pop_front();
				task.Reset();
			}
			if (err == MSG_ERROR_DB) {
				m_session->m_sendManager->Push(
					new LocalCommandRequest(COMMAND_DISCARD_UNSENT, NULL, 0));
				m_session->m_db->Flush();
				m_session->Notify(CommandSession::NOTIFY_2, 0);
			}
		}
		m_taskSemaphore.Wait(NULL);
		if (IsCanceled())
			break;
		replySize = 0;
		{
			ScopedLock lock(&m_taskMutex);

			if (m_tasks.size() == 0)
				continue;
			task = m_tasks.front();
		}
		if (task->m_canceled) {
			err = MSG_ERROR_CANCELED;
		} else {
			task->m_running = true;
			err = 0;
			sce_paf_memset(reply->m_data, 0, reply->m_size);
			{
				SceUInt64 sessionId = task->m_request->m_sessionId;
				ScopedLock lock(&m_cancelMutex);

				for (CancelList::iterator it = m_canceled.begin();
				     it != m_canceled.end(); ++it) {
					if (it->m_sessionId == sessionId && it->m_id == task->m_id) {
						m_canceled.erase(it);
						err = MSG_ERROR_CANCELED;
						break;
					}
				}
			}
			if (err != MSG_ERROR_CANCELED) {
				MessagesDb *db = m_session->m_db;
				int method = task->m_request->m_method;
				const paf::string &onlineId = m_session->GetOnlineId();

				if (onlineId.length() == 0) {
					err = MSG_ERROR_NOT_SIGNED_IN;
				} else {
					if (method == COMMAND_RESET) {
						m_webApi.Term();
					} else if (!m_webApi.m_initialized) {
						if (m_session->IsNetworkAllowed())
							err = m_webApi.Init(&m_session->m_npOnlineId,
									    m_session->GetWebApiContext(0));
						else
							err = MSG_ERROR_INIT_FAILED;
					}
					if (err == 0) {
						const void *param = task->m_request->m_param->m_data;
						SceSize size = task->m_request->m_param->m_size;

						if (param == NULL) {
							err = MSG_ERROR_INVALID_TEXT;
						} else {
							switch (method) {
							case COMMAND_ADD_MEMBERS:
								if (size == sizeof(GroupMembersParam)) {
									err = AddMembers((const GroupMembersParam *)param, onlineId,
											 (SceUInt64 *)reply->m_data);
									replySize = sizeof(SceUInt64);
								}
								break;
							case COMMAND_LEAVE_GROUP:
								if (size == sizeof(GroupParam)) {
									err = LeaveGroup((const GroupParam *)param, onlineId);
									db->UpdateUnreadCount();
								}
								break;
							case COMMAND_SET_GROUP_NAME:
								if (size == sizeof(GroupNameParam)) {
									const GroupNameParam *group = (const GroupNameParam *)param;
									paf::string groupId;

									if (db->GetServerGroupId(group->groupId, &groupId) != 0) {
										err = MSG_ERROR_NOT_FOUND;
									} else {
										err = m_webApi.SetGroupName(group, groupId, onlineId);
										if (err == 0)
											err = db->SetGroupName(group->groupId, Utf16ToUtf8(group->name));
									}
								}
								break;
							case COMMAND_GET_ATTACHMENTS:
								if (size == sizeof(AttachmentParam)) {
									AcquirePowerTick();
									err = GetAttachments((const AttachmentParam *)param, onlineId);
									ReleasePowerTick();
								}
								break;
							case COMMAND_SET_MESSAGE_FLAGS:
								if (size == sizeof(MessageFlagsParam)) {
									err = SetMessageFlags((const MessageFlagsParam *)param, onlineId);
									db->UpdateUnreadCount();
								}
								break;
							case COMMAND_SET_MESSAGES_FLAGS:
								if (size == sizeof(MessageListParam)) {
									err = SetMessagesFlags((const MessageListParam *)param);
									db->UpdateUnreadCount();
								}
								break;
							case COMMAND_DELETE_MESSAGES:
								if (size == sizeof(MessageListParam)) {
									err = DeleteMessages((const MessageListParam *)param, onlineId);
									db->UpdateUnreadCount();
								}
								break;
							case COMMAND_SYNC:
								if (size == sizeof(SyncParam)) {
									const SyncParam *sync = (const SyncParam *)param;
									SceUInt32 targets;

									AcquirePowerTick();
									if ((sync->flags & SYNC_FLAG_USE_NETWORK) != 0)
										task->m_request->BeginNetwork();
									targets = sync->targets;
									if ((sync->flags & SYNC_FLAG_CHECK) != 0) {
										err = CheckUpdates(onlineId, &targets);
										if (err != 0) {
											ReleasePowerTick();
											break;
										}
									}
									{
										SyncStatus status;
										StoreLocalMessagesArg arg = { this, (SceUInt32)sync->flags, &status };
										ProcessUndertaker thread(StoreLocalMessages, 0, &arg);
										int result;

										if ((targets & SYNC_TARGET_LOCAL) != 0)
											thread.Start();
										if ((targets & SYNC_TARGET_GROUPS) != 0)
											err = SyncGroups(onlineId, sync->flags, &status);
										if ((targets & SYNC_TARGET_INVITATIONS) != 0) {
											result = SyncInvitations(onlineId, sync->flags, &status);
											if (result != 0 && err == 0)
												err = result;
										}
										if ((targets & SYNC_TARGET_GAME_DATA) != 0) {
											result = SyncGameData(onlineId, sync->flags, &status);
											if (result != 0 && err == 0)
												err = result;
										}
										if ((targets & SYNC_TARGET_SYSTEM) != 0) {
											result = SyncSystemMessages(onlineId, sync->flags, &status);
											if (result != 0 && err == 0)
												err = result;
										}
										if ((targets & SYNC_TARGET_LOCAL) != 0) {
											result = thread.GetResult();
											if (result != 0 && err == 0)
												err = result;
										}
										if (status.m_messageCount != 0 || status.m_invitations.count != 0 ||
										    status.m_gameDataCount != 0 || status.m_systemCount != 0 ||
										    status.m_localCount != 0)
											m_session->m_eventManager->Enqueue(new Event(
												Event::TYPE_SYNCHRONIZED, 0, 0, new SyncStatusData(status)));
										db->UpdateUnreadCount();
										task->m_request->ClearPendingSync(sync->targets);
										for (RequestList::iterator it = task->m_joined.begin();
										     it != task->m_joined.end(); ++it)
											(*it)->ClearPendingSync(sync->targets);
									}
									ReleasePowerTick();
								}
								break;
							case COMMAND_STORE_THUMBNAIL:
								if (size == sizeof(ThumbnailParam)) {
									const ThumbnailParam *thumbnail = (const ThumbnailParam *)param;

									err = StoreThumbnailFile(thumbnail);
									FileRemove(thumbnail->path);
								}
								break;
							case COMMAND_RECV_LAST:
								/* what came before it is done when the listeners hear of it */
								if (size == sizeof(int)) {
									m_session->m_eventManager->Enqueue(new Event(Event::TYPE_RECEIVED, 0, 0, task));
									task.Reset();

									ScopedLock lock(&m_taskMutex);

									m_tasks.pop_front();
								}
								break;
							case COMMAND_NOTIFY:
								if (size == sizeof(NotifyParam)) {
									switch (((const NotifyParam *)param)->kind) {
									case NotifyParam::KIND_DATABASE:
										db->Flush();
										m_session->Notify(CommandSession::NOTIFY_2, 0);
										err = 0;
										break;
									case NotifyParam::KIND_NOTHING:
										m_session->NotifyNothing();
										err = 0;
										break;
									default:
										err = MSG_ERROR_INVALID_TEXT;
										break;
									}
								}
								break;
							}
						}
					}
				}
			}
		}
	}
}

int ReceiveManager::StoreLocalMessages(int arg, void *data)
{
	const StoreLocalMessagesArg *store = (const StoreLocalMessagesArg *)data;

	if (store != NULL) {
		ReceiveManager *manager = store->manager;

		if (manager != NULL) {
			int err = 0;

			manager->m_session->GetOnlineId();
			if (arg == 0)
				err = manager->m_session->m_db->StoreLocalMessages(store->status);
			return err;
		}
	}
	return 0;
}

}
