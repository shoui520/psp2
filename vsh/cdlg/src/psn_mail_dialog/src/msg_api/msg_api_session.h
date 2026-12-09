/*
 * High-level msg_api session interface (MsgApiSession / MsgApiSessionImpl)
 * and paf::File adapter (StreamFile) used by SceNpMessage and
 * SceNpMessageDialogImpl.
 */
#ifndef MSG_API_SESSION_H
#define MSG_API_SESSION_H

#include <stddef.h>
#include <scetypes.h>
#include <file/file.h>
#include <common/shared_ptr.h>
#include "msg_api_types.h"
#include "msg_api_workers.h"

namespace msg_api {

class MsgApiCore;

/* Virtual group ID accessors */
SceInt64 GetOfferGroupId();
SceInt64 GetInviteGroupId();
SceInt64 GetSentGroupId();

/* paf::File adapter wrapping an IntrusivePtr<IStream> (32 bytes) */
class StreamFile : public paf::File {
public:
	inline __attribute__((always_inline)) explicit StreamFile(const IntrusivePtr<IStream> &stream)
		: m_asyncBusy(false)
		, m_opened(false)
		, m_size(0)
		, m_pos(0)
		, m_asyncResult(0)
		, m_stream(stream)
	{
	}
	virtual ~StreamFile() {}

	virtual int32_t GetFileType() const;
	virtual int32_t GetCapability() const;
	virtual int64_t GetFileSize() const;
	virtual int32_t Open(const OpenArg *param);
	virtual int32_t OpenAsync(const OpenArg *param);
	virtual int32_t Close();
	virtual int32_t CloseAsync();
	virtual bool IsOpened() const;
	virtual bool IsEof();
	virtual int32_t Abort();
	virtual int32_t Read(void *buf, size_t nbyte);
	virtual int32_t ReadAsync(void *buf, size_t nbyte);
	virtual int32_t Write(const void *buf, size_t nbyte);
	virtual int32_t WriteAsync(const void *buf, size_t nbyte);
	virtual int64_t Seek(int64_t offset, int32_t whence);
	virtual int32_t SeekAsync(int64_t offset, int32_t whence);
	virtual int32_t Flush();
	virtual int32_t FlushAsync();
	virtual int32_t WaitAsync(int64_t *result);
	virtual int32_t PollAsync(int64_t *result);

private:
	bool m_asyncBusy;                /* +0x04 */
	bool m_opened;                   /* +0x05 */
	SceInt64 m_size;                 /* +0x08 */
	SceInt32 m_pos;                  /* +0x10 */
	SceInt32 m_asyncResult;          /* +0x14 */
	IntrusivePtr<IStream> m_stream;  /* +0x18 */
};

/* Parameter structure passed to MsgApiSession::SendMessage */
struct MsgApiSendParam {
	SceInt32 sendMode;               /* +0x000: 1=existing group, 2=new group, 3=invite/offer */
	SceInt32 padding;                /* +0x004 */
	SceUInt64 recipientCount;        /* +0x008 */
	SceInt64 groupId;                /* +0x010 */
	const SceNpId *recipients;       /* +0x018 */
	const wchar_t *groupName;        /* +0x01C */
	const wchar_t *body;             /* +0x020 */
	SceUInt32 messageKind;           /* +0x024 */
	MsgApiSendAuxData aux;           /* +0x028 */
};

/* Abstract session interface (matches Sony's 32-slot vtable @ 0x8106f754) */
class MsgApiSession {
public:
	static MsgApiSession *Create();
	static void Destroy(MsgApiSession *session);

	virtual ~MsgApiSession() {}

	virtual SceInt32 Init(MsgApiCallback cb, SceInt32 budget, void *userData, SceUInt32 flags) = 0;
	virtual SceInt32 Term() = 0;
	virtual SceInt32 CancelReceiveTask(SceInt32 taskId, SceInt32 reason) = 0;
	virtual SceInt32 CancelReceiveTaskDefault(SceInt32 taskId, SceInt32 reason)
	{
		return CancelReceiveTask(taskId, reason);
	}
	virtual SceInt32 HasThumbnail(SceInt64 groupId, const char *msgId) = 0;
	virtual SceInt32 CancelSendTask(SceInt32 taskId, SceInt32 reason) = 0;
	virtual bool IsConnected() = 0;
	virtual SceInt32 GetMessageById(SceInt64 groupId, const char *msgId,
					MsgApiMessageInfo *outInfo) = 0;
	virtual SceInt32 GetMessageCount(SceInt64 groupId, SceInt32 filterFlags,
					 SceUInt32 stateMask, const char *npCommId,
					 SceInt32 *outTotal, SceInt32 *outUnseen) = 0;
	virtual SceInt32 OpenAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					SceInt32 *outAttachType,
					paf::common::SharedPtr<paf::File> *outFile) = 0;
	virtual SceInt32 ReadAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					void *buf, SceSize bufSize, SceSize *outSize) = 0;
	virtual SceInt32 OpenIndexIcon(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
				       paf::common::SharedPtr<paf::File> *outFile) = 0;
	virtual SceInt32 OpenThumbnail(SceInt64 groupId, const char *msgId,
				       paf::common::SharedPtr<paf::File> *outFile) = 0;
	virtual SceInt32 OpenAvatarIcon(SceInt64 groupId, const char *msgId,
					paf::common::SharedPtr<paf::File> *outFile) = 0;
	virtual SceInt32 OpenAvatarPanel(SceInt64 groupId, const char *msgId,
					 paf::common::SharedPtr<paf::File> *outFile) = 0;
	virtual SceInt32 OpenDb() = 0;
	virtual SceInt32 CloseDb() = 0;
	virtual SceInt32 SyncAll(SceInt64 groupId) = 0;
	virtual SceInt32 SyncWithFlags(SceUInt32 flags, SceInt64 groupId) = 0;
	virtual SceInt32 CreateGroup(SceInt64 groupId, const SceNpOnlineId *members,
				     SceUInt32 memberCount) = 0;
	virtual SceInt32 LeaveGroup(SceInt64 groupId) = 0;
	virtual SceInt32 UpdateGroupName(SceInt64 groupId, const wchar_t *name) = 0;
	virtual SceInt32 UploadGroupImage(SceInt64 groupId, SceUInt64 imageId,
					  const void *data, SceSize size) = 0;
	virtual SceInt32 SetMessageFlags(SceInt64 groupId, const char *msgId,
					 SceUInt32 flagMask) = 0;
	virtual SceInt32 DeleteMessage(SceInt64 groupId, const char *msgId) = 0;
	virtual SceInt32 DownloadAttachment(SceInt64 groupId, const char *msgId,
					    SceUInt32 flags) = 0;
	virtual SceInt32 RetrySend(SceInt64 groupId, const char *msgId) = 0;
	virtual SceInt32 SendMessage(const MsgApiSendParam *param, SceInt64 *outFakeUid) = 0;
	virtual SceInt32 SearchGroups(SceInt32 limit, SceUInt64 filterFlags) = 0;
	virtual SceInt32 SearchMessages(SceInt64 groupId, SceInt32 offset, SceInt32 limit,
					SceInt32 filterFlags, SceUInt32 stateMask,
					const char *npCommId) = 0;
};

} /* namespace msg_api */

#endif
