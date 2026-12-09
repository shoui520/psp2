/*
 * NpMessageDialogTask: background task worker bridging UI events 15..39
 * to msg_api::MsgApiSession.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <std/string.h>
#include <wchar.h>
#include "psm_proxy_common.h"

namespace paf {

template<>
__attribute__((noinline))
list<msg_api::IntrusivePtr<psm_proxy::DialogEvent>,
     allocator<msg_api::IntrusivePtr<psm_proxy::DialogEvent> > >::iterator
list<msg_api::IntrusivePtr<psm_proxy::DialogEvent>,
     allocator<msg_api::IntrusivePtr<psm_proxy::DialogEvent> > >::erase(iterator where)
{
	_Node *node = where.node;
	_Node *next = node->next;
	node->prev->next = next;
	next->prev = node->prev;
	destroy(&node->value);
	operator delete(node);
	--count;
	return iterator(next);
}

} /* namespace paf */

extern "C" int sceKernelIsCDialogAvailable(void);

namespace psm_proxy {

NpMessageDialogTask::NpMessageDialogTask()
	: paf::thread::Thread(0x10000102, 0x8000, "NpMessageDialogTask", NULL),
	  m_isSignedIn(false),
	  m_session(NULL),
	  m_sessionInited(false),
	  m_groupId(0),
	  m_msgKind(0),
	  m_waitResult(0),
	  m_activeTaskId(0)
{
	m_sema.Create("NpMessageDialogTask", 0, 256);
	m_mutex.Create("NpMessageDialogTask");
	m_waitSema.Create("NpMessageDialogTaskAPI", 0, 256);
	m_userCacheMutex.Create("NpMessageDialogTaskUser");
	m_msgListMutex.Create("NpMessageDialogTaskMsg");
}

NpMessageDialogTask::~NpMessageDialogTask()
{
}

void NpMessageDialogTask::Register()
{
	SceNpId npId;
	sce_paf_memset(&npId, 0, sizeof(npId));
	if (sceNpManagerGetNpId(&npId) == 0) {
		m_selfUser = new UserItem(npId.handle.data, true);
		if (m_selfUser) {
			m_selfUser->SetNpId(npId);
			paf::string key = ToLowerAscii(m_selfUser->m_onlineId);
			m_userCache[key] = m_selfUser;
			m_selfUser->ApplyToWidgets(GetApp()->GetPlugin(), NULL, NULL, NULL, NULL);
			m_isSignedIn = true;
		}
	}

	switch (GetApp()->GetParam().type) {
	case SCE_NP_MESSAGE_DIALOG_TYPE_APP_DATA_ATTACHMENT:
		m_groupId = msg_api::GetOfferGroupId();
		m_msgKind = 10;
		break;
	case SCE_NP_MESSAGE_DIALOG_TYPE_INVITATION_ATTACHMENT:
		m_groupId = msg_api::GetInviteGroupId();
		m_msgKind = 11;
		break;
	case SCE_NP_MESSAGE_DIALOG_TYPE_STORE_LINK_ATTACHMENT:
		m_groupId = msg_api::GetSentGroupId();
		m_msgKind = 3;
		break;
	default:
		break;
	}

	m_session = msg_api::MsgApiSession::Create();
	Start();
	GetApp()->GetEventBus().AddListener(this);
}

void NpMessageDialogTask::Unregister()
{
	GetApp()->GetEventBus().RemoveListener(this);
	Cancel();
	m_sema.Signal();
	Join();
	if (m_session != NULL) {
		msg_api::MsgApiSession::Destroy(m_session);
		m_session = NULL;
	}
}

static __attribute__((always_inline)) inline void enqueueTaskEvent(
	msg_api::Mutex *mutex,
	paf::list<msg_api::IntrusivePtr<DialogEvent> > *queue,
	msg_api::Semaphore *sema,
	msg_api::IntrusivePtr<DialogEvent> ev)
{
	msg_api::ScopedLock lock(mutex);
	queue->push_back(ev);
	sema->Signal();
}

SceInt32 NpMessageDialogTask::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_TASK_INIT:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_SYNC:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_FETCH_DETAIL:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_GET_LIST:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_GET_MSG:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_SEND:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_EXTRACT_GET:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_MARK_READ:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_MARK_USED:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_GET_URI:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_GET_LATEST:
		enqueueTaskEvent(&m_mutex, &m_queue, &m_sema, ev);
		return 1;
	case EV_TASK_CANCEL: {
		msg_api::ScopedLock lock(&m_mutex);
		msg_api::IntrusivePtr<DialogEvent> target(
			static_cast<DialogEvent *>(ev->m_obj.Get()));
		if (m_activeEvent.Get() == target.Get() && target) {
			switch (target->m_id) {
			case EV_TASK_SYNC:
			case EV_TASK_FETCH_DETAIL:
			case EV_TASK_SEND:
			case EV_TASK_MARK_READ:
			case EV_TASK_MARK_USED:
				target->Cancel();
				break;
			default:
				break;
			}
			return 0;
		}
		for (paf::list<msg_api::IntrusivePtr<DialogEvent> >::iterator it = m_queue.begin();
		     it != m_queue.end(); ++it) {
			if (it->Get() == target.Get()) {
				m_queue.erase(it);
				if (target && target->m_id == EV_TASK_SEND) {
					GetApp()->GetEventBus().PostMain(
						EV_TASK_SEND_DONE,
						(SceInt32)msg_api::MSG_API_ERROR_CANCELED,
						reinterpret_cast<SceInt64>(target.Get()));
				}
				break;
			}
		}
		return 1;
	}
	default:
		return 0;
	}
}

msg_api::IntrusivePtr<UserItem> NpMessageDialogTask::GetOrCreateUser(const char *onlineId)
{
	msg_api::ScopedLock lock(&m_userCacheMutex);
	paf::string key = ToLowerAscii(paf::string(onlineId != NULL ? onlineId : ""));
	paf::map<paf::string, msg_api::IntrusivePtr<UserItem> >::iterator it = m_userCache.find(key);
	if (it == m_userCache.end()) {
		msg_api::IntrusivePtr<UserItem> user(new UserItem(onlineId, false));
		m_userCache[key] = user;
		return user;
	}
	return it->second;
}

void NpMessageDialogTask::GetMessageListSnapshot(paf::vector<msg_api::IntrusivePtr<MessageItem> > &out)
{
	msg_api::ScopedLock lock(&m_msgListMutex);
	out = m_msgList;
}

paf::common::SharedPtr<paf::File> NpMessageDialogTask::OpenIndexIcon(MessageItem *msg)
{
	paf::common::SharedPtr<paf::File> file;
	if (m_session != NULL && msg != NULL)
		m_session->OpenIndexIcon(m_groupId, msg->m_messageId.c_str(), msg->m_messageKind, &file);
	return file;
}

void NpMessageDialogTask::PostTaskResult(SceInt32 doneEventId, SceInt32 resultCode,
					 SceInt64 reqPtr,
					 const msg_api::IntrusivePtr<msg_api::RefObj> &obj)
{
	if (resultCode == (SceInt32)msg_api::MSG_API_ERROR_DB_NOT_OPEN) {
		GetApp()->GetEventBus().PostMain(EV_FATAL_ERROR, resultCode, reqPtr, obj);
	} else {
		GetApp()->GetEventBus().PostMain(doneEventId, resultCode, reqPtr, obj);
	}
}

void NpMessageDialogTask::WaitWithCancelCheck()
{
	for (;;) {
		SceUInt timeout = 32000;
		if (m_waitSema.Wait(&timeout) == 0)
			break;
		if (m_activeEvent && m_activeEvent->IsCanceled()) {
			if (m_activeEvent->m_id == EV_TASK_SEND)
				m_session->CancelSendTask(m_activeTaskId, 0);
			else
				m_session->CancelReceiveTask(m_activeTaskId, 0);
			m_waitSema.Wait(NULL);
			break;
		}
	}
}

void NpMessageDialogTask::StaticMsgApiCallback(const msg_api::MsgApiCallbackData *event,
					       void *userData)
{
	NpMessageDialogTask *self = static_cast<NpMessageDialogTask *>(userData);
	if (self != NULL && event != NULL)
		self->OnMsgApiCallback(event);
}

void NpMessageDialogTask::OnMsgApiCallback(const msg_api::MsgApiCallbackData *event)
{
	m_waitResult = event->result;

	switch (event->eventType) {
	case msg_api::TASK_NOTIFY_RESIDENT: {
		SceInt32 reason = 0;
		if (event->data != NULL)
			reason = *static_cast<const SceInt32 *>(event->data);
		GetApp()->GetEventBus().PostMain(EV_TASK_PUSH_NOTIFY, reason);
		break;
	}
	case msg_api::TASK_SEARCH_MESSAGES: {
		if (event->result != 0 || event->count <= 0) {
			m_waitSema.Signal();
			break;
		}
		if (event->data != NULL && event->dataSize == sizeof(msg_api::MsgApiMessageInfo)) {
			const msg_api::MsgApiMessageInfo *info =
				static_cast<const msg_api::MsgApiMessageInfo *>(event->data);
			msg_api::IntrusivePtr<MessageItem> item(new MessageItem(*info, false));
			if (item) {
				msg_api::ScopedLock lock(&m_msgListMutex);
				paf::vector<msg_api::IntrusivePtr<MessageItem> >::iterator insertPos =
					m_msgList.end();
				bool dup = false;
				for (paf::vector<msg_api::IntrusivePtr<MessageItem> >::iterator it =
					     m_msgList.begin();
				     it != m_msgList.end(); ++it) {
					if (insertPos == m_msgList.end() &&
					    (*it)->m_recvDate > item->m_recvDate) {
						insertPos = it;
					}
					if (sce_paf_strcmp((*it)->m_messageId.c_str(),
							   item->m_messageId.c_str()) == 0) {
						dup = true;
						break;
					}
				}
				if (!dup) {
					m_msgList.insert(insertPos, item);
					if (m_msgList.size() > 200)
						m_msgList.erase(m_msgList.begin());
				}
			}
		}
		break;
	}
	case msg_api::TASK_SEND_MESSAGE: {
		if (event->result == (SceInt32)msg_api::MSG_API_ERROR_INVALID_ARGUMENT) {
			GetApp()->GetEventBus().PostSub(
				EV_TASK_SEND_PROGRESS, event->count,
				reinterpret_cast<SceInt64>(m_activeEvent.Get()));
		} else {
			m_waitSema.Signal();
		}
		break;
	}
	case msg_api::TASK_RECV_DELETE_GROUP:
		m_waitSema.Signal();
		break;
	case msg_api::TASK_RECV_DELETE_MESSAGE:
		if (event->result != (SceInt32)msg_api::MSG_API_ERROR_INVALID_ARGUMENT) {
			if (event->result != 0)
				m_detailMsg.Reset(NULL);
		}
		break;
	case msg_api::TASK_RECV_SYNC_ALL:
	default:
		break;
	}
}

void NpMessageDialogTask::EntryFunction()
{
	for (;;) {
		m_sema.Wait(NULL);
		if (IsCanceled())
			break;

		{
			msg_api::ScopedLock lock(&m_mutex);
			if (m_queue.size() == 0)
				continue;
			m_activeEvent = m_queue.front();
			m_queue.pop_front();
		}

		if (!m_activeEvent)
			continue;

		SceInt64 reqPtr = reinterpret_cast<SceInt64>(m_activeEvent.Get());

		switch (m_activeEvent->m_id) {
		case EV_TASK_INIT: {
			SceInt32 budget = (sceKernelIsCDialogAvailable() != 0) ? 3 : 2;
			SceInt32 ret = m_session->Init(StaticMsgApiCallback, budget, this, 0);
			m_waitResult = ret;
			m_sessionInited = true;
			PostTaskResult(EV_TASK_INIT_DONE, ret, 0,
				       msg_api::IntrusivePtr<msg_api::RefObj>());
			break;
		}
		case EV_TASK_SYNC: {
			SceInt32 msgType = GetApp()->GetParam().type;
			SceUInt32 syncFlag = 31;
			if (msgType == SCE_NP_MESSAGE_DIALOG_TYPE_APP_DATA_ATTACHMENT)
				syncFlag = 2;
			else if (msgType == SCE_NP_MESSAGE_DIALOG_TYPE_INVITATION_ATTACHMENT)
				syncFlag = 4;
			else if (msgType == SCE_NP_MESSAGE_DIALOG_TYPE_STORE_LINK_ATTACHMENT)
				syncFlag = 1;

			SceInt32 ret = (SceInt32)msg_api::MSG_API_ERROR_CANCELED;
			if (!m_activeEvent->IsCanceled()) {
				SceUInt32 reqFlag = static_cast<SceUInt32>(m_activeEvent->m_valueB);
				if (reqFlag == 0 || reqFlag == syncFlag) {
					ret = m_session->SyncWithFlags(syncFlag, 1);
				} else {
					SceInt32 chatRestricted = 0;
					if ((syncFlag == 4 || syncFlag == 2) &&
					    sceNpManagerGetChatRestrictionFlag(&chatRestricted) == 0 &&
					    chatRestricted != 0) {
						ret = m_session->SyncWithFlags(30, 1);
					} else {
						ret = m_session->SyncAll(0);
					}
				}
				if (ret >= 0) {
					m_activeTaskId = ret;
					WaitWithCancelCheck();
					ret = m_waitResult;
				}
			}
			PostTaskResult(EV_TASK_SYNC_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>());
			break;
		}
		case EV_TASK_FETCH_DETAIL: {
			msg_api::IntrusivePtr<StringPayload> idObj(
				static_cast<StringPayload *>(m_activeEvent->m_obj.Get()));
			paf::string msgId = idObj ? idObj->m_str : paf::string("");

			msg_api::MsgApiMessageInfo info;
			sce_paf_memset(&info, 0, sizeof(info));
			m_session->GetMessageById(m_groupId, msgId.c_str(), &info);
			m_detailMsg = new MessageItem(info, true);

			SceInt32 ret = (SceInt32)msg_api::MSG_API_ERROR_CANCELED;
			if (!m_activeEvent->IsCanceled()) {
				ret = m_session->DownloadAttachment(m_groupId, msgId.c_str(), 0);
				if (ret >= 0) {
					m_activeTaskId = ret;
					WaitWithCancelCheck();
					ret = m_waitResult;
					if (ret == 0) {
						paf::common::SharedPtr<paf::File> attachFile;
						SceInt32 attachType = 0;
						ret = m_session->OpenAttachment(
							m_groupId, msgId.c_str(), m_msgKind,
							&attachType, &attachFile);
						if (m_detailMsg && attachFile) {
							m_detailMsg->SetDataSize(
								static_cast<SceUInt32>(attachFile->GetFileSize()));
							m_detailMsg->m_hasDetail = true;
						}
					}
				}
			}
			PostTaskResult(EV_TASK_FETCH_DETAIL_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>(m_detailMsg.Get()));
			break;
		}
		case EV_TASK_GET_LIST: {
			paf::string commId = GetApp()->GetCommIdStr();
			SceInt32 ret = m_session->SearchMessages(
				m_groupId, 0, 200, 55, 0, commId.c_str());
			if (ret >= 0)
				m_waitSema.Wait(NULL);
			PostTaskResult(EV_TASK_GET_LIST_DONE, m_waitResult, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>());
			break;
		}
		case EV_TASK_GET_MSG: {
			msg_api::IntrusivePtr<StringPayload> idObj(
				static_cast<StringPayload *>(m_activeEvent->m_obj.Get()));
			paf::string msgId = idObj ? idObj->m_str : paf::string("");

			msg_api::MsgApiMessageInfo info;
			sce_paf_memset(&info, 0, sizeof(info));
			SceInt32 ret = m_session->GetMessageById(m_groupId, msgId.c_str(), &info);
			m_waitResult = ret;
			msg_api::IntrusivePtr<MessageItem> msg;
			if (ret == 0)
				msg = new MessageItem(info, true);
			PostTaskResult(EV_TASK_GET_MSG_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>(msg.Get()));
			break;
		}
		case EV_TASK_SEND: {
			NpMessageDialogApp *app = GetApp();
			const SendStatePayload &st = app->GetSendState();
			const SceNpMessageDialogMessageSendParam *sp = app->GetParam().sendParam;

			SceNpId npIds[SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS];
			sce_paf_memset(npIds, 0, sizeof(npIds));
			SceSize count = st.m_recipients.size();
			if (count > SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS)
				count = SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS;
			for (SceSize i = 0; i < count; ++i)
				npIds[i] = st.m_recipients[i]->m_npId;

			msg_api::MsgApiSendParam sendParam;
			sce_paf_memset(&sendParam, 0, sizeof(sendParam));
			sendParam.sendMode = 3;
			sendParam.recipientCount = count;
			sendParam.recipients = npIds;
			sendParam.body = st.m_body.c_str();
			sendParam.messageKind = static_cast<SceUInt32>(m_msgKind);

			if (sp != NULL) {
				sendParam.aux.expireMinutes = sp->expireMinutes;
				sendParam.aux.attachment.sourceType = 2;
				sendParam.aux.attachment.attachFileType = msg_api::ATTACH_TYPE_BIN;
				sendParam.aux.attachment.mem.ptr = sp->data;
				sendParam.aux.attachment.mem.size = sp->dataSize;

				const char *iconPath = reinterpret_cast<const char *>(sp->indexIconPath);
				if (iconPath != NULL && sce_paf_strlen(iconPath) != 0) {
					const char *dot = sce_paf_strrchr(iconPath, '.');
					if (dot != NULL) {
						const char *ext = dot + 1;
						SceInt32 extType = 0;
						if (sce_paf_strcasecmp(ext, "jpg") == 0)
							extType = msg_api::ATTACH_TYPE_JPG;
						else if (sce_paf_strcasecmp(ext, "png") == 0)
							extType = msg_api::ATTACH_TYPE_PNG;
						if (extType != 0) {
							sendParam.aux.indexIcon.sourceType = 1;
							sendParam.aux.indexIcon.attachFileType = extType;
							sce_paf_strncpy(sendParam.aux.indexIcon.filePath,
									iconPath, 256);
						}
					}
				}
			}

			paf::wstring titleNameW = msg_api::Utf8ToUtf16(app->GetTitleNameStr());
			sce_paf_wcsncpy(sendParam.aux.titleName, titleNameW.c_str(), 128);
			sce_paf_strncpy(sendParam.aux.titleId, app->GetTitleIdStr().c_str(), 9);
			sce_paf_strncpy(sendParam.aux.npCommId, app->GetCommIdStr().c_str(), 13);
			sceAppMgrAppParamGetString(sceKernelGetProcessId(), 6,
						   sendParam.aux.contentId, 48);

			SceInt32 ret = (SceInt32)msg_api::MSG_API_ERROR_CANCELED;
			if (!m_activeEvent->IsCanceled()) {
				ret = m_session->SendMessage(&sendParam, NULL);
				if (ret >= 0) {
					m_activeTaskId = ret;
					WaitWithCancelCheck();
					ret = m_waitResult;
				}
			}
			PostTaskResult(EV_TASK_SEND_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>());
			break;
		}
		case EV_TASK_EXTRACT_GET: {
			msg_api::IntrusivePtr<MessageItem> msg(
				static_cast<MessageItem *>(m_activeEvent->m_obj.Get()));
			SceInt32 ret = (SceInt32)0x8068620Au;
			if (msg) {
				SceInt32 msgType = GetApp()->GetParam().type;
				SceInt32 kind = 0;
				if (msgType == SCE_NP_MESSAGE_DIALOG_TYPE_APP_DATA_ATTACHMENT)
					kind = 10;
				else if (msgType == SCE_NP_MESSAGE_DIALOG_TYPE_INVITATION_ATTACHMENT)
					kind = 11;
				else if (msgType == SCE_NP_MESSAGE_DIALOG_TYPE_STORE_LINK_ATTACHMENT)
					kind = 3;

				const SceNpMessageDialogMessageGetParam *gp = GetApp()->GetParam().getParam;
				if (gp != NULL && gp->messageBody != NULL) {
					CopyUtf16ToUtf8Truncated(
						msg->m_body, static_cast<char *>(gp->messageBody),
						gp->messageBodySize);
				}

				paf::common::SharedPtr<paf::File> attachFile;
				SceInt32 attachType = 0;
				ret = m_session->OpenAttachment(
					m_groupId, msg->m_messageId.c_str(), kind,
					&attachType, &attachFile);
				if (ret == 0 && gp != NULL && gp->attachedData != NULL && attachFile)
					attachFile->Read(gp->attachedData, gp->attachedDataSize);
			}
			PostTaskResult(EV_TASK_EXTRACT_GET_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>());
			break;
		}
		case EV_TASK_MARK_READ: {
			msg_api::IntrusivePtr<MessageItem> msg(
				static_cast<MessageItem *>(m_activeEvent->m_obj.Get()));
			SceInt32 ret = (SceInt32)msg_api::MSG_API_ERROR_CANCELED;
			if (!m_activeEvent->IsCanceled()) {
				if (msg) {
					ret = m_session->SetMessageFlags(
						m_groupId, msg->m_messageId.c_str(), 1);
					if (ret >= 0) {
						m_activeTaskId = ret;
						WaitWithCancelCheck();
						ret = m_waitResult;
					}
				} else {
					ret = (SceInt32)0x8068620Au;
				}
			}
			PostTaskResult(EV_TASK_MARK_READ_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>());
			break;
		}
		case EV_TASK_MARK_USED: {
			msg_api::IntrusivePtr<MessageItem> msg(
				static_cast<MessageItem *>(m_activeEvent->m_obj.Get()));
			SceInt32 ret = (SceInt32)msg_api::MSG_API_ERROR_CANCELED;
			if (!m_activeEvent->IsCanceled()) {
				if (msg) {
					ret = m_session->SetMessageFlags(
						m_groupId, msg->m_messageId.c_str(), 5);
					if (ret >= 0) {
						m_activeTaskId = ret;
						WaitWithCancelCheck();
						ret = m_waitResult;
					}
				} else {
					ret = (SceInt32)0x8068620Au;
				}
			}
			PostTaskResult(EV_TASK_MARK_USED_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>());
			break;
		}
		case EV_TASK_GET_URI: {
			msg_api::IntrusivePtr<MessageItem> msg(
				static_cast<MessageItem *>(m_activeEvent->m_obj.Get()));
			char uriBuf[128];
			sce_paf_memset(uriBuf, 0, sizeof(uriBuf));
			SceInt32 ret = (SceInt32)msg_api::MSG_API_ERROR_CANCELED;
			if (!m_activeEvent->IsCanceled()) {
				if (msg) {
					SceSize outSize = 0;
					ret = m_session->ReadAttachment(
						m_groupId, msg->m_messageId.c_str(),
						msg->m_messageKind, uriBuf, sizeof(uriBuf), &outSize);
				} else {
					ret = (SceInt32)0x8068620Au;
				}
			}
			msg_api::IntrusivePtr<StringPayload> payload(new StringPayload(uriBuf));
			PostTaskResult(EV_TASK_GET_URI_DONE, ret, reqPtr,
				       msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
			break;
		}
		case EV_TASK_GET_LATEST: {
			paf::string commId = GetApp()->GetCommIdStr();
			SceInt32 ret = m_session->SearchMessages(
				m_groupId, 0, 1, 63, 0, commId.c_str());
			if (ret >= 0)
				m_waitSema.Wait(NULL);
			paf::string latestId;
			{
				msg_api::ScopedLock lock(&m_msgListMutex);
				if (!m_msgList.empty())
					latestId = m_msgList.back()->m_messageId;
			}
			msg_api::IntrusivePtr<StringPayload> payload(new StringPayload(latestId));
			PostTaskResult(EV_TASK_GET_LATEST_DONE, m_waitResult, 0,
				       msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
			break;
		}
		default:
			break;
		}

		{
			msg_api::ScopedLock lock(&m_mutex);
			m_activeEvent.Reset(NULL);
		}
	}

	msg_api::ScopedLock lock(&m_mutex);
	for (paf::list<msg_api::IntrusivePtr<DialogEvent> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		(*it)->Cancel();
	}
	m_queue.clear();
}

} /* namespace psm_proxy */
