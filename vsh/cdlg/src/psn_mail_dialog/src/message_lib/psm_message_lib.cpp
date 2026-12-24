/*
 * SceNpMessage (vs0:sys/external/np_message.suprx)
 * Sony source path: vsh/cdlg/src/psn_mail_dialog/src/message_lib/psm_message_lib.cpp
 *
 * Public C API wrapper over msg_api::MsgApiSession running on a dedicated
 * worker thread ("SceNpMessageLib").
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/libkernel.h>
#include <libkernel/libkernel.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <rtc.h>
#include <np/np_common.h>
#include <np/np_message.h>
#include <sqlite3.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/list>
#include <thread/thread.h>
#include <file/file.h>
#include <common/shared_ptr.h>
#include "np/np_community/np_community.h"
#include "msg_api_types.h"
#include "msg_api_sync.h"
#include "msg_api_session.h"
#include "np_community_ext.h"

extern "C" {
void psmModuleCrtInit(void);
void psmModuleCrtFini(void);

int sceClibPrintf(const char *fmt, ...);
void *sceClibMemcpy_safe(void *dst, const void *src, SceSize len);
int sceAppMgrIsDevelopmentMode(void);
int sceAppMgrAppParamGetString(SceUID pid, int param, char *string, SceSize length);
int sceAppMgrGetStatusByName(const char *name, void *statusBuf);
int sceNpManagerGetNpId(SceNpId *npId);
int sceNpManagerGetChatRestrictionFlag(int *flag);
int SceNpManager_A775A452(void);
int SceNpManager_96DF1B76(SceNpCommunicationId **outCommId);
void SceNpManager_9554802B(const char *moduleName, const char *message, const void *info);
SceUInt32 SceLibKernel_9F793F84(void);
}

/* SceNpMessage error codes (0x80551E01..0x80551E0D) */
enum {
	SCE_NP_MESSAGE_ERROR_ALREADY_INITIALIZED  = (int)0x80551E01u,
	SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED      = (int)0x80551E02u,
	SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT     = (int)0x80551E03u,
	SCE_NP_MESSAGE_ERROR_ABORTED              = (int)0x80551E04u,
	SCE_NP_MESSAGE_ERROR_OUT_OF_MEMORY        = (int)0x80551E05u,
	SCE_NP_MESSAGE_ERROR_NO_DATA              = (int)0x80551E06u,
	SCE_NP_MESSAGE_ERROR_INTERNAL             = (int)0x80551E07u,
	SCE_NP_MESSAGE_ERROR_NO_COMM_ID           = (int)0x80551E08u,
	SCE_NP_MESSAGE_ERROR_IPMI                 = (int)0x80551E09u,
	SCE_NP_MESSAGE_ERROR_DB                   = (int)0x80551E0Au,
	SCE_NP_MESSAGE_ERROR_NOT_SIGNED_IN        = (int)0x80551E0Cu,
	SCE_NP_MESSAGE_ERROR_NOT_FOUND            = (int)0x80551E0Du
};

struct SceNpMessageInitParam {
	SceUInt32 sdkVersion;
	SceNpMessageType messageType;
	SceUInt32 filterFlags;
	SceUInt8 reserved[32];
};

typedef char psm_check_init_param_size[(sizeof(SceNpMessageInitParam) == 0x2C) ? 1 : -1];

namespace psm_lib {

enum LibCmdId {
	CMD_INIT = 0,
	CMD_TERM = 1,
	CMD_SYNC = 2,
	CMD_GET_COUNT = 3,
	CMD_GET_ENTRIES = 4,
	CMD_GET_ENTRY = 5,
	CMD_GET_MESSAGE = 6,
	CMD_GET_ATTACHED_DATA = 7,
	CMD_SET_USED_FLAG = 8
};

struct LibCmd : public msg_api::RefObj {
	explicit LibCmd(SceInt32 id)
		: aborted(false)
		, cmdId(id)
		, result(msg_api::MSG_API_ERROR_FAILED)
	{
	}
	virtual ~LibCmd() {}

	bool aborted;      /* +0x08 */
	SceInt32 cmdId;    /* +0x0C */
	SceInt32 result;   /* +0x10 */
};

struct GetCountCmd : public LibCmd {
	GetCountCmd(SceUInt32 *total, SceUInt32 *unread)
		: LibCmd(CMD_GET_COUNT), outTotal(total), outUnread(unread) {}
	SceUInt32 *outTotal;
	SceUInt32 *outUnread;
};

struct GetEntriesCmd : public LibCmd {
	GetEntriesCmd(SceInt32 off, SceUInt32 maxCnt, SceNpMessageEntry *buf, SceUInt32 *outCnt)
		: LibCmd(CMD_GET_ENTRIES), offset(off), maxCount(maxCnt), entries(buf), outCount(outCnt) {}
	SceInt32 offset;
	SceUInt32 maxCount;
	SceNpMessageEntry *entries;
	SceUInt32 *outCount;
};

struct GetEntryCmd : public LibCmd {
	GetEntryCmd(const SceNpMessageId *id, SceNpMessageEntry *out)
		: LibCmd(CMD_GET_ENTRY), msgId(id), outEntry(out) {}
	const SceNpMessageId *msgId;
	SceNpMessageEntry *outEntry;
};

struct GetMessageCmd : public LibCmd {
	GetMessageCmd(const SceNpMessageId *id, char *buf, SceSize sz, SceSize *outSz)
		: LibCmd(CMD_GET_MESSAGE), msgId(id), outBuf(buf), bufSize(sz), outSize(outSz) {}
	const SceNpMessageId *msgId;
	char *outBuf;
	SceSize bufSize;
	SceSize *outSize;
};

struct GetAttachedDataCmd : public LibCmd {
	GetAttachedDataCmd(const SceNpMessageId *id, void *buf, SceSize sz, SceSize *outSz)
		: LibCmd(CMD_GET_ATTACHED_DATA), msgId(id), outBuf(buf), bufSize(sz), outSize(outSz) {}
	const SceNpMessageId *msgId;
	void *outBuf;
	SceSize bufSize;
	SceSize *outSize;
};

struct SetUsedFlagCmd : public LibCmd {
	explicit SetUsedFlagCmd(const SceNpMessageId *id)
		: LibCmd(CMD_SET_USED_FLAG), msgId(id) {}
	const SceNpMessageId *msgId;
};

/* Development-mode conflict detector with SceNpMessageDialog */
class ConflictGuard {
public:
	__attribute__((noinline)) ConflictGuard();
	__attribute__((noinline)) ~ConflictGuard();
	void Acquire();

private:
	SceUID m_semaId;
	bool m_owner;
	bool m_blocking;
};

ConflictGuard::ConflictGuard()
	: m_semaId(-1)
	, m_owner(false)
	, m_blocking(SceLibKernel_9F793F84() >= 0x1800000u)
{
}

ConflictGuard::~ConflictGuard()
{
	if (m_semaId > 0 && sceAppMgrIsDevelopmentMode() != 0) {
		if (m_blocking)
			sceKernelSignalSema(m_semaId, 1);
		if (m_owner)
			sceKernelDeleteSema(m_semaId);
		else
			sceKernelCloseSema(m_semaId);
		m_semaId = -1;
	}
}

void ConflictGuard::Acquire()
{
	if (sceAppMgrIsDevelopmentMode() == 0)
		return;

	for (;;) {
		char name[32];
		sce_paf_memset(name, 0, sizeof(name));
		SceUID pid = sceKernelGetProcessId();
		sce_paf_snprintf(name, sizeof(name), "%s_%08x", "SceNpMessageConflict", pid);

		SceUID uid = sceKernelCreateSema(name, 0x80, m_blocking ? 0 : 1, 1, NULL);
		if (uid >= 0) {
			m_semaId = uid;
			m_owner = true;
			return;
		}

		sceClibPrintf("\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("[SceNpMessage] <<<<< WARNING >>>>> Conflict with NpMessageDialog.\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("Limitations\n");
		sceClibPrintf("NP message library and NP Message Dialog library cannot be used simultaneously.\n");
		sceClibPrintf("Make sure that one of the libraries is in the terminated state before using the other.\n");
		sceClibPrintf("********************************************************************************\n");
		sceClibPrintf("\n");

		char info[32];
		sce_paf_memset(info, 0, sizeof(info));
		sce_paf_strncpy(info, "NpMessageLib", 31);
		SceNpManager_9554802B("NpMessageLib", "Conflict with NpMessageDialog.", info);

		SceUID existing = sceKernelOpenSema(name);
		if (existing >= 0) {
			m_semaId = existing;
			if (m_blocking)
				sceKernelWaitSema(existing, 1, NULL);
			return;
		}
	}
}

static SceSize copyUtf16ToUtf8Truncated(const wchar_t *src, SceSize srcLen,
					char *dst, SceSize maxBytes)
{
	if (dst == NULL)
		return 0;

	char *out = dst;
	char *end = dst + maxBytes;
	const wchar_t *p = src;
	const wchar_t *srcEnd = src + srcLen;

	while (out < end && p < srcEnd) {
		SceUInt32 ch = static_cast<SceUInt16>(*p++);
		if (ch < 0x80) {
			*out++ = static_cast<char>(ch);
		} else if (ch < 0x800) {
			if (end - out < 2)
				break;
			out[0] = static_cast<char>((ch >> 6) | 0xC0);
			out[1] = static_cast<char>((ch & 0x3F) | 0x80);
			out += 2;
		} else {
			if (end - out < 3)
				break;
			out[0] = static_cast<char>((ch >> 12) | 0xE0);
			out[1] = static_cast<char>(((ch >> 6) & 0x3F) | 0x80);
			out[2] = static_cast<char>((ch & 0x3F) | 0x80);
			out += 3;
		}
	}
	if (out < end)
		*out = '\0';
	return static_cast<SceSize>(out - dst);
}

static SceInt32 convertMsgApiError(SceInt32 err)
{
	if (err == 0)
		return 0;

	switch (err) {
	case msg_api::MSG_API_ERROR_NO_DATA:
	case msg_api::MSG_API_ERROR_SERVER_FIRST:
	case (SceInt32)0x80686218u:
	case (SceInt32)0x80686219u:
	case (SceInt32)0x8068621Au:
	case (SceInt32)0x8068621Bu:
	case (SceInt32)0x8068621Cu:
	case msg_api::MSG_API_ERROR_SERVICE_MAINTENANCE:
	case (SceInt32)0x8068621Eu:
	case (SceInt32)0x8068621Fu:
	case msg_api::MSG_API_ERROR_SERVER_LAST:
		return SCE_NP_MESSAGE_ERROR_NO_DATA;
	case msg_api::MSG_API_ERROR_FAILED:
	case msg_api::MSG_API_ERROR_NOT_INITIALIZED:
		return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
	case msg_api::MSG_API_ERROR_INVALID_ARGUMENT:
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	case msg_api::MSG_API_ERROR_FILE_IO:
	case msg_api::MSG_API_ERROR_NOT_FOUND:
		return SCE_NP_MESSAGE_ERROR_NOT_FOUND;
	case msg_api::MSG_API_ERROR_OUT_OF_MEMORY:
		return SCE_NP_MESSAGE_ERROR_OUT_OF_MEMORY;
	case msg_api::MSG_API_ERROR_IPMI:
	case msg_api::MSG_API_ERROR_IPMI_REQUEST_FAILED:
		return SCE_NP_MESSAGE_ERROR_IPMI;
	case msg_api::MSG_API_ERROR_DB_CORRUPT:
		return SCE_NP_MESSAGE_ERROR_DB;
	case msg_api::MSG_API_ERROR_NOT_SIGNED_IN:
		return SCE_NP_MESSAGE_ERROR_NOT_SIGNED_IN;
	case msg_api::MSG_API_ERROR_CANCELED:
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	default:
		return SCE_NP_MESSAGE_ERROR_INTERNAL;
	}
}

class NpMessageLibThread : public paf::thread::Thread {
public:
	NpMessageLibThread();
	virtual ~NpMessageLibThread();

	__attribute__((noinline)) SceInt32 Prepare(SceNpMessageInitParam *param);
	__attribute__((noinline)) void SyncLockFunc();
	__attribute__((noinline)) void EnqueueCmd(LibCmd *cmd);
	SceInt32 DoInit();
	SceInt32 DoTerm();
	SceInt32 DoSync();
	SceInt32 DoGetCount(SceUInt32 *total, SceUInt32 *unread);
	SceInt32 DoGetEntries(SceInt32 offset, SceUInt32 maxCount, SceNpMessageEntry *entries,
			      SceUInt32 *outCount);
	SceInt32 DoGetEntry(const SceNpMessageId *id, SceNpMessageEntry *outEntry);
	SceInt32 DoGetMessage(const SceNpMessageId *id, char *buf, SceSize bufSize, SceSize *outSize);
	SceInt32 DoGetAttachedData(const SceNpMessageId *id, void *buf, SceSize bufSize,
				   SceSize *outSize);
	SceInt32 DoSetUsedFlag(const SceNpMessageId *id);
	__attribute__((noinline)) void RequestAbort();
	__attribute__((noinline)) void WaitAbortComplete();

	static void OnMsgApiCallback(const msg_api::MsgApiCallbackData *event, void *userData);
	void ConvertEntry(SceInt32 titleCtxId, const msg_api::MsgApiMessageInfo *src,
			  SceNpMessageEntry *dst);
	void HandleCallback(const msg_api::MsgApiCallbackData *event);
	void WaitApiTask(SceInt32 taskId);
	SceInt32 BuildFilterFlags() const;
	virtual void EntryFunction();

private:
	SceInt32 RunSyncCmd(const msg_api::IntrusivePtr<LibCmd> &cmd);

	SceNpMessageInitParam *m_initParam;
	msg_api::Mutex m_funcMutex;
	msg_api::Semaphore m_waitSema;
	msg_api::Mutex m_queueMutex;
	msg_api::Semaphore m_queueSema;
	msg_api::Semaphore m_apiSema;
	SceInt32 m_asyncResult;
	paf::list<msg_api::IntrusivePtr<LibCmd> > m_cmdQueue;
	msg_api::IntrusivePtr<LibCmd> m_currentCmd;
	SceInt64 m_groupId;
	SceUInt32 m_syncFlags;
	SceInt32 m_titleCtxId;
	msg_api::MsgApiSession *m_session;
	bool m_useTimeout;
	paf::string m_commId;
	ConflictGuard *m_conflictGuard;
};

NpMessageLibThread::NpMessageLibThread()
	: paf::thread::Thread(0x100000FB, 0x8000, "SceNpMessageLib", NULL)
	, m_initParam(NULL)
	, m_asyncResult(0)
	, m_groupId(0)
	, m_syncFlags(0)
	, m_titleCtxId(-1)
	, m_session(NULL)
	, m_useTimeout(true)
	, m_conflictGuard(new ConflictGuard())
{
	m_funcMutex.Create("SceNpMessageLibFunc");
	m_waitSema.Create("SceNpMessageLibWait", 0, 1);
	m_apiSema.Create("SceNpMessageLibAPI", 0, 1);
	m_queueMutex.Create("SceNpMessageLibQueueMutex");
	m_queueSema.Create("SceNpMessageLibQueueSem", 0, 1);
	Start();
}

NpMessageLibThread::~NpMessageLibThread()
{
	Cancel();
	m_queueSema.Signal();
	Join();
	if (m_session != NULL)
		msg_api::MsgApiSession::Destroy(&m_session);
	if (m_titleCtxId >= 0) {
		npCommunityDeleteTitleCtx(m_titleCtxId);
		m_titleCtxId = -1;
	}
	if (m_conflictGuard != NULL) {
		delete m_conflictGuard;
		m_conflictGuard = NULL;
	}
}

SceInt32 NpMessageLibThread::Prepare(SceNpMessageInitParam *param)
{
	if (m_conflictGuard != NULL)
		m_conflictGuard->Acquire();
	msg_api::ScopedLock lock(&m_funcMutex);
	if (m_session != NULL)
		return SCE_NP_MESSAGE_ERROR_ALREADY_INITIALIZED;
	if (msg_api::MsgApiSession::Create(&m_session) != 0)
		return SCE_NP_MESSAGE_ERROR_OUT_OF_MEMORY;
	m_initParam = param;
	return 0;
}

void NpMessageLibThread::SyncLockFunc()
{
	msg_api::ScopedLock lock(&m_funcMutex);
}

void NpMessageLibThread::EnqueueCmd(LibCmd *cmd)
{
	msg_api::ScopedLock lock(&m_queueMutex);
	msg_api::IntrusivePtr<LibCmd> ref(cmd);
	m_cmdQueue.push_back(ref);
	m_queueSema.Signal();
}

SceInt32 NpMessageLibThread::RunSyncCmd(const msg_api::IntrusivePtr<LibCmd> &cmd)
{
	msg_api::ScopedLock lock(&m_funcMutex);
	EnqueueCmd(cmd.Get());
	m_waitSema.Wait(NULL);
	return cmd ? cmd->result : SCE_NP_MESSAGE_ERROR_OUT_OF_MEMORY;
}

SceInt32 NpMessageLibThread::DoInit()
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(new LibCmd(CMD_INIT)));
}

SceInt32 NpMessageLibThread::DoTerm()
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(new LibCmd(CMD_TERM)));
}

SceInt32 NpMessageLibThread::DoSync()
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(new LibCmd(CMD_SYNC)));
}

SceInt32 NpMessageLibThread::DoGetCount(SceUInt32 *total, SceUInt32 *unread)
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(new GetCountCmd(total, unread)));
}

SceInt32 NpMessageLibThread::DoGetEntries(SceInt32 offset, SceUInt32 maxCount,
					  SceNpMessageEntry *entries, SceUInt32 *outCount)
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(
		new GetEntriesCmd(offset, maxCount, entries, outCount)));
}

SceInt32 NpMessageLibThread::DoGetEntry(const SceNpMessageId *id, SceNpMessageEntry *outEntry)
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(new GetEntryCmd(id, outEntry)));
}

SceInt32 NpMessageLibThread::DoGetMessage(const SceNpMessageId *id, char *buf,
					  SceSize bufSize, SceSize *outSize)
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(
		new GetMessageCmd(id, buf, bufSize, outSize)));
}

SceInt32 NpMessageLibThread::DoGetAttachedData(const SceNpMessageId *id, void *buf,
					       SceSize bufSize, SceSize *outSize)
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(
		new GetAttachedDataCmd(id, buf, bufSize, outSize)));
}

SceInt32 NpMessageLibThread::DoSetUsedFlag(const SceNpMessageId *id)
{
	return RunSyncCmd(msg_api::IntrusivePtr<LibCmd>(new SetUsedFlagCmd(id)));
}

void NpMessageLibThread::RequestAbort()
{
	msg_api::ScopedLock lock(&m_queueMutex);
	if (m_currentCmd)
		m_currentCmd->aborted = true;
}

void NpMessageLibThread::WaitAbortComplete()
{
	msg_api::ScopedLock lock(&m_funcMutex);
}

void NpMessageLibThread::OnMsgApiCallback(const msg_api::MsgApiCallbackData *event, void *userData)
{
	if (userData != NULL)
		static_cast<NpMessageLibThread *>(userData)->HandleCallback(event);
}

void NpMessageLibThread::ConvertEntry(SceInt32 titleCtxId, const msg_api::MsgApiMessageInfo *src,
				      SceNpMessageEntry *dst)
{
	sce_paf_memset(dst, 0, sizeof(*dst));
	sce_paf_strncpy(reinterpret_cast<char *>(dst->messageId.uid), src->messageId, 69);

	if (src->recvDate != 0) {
		SceRtcTick utc = { src->recvDate };
		SceRtcTick local;
		sceRtcConvertUtcToLocalTime(&utc, &local);
		sceRtcSetTick(&dst->dateTime, &local);
	}

	SceNpOnlineId onlineId;
	sce_paf_memset(&onlineId, 0, sizeof(onlineId));
	sce_paf_strncpy(reinterpret_cast<char *>(onlineId.data),
			reinterpret_cast<const char *>(src->fromOnlineId.data), 16);

	int reqId = npCommunityCreateRequest(titleCtxId);
	if (reqId >= 0) {
		if (m_useTimeout) {
			npCommunitySetTimeout(reqId, 5, 1000000, 10000000,
					      10000000, 10000000);
		}
		npCommunityLookupNpId(reqId, &onlineId, &dst->from, NULL);
		npCommunityDeleteRequest(reqId);
	}

	sce_paf_memset(dst->preview, 0, sizeof(dst->preview));
	copyUtf16ToUtf8Truncated(src->body, sce_paf_wcslen(src->body),
				 reinterpret_cast<char *>(dst->preview),
				 sizeof(dst->preview) - 1);

	dst->messageFlag = 0;
	if (src->flags & 1)
		dst->messageFlag |= 2;
	if (src->flags & 4)
		dst->messageFlag |= 0x80;

	SceUInt64 expTick = 0;
	if (src->messageKind == 10)
		expTick = src->ext.smaps.expiredDate;
	else if (src->messageKind == 11)
		expTick = src->ext.invite.expiredDate;

	if (expTick != 0) {
		SceRtcTick utc = { expTick };
		SceRtcTick local;
		sceRtcConvertUtcToLocalTime(&utc, &local);
		sceRtcSetTick(&dst->expirationDate, &local);
	}
}

void NpMessageLibThread::HandleCallback(const msg_api::MsgApiCallbackData *event)
{
	m_asyncResult = convertMsgApiError(event->result);
	if (event->eventType == msg_api::TASK_SEARCH_MESSAGES) {
		if (event->count != 0) {
			GetEntriesCmd *cmd = static_cast<GetEntriesCmd *>(m_currentCmd.Get());
			SceUInt32 idx = (*cmd->outCount)++;
			ConvertEntry(m_titleCtxId,
				     static_cast<const msg_api::MsgApiMessageInfo *>(event->data),
				     &cmd->entries[idx]);
			return;
		}
		m_apiSema.Signal();
		return;
	}
	if (event->eventType == msg_api::TASK_RECV_SET_FLAGS ||
	    event->eventType == msg_api::TASK_RECV_DOWNLOAD_ATTACHMENT ||
	    event->eventType == msg_api::TASK_RECV_SYNC) {
		m_apiSema.Signal();
	}
}

void NpMessageLibThread::WaitApiTask(SceInt32 taskId)
{
	for (;;) {
		SceUInt timeout = 32000;
		if (m_apiSema.Wait(&timeout) == 0)
			break;
		if (m_currentCmd && m_currentCmd->aborted) {
			switch (m_currentCmd->cmdId) {
			case CMD_INIT:
			case CMD_TERM:
			case CMD_SYNC:
			case CMD_GET_ATTACHED_DATA:
			case CMD_SET_USED_FLAG:
				m_session->CancelReceiveTask(taskId, 1);
				break;
			default:
				break;
			}
			m_apiSema.Wait(NULL);
			break;
		}
	}
}

SceInt32 NpMessageLibThread::BuildFilterFlags() const
{
	SceUInt32 f = 0x3F;
	if (m_initParam != NULL) {
		if (m_initParam->filterFlags & 1)
			f = 0x3D;
		if (m_initParam->filterFlags & 2)
			f ^= 1;
	}
	return static_cast<SceInt32>(f);
}

void NpMessageLibThread::EntryFunction()
{
	for (;;) {
		{
			msg_api::ScopedLock lock(&m_queueMutex);
			m_currentCmd.Reset(NULL);
		}
		m_queueSema.Wait(NULL);
		if (IsCanceled())
			break;

		{
			msg_api::ScopedLock lock(&m_queueMutex);
			if (m_cmdQueue.size() != 0) {
				m_currentCmd = m_cmdQueue.front();
				m_cmdQueue.pop_front();
			}
		}
		if (!m_currentCmd)
			continue;

		if (m_session == NULL) {
			m_currentCmd->result = SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
			m_waitSema.Signal();
			continue;
		}
		if (SceNpManager_A775A452() != 1) {
			m_currentCmd->result = SCE_NP_MESSAGE_ERROR_NOT_SIGNED_IN;
			m_waitSema.Signal();
			continue;
		}

		switch (m_currentCmd->cmdId) {
		case CMD_INIT: {
			SceNpId npId;
			if (m_titleCtxId < 0 && sceNpManagerGetNpId(&npId) == 0) {
				int ctx = npCommunityCreateTitleCtx(NULL, &npId);
				if (ctx >= 0)
					m_titleCtxId = ctx;
			}
			if (m_titleCtxId < 0) {
				m_currentCmd->result = SCE_NP_MESSAGE_ERROR_INTERNAL;
			} else {
				m_groupId = 0;
				m_syncFlags = 31;
				char statusBuf[128];
				sce_paf_memset(statusBuf, 0, sizeof(statusBuf));
				if (sceAppMgrGetStatusByName(NULL, statusBuf) == 0 &&
				    sce_paf_memcmp(statusBuf + 12, "NPXS10001", 9) == 0) {
					m_useTimeout = false;
				}

				char commStr[14];
				sce_paf_memset(commStr, 0, sizeof(commStr));
				sceAppMgrAppParamGetString(sceKernelGetProcessId(), 7, commStr, 13);
				m_commId = commStr;
				if (m_commId.empty()) {
					SceNpCommunicationId *comm = NULL;
					if (SceNpManager_96DF1B76(&comm) == 0 && comm != NULL) {
						msg_api::AssignFormat(m_commId, "%s_%02d",
								      comm->data, comm->num);
					}
				}

				if (m_initParam->messageType == SCE_NP_MESSAGE_TYPE_APP_DATA_ATTACHMENT) {
					m_groupId = msg_api::GetOfferGroupId();
					m_syncFlags = 2;
				} else if (m_initParam->messageType == SCE_NP_MESSAGE_TYPE_INVITATION_ATTACHMENT) {
					m_groupId = msg_api::GetInviteGroupId();
					m_syncFlags = 4;
				} else if (m_initParam->messageType == SCE_NP_MESSAGE_TYPE_STORE_LINK_ATTACHMENT) {
					m_groupId = msg_api::GetSentGroupId();
					m_syncFlags = 1;
				}

				SceInt32 ret = m_session->Init(OnMsgApiCallback, 2, this);
				m_currentCmd->result = convertMsgApiError(ret);
			}
			if (m_currentCmd->result != 0) {
				msg_api::MsgApiSession::Destroy(&m_session);
			}
			m_waitSema.Signal();
			break;
		}
		case CMD_TERM:
			m_session->Term();
			m_currentCmd->result = 0;
			m_waitSema.Signal();
			break;

		case CMD_SYNC: {
			if (m_syncFlags == 1) {
				int restricted = 0;
				if (sceNpManagerGetChatRestrictionFlag(&restricted) == 0 && restricted != 0) {
					m_currentCmd->result = SCE_NP_MESSAGE_ERROR_INTERNAL;
					m_waitSema.Signal();
					break;
				}
			}
			SceInt32 taskId = m_session->SyncWithFlags(m_syncFlags, 2);
			if (taskId >= 0) {
				WaitApiTask(taskId);
				m_currentCmd->result = m_asyncResult;
			} else {
				m_currentCmd->result = convertMsgApiError(taskId);
			}
			m_waitSema.Signal();
			break;
		}
		case CMD_GET_COUNT: {
			GetCountCmd *cmd = static_cast<GetCountCmd *>(m_currentCmd.Get());
			SceInt32 total = 0;
			SceInt32 unseen = 0;
			SceInt32 ret = m_session->GetMessageCount(
				m_groupId, BuildFilterFlags(),
				m_commId.c_str(), &total, &unseen);
			cmd->result = convertMsgApiError(ret);
			if (ret == 0) {
				if (cmd->outTotal != NULL)
					*cmd->outTotal = static_cast<SceUInt32>(total);
				if (cmd->outUnread != NULL)
					*cmd->outUnread = static_cast<SceUInt32>(unseen);
			}
			m_waitSema.Signal();
			break;
		}
		case CMD_GET_ENTRIES: {
			GetEntriesCmd *cmd = static_cast<GetEntriesCmd *>(m_currentCmd.Get());
			*cmd->outCount = 0;
			SceInt32 taskId = m_session->SearchMessages(
				m_groupId, BuildFilterFlags(), static_cast<SceInt32>(cmd->maxCount),
				cmd->offset, m_commId.c_str());
			if (taskId >= 0) {
				WaitApiTask(taskId);
				cmd->result = m_asyncResult;
			} else {
				cmd->result = convertMsgApiError(taskId);
			}
			m_waitSema.Signal();
			break;
		}
		case CMD_GET_ENTRY: {
			GetEntryCmd *cmd = static_cast<GetEntryCmd *>(m_currentCmd.Get());
			msg_api::MsgApiMessageInfo info;
			sce_paf_memset(&info, 0, sizeof(info));
			const char *uidStr = reinterpret_cast<const char *>(cmd->msgId->uid);
			SceInt32 ret = m_session->GetMessageById(m_groupId, uidStr, &info);
			cmd->result = convertMsgApiError(ret);
			ConvertEntry(m_titleCtxId, &info, cmd->outEntry);
			paf::common::SharedPtr<paf::File> attachFile;
			if (cmd->result == 0 &&
			    m_session->OpenAttachment(m_groupId, uidStr, info.messageKind,
						      &attachFile, NULL) == msg_api::MSG_API_ERROR_NOT_FOUND) {
				if (sce_paf_strlen(reinterpret_cast<const char *>(cmd->outEntry->from.handle.data)) == 0)
					cmd->result = SCE_NP_MESSAGE_ERROR_NO_DATA;
			}
			m_waitSema.Signal();
			break;
		}
		case CMD_GET_MESSAGE: {
			GetMessageCmd *cmd = static_cast<GetMessageCmd *>(m_currentCmd.Get());
			msg_api::MsgApiMessageInfo info;
			sce_paf_memset(&info, 0, sizeof(info));
			const char *uidStr = reinterpret_cast<const char *>(cmd->msgId->uid);
			SceInt32 taskId = m_session->SetMessageFlags(m_groupId, uidStr, 1);
			if (taskId < 0) {
				cmd->result = convertMsgApiError(taskId);
			} else {
				WaitApiTask(taskId);
				if (m_asyncResult != 0) {
					cmd->result = m_asyncResult;
				} else {
					SceInt32 ret = m_session->GetMessageById(
						m_groupId, uidStr, &info);
					cmd->result = convertMsgApiError(ret);
					sce_paf_memset(cmd->outBuf, 0, cmd->bufSize);
					SceSize written = copyUtf16ToUtf8Truncated(
						info.body, sce_paf_wcslen(info.body),
						cmd->outBuf, cmd->bufSize - 1);
					if (cmd->outSize != NULL)
						*cmd->outSize = written;
				}
			}
			m_waitSema.Signal();
			break;
		}
		case CMD_GET_ATTACHED_DATA: {
			GetAttachedDataCmd *cmd = static_cast<GetAttachedDataCmd *>(m_currentCmd.Get());
			const char *uidStr = reinterpret_cast<const char *>(cmd->msgId->uid);
			SceInt32 taskId = m_session->DownloadAttachment(m_groupId, uidStr, 0);
			if (taskId < 0) {
				cmd->result = convertMsgApiError(taskId);
			} else {
				WaitApiTask(taskId);
				if (m_asyncResult != 0) {
					cmd->result = m_asyncResult;
				} else {
					msg_api::MsgApiMessageInfo info;
					sce_paf_memset(&info, 0, sizeof(info));
					m_session->GetMessageById(m_groupId, uidStr, &info);
					SceInt32 ret = m_session->ReadAttachment(
						m_groupId, uidStr, info.messageKind,
						cmd->outBuf, cmd->bufSize, cmd->outSize);
					cmd->result = convertMsgApiError(ret);
				}
			}
			m_waitSema.Signal();
			break;
		}
		case CMD_SET_USED_FLAG: {
			SetUsedFlagCmd *cmd = static_cast<SetUsedFlagCmd *>(m_currentCmd.Get());
			const char *uidStr = reinterpret_cast<const char *>(cmd->msgId->uid);
			SceInt32 taskId = m_session->SetMessageFlags(m_groupId, uidStr, 4);
			if (taskId < 0) {
				cmd->result = convertMsgApiError(taskId);
			} else {
				WaitApiTask(taskId);
				cmd->result = m_asyncResult;
			}
			m_waitSema.Signal();
			break;
		}
		default:
			break;
		}
	}
}

static NpMessageLibThread *g_instance = NULL;
static SceUID g_instanceMutex = 0;
static bool g_communityInitedByUs = false;
static bool g_initialized = false;
static bool g_aborting = false;
static bool g_aborted = false;
static SceNpMessageInitParam g_initParam;
static SceUInt8 g_communityMem[10240];

static void cleanupInstance()
{
	if (g_instanceMutex > 0)
		sceKernelLockMutex(g_instanceMutex, 1, NULL);

	if (g_instance != NULL) {
		g_instance->DoTerm();
		g_initialized = false;
		g_instance->SyncLockFunc();
		delete g_instance;
		g_instance = NULL;
	}

	if (g_instanceMutex > 0)
		sceKernelUnlockMutex(g_instanceMutex, 1);

	if (g_communityInitedByUs) {
		npCommunityTerm();
		g_communityInitedByUs = false;
	}
	sceClibMemset(&g_initParam, 0, sizeof(g_initParam));
}

static SceInt32 initInternal(SceNpMessageType messageType)
{
	if (sceAppMgrIsDevelopmentMode() == 0) {
		char commId[13];
		sce_paf_memset(commId, 0, sizeof(commId));
		if (sceAppMgrAppParamGetString(sceKernelGetProcessId(), 7, commId, sizeof(commId)) != 0)
			return SCE_NP_MESSAGE_ERROR_NO_COMM_ID;
		if (commId[0] == '\0')
			return SCE_NP_MESSAGE_ERROR_NO_COMM_ID;
	}

	int isInit = 0;
	npCommunityIsInitialized(&isInit);
	if (isInit == 0) {
		if (npCommunityInitWithMem(sizeof(g_communityMem), g_communityMem) >= 0)
			g_communityInitedByUs = true;
	}

	if (messageType <= 0 || messageType > 3)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;

	if (g_instance != NULL && g_initialized)
		return SCE_NP_MESSAGE_ERROR_ALREADY_INITIALIZED;

	if (g_instanceMutex > 0)
		sceKernelLockMutex(g_instanceMutex, 1, NULL);

	if (g_instance == NULL) {
		g_initParam.messageType = messageType;
		g_instance = new NpMessageLibThread();
		if (g_instance != NULL)
			g_instance->Prepare(&g_initParam);
	}

	if (g_instanceMutex > 0)
		sceKernelUnlockMutex(g_instanceMutex, 1);

	SceInt32 ret = 0;
	if (!g_initialized) {
		if (g_instance == NULL || g_aborting) {
			ret = SCE_NP_MESSAGE_ERROR_ABORTED;
		} else {
			ret = g_instance->DoInit();
			if (ret != 0) {
				if (ret != SCE_NP_MESSAGE_ERROR_ABORTED)
					cleanupInstance();
			} else {
				g_aborted = false;
				g_initialized = true;
			}
		}
	}
	return ret;
}

} /* namespace psm_lib */

using namespace psm_lib;

extern "C" {

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	psmModuleCrtInit();
	sceClibMemset(&g_initParam, 0, sizeof(g_initParam));
	SceUID mtx = sceKernelCreateMutex("SceNpMessageLibInstance", 0, 0, NULL);
	if (mtx > 0)
		g_instanceMutex = mtx;
	return 0;
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	if (g_instanceMutex > 0) {
		sceKernelDeleteMutex(g_instanceMutex);
		g_instanceMutex = 0;
	}
	psmModuleCrtFini();
	sqlite3_shutdown();
	return 0;
}

int sceNpMessageInitWithParam(const SceNpMessageInitParam *param)
{
	if (param == NULL || param->sdkVersion > 0x03650011u)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	if (param->messageType <= 0 || param->messageType > 3)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	sceClibMemcpy_safe(&g_initParam, param, sizeof(g_initParam));
	return initInternal(g_initParam.messageType);
}

int sceNpMessageInit(SceNpMessageType messageType)
{
	return initInternal(messageType);
}

int sceNpMessageTerm(void)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (g_instance == NULL || !g_initialized)
		return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
	cleanupInstance();
	return 0;
}

int sceNpMessageSyncMessage(void)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (g_instance != NULL && g_initialized)
		return g_instance->DoSync();
	return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
}

int sceNpMessageGetMessageEntryCount(SceUInt32 *totalNum, SceUInt32 *unreadNum)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (totalNum == NULL || unreadNum == NULL)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	if (g_instance != NULL && g_initialized)
		return g_instance->DoGetCount(totalNum, unreadNum);
	return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
}

int sceNpMessageGetMessageEntries(SceInt32 offset, SceUInt32 maxCount,
				  SceNpMessageEntry *entries, SceUInt32 *outCount)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (offset < 0 || maxCount == 0 || maxCount > 50 || entries == NULL || outCount == NULL)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	if (g_instance != NULL && g_initialized)
		return g_instance->DoGetEntries(offset, maxCount, entries, outCount);
	return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
}

int sceNpMessageGetMessageEntry(const SceNpMessageId *messageId, SceNpMessageEntry *entry)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (messageId == NULL || messageId->uid[0] == '\0' || entry == NULL)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	if (g_instance != NULL && g_initialized)
		return g_instance->DoGetEntry(messageId, entry);
	return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
}

int sceNpMessageGetMessage(const SceNpMessageId *messageId, char *buf,
			   SceSize bufSize, SceSize *outSize)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (messageId == NULL || messageId->uid[0] == '\0' ||
	    buf == NULL || bufSize == 0 || outSize == NULL)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	if (g_instance != NULL && g_initialized)
		return g_instance->DoGetMessage(messageId, buf, bufSize, outSize);
	return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
}

int sceNpMessageGetAttachedData(const SceNpMessageId *messageId, void *buf,
				SceSize bufSize, SceSize *outSize)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (messageId == NULL || messageId->uid[0] == '\0' ||
	    buf == NULL || bufSize == 0 || outSize == NULL)
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	if (g_instance != NULL && g_initialized)
		return g_instance->DoGetAttachedData(messageId, buf, bufSize, outSize);
	return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
}

int sceNpMessageSetAttachedDataUsedFlag(const SceNpMessageId *messageId)
{
	if (g_aborted || g_aborting)
		return SCE_NP_MESSAGE_ERROR_ABORTED;
	if (messageId == NULL || messageId->uid[0] == '\0')
		return SCE_NP_MESSAGE_ERROR_INVALID_ARGUMENT;
	if (g_instance != NULL && g_initialized)
		return g_instance->DoSetUsedFlag(messageId);
	return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;
}

int sceNpMessageAbort(void)
{
	if (g_instance == NULL)
		return SCE_NP_MESSAGE_ERROR_NOT_INITIALIZED;

	g_aborting = true;
	g_instance->RequestAbort();

	if (g_instanceMutex > 0)
		sceKernelLockMutex(g_instanceMutex, 1, NULL);

	if (g_instance != NULL) {
		g_instance->WaitAbortComplete();
		g_initialized = false;
		g_instance->SyncLockFunc();
		delete g_instance;
		g_instance = NULL;
	}

	if (g_instanceMutex > 0)
		sceKernelUnlockMutex(g_instanceMutex, 1);

	if (g_communityInitedByUs) {
		npCommunityTerm();
		g_communityInitedByUs = false;
	}
	sceClibMemset(&g_initParam, 0, sizeof(g_initParam));
	g_aborted = true;
	g_aborting = false;
	return 0;
}

} /* extern "C" */
