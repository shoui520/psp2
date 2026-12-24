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
	explicit StreamFile(IntrusivePtr<IStream> stream)
		: m_opened(false)
		, m_size(0)
		, m_pos(0)
		, m_stream(stream)
	{
		m_size = m_stream->GetSize();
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
	SceUInt32 m_asyncResult;         /* +0x14 */
	IntrusivePtr<IStream> m_stream;  /* +0x18 */
};

/* Parameter structure passed to MsgApiSession::SendMessage (0xBC0) */
struct MsgApiSendParam {
	SceInt32 sendMode;               /* +0x000: 1=existing group, 2=new group, 3=NP IDs */
	union {
		SceUInt64 groupId;       /* +0x008: mode 1 */
		SceUInt32 recipientCount;/* +0x008: modes 2 and 3 */
	} target;
	union {
		char onlineIds[99][17];  /* +0x010: mode 2 */
		SceNpId npIds[16];       /* +0x010: mode 3 */
	} recipients;
	wchar_t groupName[129];          /* +0x6A4 */
	SceUInt32 messageKind;           /* +0x7A8 */
	wchar_t body[513];               /* +0x7AC */
	const MsgApiSendSource *attachment; /* +0xBB0 */
	const MsgApiSendSource *indexIcon;  /* +0xBB4 */
	const MsgApiSendExtra *extra;    /* +0xBB8 */
};

typedef char msg_api_check_send_param_size[(sizeof(MsgApiSendParam) == 0xBC0) ? 1 : -1];

/* Abstract session interface (32-slot vtable) */
class MsgApiSession {
public:
	static SceInt32 Create(MsgApiSession **outSession);
	static SceInt32 Destroy(MsgApiSession **session);

	virtual ~MsgApiSession() {}

	virtual SceInt32 Init(MsgApiCallback cb, SceInt32 budget, void *userData) = 0;
	virtual void Term() = 0;
	virtual SceInt32 CancelReceiveTask(SceInt32 taskId, SceUInt64 flags) = 0;
	virtual SceInt32 CancelTask(SceInt32 taskId, SceUInt64 flags)
	{
		return CancelReceiveTask(taskId, flags);
	}
	virtual SceInt32 HasThumbnail(SceInt64 groupId, const char *msgId) = 0;
	virtual SceInt32 CancelSendTask(SceInt32 taskId, SceUInt64 flags) = 0;
	virtual bool IsConnected() = 0;
	virtual SceInt32 GetMessageById(SceInt64 groupId, const char *msgId,
					MsgApiMessageInfo *outInfo) = 0;
	virtual SceInt32 GetMessageCount(SceInt64 groupId, SceUInt64 filterFlags,
					 const char *npCommId, SceInt32 *outTotal,
					 SceInt32 *outUnseen) = 0;
	virtual SceInt32 OpenAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					paf::common::SharedPtr<paf::File> *outFile,
					SceInt32 *outFileType) = 0;
	virtual SceInt32 ReadAttachment(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
					void *buf, SceSize bufSize, SceSize *outSize) = 0;
	virtual SceInt32 OpenIndexIcon(SceInt64 groupId, const char *msgId, SceInt32 msgKind,
				       paf::common::SharedPtr<paf::File> *outFile,
				       SceInt32 *outFileType) = 0;
	virtual SceInt32 OpenThumbnail(SceInt64 groupId, const char *msgId,
				       paf::common::SharedPtr<paf::File> *outFile,
				       SceInt32 *outFileType) = 0;
	virtual SceInt32 OpenAvatarIcon(SceInt64 groupId, const char *msgId,
					paf::common::SharedPtr<paf::File> *outFile) = 0;
	virtual SceInt32 OpenAvatarPanel(SceInt64 groupId, const char *msgId,
					 paf::common::SharedPtr<paf::File> *outFile) = 0;
	virtual const char *GetWorkDir() = 0;
	virtual const char *GetServerWorkDir() = 0;
	virtual SceInt32 SyncAll(SceInt64 groupId) = 0;
	virtual SceInt32 SyncWithFlags(SceUInt32 flags, SceInt64 groupId) = 0;
	virtual SceInt32 AddMembers(SceInt64 groupId, const char *const *onlineIds,
				    SceUInt32 count) = 0;
	virtual SceInt32 LeaveGroup(SceInt64 groupId) = 0;
	virtual SceInt32 UpdateGroupName(SceInt64 groupId, const wchar_t *name) = 0;
	virtual SceInt32 DownloadAttachment(SceInt64 groupId, const char *msgId,
					    SceUInt64 flags) = 0;
	virtual SceInt32 SetMessageFlags(SceInt64 groupId, const char *msgId,
					 SceUInt32 flagMask) = 0;
	virtual SceInt32 DeleteMessage(SceInt64 groupId, const char *msgId) = 0;
	virtual SceInt32 MarkMessagesSeen(SceInt64 groupId, const char *const *msgIds,
					  SceUInt32 count) = 0;
	virtual SceInt32 UploadThumbnail(SceInt64 groupId, const char *msgId,
					 const void *data, SceSize size) = 0;
	virtual SceInt32 SendMessage(const MsgApiSendParam *param, char *outFakeUid,
				     SceSize outFakeUidSize, SceUInt64 flags) = 0;
	virtual SceInt32 SearchGroups(SceInt32 limit, SceUInt64 filterFlags) = 0;
	virtual SceInt32 SearchMessages(SceInt64 groupId, SceUInt64 filterFlags, SceInt32 limit,
					SceInt32 offset, const char *npCommId) = 0;
};

} /* namespace msg_api */

#endif
