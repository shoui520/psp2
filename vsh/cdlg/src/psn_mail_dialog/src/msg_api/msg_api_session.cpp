/*
 * Implementation of msg_api::MsgApiSession, MsgApiSessionImpl, and StreamFile.
 */
#include <stddef.h>
#include <stdlib.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "msg_api_session.h"
#include "msg_api_core.h"
#include "msg_api_db.h"
#include "msg_api_ipmi.h"
#include "msg_api_util.h"
#include "msg_api_workers.h"

namespace msg_api {

SceInt64 GetOfferGroupId()
{
	return GROUP_ID_OFFER;
}

SceInt64 GetInviteGroupId()
{
	return GROUP_ID_INVITE;
}

SceInt64 GetSentGroupId()
{
	return GROUP_ID_SENT;
}

/* ---------------- StreamFile (paf::File adapter) ---------------- */

int32_t StreamFile::GetFileType() const
{
	return 258;
}

int32_t StreamFile::GetCapability() const
{
	return 23;
}

int64_t StreamFile::GetFileSize() const
{
	return m_size;
}

int32_t StreamFile::Open(const OpenArg *param)
{
	(void)param;
	if (m_opened)
		return (int32_t)0x80AF5028u;
	m_opened = true;
	m_pos = 0;
	m_size = m_stream->GetSize();
	return 0;
}

int32_t StreamFile::OpenAsync(const OpenArg *param)
{
	if (m_asyncBusy)
		return (int32_t)0x80AF5042u;
	m_asyncBusy = true;
	m_asyncResult = Open(param);
	return 0;
}

int32_t StreamFile::Close()
{
	if (!m_opened)
		return (int32_t)0x80AF5029u;
	m_stream.Reset(NULL);
	m_opened = false;
	return 0;
}

int32_t StreamFile::CloseAsync()
{
	if (m_asyncBusy)
		return (int32_t)0x80AF5042u;
	m_asyncBusy = true;
	m_asyncResult = Close();
	return 0;
}

bool StreamFile::IsOpened() const
{
	return m_opened;
}

bool StreamFile::IsEof()
{
	return static_cast<SceUInt64>(m_pos) >= static_cast<SceUInt64>(m_size);
}

int32_t StreamFile::Abort()
{
	return 0;
}

int32_t StreamFile::Read(void *buf, size_t nbyte)
{
	if (m_size - m_pos <= nbyte)
		nbyte = m_size - m_pos;
	int32_t n = m_stream->Read(buf, nbyte);
	m_pos += n;
	return n;
}

int32_t StreamFile::ReadAsync(void *buf, size_t nbyte)
{
	if (!IsOpened())
		return (int32_t)0x80AF5029u;
	if (m_asyncBusy)
		return (int32_t)0x80AF5042u;
	if (buf == NULL)
		return (int32_t)0x80AF5002u;
	m_asyncBusy = true;
	if (IsEof())
		m_asyncResult = 0;
	else
		m_asyncResult = Read(buf, nbyte);
	return 0;
}

int32_t StreamFile::Write(const void *buf, size_t nbyte)
{
	(void)buf;
	(void)nbyte;
	return (int32_t)0x80AF5004u;
}

int32_t StreamFile::WriteAsync(const void *buf, size_t nbyte)
{
	(void)buf;
	(void)nbyte;
	return (int32_t)0x80AF5004u;
}

int64_t StreamFile::Seek(int64_t offset, int32_t whence)
{
	if (!IsOpened())
		return (int32_t)0x80AF5029u;

	int64_t target;
	switch (whence) {
	case 0:
		target = offset;
		break;
	case 1:
		target = m_pos + offset;
		break;
	case 2:
		target = m_size + offset;
		break;
	default:
		return (int32_t)0x80AF5002u;
	}

	if (target < 0)
		return (int32_t)0x80AF5001u;
	if (target > m_size)
		return (int32_t)0x80AF5002u;

	m_pos = static_cast<SceInt32>(target);
	m_stream->Seek(offset, whence);
	return 0;
}

int32_t StreamFile::SeekAsync(int64_t offset, int32_t whence)
{
	if (!m_asyncBusy)
		return (int32_t)0x80AF5041u;
	m_asyncBusy = true;
	m_asyncResult = static_cast<SceInt32>(Seek(offset, whence));
	return 0;
}

int32_t StreamFile::Flush()
{
	return (int32_t)0x80AF5004u;
}

int32_t StreamFile::FlushAsync()
{
	return (int32_t)0x80AF5004u;
}

int32_t StreamFile::WaitAsync(int64_t *result)
{
	if (!m_asyncBusy)
		return (int32_t)0x80AF5042u;
	*result = m_asyncResult;
	m_asyncBusy = false;
	return 0;
}

int32_t StreamFile::PollAsync(int64_t *result)
{
	if (!IsOpened())
		return (int32_t)0x80AF5029u;
	return WaitAsync(result);
}

/* ---------------- MsgApiSessionImpl ---------------- */

/* MessageInfo.message_kind of an API message kind */
static inline SceUInt32 dbMessageKind(SceInt32 msgKind)
{
	switch (msgKind) {
	case 1:  return 1;
	case 2:  return 3;
	case 3:  return 8;
	case 4:  return 1011;
	case 5:  return 1012;
	case 10: return 7;
	case 11: return 4;
	default: return 0;
	}
}

/* Name of the message part that holds the attachment */
static inline SceInt32 getAttachmentPartName(SceInt64 groupId, SceInt32 msgKind,
					     const char **outName, SceInt32 *outFileType)
{
	switch (groupId & GROUP_ID_KIND_MASK) {
	case GROUP_ID_SMAPS_MASK:
		switch (msgKind) {
		case 13:
			*outName = "game-data-binary-0";
			break;
		case 14:
			*outName = "image-data-0";
			break;
		default:
			*outName = "systemMessage";
			break;
		}
		return 0;
	case GROUP_ID_LOCAL_MASK:
		*outName = NULL;
		if (outFileType != NULL) {
			switch (msgKind) {
			case 21:
				*outFileType = ATTACH_TYPE_BIN;
				break;
			case 22:
				*outFileType = ATTACH_TYPE_TXT;
				break;
			default:
				*outFileType = ATTACH_TYPE_UNKNOWN;
				break;
			}
		}
		return 0;
	default:
		switch (dbMessageKind(msgKind)) {
		case 3:    *outName = "image-data-0"; return 0;
		case 4:    *outName = "invitationData"; return 0;
		case 7:    *outName = "gameData"; return 0;
		case 8:    *outName = "store-url-0"; return 0;
		case 1011: *outName = "voice-data-0"; return 0;
		case 1012: *outName = "calendar-data-0"; return 0;
		default:   return MSG_API_ERROR_NOT_FOUND;
		}
	}
}

/* Name of the message part that holds the index icon */
static inline SceInt32 getIndexIconPartName(SceInt64 groupId, SceInt32 msgKind,
					    const char **outName)
{
	if ((groupId & GROUP_ID_KIND_MASK) == GROUP_ID_SMAPS_MASK) {
		*outName = "index-icon-0";
		return 0;
	}
	switch (dbMessageKind(msgKind)) {
	case 3:
	case 8:
	case 1011:
		*outName = "index-icon-0";
		return 0;
	case 4:
		*outName = "indexIcon";
		return 0;
	case 7:
		*outName = "indexIcon";
		return 0;
	default:
		return MSG_API_ERROR_NOT_FOUND;
	}
}

#ifdef PSM_PROXY_BUILD
extern "C" unsigned long long sce_paf_strtoull(const char *str, char **end, int base);
#endif

static inline SceInt64 parseMessageId(const char *msgId)
{
#ifdef PSM_PROXY_BUILD
	return sce_paf_strtoull(msgId, NULL, 10);
#else
	return sce_paf_strtoll(msgId, NULL, 10);
#endif
}

/* Requests handed to the receive, search and send workers */
struct SyncReq {
	SceInt32 taskId;
	SceInt64 groupId;
	SceUInt32 flags;
};

struct GroupMembersReq {
	SceInt32 taskId;
	SceInt64 groupId;
	char onlineIds[99][17];
	SceUInt8 count;
};

struct GroupReq {
	SceInt32 taskId;
	SceInt64 groupId;
};

struct GroupNameReq {
	SceInt32 taskId;
	SceInt64 groupId;
	wchar_t name[129];
};

struct MessageReq {
	SceInt32 taskId;
	SceInt64 groupId;
	SceInt64 rowId;
};

struct MessageFlagsReq {
	SceInt32 taskId;
	SceInt64 groupId;
	SceInt64 rowId;
	SceUInt32 flags;
};

struct MessageListReq {
	SceInt32 taskId;
	SceInt64 groupId;
	SceInt64 rowIds[200];
	SceUInt8 count;
	SceUInt32 flags;
};

class MsgApiSessionImpl : public MsgApiSession {
public:
	MsgApiSessionImpl() {}
	virtual ~MsgApiSessionImpl();

	virtual SceInt32 Init(MsgApiCallback cb, SceInt32 budget, void *userData);
	virtual void Term();
	virtual SceInt32 CancelReceiveTask(SceInt32 taskId, SceUInt64 flags);
	virtual SceInt32 HasThumbnail(SceInt64 groupId, const char *msgId);
	virtual SceInt32 CancelSendTask(SceInt32 taskId, SceUInt64 flags);
	virtual bool IsConnected();
	virtual SceInt32 GetMessageById(SceInt64 groupId, const char *msgId,
					MsgApiMessageInfo *outInfo);
	virtual SceInt32 GetMessageCount(SceInt64 groupId, SceUInt64 filterFlags,
					 const char *npCommId, SceInt32 *outTotal,
					 SceInt32 *outUnseen);
	virtual SceInt32 OpenAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					paf::common::SharedPtr<paf::File> *outFile,
					SceInt32 *outFileType);
	virtual SceInt32 ReadAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					void *buf, SceSize bufSize, SceSize *outSize);
	virtual SceInt32 OpenIndexIcon(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
				       paf::common::SharedPtr<paf::File> *outFile,
				       SceInt32 *outFileType);
	virtual SceInt32 OpenThumbnail(SceInt64 groupId, const char *msgId,
				       paf::common::SharedPtr<paf::File> *outFile,
				       SceInt32 *outFileType);
	virtual SceInt32 OpenAvatarIcon(SceInt64 groupId, const char *msgId,
					paf::common::SharedPtr<paf::File> *outFile);
	virtual SceInt32 OpenAvatarPanel(SceInt64 groupId, const char *msgId,
					 paf::common::SharedPtr<paf::File> *outFile);
	virtual const char *GetWorkDir();
	virtual const char *GetServerWorkDir();
	virtual SceInt32 SyncAll(SceInt64 groupId);
	virtual SceInt32 SyncWithFlags(SceUInt32 flags, SceInt64 groupId);
	virtual SceInt32 AddMembers(SceInt64 groupId, const char *const *onlineIds,
				    SceUInt32 count);
	virtual SceInt32 LeaveGroup(SceInt64 groupId);
	virtual SceInt32 UpdateGroupName(SceInt64 groupId, const wchar_t *name);
	virtual SceInt32 DownloadAttachment(SceInt64 groupId, const char *msgId, SceUInt64 flags);
	virtual SceInt32 SetMessageFlags(SceInt64 groupId, const char *msgId, SceUInt32 flagMask);
	virtual SceInt32 DeleteMessage(SceInt64 groupId, const char *msgId);
	virtual SceInt32 MarkMessagesSeen(SceInt64 groupId, const char *const *msgIds,
					  SceUInt32 count);
	virtual SceInt32 UploadThumbnail(SceInt64 groupId, const char *msgId,
					 const void *data, SceSize size);
	virtual SceInt32 SendMessage(const MsgApiSendParam *param, char *outFakeUid,
				     SceSize outFakeUidSize, SceUInt64 flags);
	virtual SceInt32 SearchGroups(SceInt32 limit, SceUInt64 filterFlags);
	virtual SceInt32 SearchMessages(SceInt64 groupId, SceUInt64 filterFlags, SceInt32 limit,
					SceInt32 offset, const char *npCommId);

private:
	inline SceInt64 GetRowId(SceInt64 groupId, const char *msgId);
	SceInt32 ResolveAttachmentKey(SceInt64 groupId, const char *msgId,
				      SceInt64 *outGroupId, SceInt64 *outMsgId);
	__attribute__((always_inline)) inline SceInt32 NotifyCanceled(const IntrusivePtr<MsgApiTask> &removed);

	IntrusivePtr<MsgApiCore> m_core;
};

SceInt32 MsgApiSession::Create(MsgApiSession **outSession)
{
	*outSession = new MsgApiSessionImpl();
	return (*outSession != NULL) ? 0 : MSG_API_ERROR_OUT_OF_MEMORY;
}

SceInt32 MsgApiSession::Destroy(MsgApiSession **session)
{
	if (*session != NULL) {
		delete *session;
		*session = NULL;
	}
	return 0;
}

void MsgApiSessionImpl::Term()
{
	if (m_core) {
		m_core->Term();
		m_core = NULL;
	}
}

MsgApiSessionImpl::~MsgApiSessionImpl()
{
	MsgApiSessionImpl::Term();
}

SceInt32 MsgApiSessionImpl::Init(MsgApiCallback cb, SceInt32 budget, void *userData)
{
	if (m_core)
		return 0;

	IntrusivePtr<MsgApiCore> core(new MsgApiCore(cb, userData));
	if (!core)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	SceInt32 ret = core->Init();
	if (ret != 0)
		return ret;
	ret = core->ConnectIpmi(budget);
	if (ret != 0)
		return ret;
	ret = core->m_db->Open();
	if (ret != 0)
		return ret;

	m_core = core;
	return 0;
}

SceInt32 MsgApiSessionImpl::SyncAll(SceInt64 groupId)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_SYNC, m_core->m_uid->AllocId(), 0, sizeof(SyncReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	SyncReq *req = static_cast<SyncReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	req->flags = 31;
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::SyncWithFlags(SceUInt32 flags, SceInt64 groupId)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_SYNC, m_core->m_uid->AllocId(), 0, sizeof(SyncReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	SyncReq *req = static_cast<SyncReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	req->flags = flags;
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::AddMembers(SceInt64 groupId, const char *const *onlineIds,
				       SceUInt32 count)
{
	if (groupId == 0 || onlineIds == NULL || count == 0 || count > 99)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_ADD_MEMBERS, m_core->m_uid->AllocId(), 0,
			       sizeof(GroupMembersReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	GroupMembersReq *req = static_cast<GroupMembersReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	for (SceUInt32 i = 0; i < count && i < 99; ++i) {
		sce_paf_strncpy(req->onlineIds[i], onlineIds[i], 16);
		req->count++;
	}
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::LeaveGroup(SceInt64 groupId)
{
	if (groupId == 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_LEAVE_GROUP, m_core->m_uid->AllocId(), 0,
			       sizeof(GroupReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	GroupReq *req = static_cast<GroupReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::UpdateGroupName(SceInt64 groupId, const wchar_t *name)
{
	if (groupId == 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_UPDATE_GROUP_NAME, m_core->m_uid->AllocId(), 0,
			       sizeof(GroupNameReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	GroupNameReq *req = static_cast<GroupNameReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	sce_paf_wcsncpy(req->name, name, 128);
	worker->Enqueue(task);
	return task->m_id;
}

inline SceInt64 MsgApiSessionImpl::GetRowId(SceInt64 groupId, const char *msgId)
{
	switch (groupId & GROUP_ID_KIND_MASK) {
	case GROUP_ID_INVITE_MASK: {
		SceInt64 rowId = 0;
		m_core->m_db->FindInviteRowId(msgId, &rowId);
		return rowId;
	}
	case GROUP_ID_SENT_MASK: {
		SceInt64 rowId = 0;
		m_core->m_db->FindRowIdBySentMsgId(msgId, &rowId);
		return rowId;
	}
	default:
		return parseMessageId(msgId);
	}
}

SceInt32 MsgApiSessionImpl::DownloadAttachment(SceInt64 groupId, const char *msgId,
					       SceUInt64 flags)
{
	if (groupId == 0 || msgId == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_DOWNLOAD_ATTACHMENT, m_core->m_uid->AllocId(),
			       sizeof(SceUInt64), sizeof(MessageReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	SceUInt64 *aux = static_cast<SceUInt64 *>(task->m_auxBuf);
	if (aux == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	*aux = flags;
	MessageReq *req = static_cast<MessageReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	req->rowId = GetRowId(groupId, msgId);
	worker->Enqueue(task);
	return task->m_id;
}

/* Reports a task that was dropped before it ran */
__attribute__((always_inline)) inline SceInt32 MsgApiSessionImpl::NotifyCanceled(const IntrusivePtr<MsgApiTask> &removed)
{
	IntrusivePtr<MasterWorker> master = m_core->m_masterWorker;
	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_MASTER_CANCEL_NOTIFY, m_core->m_uid->AllocId(),
			       sizeof(CanceledTask), 0));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	CanceledTask *aux = static_cast<CanceledTask *>(task->m_auxBuf);
	if (aux == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	aux->type = removed->m_type;
	aux->id = removed->m_id;
	master->Enqueue(task);
	return 0;
}

SceInt32 MsgApiSessionImpl::CancelReceiveTask(SceInt32 taskId, SceUInt64 flags)
{
	if (taskId <= 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if ((flags & 0x10000) != 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> removed;
	SceInt32 ret = worker->CancelTask(taskId, flags, removed);
	if (removed)
		ret = NotifyCanceled(removed);
	return ret;
}

SceInt32 MsgApiSessionImpl::SetMessageFlags(SceInt64 groupId, const char *msgId,
					    SceUInt32 flagMask)
{
	if (groupId == 0 || msgId == NULL || flagMask == 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_SET_FLAGS, m_core->m_uid->AllocId(), 0,
			       sizeof(MessageFlagsReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	MessageFlagsReq *req = static_cast<MessageFlagsReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	req->rowId = GetRowId(groupId, msgId);
	req->flags = flagMask;
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::DeleteMessage(SceInt64 groupId, const char *msgId)
{
	if (groupId == 0 || msgId == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if ((groupId & GROUP_ID_KIND_MASK) == GROUP_ID_SENT_MASK)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_DELETE_MESSAGE, m_core->m_uid->AllocId(), 0,
			       sizeof(MessageListReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	MessageListReq *req = static_cast<MessageListReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	req->rowIds[0] = GetRowId(groupId, msgId);
	req->count = 1;
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::MarkMessagesSeen(SceInt64 groupId, const char *const *msgIds,
					     SceUInt32 count)
{
	if (groupId == 0 || msgIds == NULL || count == 0 || count > 200)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_SET_FLAGS_MULTI, m_core->m_uid->AllocId(), 0,
			       sizeof(MessageListReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	MessageListReq *req = static_cast<MessageListReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	req->groupId = groupId;
	req->flags = 1;
	for (SceUInt32 i = 0; i < count && i < 200; ++i) {
		req->rowIds[i] = GetRowId(groupId, msgIds[i]);
		req->count++;
	}
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::ResolveAttachmentKey(SceInt64 groupId, const char *msgId,
						 SceInt64 *outGroupId, SceInt64 *outMsgId)
{
	switch (groupId & GROUP_ID_KIND_MASK) {
	case GROUP_ID_OFFER_MASK:
	case GROUP_ID_LOCAL_MASK:
		*outGroupId = groupId;
		*outMsgId = parseMessageId(msgId);
		return 0;
	case GROUP_ID_INVITE_MASK:
		*outGroupId = groupId;
		return m_core->m_db->FindInviteRowId(msgId, outMsgId);
	case GROUP_ID_SENT_MASK:
		return m_core->m_db->FindGroupAndFakeUidBySentMsgId(msgId, outGroupId, outMsgId);
	case GROUP_ID_SMAPS_MASK:
		*outGroupId = GROUP_ID_SMAPS_MASK | 1;
		*outMsgId = parseMessageId(msgId);
		return 0;
	default:
		*outGroupId = groupId;
		return m_core->m_db->FindFakeUidByGroupAndUid(
			groupId, parseMessageId(msgId), outMsgId);
	}
}

SceInt32 MsgApiSessionImpl::HasThumbnail(SceInt64 groupId, const char *msgId)
{
	if (groupId == 0 || msgId == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;

	SceInt64 fileGroupId;
	SceInt64 fileMsgId;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGroupId, &fileMsgId);
	if (ret != 0)
		return ret;
	return m_core->m_db->HasThumbnail(fileGroupId, fileMsgId);
}

SceInt32 MsgApiSessionImpl::UploadThumbnail(SceInt64 groupId, const char *msgId,
					    const void *data, SceSize size)
{
	if (groupId == 0 || msgId == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_RECV_UPLOAD_THUMBNAIL, m_core->m_uid->AllocId(),
			       sizeof(ThumbnailData), sizeof(ThumbnailReq)));
	ThumbnailData *aux = static_cast<ThumbnailData *>(task->m_auxBuf);
	if (aux == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	aux->data = data;
	aux->size = size;
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	ThumbnailReq *req = static_cast<ThumbnailReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &req->groupId, &req->msgId);
	if (ret != 0)
		return ret;
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::SendMessage(const MsgApiSendParam *param, char *outFakeUid,
					SceSize outFakeUidSize, SceUInt64 flags)
{
	if (param == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	switch (param->sendMode) {
	case 1:
		if (param->target.groupId == 0)
			return MSG_API_ERROR_INVALID_ARGUMENT;
		break;
	case 2:
		if (param->target.recipientCount == 0 && param->target.recipientCount > 99)
			return MSG_API_ERROR_INVALID_ARGUMENT;
		break;
	case 3:
		if (param->target.recipientCount == 0 && param->target.recipientCount > 16)
			return MSG_API_ERROR_INVALID_ARGUMENT;
		break;
	default:
		return MSG_API_ERROR_INVALID_ARGUMENT;
	}
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<SendWorker> worker = m_core->m_sendWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	SceUInt64 fakeUid;
	if (param->sendMode != 3) {
		SceInt32 ret = m_core->m_db->GenerateUniqueFakeUid(&fakeUid);
		if (ret != 0)
			return ret;
	}
	if (outFakeUid != NULL)
		sce_paf_snprintf(outFakeUid, outFakeUidSize, "%llu", fakeUid);

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_SEND_MESSAGE, m_core->m_uid->AllocId(),
			       sizeof(MsgApiSendAuxData), sizeof(MsgApiSendIpmiReq)));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	MsgApiSendAuxData *aux = static_cast<MsgApiSendAuxData *>(task->m_auxBuf);
	if (aux == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	if (param->attachment != NULL)
		aux->attachment = *param->attachment;
	if (param->indexIcon != NULL)
		aux->indexIcon = *param->indexIcon;
	if (param->extra != NULL)
		aux->extra = *param->extra;

	MsgApiSendIpmiReq *req = static_cast<MsgApiSendIpmiReq *>(task->m_reqBuf);
	if (req == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	req->sendMode = param->sendMode;
	switch (param->sendMode) {
	case 1:
		req->target = param->target.groupId;
		break;
	case 2:
		for (SceUInt32 i = 0; i < param->target.recipientCount; ++i) {
			sce_paf_strncpy(req->recipients.onlineIds[i],
					param->recipients.onlineIds[i], 16);
			req->target++;
		}
		break;
	case 3:
		for (SceUInt32 i = 0; i < param->target.recipientCount; ++i) {
			*reinterpret_cast<SceNpId *>(req->recipients.npIds[i]) =
				param->recipients.npIds[i];
			req->target++;
		}
		break;
	default:
		return MSG_API_ERROR_INVALID_ARGUMENT;
	}
	sce_paf_wcsncpy(req->groupName, param->groupName, 128);
	sce_paf_wcsncpy(req->body, param->body, 512);

	SceUInt32 kind = dbMessageKind(param->messageKind);
	req->messageKind = kind;
	if (param->messageKind == 4 && param->extra != NULL)
		req->voiceSeconds = param->extra->voiceSeconds;
	if (kind == 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	req->fakeMessageUid = fakeUid;
	req->flags = flags;

	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::CancelSendTask(SceInt32 taskId, SceUInt64 flags)
{
	if (taskId <= 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if ((flags & 0x10000) != 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<SendWorker> worker = m_core->m_sendWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> removed;
	SceInt32 ret = worker->CancelTask(taskId, flags, removed);
	if (removed)
		ret = NotifyCanceled(removed);
	return ret;
}

bool MsgApiSessionImpl::IsConnected()
{
	if (!m_core)
		return false;
	return m_core->m_ipmi->InvokeSync(20, NULL, 0, NULL, 0) == 0;
}

SceInt32 MsgApiSessionImpl::SearchGroups(SceInt32 limit, SceUInt64 filterFlags)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<SearchWorker> worker = m_core->m_searchWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_SEARCH_GROUPS, m_core->m_uid->AllocId(),
			       sizeof(SearchGroupsParam), 0));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	SearchGroupsParam *aux = static_cast<SearchGroupsParam *>(task->m_auxBuf);
	if (aux == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	aux->limit = limit;
	aux->filterFlags = filterFlags;
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::SearchMessages(SceInt64 groupId, SceUInt64 filterFlags,
					   SceInt32 limit, SceInt32 offset, const char *npCommId)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	IntrusivePtr<SearchWorker> worker = m_core->m_searchWorker;
	if (!worker)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<MsgApiTask> task(
		new MsgApiTask(TASK_SEARCH_MESSAGES, m_core->m_uid->AllocId(),
			       sizeof(SearchMessagesParam), 0));
	if (!task)
		return MSG_API_ERROR_OUT_OF_MEMORY;
	SearchMessagesParam *aux = static_cast<SearchMessagesParam *>(task->m_auxBuf);
	if (aux == NULL)
		return MSG_API_ERROR_OUT_OF_MEMORY;

	aux->groupId = groupId;
	aux->limit = limit;
	aux->offset = offset;
	aux->filterFlags = filterFlags;
	sce_paf_strncpy(aux->npCommId, npCommId, 13);
	worker->Enqueue(task);
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::GetMessageById(SceInt64 groupId, const char *msgId,
					   MsgApiMessageInfo *outInfo)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	return m_core->m_db->GetMessageById(groupId, GetRowId(groupId, msgId), outInfo);
}

SceInt32 MsgApiSessionImpl::GetMessageCount(SceInt64 groupId, SceUInt64 filterFlags,
					    const char *npCommId, SceInt32 *outTotal,
					    SceInt32 *outUnseen)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;
	return m_core->m_db->GetMessageCount(groupId, filterFlags, npCommId, outTotal, outUnseen);
}

SceInt32 MsgApiSessionImpl::OpenAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					   paf::common::SharedPtr<paf::File> *outFile,
					   SceInt32 *outFileType)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<IStream> stream;
	SceInt64 fileGroupId;
	SceInt64 fileMsgId;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGroupId, &fileMsgId);
	if (ret != 0)
		return ret;
	const char *partName;
	ret = getAttachmentPartName(groupId, msgKind, &partName, outFileType);
	if (ret != 0)
		return ret;
	ret = m_core->m_db->OpenAttachment(fileGroupId, fileMsgId, partName, stream, outFileType);
	if (ret != 0)
		return ret;
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;
	*outFile = paf::common::SharedPtr<paf::File>(new StreamFile(stream));
	return 0;
}

SceInt32 MsgApiSessionImpl::ReadAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					   void *buf, SceSize bufSize, SceSize *outSize)
{
	if (outSize == NULL)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;

	SceInt64 fileGroupId;
	SceInt64 fileMsgId;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGroupId, &fileMsgId);
	if (ret != 0)
		return ret;
	const char *partName;
	ret = getAttachmentPartName(groupId, msgKind, &partName, NULL);
	if (ret != 0)
		return ret;
	IntrusivePtr<IStream> stream;
	ret = m_core->m_db->OpenAttachment(fileGroupId, fileMsgId, partName, stream, NULL);
	if (ret != 0)
		return ret;
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;
	*outSize = stream->Read(buf, bufSize);
	return 0;
}

SceInt32 MsgApiSessionImpl::OpenIndexIcon(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					  paf::common::SharedPtr<paf::File> *outFile,
					  SceInt32 *outFileType)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<IStream> stream;
	SceInt64 fileGroupId;
	SceInt64 fileMsgId;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGroupId, &fileMsgId);
	if (ret != 0)
		return ret;
	const char *partName;
	ret = getIndexIconPartName(groupId, msgKind, &partName);
	if (ret != 0)
		return ret;
	ret = m_core->m_db->OpenAttachment(fileGroupId, fileMsgId, partName, stream, outFileType);
	if (ret != 0)
		return ret;
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;
	*outFile = paf::common::SharedPtr<paf::File>(new StreamFile(stream));
	return 0;
}

SceInt32 MsgApiSessionImpl::OpenThumbnail(SceInt64 groupId, const char *msgId,
					  paf::common::SharedPtr<paf::File> *outFile,
					  SceInt32 *outFileType)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;

	SceInt64 fileGroupId;
	SceInt64 fileMsgId;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGroupId, &fileMsgId);
	if (ret != 0)
		return ret;
	IntrusivePtr<IStream> stream;
	ret = m_core->m_db->OpenThumbnail(fileGroupId, fileMsgId, stream, outFileType);
	if (ret != 0)
		return ret;
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;
	*outFile = paf::common::SharedPtr<paf::File>(new StreamFile(stream));
	return 0;
}

SceInt32 MsgApiSessionImpl::OpenAvatarIcon(SceInt64 groupId, const char *msgId,
					   paf::common::SharedPtr<paf::File> *outFile)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<IStream> stream;
	SceInt32 ret = m_core->m_db->OpenLocalExtBlob(GetRowId(groupId, msgId), stream,
						      "avatar_icon");
	if (ret != 0)
		return ret;
	if (!stream || stream->GetSize() == 0)
		return MSG_API_ERROR_NOT_FOUND;

	IntrusivePtr<MemoryStream> memory(new MemoryStream(0));
	ret = memory->CopyFromStream(stream);
	if (ret != 0)
		return (ret == -1) ? MSG_API_ERROR_OUT_OF_MEMORY : MSG_API_ERROR_FILE_IO;
	*outFile = paf::common::SharedPtr<paf::File>(new StreamFile(memory));
	return 0;
}

SceInt32 MsgApiSessionImpl::OpenAvatarPanel(SceInt64 groupId, const char *msgId,
					    paf::common::SharedPtr<paf::File> *outFile)
{
	if (!m_core)
		return MSG_API_ERROR_NOT_INITIALIZED;

	IntrusivePtr<IStream> stream;
	SceInt32 ret = m_core->m_db->OpenLocalExtBlob(GetRowId(groupId, msgId), stream,
						      "avatar_panel");
	if (ret != 0)
		return ret;
	if (!stream || stream->GetSize() == 0)
		return MSG_API_ERROR_NOT_FOUND;

	IntrusivePtr<MemoryStream> memory(new MemoryStream(0));
	ret = memory->CopyFromStream(stream);
	if (ret != 0)
		return (ret == -1) ? MSG_API_ERROR_OUT_OF_MEMORY : MSG_API_ERROR_FILE_IO;
	*outFile = paf::common::SharedPtr<paf::File>(new StreamFile(memory));
	return 0;
}

const char *MsgApiSessionImpl::GetWorkDir()
{
	if (!m_core)
		return "";
	return m_core->m_paths->GetWorkDir().c_str();
}

const char *MsgApiSessionImpl::GetServerWorkDir()
{
	if (!m_core)
		return "";
	return m_core->m_paths->GetServerWorkDir().c_str();
}

} /* namespace msg_api */
