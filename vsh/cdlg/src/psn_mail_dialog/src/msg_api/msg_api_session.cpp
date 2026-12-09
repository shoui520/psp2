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
	m_pos = 0;
	m_opened = true;
	m_size = m_stream ? static_cast<SceInt64>(m_stream->GetSize()) : 0;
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
	SceInt64 remain = m_size - m_pos;
	if (remain < 0)
		remain = 0;
	size_t toRead = nbyte;
	if (static_cast<SceUInt64>(remain) <= nbyte)
		toRead = static_cast<size_t>(remain);
	int32_t n = m_stream->Read(buf, toRead);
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

	int64_t target = 0;
	if (whence == 0)
		target = offset;
	else if (whence == 1)
		target = static_cast<int64_t>(m_pos) + offset;
	else if (whence == 2)
		target = m_size + offset;
	else
		return (int32_t)0x80AF5002u;

	if (target < 0)
		return (int32_t)0x80AF5001u;
	if (target > m_size)
		return (int32_t)0x80AF5002u;

	m_pos = static_cast<SceInt32>(target);
	m_stream->Seek(m_pos, 0);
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
	if (result != NULL)
		*result = static_cast<int64_t>(m_asyncResult);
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

static SceInt32 apiKindToDbKind(SceInt32 apiKind)
{
	switch (apiKind) {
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

static __attribute__((always_inline)) inline const char *attachmentPartName(SceInt64 groupId, SceInt32 msgKind, SceInt32 *outLocalType)
{
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;
	if (kindMask == GROUP_ID_SMAPS_MASK) {
		if (msgKind == 13)
			return "game-data-binary-0";
		if (msgKind == 14)
			return "image-data-0";
		return "systemMessage";
	}
	if (kindMask == GROUP_ID_LOCAL_MASK) {
		if (outLocalType != NULL) {
			if (msgKind == 21)
				*outLocalType = ATTACH_TYPE_BIN;
			else if (msgKind == 22)
				*outLocalType = ATTACH_TYPE_TXT;
			else
				*outLocalType = ATTACH_TYPE_UNKNOWN;
		}
		return NULL;
	}

	switch (apiKindToDbKind(msgKind)) {
	case 3:    return "image-data-0";
	case 4:    return "invitationData";
	case 7:    return "gameData";
	case 8:    return "store-url-0";
	case 1011: return "voice-data-0";
	case 1012: return "calendar-data-0";
	default:   return NULL;
	}
}

static __attribute__((always_inline)) inline const char *indexIconPartName(SceInt64 groupId, SceInt32 msgKind)
{
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;
	if (kindMask == GROUP_ID_SMAPS_MASK)
		return "index-icon-0";

	switch (apiKindToDbKind(msgKind)) {
	case 3:
	case 8:
	case 1011:
		return "index-icon-0";
	case 4:
	case 7:
		return "indexIcon";
	default:
		return NULL;
	}
}

class MsgApiSessionImpl : public MsgApiSession {
public:
	MsgApiSessionImpl() : m_core() {}
	virtual ~MsgApiSessionImpl();

	virtual SceInt32 Init(MsgApiCallback cb, SceInt32 budget, void *userData, SceUInt32 flags);
	virtual SceInt32 Term();
	virtual SceInt32 CancelReceiveTask(SceInt32 taskId, SceInt32 reason);
	virtual SceInt32 HasThumbnail(SceInt64 groupId, const char *msgId);
	virtual SceInt32 CancelSendTask(SceInt32 taskId, SceInt32 reason);
	virtual bool IsConnected();
	virtual SceInt32 GetMessageById(SceInt64 groupId, const char *msgId,
					MsgApiMessageInfo *outInfo);
	virtual SceInt32 GetMessageCount(SceInt64 groupId, SceInt32 filterFlags,
					 SceUInt32 stateMask, const char *npCommId,
					 SceInt32 *outTotal, SceInt32 *outUnseen);
	virtual SceInt32 OpenAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					SceInt32 *outAttachType,
					paf::common::SharedPtr<paf::File> *outFile);
	virtual SceInt32 ReadAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					void *buf, SceSize bufSize, SceSize *outSize);
	virtual SceInt32 OpenIndexIcon(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
				       paf::common::SharedPtr<paf::File> *outFile);
	virtual SceInt32 OpenThumbnail(SceInt64 groupId, const char *msgId,
				       paf::common::SharedPtr<paf::File> *outFile);
	virtual SceInt32 OpenAvatarIcon(SceInt64 groupId, const char *msgId,
					paf::common::SharedPtr<paf::File> *outFile);
	virtual SceInt32 OpenAvatarPanel(SceInt64 groupId, const char *msgId,
					 paf::common::SharedPtr<paf::File> *outFile);
	virtual SceInt32 OpenDb();
	virtual SceInt32 CloseDb();
	virtual SceInt32 SyncAll(SceInt64 groupId);
	virtual SceInt32 SyncWithFlags(SceUInt32 flags, SceInt64 groupId);
	virtual SceInt32 CreateGroup(SceInt64 groupId, const SceNpOnlineId *members,
				     SceUInt32 memberCount);
	virtual SceInt32 LeaveGroup(SceInt64 groupId);
	virtual SceInt32 UpdateGroupName(SceInt64 groupId, const wchar_t *name);
	virtual SceInt32 UploadGroupImage(SceInt64 groupId, SceUInt64 imageId,
					  const void *data, SceSize size);
	virtual SceInt32 SetMessageFlags(SceInt64 groupId, const char *msgId,
					 SceUInt32 flagMask);
	virtual SceInt32 DeleteMessage(SceInt64 groupId, const char *msgId);
	virtual SceInt32 DownloadAttachment(SceInt64 groupId, const char *msgId,
					    SceUInt32 flags);
	virtual SceInt32 RetrySend(SceInt64 groupId, const char *msgId);
	virtual SceInt32 SendMessage(const MsgApiSendParam *param, SceInt64 *outFakeUid);
	virtual SceInt32 SearchGroups(SceInt32 limit, SceUInt64 filterFlags);
	virtual SceInt32 SearchMessages(SceInt64 groupId, SceInt32 offset, SceInt32 limit,
					SceInt32 filterFlags, SceUInt32 stateMask,
					const char *npCommId);

private:
	SceInt32 ResolveRowId(SceInt64 groupId, const char *msgIdStr, SceInt64 *outRowId);
	SceInt32 ResolveAttachmentKey(SceInt64 groupId, const char *msgIdStr,
				      SceInt64 *outGroupId, SceInt64 *outMsgId);
	__attribute__((always_inline)) inline void EnqueueCancelNotify(const IntrusivePtr<MsgApiTask> &cancelledTask);
	__attribute__((always_inline)) inline SceInt32 WrapStreamAsFile(const IntrusivePtr<IStream> &stream,
				  paf::common::SharedPtr<paf::File> *outFile);

	IntrusivePtr<MsgApiCore> m_core;
};

MsgApiSession *MsgApiSession::Create()
{
	return new MsgApiSessionImpl();
}

void MsgApiSession::Destroy(MsgApiSession *session)
{
	delete session;
}

SceInt32 MsgApiSessionImpl::Init(MsgApiCallback cb, SceInt32 budget, void *userData,
				 SceUInt32 flags)
{
	if (m_core)
		return (SceInt32)0x8068620Au;

	IntrusivePtr<MsgApiCore> core(new MsgApiCore(cb, userData));
	if (!core)
		return (SceInt32)0x8068620Fu;

	SceInt32 ret = core->Init(flags);
	if (ret != 0)
		return ret;

	ret = core->ConnectIpmi(budget);
	if (ret != 0)
		return ret;

	m_core = core;
	return 0;
}

SceInt32 MsgApiSessionImpl::Term()
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	SceInt32 ret = m_core->Term();
	m_core.Reset(NULL);
	return ret;
}

#ifdef PSM_PROXY_BUILD
extern "C" unsigned long long sce_paf_strtoull(const char *nptr, char **endptr, int base);
#endif

static SceInt64 ParseDecimalInt64(const char *s)
{
#ifdef PSM_PROXY_BUILD
	return static_cast<SceInt64>(sce_paf_strtoull(s, NULL, 10));
#else
	return sce_paf_strtoll(s, NULL, 10);
#endif
}

SceInt32 MsgApiSessionImpl::ResolveRowId(SceInt64 groupId, const char *msgIdStr,
					 SceInt64 *outRowId)
{
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;
	if (kindMask == GROUP_ID_INVITE_MASK)
		return m_core->m_db->FindInviteRowId(msgIdStr, outRowId);
	if (kindMask == GROUP_ID_SENT_MASK)
		return m_core->m_db->FindRowIdBySentMsgId(msgIdStr, outRowId);
	*outRowId = ParseDecimalInt64(msgIdStr);
	return 0;
}

SceInt32 MsgApiSessionImpl::ResolveAttachmentKey(SceInt64 groupId, const char *msgIdStr,
						 SceInt64 *outGroupId, SceInt64 *outMsgId)
{
	SceInt64 kindMask = groupId & GROUP_ID_KIND_MASK;
	switch (kindMask) {
	case GROUP_ID_OFFER_MASK:
	case GROUP_ID_LOCAL_MASK:
		*outGroupId = groupId;
		*outMsgId = ParseDecimalInt64(msgIdStr);
		return 0;
	case GROUP_ID_INVITE_MASK:
		*outGroupId = groupId;
		return m_core->m_db->FindInviteRowId(msgIdStr, outMsgId);
	case GROUP_ID_SENT_MASK:
		return m_core->m_db->FindGroupAndFakeUidBySentMsgId(msgIdStr, outGroupId, outMsgId);
	case GROUP_ID_SMAPS_MASK:
		*outGroupId = GROUP_ID_SMAPS_MASK | 1LL;
		*outMsgId = ParseDecimalInt64(msgIdStr);
		return 0;
	default:
		*outGroupId = groupId;
		return m_core->m_db->FindFakeUidByGroupAndUid(
			groupId, ParseDecimalInt64(msgIdStr), outMsgId);
	}
}

#pragma control autoinlinesize=0
MsgApiSessionImpl::~MsgApiSessionImpl()
{
	Term();
}
#pragma control autoinlinesize=20

inline void MsgApiSessionImpl::EnqueueCancelNotify(const IntrusivePtr<MsgApiTask> &cancelledTask)
{
	if (!cancelledTask || !m_core)
		return;
	IntrusivePtr<MasterWorker> worker = m_core->m_masterWorker;
	if (!worker)
		return;

	SceInt32 notifyId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> notifyTask(new MsgApiTask(TASK_MASTER_CANCEL_NOTIFY, notifyId, 8, 0));
	if (!notifyTask)
		return;
	if (notifyTask->m_auxBuf == NULL)
		return;
	SceInt32 *aux = static_cast<SceInt32 *>(notifyTask->m_auxBuf);
	aux[0] = cancelledTask->m_type;
	aux[1] = cancelledTask->m_id;
	worker->Enqueue(IntrusivePtr<MsgApiTask>(notifyTask));
}

inline SceInt32 MsgApiSessionImpl::WrapStreamAsFile(const IntrusivePtr<IStream> &stream,
					     paf::common::SharedPtr<paf::File> *outFile)
{
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;
	StreamFile *file = new StreamFile(stream);
	if (file == NULL)
		return (SceInt32)0x8068620Fu;
	if (file->Open(NULL) != 0) {
		delete file;
		return MSG_API_ERROR_NOT_FOUND;
	}
	*outFile = paf::common::SharedPtr<paf::File>(file);
	return 0;
}

SceInt32 MsgApiSessionImpl::CancelReceiveTask(SceInt32 taskId, SceInt32 reason)
{
	if (taskId <= 0 || (reason & 0x10000) != 0)
		return (SceInt32)0x8068620Cu;
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return (SceInt32)0x8068620Bu;

	IntrusivePtr<MsgApiTask> removed;
	SceInt32 ret = worker->CancelTask(taskId, reason, 0, &removed);
	if (removed) {
		IntrusivePtr<MasterWorker> master = m_core->m_masterWorker;
		if (master) {
			SceInt32 notifyId = m_core->m_uid->AllocId();
			IntrusivePtr<MsgApiTask> notifyTask(
				new MsgApiTask(TASK_MASTER_CANCEL_NOTIFY, notifyId, 8, 0));
			if (notifyTask && notifyTask->m_auxBuf != NULL) {
				SceInt32 *aux = static_cast<SceInt32 *>(notifyTask->m_auxBuf);
				aux[0] = removed->m_type;
				aux[1] = removed->m_id;
				master->Enqueue(IntrusivePtr<MsgApiTask>(notifyTask));
			}
		}
	}
	return ret;
}

SceInt32 MsgApiSessionImpl::HasThumbnail(SceInt64 groupId, const char *msgId)
{
	if (groupId == 0 || msgId == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core)
		return (SceInt32)0x8068620Bu;

	SceInt64 fileGid = 0;
	SceInt64 fileMid = 0;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGid, &fileMid);
	if (ret != 0)
		return ret;
	return m_core->m_db->HasThumbnail(fileGid, fileMid) ? 1 : 0;
}

SceInt32 MsgApiSessionImpl::CancelSendTask(SceInt32 taskId, SceInt32 reason)
{
	if (taskId <= 0 || (reason & 0x10000) != 0)
		return (SceInt32)0x8068620Cu;
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	IntrusivePtr<SendWorker> worker = m_core->m_sendWorker;
	if (!worker)
		return (SceInt32)0x8068620Bu;

	IntrusivePtr<MsgApiTask> removed;
	SceInt32 ret = worker->CancelTask(taskId, reason, 0, &removed);
	if (removed) {
		IntrusivePtr<MasterWorker> master = m_core->m_masterWorker;
		if (master) {
			SceInt32 notifyId = m_core->m_uid->AllocId();
			IntrusivePtr<MsgApiTask> notifyTask(
				new MsgApiTask(TASK_MASTER_CANCEL_NOTIFY, notifyId, 8, 0));
			if (notifyTask && notifyTask->m_auxBuf != NULL) {
				SceInt32 *aux = static_cast<SceInt32 *>(notifyTask->m_auxBuf);
				aux[0] = removed->m_type;
				aux[1] = removed->m_id;
				master->Enqueue(IntrusivePtr<MsgApiTask>(notifyTask));
			}
		}
	}
	return ret;
}

bool MsgApiSessionImpl::IsConnected()
{
	if (!m_core || m_core->m_ipmi == NULL)
		return false;
	return m_core->m_ipmi->InvokeSync(20, NULL, 0, NULL, 0) == 0;
}

SceInt32 MsgApiSessionImpl::GetMessageById(SceInt64 groupId, const char *msgId,
					   MsgApiMessageInfo *outInfo)
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	SceInt64 rowId = 0;
	ResolveRowId(groupId, msgId, &rowId);
	return m_core->m_db->GetMessageById(groupId, rowId, outInfo);
}

SceInt32 MsgApiSessionImpl::GetMessageCount(SceInt64 groupId, SceInt32 filterFlags,
					    SceUInt32 stateMask, const char *npCommId,
					    SceInt32 *outTotal, SceInt32 *outUnseen)
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	return m_core->m_db->GetMessageCount(groupId, filterFlags, stateMask, npCommId,
					     outTotal, outUnseen);
}

SceInt32 MsgApiSessionImpl::OpenAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					   SceInt32 *outAttachType,
					   paf::common::SharedPtr<paf::File> *outFile)
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	if (groupId == 0 || msgId == NULL || outFile == NULL)
		return (SceInt32)0x8068620Cu;

	SceInt64 fileGid = 0;
	SceInt64 fileMid = 0;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGid, &fileMid);
	if (ret != 0)
		return ret;

	const char *part = attachmentPartName(groupId, msgKind, outAttachType);
	if (part == NULL && (groupId & GROUP_ID_KIND_MASK) != GROUP_ID_LOCAL_MASK)
		return MSG_API_ERROR_NOT_FOUND;

	IntrusivePtr<IStream> stream;
	ret = m_core->m_db->OpenAttachment(fileGid, fileMid, part, stream, outAttachType);
	if (ret != 0)
		return ret;
	return WrapStreamAsFile(stream, outFile);
}

SceInt32 MsgApiSessionImpl::ReadAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					   void *buf, SceSize bufSize, SceSize *outSize)
{
	if (outSize == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core)
		return (SceInt32)0x8068620Bu;

	SceInt64 fileGid = 0;
	SceInt64 fileMid = 0;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGid, &fileMid);
	if (ret != 0)
		return ret;

	const char *part = attachmentPartName(groupId, msgKind, NULL);
	if (part == NULL && (groupId & GROUP_ID_KIND_MASK) != GROUP_ID_LOCAL_MASK)
		return MSG_API_ERROR_NOT_FOUND;

	IntrusivePtr<IStream> stream;
	ret = m_core->m_db->OpenAttachment(fileGid, fileMid, part, stream, NULL);
	if (ret != 0)
		return ret;
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;

	SceInt32 nread = stream->Read(buf, bufSize);
	*outSize = static_cast<SceSize>(nread);
	return 0;
}

SceInt32 MsgApiSessionImpl::OpenIndexIcon(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					  paf::common::SharedPtr<paf::File> *outFile)
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	if (groupId == 0 || msgId == NULL || outFile == NULL)
		return (SceInt32)0x8068620Cu;

	SceInt64 fileGid = 0;
	SceInt64 fileMid = 0;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGid, &fileMid);
	if (ret != 0)
		return ret;

	const char *part = indexIconPartName(groupId, msgKind);
	if (part == NULL)
		return MSG_API_ERROR_NOT_FOUND;

	IntrusivePtr<IStream> stream;
	ret = m_core->m_db->OpenAttachment(fileGid, fileMid, part, stream, NULL);
	if (ret != 0)
		return ret;
	return WrapStreamAsFile(stream, outFile);
}

SceInt32 MsgApiSessionImpl::OpenThumbnail(SceInt64 groupId, const char *msgId,
					  paf::common::SharedPtr<paf::File> *outFile)
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	if (groupId == 0 || msgId == NULL || outFile == NULL)
		return (SceInt32)0x8068620Cu;

	SceInt64 fileGid = 0;
	SceInt64 fileMid = 0;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &fileGid, &fileMid);
	if (ret != 0)
		return ret;

	IntrusivePtr<IStream> stream;
	ret = m_core->m_db->OpenThumbnail(fileGid, fileMid, stream);
	if (ret != 0)
		return ret;
	return WrapStreamAsFile(stream, outFile);
}

SceInt32 MsgApiSessionImpl::OpenAvatarIcon(SceInt64 groupId, const char *msgId,
					   paf::common::SharedPtr<paf::File> *outFile)
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	SceInt64 rowId = 0;
	ResolveRowId(groupId, msgId, &rowId);
	IntrusivePtr<IStream> stream;
	SceInt32 ret = m_core->m_db->OpenAttachment(groupId, rowId, "avatar_icon", stream, NULL);
	if (ret != 0)
		return ret;
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;
	IntrusivePtr<MemoryStream> memStream(new MemoryStream(0));
	if (!memStream)
		return (SceInt32)0x8068620Fu;
	if (memStream->CopyFromStream(stream.Get()) != 0)
		return MSG_API_ERROR_IO;
	IntrusivePtr<IStream> baseStream(memStream.Get());
	return WrapStreamAsFile(baseStream, outFile);
}

SceInt32 MsgApiSessionImpl::OpenAvatarPanel(SceInt64 groupId, const char *msgId,
					    paf::common::SharedPtr<paf::File> *outFile)
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	SceInt64 rowId = 0;
	ResolveRowId(groupId, msgId, &rowId);
	IntrusivePtr<IStream> stream;
	SceInt32 ret = m_core->m_db->OpenAttachment(groupId, rowId, "avatar_panel", stream, NULL);
	if (ret != 0)
		return ret;
	if (!stream)
		return MSG_API_ERROR_NOT_FOUND;
	IntrusivePtr<MemoryStream> memStream(new MemoryStream(0));
	if (!memStream)
		return (SceInt32)0x8068620Fu;
	if (memStream->CopyFromStream(stream.Get()) != 0)
		return MSG_API_ERROR_IO;
	IntrusivePtr<IStream> baseStream(memStream.Get());
	return WrapStreamAsFile(baseStream, outFile);
}

SceInt32 MsgApiSessionImpl::OpenDb()
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	return m_core->m_db->Open(m_core.Get());
}

SceInt32 MsgApiSessionImpl::CloseDb()
{
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	m_core->m_db->Close();
	return 0;
}

SceInt32 MsgApiSessionImpl::SyncAll(SceInt64 groupId)
{
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_SYNC_ALL, taskId, 0, 24));
	if (!task || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct SyncReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		SceUInt32 flags;
		SceUInt32 trailingPadding;
	};
	SyncReq *req = static_cast<SyncReq *>(task->m_reqBuf);
	req->groupId = groupId;
	req->flags = 31;
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::SyncWithFlags(SceUInt32 flags, SceInt64 groupId)
{
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_SYNC_ALL, taskId, 0, 24));
	if (!task || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct SyncReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		SceUInt32 flags;
		SceUInt32 trailingPadding;
	};
	SyncReq *req = static_cast<SyncReq *>(task->m_reqBuf);
	req->groupId = groupId;
	req->flags = flags;
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::CreateGroup(SceInt64 groupId, const SceNpOnlineId *members,
					SceUInt32 memberCount)
{
	if (groupId == 0 || members == NULL || memberCount == 0 || memberCount > 99)
		return (SceInt32)0x8068620Cu;
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_SYNC_GROUP, taskId, 0, 1704));
	if (!task || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct CreateGroupReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		char members[99][17];
		SceUInt8 count;
	};
	CreateGroupReq *req = static_cast<CreateGroupReq *>(task->m_reqBuf);
	req->groupId = groupId;
	for (SceUInt32 i = 0; i < memberCount; ++i) {
		sce_paf_strncpy(req->members[i],
				reinterpret_cast<const char *>(members[i].data), 16);
		req->count++;
	}
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::LeaveGroup(SceInt64 groupId)
{
	if (groupId == 0)
		return (SceInt32)0x8068620Cu;
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_GET_ATTACHMENT, taskId, 0, 16));
	if (!task || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct LeaveGroupReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
	};
	LeaveGroupReq *req = static_cast<LeaveGroupReq *>(task->m_reqBuf);
	req->groupId = groupId;
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::UpdateGroupName(SceInt64 groupId, const wchar_t *name)
{
	if (groupId == 0 || name == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_GET_THUMBNAIL, taskId, 0, 280));
	if (!task || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct UpdateNameReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		wchar_t name[129];
	};
	UpdateNameReq *req = static_cast<UpdateNameReq *>(task->m_reqBuf);
	req->groupId = groupId;
	sce_paf_wcsncpy(req->name, name, 128);
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::DownloadAttachment(SceInt64 groupId, const char *msgId,
					       SceUInt32 flags)
{
	if (groupId == 0 || msgId == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_DELETE_MESSAGE, taskId, 8, 24));
	if (!task || task->m_auxBuf == NULL || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	*static_cast<SceUInt32 *>(task->m_auxBuf) = flags;
	struct DownloadReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		SceInt64 rowId;
	};
	DownloadReq *req = static_cast<DownloadReq *>(task->m_reqBuf);
	req->groupId = groupId;
	ResolveRowId(groupId, msgId, &req->rowId);
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::SetMessageFlags(SceInt64 groupId, const char *msgId,
					    SceUInt32 flagMask)
{
	if (groupId == 0 || msgId == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_DELETE_GROUP, taskId, 0, 32));
	if (!task || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct SetFlagsReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		SceInt64 rowId;
		SceUInt32 flagMask;
		SceUInt32 trailingPadding;
	};
	SetFlagsReq *req = static_cast<SetFlagsReq *>(task->m_reqBuf);
	req->groupId = groupId;
	ResolveRowId(groupId, msgId, &req->rowId);
	req->flagMask = flagMask;
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::DeleteMessage(SceInt64 groupId, const char *msgId)
{
	if (groupId == 0 || msgId == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core || !m_core->m_recvWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_UPDATE_GROUP, taskId, 0, 1624));
	if (!task || task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct DeleteMsgReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		SceInt64 rowIds[200];
		SceUInt8 count;
	};
	DeleteMsgReq *req = static_cast<DeleteMsgReq *>(task->m_reqBuf);
	req->groupId = groupId;
	ResolveRowId(groupId, msgId, &req->rowIds[0]);
	req->count = 1;
	m_core->m_recvWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::UploadGroupImage(SceInt64 groupId, SceUInt64 imageId,
					     const void *data, SceSize size)
{
	if (groupId == 0 || data == NULL || size == 0)
		return (SceInt32)0x8068620Cu;
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	IntrusivePtr<ReceiveWorker> worker = m_core->m_recvWorker;
	if (!worker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_RECV_MARK_USED, taskId, 8, 280));
	if (!task)
		return (SceInt32)0x8068620Fu;
	if (task->m_auxBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct UploadAux {
		const void *data;
		SceSize size;
	};
	struct UploadReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		SceUInt64 imageId;
		char serverPath[256];
	};
	UploadAux *aux = static_cast<UploadAux *>(task->m_auxBuf);
	aux->data = data;
	aux->size = size;
	if (task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;
	UploadReq *req = static_cast<UploadReq *>(task->m_reqBuf);
	req->groupId = groupId;
	req->imageId = imageId;
	worker->Enqueue(IntrusivePtr<MsgApiTask>(task));
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::RetrySend(SceInt64 groupId, const char *msgId)
{
	if (groupId == 0 || msgId == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	IntrusivePtr<SendWorker> worker = m_core->m_sendWorker;
	if (!worker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_SEND_INVITE, taskId, 0, 24));
	if (!task)
		return (SceInt32)0x8068620Fu;
	if (task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct RetryReq {
		SceInt32 taskId;
		SceInt32 padding;
		SceInt64 groupId;
		SceInt64 rowId;
	};
	RetryReq *req = static_cast<RetryReq *>(task->m_reqBuf);
	SceInt64 resolvedGid = 0;
	SceInt64 resolvedMid = 0;
	SceInt32 ret = ResolveAttachmentKey(groupId, msgId, &resolvedGid, &resolvedMid);
	if (ret != 0)
		return ret;
	req->groupId = resolvedGid;
	req->rowId = resolvedMid;
	worker->Enqueue(IntrusivePtr<MsgApiTask>(task));
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::SendMessage(const MsgApiSendParam *param, SceInt64 *outFakeUid)
{
	if (param == NULL)
		return (SceInt32)0x8068620Cu;
	if (!m_core)
		return (SceInt32)0x8068620Bu;
	IntrusivePtr<SendWorker> worker = m_core->m_sendWorker;
	if (!worker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_SEND_MESSAGE, taskId,
						     sizeof(MsgApiSendAuxData),
						     sizeof(MsgApiSendIpmiReq)));
	if (!task)
		return (SceInt32)0x8068620Fu;
	if (task->m_auxBuf == NULL)
		return (SceInt32)0x8068620Fu;
	if (task->m_reqBuf == NULL)
		return (SceInt32)0x8068620Fu;

	MsgApiSendIpmiReq *req = static_cast<MsgApiSendIpmiReq *>(task->m_reqBuf);
	MsgApiSendAuxData *aux = static_cast<MsgApiSendAuxData *>(task->m_auxBuf);
	*aux = param->aux;

	req->sendMode = param->sendMode;
	req->recipientCount = param->recipientCount;
	req->groupId = param->groupId;
	req->messageKind = static_cast<SceUInt32>(apiKindToDbKind(static_cast<SceInt32>(param->messageKind)));

	if (param->recipients != NULL) {
		SceUInt64 count = param->recipientCount;
		if (count > 16)
			count = 16;
		for (SceUInt64 i = 0; i < count; ++i) {
			sce_paf_strncpy(req->recipients[i],
					reinterpret_cast<const char *>(param->recipients[i].handle.data),
					16);
		}
	}
	if (param->groupName != NULL)
		sce_paf_wcsncpy(req->groupName, param->groupName, 128);
	if (param->body != NULL)
		sce_paf_wcsncpy(req->body, param->body, 512);

	SceInt64 fakeUid = static_cast<SceInt64>(GetCurrentTick());
	m_core->m_db->GenerateUniqueFakeUid(&fakeUid);
	req->fakeMessageUid = static_cast<SceUInt64>(fakeUid);
	if (outFakeUid != NULL)
		*outFakeUid = fakeUid;

	worker->Enqueue(IntrusivePtr<MsgApiTask>(task));
	return task->m_id;
}

SceInt32 MsgApiSessionImpl::SearchGroups(SceInt32 limit, SceUInt64 filterFlags)
{
	if (!m_core || !m_core->m_searchWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_SEARCH_GROUPS, taskId, 16, 0));
	if (!task || task->m_auxBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct SearchGroupsAux {
		SceInt32 limit;
		SceInt32 padding;
		SceUInt64 filterFlags;
	};
	SearchGroupsAux *aux = static_cast<SearchGroupsAux *>(task->m_auxBuf);
	aux->limit = limit;
	aux->filterFlags = filterFlags;
	m_core->m_searchWorker->Enqueue(task);
	return taskId;
}

SceInt32 MsgApiSessionImpl::SearchMessages(SceInt64 groupId, SceInt32 offset, SceInt32 limit,
					   SceInt32 filterFlags, SceUInt32 stateMask,
					   const char *npCommId)
{
	if (!m_core || !m_core->m_searchWorker)
		return (SceInt32)0x8068620Bu;

	SceInt32 taskId = m_core->m_uid->AllocId();
	IntrusivePtr<MsgApiTask> task(new MsgApiTask(TASK_SEARCH_MESSAGES, taskId, 40, 0));
	if (!task || task->m_auxBuf == NULL)
		return (SceInt32)0x8068620Fu;

	struct SearchMsgsAux {
		SceInt64 groupId;
		SceInt32 offset;
		SceInt32 limit;
		SceInt32 filterFlags;
		SceUInt32 stateMask;
		char npCommId[16];
	};
	SearchMsgsAux *aux = static_cast<SearchMsgsAux *>(task->m_auxBuf);
	aux->groupId = groupId;
	aux->offset = offset;
	aux->limit = limit;
	aux->filterFlags = filterFlags;
	aux->stateMask = stateMask;
	if (npCommId != NULL)
		sce_paf_strncpy(aux->npCommId, npCommId, 13);

	m_core->m_searchWorker->Enqueue(task);
	return taskId;
}

} /* namespace msg_api */
