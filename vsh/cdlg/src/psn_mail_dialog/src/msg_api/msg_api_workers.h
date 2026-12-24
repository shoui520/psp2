/*
 * Path configuration, task objects, and the four background worker threads
 * (Master, Receive, Search, Send) for msg_api.
 */
#ifndef MSG_API_WORKERS_H
#define MSG_API_WORKERS_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/pfsmgr.h>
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
	explicit PathConfig(MsgApiCore *core);
	~PathConfig();

	SceInt32 SetBasePath(const char *serverPath);

	const paf::string &GetWorkDir() const { return m_workDir; }
	const paf::string &GetServerWorkDir() const { return m_serverWorkDir; }
	const paf::string &GetDbPath() const { return m_dbPath; }
	const paf::string &GetAttachDir() const { return m_attachDir; }
	const paf::string &GetThumbnailDir() const { return m_thumbDir; }

private:
	MsgApiCore *m_core;            /* +0x00 */
	ScePfsRndDriveId m_workMount;      /* +0x04 */
	ScePfsRndDriveId m_appDataMount;   /* +0x14 */
	paf::string m_workDir;         /* +0x24 */
	paf::string m_serverWorkDir;   /* +0x30 */
	paf::string m_dbPath;          /* +0x3C */
	paf::string m_attachDir;       /* +0x48 */
	paf::string m_thumbDir;        /* +0x54 */
};

/* Attachment source descriptor (268 bytes) */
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
};

/* Expiry plus the per-kind values of a sent message (344 bytes) */
struct MsgApiSendExtra {
	SceUInt64 expireMinutes;               /* +0x000 */
	union {
		struct {
			wchar_t titleName[129];        /* +0x008 */
			char titleId[10];              /* +0x10A */
			char npCommId[14];             /* +0x114 */
			char contentId[49];            /* +0x122 */
			SceUInt32 targetPlatformFlags; /* +0x154 */
		} title;
		SceUInt32 voiceSeconds;                /* +0x008: voice messages */
	};
};

/* Auxiliary data passed to SendWorker for MIME/JSON construction (880 bytes) */
struct MsgApiSendAuxData {
	MsgApiSendSource attachment;   /* +0x000 */
	MsgApiSendSource indexIcon;    /* +0x10C */
	MsgApiSendExtra extra;         /* +0x218 */
};

typedef char msg_api_check_send_source_size[(sizeof(MsgApiSendSource) == 0x10C) ? 1 : -1];
typedef char msg_api_check_send_extra_size[(sizeof(MsgApiSendExtra) == 0x158) ? 1 : -1];
typedef char msg_api_check_send_aux_size[(sizeof(MsgApiSendAuxData) == 0x370) ? 1 : -1];

/* IPMI send request packet (3656 bytes = 0xE48) */
struct MsgApiSendIpmiReq {
	SceInt32 taskId;               /* +0x000 */
	SceInt32 sendMode;             /* +0x004: 1=existing group, 2=new group, 3=NP IDs */
	SceUInt64 target;              /* +0x008: group ID (mode 1) or recipient count */
	SceUInt32 messageKind;         /* +0x010 (DB message_kind) */
	SceUInt64 fakeMessageUid;      /* +0x018 */
	char boundary[49];             /* +0x020 */
	union {
		char onlineIds[99][17];        /* +0x051: mode 2 */
		char npIds[16][sizeof(SceNpId)]; /* +0x051: mode 3 */
	} recipients;
	char requestFilePath[256];     /* +0x6E4 */
	wchar_t groupName[129];        /* +0x7E4 */
	wchar_t body[513];             /* +0x8E6 */
	SceUInt32 attachOffset;        /* +0xCE8: attachment position in the request file */
	SceUInt32 attachSize;          /* +0xCEC */
	char attachPartName[33];       /* +0xCF0 */
	char attachMimeType[33];       /* +0xD11 */
	SceUInt64 flags;               /* +0xD38 */
	SceUInt32 voiceSeconds;        /* +0xD40 */
	char reserved[260];            /* +0xD44 */
};

typedef char msg_api_check_send_req_size[(sizeof(MsgApiSendIpmiReq) == 0xE48) ? 1 : -1];

/* Cancel notification payload (TASK_MASTER_CANCEL_NOTIFY) */
struct CanceledTask {
	SceInt32 type;
	SceInt32 id;
};

/* Thumbnail image and its upload request (TASK_RECV_UPLOAD_THUMBNAIL) */
struct ThumbnailData {
	const void *data;
	SceSize size;
};

struct ThumbnailReq {
	SceInt32 taskId;
	SceInt64 groupId;
	SceInt64 msgId;
	char serverPath[256];
};

/* Search conditions (TASK_SEARCH_GROUPS, TASK_SEARCH_MESSAGES) */
struct SearchGroupsParam {
	SceInt32 limit;
	SceUInt64 filterFlags;
};

struct SearchMessagesParam {
	SceInt64 groupId;
	SceInt32 limit;
	SceInt32 offset;
	SceUInt64 filterFlags;
	char npCommId[14];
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
	WorkerBase(MsgApiCore *core, const char *name, SceSize stackSize);
	virtual ~WorkerBase();

	void StopWorker();

	void Enqueue(IntrusivePtr<MsgApiTask> task);
	SceInt32 CancelTask(SceInt32 taskId, SceUInt64 flags,
			    IntrusivePtr<MsgApiTask> &outRemovedTask);

	virtual SceInt32 CancelActiveTask(SceInt32 taskId, SceUInt64 flags);
	virtual bool IsReady();
	virtual void ProcessTask(MsgApiTask *task) = 0;
	virtual void EntryFunction();

protected:
	Mutex m_queueMutex;                         /* +0x18 */
	Semaphore m_queueSema;                      /* +0x40 */
	paf::list<IntrusivePtr<MsgApiTask> > m_queue; /* +0x4C */
	MsgApiCore *m_core;                         /* +0x58 */
	IntrusivePtr<MsgApiTask> m_currentTask;     /* +0x5C */
	Mutex m_cancelMutex;                        /* +0x60 */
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
	virtual SceInt32 CancelActiveTask(SceInt32 taskId, SceUInt64 flags);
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
	virtual SceInt32 CancelActiveTask(SceInt32 taskId, SceUInt64 flags);
	virtual void ProcessTask(MsgApiTask *task);

private:
	static SceSize GetSourceSize(const MsgApiSendSource *src);
	static const char *GetMimeType(SceInt32 attachFileType);
	static void EscapeJsonUtf16(const wchar_t *src, SceSize len, wchar_t *dst);
	static SceInt32 BuildGameDataMime(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
					  IStream *outStream, const paf::string &selfOnlineId);
	static SceInt32 BuildInviteMime(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
					IStream *outStream, const paf::string &selfOnlineId);
	static SceInt32 BuildMessageMime(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
					 IStream *outStream, const paf::string &selfOnlineId);
	void ExecuteSend(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
			 MsgApiCallbackData *cbData);
	void SendWithProgress(SceUInt32 methodId, const void *reqBuf, SceSize reqSize,
			      MsgApiCallbackData *cbData);
};

} /* namespace msg_api */

#endif
