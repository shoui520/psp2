/*
 * Path configuration, task objects, and the four background worker threads
 * (Master, Receive, Search, Send) for msg_api.
 */
#ifndef MSG_API_WORKERS_H
#define MSG_API_WORKERS_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/list>
#include <thread/thread.h>
#include "msg_api_types.h"
#include "msg_api_sync.h"

namespace msg_api {

class MsgApiCore;

/* Mounts AppMgr work/app-data directories and formats DB/attach/thumbnail paths (96 bytes) */
class PathConfig {
public:
	PathConfig() : m_flags(0)
	{
		m_workMount[0] = '\0';
		m_appDataMount[0] = '\0';
	}
	~PathConfig();

	SceInt32 Init(SceUInt32 flags);
	SceInt32 SetBasePath(const char *serverPath);

	const paf::string &GetWorkDir() const { return m_workDir; }
	const paf::string &GetServerWorkDir() const { return m_serverWorkDir; }
	const paf::string &GetDbPath() const { return m_dbPath; }
	const paf::string &GetAttachDir() const { return m_attachDir; }
	const paf::string &GetThumbnailDir() const { return m_thumbDir; }

private:
	SceUInt32 m_flags;             /* +0x00 */
	char m_workMount[16];          /* +0x04 */
	char m_appDataMount[16];       /* +0x14 */
	paf::string m_workDir;         /* +0x24 */
	paf::string m_serverWorkDir;   /* +0x30 */
	paf::string m_dbPath;          /* +0x3C */
	paf::string m_attachDir;       /* +0x48 */
	paf::string m_thumbDir;        /* +0x54 */
};

/* Attachment source descriptor used in SendAuxData (276 bytes) */
struct MsgApiSendSource {
	SceInt32 sourceType;           /* +0x00: 0=none, 1=file path, 2=memory buffer */
	SceInt32 attachFileType;       /* +0x04: MsgApiAttachFileType */
	union {
		char filePath[260];    /* +0x08 */
		struct {
			const void *ptr;   /* +0x08 */
			SceSize size;      /* +0x0C */
		} mem;
	};
	SceUInt32 voiceSeconds;        /* +0x10C */
};

/* Auxiliary data passed to SendWorker for MIME/JSON construction */
struct MsgApiSendAuxData {
	MsgApiSendSource attachment;   /* +0x000 (272B) */
	MsgApiSendSource indexIcon;    /* +0x110 (272B) */
	SceUInt64 expireMinutes;       /* +0x218 */
	wchar_t titleName[129];        /* +0x220 */
	char titleId[10];              /* +0x322 */
	char npCommId[14];             /* +0x32C */
	char contentId[49];            /* +0x33A */
	SceUInt32 targetPlatformFlags; /* +0x36C */
};

/* IPMI send request packet (3656 bytes = 0xE48) */
struct MsgApiSendIpmiReq {
	SceInt32 taskId;               /* +0x000 */
	SceInt32 sendMode;             /* +0x004: 1=existing group, 2=new group, 3=invite/offer */
	SceUInt64 recipientCount;      /* +0x008 */
	SceUInt32 messageKind;         /* +0x010 (DB message_kind) */
	SceUInt32 padding;             /* +0x014 */
	SceInt64 groupId;              /* +0x018 */
	char boundary[49];             /* +0x020 */
	char recipients[16][36];       /* +0x051 (SceNpId onlineId strings, 36B stride) */
	char reservedRecipients[1107]; /* up to +0x6E4 */
	char requestFilePath[256];     /* +0x6E4 (1764) */
	wchar_t groupName[129];        /* +0x7E4 (2020) */
	wchar_t body[513];             /* +0x8E6 (2278) */
	SceUInt64 fakeMessageUid;      /* +0xCE8 (3304) */
	char reservedTail[344];        /* up to 3656 */
};

/* Worker task queued onto a WorkerBase (32 bytes) */
class MsgApiTask : public RefObj {
public:
	MsgApiTask(SceInt32 taskType, SceInt32 taskId, SceSize auxSize, SceSize reqSize);
	virtual ~MsgApiTask();

	bool m_cancelled;      /* +0x08 */
	SceInt32 m_type;       /* +0x0C */
	SceInt32 m_id;         /* +0x10 */
	void *m_auxBuf;        /* +0x14 */
	SceSize m_reqSize;     /* +0x18 */
	void *m_reqBuf;        /* +0x1C */
};

/* Base class for background worker threads (136 bytes) */
class WorkerBase : public RefObj, public paf::thread::Thread {
public:
	WorkerBase(const char *name, SceSize stackSize, MsgApiCore *core);
	virtual ~WorkerBase();

	bool StartWorker();
	void StopWorker();

	void Enqueue(const IntrusivePtr<MsgApiTask> &task);
	SceInt32 CancelTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra,
			    IntrusivePtr<MsgApiTask> *outRemovedTask);

	virtual SceInt32 CancelActiveTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra);
	bool IsInitialized() const { return m_initialized; }
	virtual void ProcessTask(MsgApiTask *task) = 0;
	virtual void EntryFunction();

protected:
	Mutex m_queueMutex;                         /* +0x18 */
	Semaphore m_queueSema;                      /* +0x40 */
	paf::list<IntrusivePtr<MsgApiTask> > m_queue; /* +0x4C */
	MsgApiCore *m_core;                         /* +0x58 */
	IntrusivePtr<MsgApiTask> m_currentTask;     /* +0x5C */
	Mutex m_cancelMutex;                        /* +0x60 */
	bool m_initialized;                         /* +0x88 */
};

/* Master worker: cancel notifications (1280) and DB corruption reports (1282) */
class MasterWorker : public WorkerBase {
public:
	explicit MasterWorker(MsgApiCore *core);
	virtual ~MasterWorker();
	virtual void ProcessTask(MsgApiTask *task);
};

/* Receive worker: IPMI receive/sync/download/delete/update operations (256..264) */
class ReceiveWorker : public WorkerBase {
public:
	explicit ReceiveWorker(MsgApiCore *core);
	virtual ~ReceiveWorker();
	virtual SceInt32 CancelActiveTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra);
	virtual void ProcessTask(MsgApiTask *task);
};

/* Search worker: SQLite DB queries for groups (768) and messages (769) */
class SearchWorker : public WorkerBase {
public:
	explicit SearchWorker(MsgApiCore *core);
	virtual ~SearchWorker();
	virtual void ProcessTask(MsgApiTask *task);
};

/* Send worker: MIME/JSON packaging + IPMI send/retry/cancel (512..514) */
class SendWorker : public WorkerBase {
public:
	explicit SendWorker(MsgApiCore *core);
	virtual ~SendWorker();
	virtual SceInt32 CancelActiveTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra);
	virtual void ProcessTask(MsgApiTask *task);

private:
	static SceSize GetSourceSize(const MsgApiSendSource *src);
	static const char *GetMimeType(SceInt32 attachFileType);
	static void EscapeJsonUtf16(const wchar_t *src, SceSize len, wchar_t *dst);

	SceInt32 BuildGameDataMime(const MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				   IStream *outStream);
	SceInt32 BuildInviteMime(const MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				 IStream *outStream, const paf::string &selfOnlineId);
	SceInt32 BuildMessageMime(const MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				  IStream *outStream, const paf::string &selfOnlineId);
	void ExecuteSend(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
			 MsgApiCallbackData *cbData);
	void SendWithProgress(SceUInt32 methodId, const void *reqBuf, SceSize reqSize,
			      MsgApiCallbackData *cbData);
};

} /* namespace msg_api */

#endif
