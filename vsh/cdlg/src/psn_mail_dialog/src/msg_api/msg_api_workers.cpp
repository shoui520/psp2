/*
 * Implementation of msg_api::PathConfig, MsgApiTask, WorkerBase,
 * MasterWorker, ReceiveWorker, SearchWorker, and SendWorker.
 */
#include <stddef.h>
#include <stdlib.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "msg_api_workers.h"
#include "msg_api_core.h"
#include "msg_api_db.h"
#include "msg_api_ipmi.h"
#include "msg_api_util.h"

extern "C" {
int sceAppMgrWorkDirMount(int id, char *mountPoint);
int sceAppMgrAppDataMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrGetUserDirPath(int id, char *buf, SceSize size);
}

namespace msg_api {

PathConfig::~PathConfig()
{
#ifndef PSM_PROXY_BUILD
	if (m_workMount[0] != '\0')
		sceAppMgrUmount(m_workMount);
	if (m_appDataMount[0] != '\0')
		sceAppMgrUmount(m_appDataMount);
#endif
}

SceInt32 PathConfig::Init(SceUInt32 flags)
{
	m_flags = flags;
	sceAppMgrWorkDirMount(201, m_workMount);
	sceAppMgrAppDataMount(102, m_appDataMount);
	AssignFormat(m_dbPath, "%s/messages.db", m_appDataMount);
	AssignFormat(m_attachDir, "%s/attach/", m_appDataMount);
	AssignFormat(m_thumbDir, "%s/thumbnail/", m_appDataMount);
	return 0;
}

SceInt32 PathConfig::SetBasePath(const char *serverPath)
{
	m_serverWorkDir = (serverPath != NULL) ? serverPath : "";
	m_workDir = m_workMount;
	size_t prefixLen = sce_paf_strlen("ur0:temp/attach");
	if (m_serverWorkDir.size() > prefixLen)
		m_workDir += m_serverWorkDir.c_str() + prefixLen;
	return 0;
}

MsgApiTask::MsgApiTask(SceInt32 taskType, SceInt32 taskId, SceSize auxSize, SceSize reqSize)
	: m_cancelled(false)
	, m_type(taskType)
	, m_id(taskId)
	, m_auxBuf(NULL)
	, m_reqSize(reqSize)
	, m_reqBuf(NULL)
{
	if (auxSize != 0) {
		m_auxBuf = sce_paf_malloc(auxSize);
		if (m_auxBuf != NULL)
			sce_paf_memset(m_auxBuf, 0, auxSize);
	}
	if (m_reqSize != 0) {
		m_reqBuf = sce_paf_malloc(m_reqSize);
		if (m_reqBuf != NULL)
			sce_paf_memset(m_reqBuf, 0, m_reqSize);
	}
}

MsgApiTask::~MsgApiTask()
{
	if (m_auxBuf != NULL) {
		sce_paf_free(m_auxBuf);
		m_auxBuf = NULL;
	}
	if (m_reqBuf != NULL) {
		sce_paf_free(m_reqBuf);
		m_reqBuf = NULL;
	}
}

WorkerBase::WorkerBase(const char *name, SceSize stackSize, MsgApiCore *core)
	: paf::thread::Thread(0x100000FB, stackSize, name, NULL)
	, m_core(core)
	, m_initialized(false)
{
	if (m_queueMutex.Create(name) == 0 &&
	    m_queueSema.Create(name, 0, 256) == 0) {
		paf::string cancelName = paf::string(name) + "Cancel";
		if (m_cancelMutex.Create(cancelName.c_str()) == 0)
			m_initialized = true;
	}
}

WorkerBase::~WorkerBase()
{
	StopWorker();
}

bool WorkerBase::StartWorker()
{
	if (!m_initialized)
		return false;
	return paf::thread::Thread::Start() == 0;
}

void WorkerBase::StopWorker()
{
	Cancel();
	{
		ScopedLock lock(&m_queueMutex);
		if (m_currentTask)
			CancelActiveTask(m_currentTask->m_id, 0x10000, 0);
	}
	m_queueSema.Signal();
	Join();
}

void WorkerBase::Enqueue(const IntrusivePtr<MsgApiTask> &task)
{
	ScopedLock lock(&m_queueMutex);
	m_queue.push_back(task);
	m_queueSema.Signal();
}

SceInt32 WorkerBase::CancelActiveTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra)
{
	(void)taskId;
	(void)reason;
	(void)extra;
	return 0;
}

SceInt32 WorkerBase::CancelTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra,
				IntrusivePtr<MsgApiTask> *outRemovedTask)
{
	ScopedLock lock(&m_queueMutex);
	for (paf::list<IntrusivePtr<MsgApiTask> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		IntrusivePtr<MsgApiTask> task = *it;
		if (task && task->m_id == taskId) {
			task->m_cancelled = true;
			m_queue.erase(it);
			if (outRemovedTask != NULL)
				*outRemovedTask = task;
			return 0;
		}
	}

	if (m_currentTask && m_currentTask->m_id == taskId) {
		m_currentTask->m_cancelled = true;
		return CancelActiveTask(m_currentTask->m_id, reason, extra);
	}
	return 0;
}

void WorkerBase::EntryFunction()
{
	for (;;) {
		m_queueSema.Wait(NULL);
		if (IsCanceled())
			break;

		{
			ScopedLock lock(&m_queueMutex);
			if (m_queue.size() != 0) {
				m_currentTask = m_queue.front();
				m_queue.pop_front();
			}
		}

		if (m_currentTask) {
			ProcessTask(m_currentTask.Get());
			ScopedLock lock(&m_queueMutex);
			m_currentTask.Reset(NULL);
		}
	}
}

/* ---------------- MasterWorker ---------------- */

MasterWorker::MasterWorker(MsgApiCore *core)
	: WorkerBase("SceMsgApiMaster", 0x1000, core)
{
}

MasterWorker::~MasterWorker()
{
}

void MasterWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cb;
	sce_paf_memset(&cb, 0, sizeof(cb));
	cb.eventType = task->m_id;
	cb.taskId = task->m_type;

	if (task->m_type == TASK_MASTER_CANCEL_NOTIFY) {
		struct CancelAux {
			SceInt32 origTaskType;
			SceInt32 origTaskId;
		};
		const CancelAux *aux = static_cast<const CancelAux *>(task->m_auxBuf);
		if (aux != NULL) {
			cb.taskId = aux->origTaskType;
			cb.eventType = aux->origTaskId;
			cb.result = MSG_API_ERROR_CANCELED;
			m_core->InvokeCallback(&cb);
		}
	} else if (task->m_type == TASK_MASTER_DB_CORRUPT) {
		char userDir[33];
		sce_paf_memset(userDir, 0, sizeof(userDir));
		sceAppMgrGetUserDirPath(1, userDir, sizeof(userDir));
		char dbPath[200];
		sce_paf_memset(dbPath, 0, sizeof(dbPath));
		sce_paf_snprintf(dbPath, sizeof(dbPath), "%s/psnmsg/messages.db", userDir);
		SceInt32 reply = 0;
		if (m_core->m_ipmi != NULL)
			m_core->m_ipmi->InvokeSync(8208, dbPath, sizeof(dbPath), &reply, sizeof(reply));
	}
}

/* ---------------- ReceiveWorker ---------------- */

static SceUInt32 receiveIpmiMethodForTask(SceInt32 taskType)
{
	switch (taskType) {
	case TASK_RECV_SYNC_ALL:       return 2;
	case TASK_RECV_SYNC_GROUP:     return 3;
	case TASK_RECV_GET_ATTACHMENT: return 4;
	case TASK_RECV_GET_THUMBNAIL:  return 5;
	case TASK_RECV_DELETE_MESSAGE: return 6;
	case TASK_RECV_DELETE_GROUP:   return 9;
	case TASK_RECV_MARK_SEEN:      return 10;
	case TASK_RECV_MARK_USED:      return 12;
	case TASK_RECV_UPDATE_GROUP:   return 11;
	default:                       return 0;
	}
}

ReceiveWorker::ReceiveWorker(MsgApiCore *core)
	: WorkerBase("SceMsgApiReceive", 0x8000, core)
{
}

ReceiveWorker::~ReceiveWorker()
{
}

SceInt32 ReceiveWorker::CancelActiveTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra)
{
	SceInt32 req[4] = { taskId, 0, reason, extra };
	return m_core->m_ipmi->InvokeSync(8, req, sizeof(req), NULL, 0);
}

void ReceiveWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cb;
	sce_paf_memset(&cb, 0, sizeof(cb));
	cb.eventType = task->m_id;
	cb.taskId = task->m_type;

	SceInt32 *reqHeader = static_cast<SceInt32 *>(task->m_reqBuf);
	*reqHeader = task->m_id;

	switch (task->m_type) {
	case TASK_RECV_SYNC_ALL:
	case TASK_RECV_GET_ATTACHMENT:
	case TASK_RECV_GET_THUMBNAIL:
	case TASK_RECV_DELETE_GROUP:
	case TASK_RECV_MARK_SEEN:
	case TASK_RECV_UPDATE_GROUP: {
		SceUInt32 method = receiveIpmiMethodForTask(task->m_type);
		cb.result = m_core->m_ipmi->InvokeSync(method, task->m_reqBuf, task->m_reqSize, NULL, 0);
		m_core->InvokeCallback(&cb);
		break;
	}
	case TASK_RECV_SYNC_GROUP: {
		SceInt64 outGroupId = 0;
		SceUInt32 method = receiveIpmiMethodForTask(task->m_type);
		cb.result = m_core->m_ipmi->InvokeSync(method, task->m_reqBuf, task->m_reqSize,
						       &outGroupId, sizeof(outGroupId));
		cb.data = &outGroupId;
		cb.dataSize = sizeof(outGroupId);
		m_core->InvokeCallback(&cb);
		break;
	}
	case TASK_RECV_DELETE_MESSAGE: {
		SceUInt32 flags = (task->m_auxBuf != NULL)
			? *static_cast<SceUInt32 *>(task->m_auxBuf) : 0;
		bool reportProgress = (flags & 1) != 0;
		char replyBuf[24];
		sce_paf_memset(replyBuf, 0, sizeof(replyBuf));
		SceInt32 pollReqId = *reqHeader;
		struct ProgressReply {
			SceInt32 status;
			SceInt32 progress;
		} progReply;
		sce_paf_memset(&progReply, 0, sizeof(progReply));

		SceInt32 ret = 0;
		for (int attempt = 0; attempt < 2; ++attempt) {
			SceInt32 asyncReqId = -1;
			ret = m_core->m_ipmi->InvokeAsync(6, task->m_reqBuf, 24, &asyncReqId);
			if (ret == 0) {
				SceInt32 progRet = 0;
				for (;;) {
					if (reportProgress) {
						progRet = m_core->m_ipmi->InvokeSync(
							7, &pollReqId, sizeof(pollReqId),
							&progReply, sizeof(progReply));
						if (progRet == 0 && cb.count != progReply.progress) {
							cb.count = progReply.progress;
							cb.result = MSG_API_ERROR_INVALID_ARGUMENT;
							m_core->InvokeCallback(&cb);
						}
					}
					if (progRet == (SceInt32)0x80686210u ||
					    progRet == (SceInt32)0x80686212u) {
						ret = progRet;
						break;
					}
					SceUInt32 timeout = 200000;
					ret = m_core->m_ipmi->WaitAsyncResult(
						6, replyBuf, sizeof(replyBuf), &asyncReqId, &timeout);
					if (ret != MSG_API_ERROR_ALREADY_USED)
						break;
				}
			}
			if (ret != (SceInt32)0x80686210u)
				break;
		}
		if (ret == (SceInt32)0x80686210u)
			ret = (SceInt32)0x80686212u;
		cb.result = ret;
		m_core->InvokeCallback(&cb);
		break;
	}
	case TASK_RECV_MARK_USED: {
		struct UploadReq {
			SceInt32 taskId;
			SceInt32 padding;
			SceInt64 groupId;
			SceUInt64 imageId;
			char serverPath[256];
		};
		struct UploadAux {
			const void *data;
			SceSize size;
		};
		UploadReq *ureq = static_cast<UploadReq *>(task->m_reqBuf);
		const UploadAux *uaux = static_cast<const UploadAux *>(task->m_auxBuf);

		sce_paf_snprintf(ureq->serverPath, 255, "%s/%llu.jpg",
				 m_core->m_paths->GetServerWorkDir().c_str(),
				 ureq->imageId);
		paf::string localFile;
		AssignFormat(localFile, "%s/%llu.jpg",
			     m_core->m_paths->GetWorkDir().c_str(),
			     ureq->imageId);

		FileStream fs;
		if (!fs.Open(localFile.c_str(), FileStream::OPEN_WRITE_NEW)) {
			cb.result = 0;
			m_core->InvokeCallback(&cb);
			break;
		}
		SceInt32 written = fs.Write(uaux->data, uaux->size);
		if (written != static_cast<SceInt32>(uaux->size)) {
			cb.result = (SceInt32)0x8068620Du;
			break;
		}
		fs.Close();
		cb.result = m_core->m_ipmi->InvokeSync(12, ureq, 280, NULL, 0);
		FileRemove(paf::string(ureq->serverPath));
		m_core->InvokeCallback(&cb);
		break;
	}
	default:
		break;
	}
}

/* ---------------- SearchWorker ---------------- */

SearchWorker::SearchWorker(MsgApiCore *core)
	: WorkerBase("SceMsgApiSearch", 0x4000, core)
{
}

SearchWorker::~SearchWorker()
{
}

void SearchWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cb;
	sce_paf_memset(&cb, 0, sizeof(cb));
	cb.eventType = task->m_id;
	cb.taskId = task->m_type;

	if (task->m_type == TASK_SEARCH_GROUPS) {
		struct SearchGroupsAux {
			SceInt32 limit;
			SceInt32 padding;
			SceUInt64 filterFlags;
		};
		const SearchGroupsAux *aux = static_cast<const SearchGroupsAux *>(task->m_auxBuf);
		cb.result = m_core->m_db->GetGroups(aux->limit, aux->filterFlags, &cb);
		m_core->InvokeCallback(&cb);
	} else if (task->m_type == TASK_SEARCH_MESSAGES) {
		struct SearchMsgsAux {
			SceInt64 groupId;
			SceInt32 offset;
			SceInt32 limit;
			SceInt32 filterFlags;
			SceUInt32 stateMask;
			char npCommId[16];
		};
		const SearchMsgsAux *aux = static_cast<const SearchMsgsAux *>(task->m_auxBuf);
		SceInt64 kindMask = aux->groupId & GROUP_ID_KIND_MASK;
		if (kindMask == GROUP_ID_OFFER_MASK ||
		    kindMask == GROUP_ID_INVITE_MASK ||
		    kindMask == GROUP_ID_LOCAL_MASK ||
		    kindMask == GROUP_ID_SENT_MASK ||
		    kindMask == GROUP_ID_SMAPS_MASK) {
			cb.result = m_core->m_db->GetMessagesSpecial(
				aux->groupId, aux->offset, aux->limit,
				aux->filterFlags, aux->stateMask, aux->npCommId, &cb);
		} else {
			cb.result = m_core->m_db->GetMessagesRegular(
				aux->groupId, aux->offset, aux->limit,
				aux->filterFlags, aux->stateMask, &cb);
		}
		m_core->InvokeCallback(&cb);
	}
}

/* ---------------- SendWorker ---------------- */

SendWorker::SendWorker(MsgApiCore *core)
	: WorkerBase("SceMsgApiSend", 0x8000, core)
{
}

SendWorker::~SendWorker()
{
}

SceInt32 SendWorker::CancelActiveTask(SceInt32 taskId, SceInt32 reason, SceInt32 extra)
{
	SceInt32 req[4] = { taskId, 0, reason, extra };
	return m_core->m_ipmi->InvokeSync(16, req, sizeof(req), NULL, 0);
}

SceSize SendWorker::GetSourceSize(const MsgApiSendSource *src)
{
	if (src == NULL)
		return 0;
	if (src->sourceType == 1) {
		SceSize sz = 0;
		paf::string path(src->filePath);
		if (!FileExists(path, &sz))
			return 0;
		return sz;
	}
	if (src->sourceType == 2)
		return src->mem.size;
	return 0;
}

const char *SendWorker::GetMimeType(SceInt32 attachFileType)
{
	switch (attachFileType) {
	case ATTACH_TYPE_TXT:  return "text/plain";
	case ATTACH_TYPE_JPG:  return "image/jpeg";
	case ATTACH_TYPE_GIF:  return "image/gif";
	case ATTACH_TYPE_PNG:  return "image/png";
	case ATTACH_TYPE_BMP:  return "image/bmp";
	case ATTACH_TYPE_TIFF: return "image/tiff";
	case ATTACH_TYPE_MPO:  return "image/mpo";
	case ATTACH_TYPE_3GPP: return "audio/3gpp";
	case ATTACH_TYPE_ICS:  return "text/calendar";
	default:               return "application/octet-stream";
	}
}

void SendWorker::EscapeJsonUtf16(const wchar_t *src, SceSize len, wchar_t *dst)
{
	SceSize out = 0;
	for (SceSize i = 0; i < len; ++i) {
		wchar_t ch = src[i];
		switch (ch) {
		case L'"':
		case L'/':
		case L'\\':
			dst[out++] = L'\\';
			dst[out++] = ch;
			break;
		case L'\b':
		case L'\f':
			dst[out++] = L'\\';
			dst[out++] = L'f';
			break;
		case L'\n':
			dst[out++] = L'\\';
			dst[out++] = L'n';
			break;
		case L'\r':
			dst[out++] = L'\\';
			dst[out++] = L'r';
			break;
		case L'\t':
			dst[out++] = L'\\';
			dst[out++] = L't';
			break;
		default:
			dst[out++] = ch;
			break;
		}
	}
	dst[out] = L'\0';
}

static __attribute__((always_inline)) inline bool writeSourcePayload(const MsgApiSendSource *src, IStream *outStream)
{
	if (src->sourceType == 1) {
		FileStream fs;
		if (!fs.Open(src->filePath, FileStream::OPEN_READ))
			return false;
		char buf[4096];
		for (;;) {
			SceInt32 n = fs.Read(buf, sizeof(buf));
			if (n <= 0)
				break;
			if (outStream->Write(buf, static_cast<SceSize>(n)) != n)
				return false;
		}
		return true;
	}
	if (src->sourceType == 2 && src->mem.ptr != NULL && src->mem.size > 0) {
		return outStream->Write(src->mem.ptr, src->mem.size) ==
		       static_cast<SceInt32>(src->mem.size);
	}
	return true;
}

SceInt32 SendWorker::BuildGameDataMime(const MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				       IStream *outStream)
{
	if (req->sendMode != 3 || req->recipientCount == 0)
		return (SceInt32)0x8068620Cu;

	char *jsonBuf = static_cast<char *>(Alloc(3072));
	char *hdrBuf = static_cast<char *>(Alloc(0x4000));
	wchar_t *escBuf = static_cast<wchar_t *>(Alloc(2052));
	if (jsonBuf == NULL || hdrBuf == NULL || escBuf == NULL) {
		Free(jsonBuf);
		Free(hdrBuf);
		Free(escBuf);
		return (SceInt32)0x8068620Fu;
	}
	sce_paf_memset(jsonBuf, 0, 3072);
	sce_paf_memset(hdrBuf, 0, 0x4000);

	char *p = jsonBuf;
	char *end = jsonBuf + 3072;
	p += sce_paf_snprintf(p, static_cast<size_t>(end - p), "{\"to\":[");
	for (SceUInt64 i = 0; i < req->recipientCount; ++i) {
		if (sce_paf_strlen(req->recipients[i]) == 0) {
			Free(jsonBuf);
			Free(hdrBuf);
			Free(escBuf);
			return (SceInt32)0x8068620Cu;
		}
		p += sce_paf_snprintf(p, static_cast<size_t>(end - p),
				      (i == 0) ? "\"%s\"" : ",\"%s\"", req->recipients[i]);
	}

	sce_paf_memset(escBuf, 0, 2052);
	EscapeJsonUtf16(req->body, sce_paf_wcslen(req->body), escBuf);
	paf::string bodyUtf8 = Utf16ToUtf8(paf::wstring(escBuf));

	sce_paf_memset(escBuf, 0, 2052);
	EscapeJsonUtf16(aux->titleName, sce_paf_wcslen(aux->titleName), escBuf);
	paf::string titleUtf8 = Utf16ToUtf8(paf::wstring(escBuf));

	sce_paf_snprintf(
		p, static_cast<size_t>(end - p),
		"],\"item\":{\"message\":\"%s\",\"gameDataDetail\":{\"dataName\":\" \","
		"\"dataDescription\":\" \",\"expireMinutes\":\"%llu\","
		"\"availablePlatforms\":[\"PSVITA\"],\"npTitleDetail\":{"
		"\"npTitleId\":\"%s_00\",\"npTitleName\":\"%s\","
		"\"npCommunicationId\":\"%s\",\"contentId\":\"%s\"}}}}",
		bodyUtf8.c_str(), aux->expireMinutes,
		aux->titleId, titleUtf8.c_str(), aux->npCommId, aux->contentId);

	SceSize jsonLen = sce_paf_strlen(jsonBuf);
	int n = sce_paf_snprintf(
		hdrBuf, 0x4000,
		"--%s\r\nContent-Type: application/json; charset=utf-8\r\n"
		"Content-Description: message\r\nContent-Length: %u\r\n\r\n%s",
		req->boundary, static_cast<unsigned int>(jsonLen), jsonBuf);
	outStream->Write(hdrBuf, static_cast<SceSize>(n));

	SceSize attachLen = GetSourceSize(&aux->attachment);
	if (attachLen > 0) {
		n = sce_paf_snprintf(
			hdrBuf, 0x4000,
			"\r\n--%s\r\nContent-Type: application/octet-stream\r\n"
			"Content-Disposition: attachment\r\n"
			"Content-Description: game-data-binary-0\r\n"
			"Content-Length: %u\r\n\r\n",
			req->boundary, static_cast<unsigned int>(attachLen));
		outStream->Write(hdrBuf, static_cast<SceSize>(n));
		writeSourcePayload(&aux->attachment, outStream);
	}

	SceSize iconLen = GetSourceSize(&aux->indexIcon);
	if (iconLen > 0) {
		n = sce_paf_snprintf(
			hdrBuf, 0x4000,
			"\r\n--%s\r\nContent-Type: %s\r\n"
			"Content-Disposition: attachment\r\n"
			"Content-Description: index-icon-0\r\n"
			"Content-Transfer-Encoding: binary\r\n"
			"Content-Length: %u\r\n\r\n",
			req->boundary, GetMimeType(aux->indexIcon.attachFileType),
			static_cast<unsigned int>(iconLen));
		outStream->Write(hdrBuf, static_cast<SceSize>(n));
		writeSourcePayload(&aux->indexIcon, outStream);
	}

	n = sce_paf_snprintf(hdrBuf, 0x4000, "\r\n--%s--\r\n", req->boundary);
	outStream->Write(hdrBuf, static_cast<SceSize>(n));

	Free(jsonBuf);
	Free(hdrBuf);
	Free(escBuf);
	return 0;
}

SceInt32 SendWorker::BuildInviteMime(const MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				     IStream *outStream, const paf::string &selfOnlineId)
{
	(void)selfOnlineId;
	if (req->sendMode != 3 || req->recipientCount == 0)
		return (SceInt32)0x8068620Cu;

	char *jsonBuf = static_cast<char *>(Alloc(3072));
	char *hdrBuf = static_cast<char *>(Alloc(0x4000));
	wchar_t *escBuf = static_cast<wchar_t *>(Alloc(2052));
	if (jsonBuf == NULL || hdrBuf == NULL || escBuf == NULL) {
		Free(jsonBuf);
		Free(hdrBuf);
		Free(escBuf);
		return (SceInt32)0x8068620Fu;
	}
	sce_paf_memset(jsonBuf, 0, 3072);
	sce_paf_memset(hdrBuf, 0, 0x4000);

	bool isParty = (sce_paf_strcmp(aux->titleId, "NPXS10001") == 0);
	char *p = jsonBuf;
	char *end = jsonBuf + 3072;
	p += sce_paf_snprintf(p, static_cast<size_t>(end - p), "{\"to\":[");
	for (SceUInt64 i = 0; i < req->recipientCount; ++i) {
		if (sce_paf_strlen(req->recipients[i]) == 0) {
			Free(jsonBuf);
			Free(hdrBuf);
			Free(escBuf);
			return (SceInt32)0x8068620Cu;
		}
		p += sce_paf_snprintf(p, static_cast<size_t>(end - p),
				      (i == 0) ? "\"%s\"" : ",\"%s\"", req->recipients[i]);
	}

	sce_paf_memset(escBuf, 0, 2052);
	EscapeJsonUtf16(req->body, sce_paf_wcslen(req->body), escBuf);
	paf::string bodyUtf8 = Utf16ToUtf8(paf::wstring(escBuf));

	sce_paf_memset(escBuf, 0, 2052);
	EscapeJsonUtf16(aux->titleName, sce_paf_wcslen(aux->titleName), escBuf);
	paf::string titleUtf8 = Utf16ToUtf8(paf::wstring(escBuf));

	const char *availPlats = (isParty || (aux->targetPlatformFlags & PLATFORM_PS4))
		? "[\"PSVITA\",\"PS4\"]" : "[\"PSVITA\"]";
	sce_paf_snprintf(
		p, static_cast<size_t>(end - p),
		"],\"availablePlatforms\":%s,\"message\":\"%s\",\"expiredMinutes\":%llu,"
		"\"npTitleDetail\":{\"npTitleId\":\"%s_00\",\"npTitleName\":\"%s\","
		"\"npCommunicationId\":\"%s\",\"contentId\":\"%s\"}}",
		availPlats, bodyUtf8.c_str(), aux->expireMinutes,
		aux->titleId, titleUtf8.c_str(), aux->npCommId, aux->contentId);

	SceSize jsonLen = sce_paf_strlen(jsonBuf);
	int n = sce_paf_snprintf(
		hdrBuf, 0x4000,
		"--%s\r\nContent-Type: application/json; charset=utf-8\r\n"
		"Content-Description: invitation-request\r\nContent-Length: %u\r\n\r\n%s",
		req->boundary, static_cast<unsigned int>(jsonLen), jsonBuf);
	outStream->Write(hdrBuf, static_cast<SceSize>(n));

	SceSize attachLen = GetSourceSize(&aux->attachment);
	if (attachLen > 0) {
		n = sce_paf_snprintf(
			hdrBuf, 0x4000,
			"\r\n--%s\r\nContent-Type: application/octet-stream\r\n"
			"Content-Description: invitation-data\r\n"
			"Content-Length: %u\r\n\r\n",
			req->boundary, static_cast<unsigned int>(attachLen));
		outStream->Write(hdrBuf, static_cast<SceSize>(n));
		writeSourcePayload(&aux->attachment, outStream);
	}

	SceSize iconLen = GetSourceSize(&aux->indexIcon);
	if (iconLen > 0) {
		n = sce_paf_snprintf(
			hdrBuf, 0x4000,
			"\r\n--%s\r\nContent-Type: %s\r\n"
			"Content-Description: invitation-indexIcon\r\n"
			"Content-Length: %u\r\n\r\n",
			req->boundary, GetMimeType(aux->indexIcon.attachFileType),
			static_cast<unsigned int>(iconLen));
		outStream->Write(hdrBuf, static_cast<SceSize>(n));
		writeSourcePayload(&aux->indexIcon, outStream);
	}

	n = sce_paf_snprintf(hdrBuf, 0x4000, "\r\n--%s--\r\n", req->boundary);
	outStream->Write(hdrBuf, static_cast<SceSize>(n));

	Free(jsonBuf);
	Free(hdrBuf);
	Free(escBuf);
	return 0;
}

SceInt32 SendWorker::BuildMessageMime(const MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				      IStream *outStream, const paf::string &selfOnlineId)
{
	char *jsonBuf = static_cast<char *>(Alloc(3072));
	char *hdrBuf = static_cast<char *>(Alloc(0x4000));
	wchar_t *escBuf = static_cast<wchar_t *>(Alloc(2052));
	if (jsonBuf == NULL || hdrBuf == NULL || escBuf == NULL) {
		Free(jsonBuf);
		Free(hdrBuf);
		Free(escBuf);
		return (SceInt32)0x8068620Fu;
	}
	sce_paf_memset(jsonBuf, 0, 3072);
	sce_paf_memset(hdrBuf, 0, 0x4000);

	sce_paf_memset(escBuf, 0, 2052);
	EscapeJsonUtf16(req->body, sce_paf_wcslen(req->body), escBuf);
	paf::string bodyUtf8 = Utf16ToUtf8(paf::wstring(escBuf));

	sce_paf_memset(escBuf, 0, 2052);
	EscapeJsonUtf16(req->groupName, sce_paf_wcslen(req->groupName), escBuf);
	paf::string groupNameUtf8 = Utf16ToUtf8(paf::wstring(escBuf));

	if (req->sendMode == 1) {
		sce_paf_snprintf(
			jsonBuf, 3072,
			"{\"message\":{\"messageKind\":%d, \"fakeMessageUid\":%llu,\"body\":\"%s\"}}",
			static_cast<int>(req->messageKind), req->fakeMessageUid, bodyUtf8.c_str());
	} else if (req->sendMode == 2 || req->sendMode == 3) {
		char *p = jsonBuf;
		char *end = jsonBuf + 3072;
		p += sce_paf_snprintf(p, static_cast<size_t>(end - p), "{\"to\":[");
		bool first = true;
		for (SceUInt64 i = 0; i < req->recipientCount; ++i) {
			if (sce_paf_strlen(req->recipients[i]) == 0)
				continue;
			if (!selfOnlineId.empty() &&
			    sce_paf_strcmp(req->recipients[i], selfOnlineId.c_str()) == 0)
				continue;
			p += sce_paf_snprintf(p, static_cast<size_t>(end - p),
					      first ? "\"%s\"" : ",\"%s\"", req->recipients[i]);
			first = false;
		}
		if (req->messageKind == 8) {
			sce_paf_memset(escBuf, 0, 2052);
			EscapeJsonUtf16(aux->titleName, sce_paf_wcslen(aux->titleName), escBuf);
			paf::string titleUtf8 = Utf16ToUtf8(paf::wstring(escBuf));
			sce_paf_snprintf(
				p, static_cast<size_t>(end - p),
				"],\"message\":{\"messageKind\":%u,\"body\":\"%s\","
				"\"expireMinutes\":%llu,\"npTitleDetail\":{"
				"\"npTitleId\":\"%s_00\",\"npTitleName\":\"%s\","
				"\"npCommunicationId\":\"%s\",\"contentId\":\"%s\"}}}",
				static_cast<unsigned int>(req->messageKind),
				bodyUtf8.c_str(), aux->expireMinutes,
				aux->titleId, titleUtf8.c_str(), aux->npCommId, aux->contentId);
		} else {
			paf::string grpPart;
			if (!groupNameUtf8.empty()) {
				grpPart = "\"messageGroupName\":\"";
				grpPart += groupNameUtf8.c_str();
				grpPart += "\",";
			}
			sce_paf_snprintf(
				p, static_cast<size_t>(end - p),
				"],%s\"message\":{\"messageKind\":%u, \"fakeMessageUid\":%llu,\"body\":\"%s\"}}",
				grpPart.c_str(), static_cast<unsigned int>(req->messageKind),
				req->fakeMessageUid, bodyUtf8.c_str());
		}
	}

	SceSize jsonLen = sce_paf_strlen(jsonBuf);
	int n = sce_paf_snprintf(
		hdrBuf, 0x4000,
		"--%s\r\nContent-Type: application/json; charset=utf-8\r\n"
		"Content-Description: message\r\nContent-Length: %u\r\n\r\n%s",
		req->boundary, static_cast<unsigned int>(jsonLen), jsonBuf);
	outStream->Write(hdrBuf, static_cast<SceSize>(n));

	SceSize attachLen = GetSourceSize(&aux->attachment);
	if (attachLen > 0) {
		const char *desc = "image-data-0";
		if (req->messageKind == 8)
			desc = "store-url-0";
		else if (req->messageKind == 1011)
			desc = "voice-data-0";
		else if (req->messageKind == 1012)
			desc = "calendar-data-0";

		char mimeStr[32];
		sce_paf_snprintf(mimeStr, sizeof(mimeStr), "%s",
				 GetMimeType(aux->attachment.attachFileType));
		char extraHdr[64];
		extraHdr[0] = '\0';
		if (req->messageKind == 1011) {
			sce_paf_snprintf(extraHdr, sizeof(extraHdr),
					 "Content-Voice-Data-Playback-Time: %u\r\n",
					 static_cast<unsigned int>(aux->attachment.voiceSeconds));
		}

		n = sce_paf_snprintf(
			hdrBuf, 0x4000,
			"\r\n--%s\r\nContent-Type: %s\r\n"
			"Content-Disposition: attachment\r\n"
			"Content-Description: %s\r\n"
			"Content-Transfer-Encoding: binary\r\n"
			"Content-Length: %u\r\n%s\r\n",
			req->boundary, mimeStr, desc,
			static_cast<unsigned int>(attachLen), extraHdr);
		outStream->Write(hdrBuf, static_cast<SceSize>(n));
		writeSourcePayload(&aux->attachment, outStream);
	}

	SceSize iconLen = GetSourceSize(&aux->indexIcon);
	if (iconLen > 0) {
		n = sce_paf_snprintf(
			hdrBuf, 0x4000,
			"\r\n--%s\r\nContent-Type: %s\r\n"
			"Content-Disposition: attachment\r\n"
			"Content-Description: index-icon-0\r\n"
			"Content-Transfer-Encoding: binary\r\n"
			"Content-Length: %u\r\n\r\n",
			req->boundary, GetMimeType(aux->indexIcon.attachFileType),
			static_cast<unsigned int>(iconLen));
		outStream->Write(hdrBuf, static_cast<SceSize>(n));
		writeSourcePayload(&aux->indexIcon, outStream);
	}

	n = sce_paf_snprintf(hdrBuf, 0x4000, "\r\n--%s--\r\n", req->boundary);
	outStream->Write(hdrBuf, static_cast<SceSize>(n));

	Free(jsonBuf);
	Free(hdrBuf);
	Free(escBuf);
	return 0;
}

void SendWorker::SendWithProgress(SceUInt32 methodId, const void *reqBuf, SceSize reqSize,
				  MsgApiCallbackData *cbData)
{
	SceInt32 taskId = cbData->eventType;
	struct SendProgReply {
		SceInt32 status;
		SceInt32 progress;
	} progReply;
	sce_paf_memset(&progReply, 0, sizeof(progReply));

	struct SendDoneReply {
		SceInt64 groupId;
		char sentMsgId[104];
	} doneReply;
	sce_paf_memset(&doneReply, 0, sizeof(doneReply));

	SceInt32 asyncReqId = -1;
	SceInt32 ret = m_core->m_ipmi->InvokeAsync(methodId, reqBuf, reqSize, &asyncReqId);
	if (ret == 0) {
		for (;;) {
			SceInt32 progRet = m_core->m_ipmi->InvokeSync(
				15, &taskId, sizeof(taskId), &progReply, sizeof(progReply));
			if (progRet == 0 && cbData->count != progReply.progress &&
			    progReply.progress > 0 && progReply.progress < 100) {
				cbData->count = progReply.progress;
				cbData->result = MSG_API_ERROR_INVALID_ARGUMENT;
				m_core->InvokeCallback(cbData);
			}
			if (progRet == (SceInt32)0x80686210u ||
			    progRet == (SceInt32)0x80686212u) {
				ret = progRet;
				break;
			}
			SceUInt32 timeout = 200000;
			ret = m_core->m_ipmi->WaitAsyncResult(
				methodId, &doneReply, sizeof(doneReply), &asyncReqId, &timeout);
			if (ret != MSG_API_ERROR_ALREADY_USED)
				break;
		}
	}
	if (ret == (SceInt32)0x80686210u)
		ret = (SceInt32)0x80686212u;
	cbData->result = ret;
	cbData->data = &doneReply;
	cbData->dataSize = sizeof(doneReply);
	m_core->InvokeCallback(cbData);
}

void SendWorker::ExecuteSend(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
			     MsgApiCallbackData *cbData)
{
	sce_paf_snprintf(req->requestFilePath, 255, "%s/sendRequestData.bin",
			 m_core->m_paths->GetServerWorkDir().c_str());
	paf::string localReqFile;
	AssignFormat(localReqFile, "%s/sendRequestData.bin",
		     m_core->m_paths->GetWorkDir().c_str());

	sce_paf_memset(req->boundary, 0, sizeof(req->boundary));
	static const char kBoundaryChars[] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890'+_-.";
	SceUInt64 tick = GetCurrentTick();
	sce_paf_srand(static_cast<unsigned int>(tick));
	for (int i = 0; i < 48; ++i) {
		SceUInt32 t = sceKernelGetProcessTimeLow();
		req->boundary[i] = kBoundaryChars[(static_cast<unsigned int>(sce_paf_rand()) + t) % 67];
	}
	req->boundary[48] = '\0';

	FileStream fs;
	if (!fs.Open(localReqFile.c_str(), FileStream::OPEN_WRITE_NEW)) {
		cbData->result = (SceInt32)0x8068620Du;
		m_core->InvokeCallback(cbData);
		return;
	}

	SceInt32 buildRet = (SceInt32)0x8068620Cu;
	SceUInt32 kind = req->messageKind;
	if (kind == 1 || kind == 3 || kind == 8 || kind == 9 || kind == 1011 || kind == 1012) {
		buildRet = BuildMessageMime(req, aux, &fs, m_core->GetSelfOnlineId());
	} else if (kind == 4) {
		buildRet = BuildInviteMime(req, aux, &fs, m_core->GetSelfOnlineId());
	} else if (kind == 7) {
		(void)m_core->GetSelfOnlineId();
		buildRet = BuildGameDataMime(req, aux, &fs);
	}

	if (buildRet != 0) {
		cbData->result = buildRet;
		m_core->InvokeCallback(cbData);
		return;
	}

	fs.Close();
	SendWithProgress(14, req, sizeof(*req), cbData);
}

void SendWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cb;
	sce_paf_memset(&cb, 0, sizeof(cb));
	cb.eventType = task->m_id;
	cb.taskId = task->m_type;

	SceInt32 *reqHeader = static_cast<SceInt32 *>(task->m_reqBuf);
	*reqHeader = task->m_id;

	if (task->m_type == TASK_SEND_MESSAGE) {
		ExecuteSend(static_cast<MsgApiSendIpmiReq *>(task->m_reqBuf),
			    static_cast<const MsgApiSendAuxData *>(task->m_auxBuf),
			    &cb);
	} else if (task->m_type == TASK_SEND_INVITE) {
		SendWithProgress(18, task->m_reqBuf, task->m_reqSize, &cb);
	} else if (task->m_type == TASK_SEND_GAMEDATA) {
		cb.result = m_core->m_ipmi->InvokeSync(19, task->m_reqBuf, 4, NULL, 0);
		m_core->InvokeCallback(&cb);
	}
}

} /* namespace msg_api */
