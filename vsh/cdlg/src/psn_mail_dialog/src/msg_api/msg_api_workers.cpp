/*
 * Implementation of msg_api::PathConfig, MsgApiTask, WorkerBase,
 * MasterWorker, ReceiveWorker, SearchWorker, and SendWorker.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/processmgr.h>
#include <kernel/appmgr.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "msg_api_workers.h"
#include "msg_api_core.h"
#include "msg_api_db.h"
#include "msg_api_ipmi.h"
#include "msg_api_util.h"

namespace msg_api {

PathConfig::~PathConfig()
{
#ifndef PSM_PROXY_BUILD
	if (m_workMount.drive_id[0] != '\0')
		sceAppMgrUmount(m_workMount.drive_id);
	if (m_appDataMount.drive_id[0] != '\0')
		sceAppMgrUmount(m_appDataMount.drive_id);
#endif
}

PathConfig::PathConfig(MsgApiCore *core)
	: m_core(core)
{
	sceAppMgrWorkDirMount(201, &m_workMount);
	sceAppMgrAppDataMount(102, &m_appDataMount);
	AssignFormat(m_dbPath, "%s/messages.db", m_appDataMount.drive_id);
	AssignFormat(m_attachDir, "%s/attach/", m_appDataMount.drive_id);
	AssignFormat(m_thumbDir, "%s/thumbnail/", m_appDataMount.drive_id);
}

/* The server names its side of the work directory; ours is below the same mount */
SceInt32 PathConfig::SetBasePath(const char *serverPath)
{
	m_serverWorkDir = serverPath;
	m_workDir = m_workMount.drive_id;
	m_workDir.append(m_serverWorkDir.substr(sce_paf_strlen("ur0:temp/attach"), (size_t)-1));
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
	if (m_reqBuf != NULL)
		sce_paf_free(m_reqBuf);
	if (m_auxBuf != NULL)
		sce_paf_free(m_auxBuf);
}

/* ---------------- MasterWorker ---------------- */

MasterWorker::MasterWorker(MsgApiCore *core)
	: WorkerBase(core, "SceMsgApiMaster", 0x1000)
{
}

MasterWorker::~MasterWorker()
{
}

void MasterWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cbData;
	sce_paf_memset(&cbData, 0, sizeof(cbData));
	cbData.taskId = task->m_id;
	cbData.eventType = task->m_type;

	switch (task->m_type) {
	case TASK_MASTER_CANCEL_NOTIFY: {
		const CanceledTask *aux = static_cast<const CanceledTask *>(task->m_auxBuf);
		cbData.eventType = aux->type;
		cbData.taskId = aux->id;
		cbData.result = MSG_API_ERROR_CANCELED;
		m_core->InvokeCallback(&cbData);
		break;
	}
	case TASK_MASTER_DB_CORRUPT: {
		char userDir[33];
		char dbPath[200];
		SceInt32 reply;
		sce_paf_memset(userDir, 0, sizeof(userDir));
		sceAppMgrGetUserDirPath(1, userDir, sizeof(userDir));
		sce_paf_memset(dbPath, 0, sizeof(dbPath));
		sce_paf_snprintf(dbPath, sizeof(dbPath), "%s/psnmsg/messages.db", userDir);
		m_core->m_ipmi->InvokeSync(8208, dbPath, sizeof(dbPath), &reply, sizeof(reply));
		break;
	}
	default:
		break;
	}
}

/* ---------------- ReceiveWorker ---------------- */

static inline SceUInt32 receiveMethod(SceInt32 taskType)
{
	switch (taskType) {
	case TASK_RECV_SYNC:                return 2;
	case TASK_RECV_ADD_MEMBERS:         return 3;
	case TASK_RECV_LEAVE_GROUP:         return 4;
	case TASK_RECV_UPDATE_GROUP_NAME:   return 5;
	case TASK_RECV_DOWNLOAD_ATTACHMENT: return 6;
	case TASK_RECV_SET_FLAGS:           return 9;
	case TASK_RECV_SET_FLAGS_MULTI:     return 10;
	case TASK_RECV_UPLOAD_THUMBNAIL:    return 12;
	case TASK_RECV_DELETE_MESSAGE:      return 11;
	default:                            return 0;
	}
}

/* Cancel request of the receive (8) and send (16) methods */
struct CancelReq {
	SceInt32 taskId;
	SceUInt64 flags;
};

/* Transfer progress reply of methods 7 and 15 */
struct ProgressReply {
	SceInt32 status;
	SceInt32 progress;
};

ReceiveWorker::ReceiveWorker(MsgApiCore *core)
	: WorkerBase(core, "SceMsgApiReceive", 0x8000)
{
}

ReceiveWorker::~ReceiveWorker()
{
}

SceInt32 ReceiveWorker::CancelActiveTask(SceInt32 taskId, SceUInt64 flags)
{
	CancelReq req;
	req.taskId = taskId;
	req.flags = flags;
	return m_core->m_ipmi->InvokeSync(8, &req, sizeof(req), NULL, 0);
}

void ReceiveWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cbData;
	sce_paf_memset(&cbData, 0, sizeof(cbData));
	cbData.taskId = task->m_id;
	cbData.eventType = task->m_type;

	void *aux = task->m_auxBuf;
	void *req = task->m_reqBuf;
	SceSize reqSize = task->m_reqSize;
	*static_cast<SceInt32 *>(req) = cbData.taskId;

	switch (cbData.eventType) {
	case TASK_RECV_SYNC:
	case TASK_RECV_LEAVE_GROUP:
	case TASK_RECV_UPDATE_GROUP_NAME:
	case TASK_RECV_SET_FLAGS:
	case TASK_RECV_SET_FLAGS_MULTI:
	case TASK_RECV_DELETE_MESSAGE:
		cbData.result = m_core->m_ipmi->InvokeSync(receiveMethod(cbData.eventType), req,
							   reqSize, NULL, 0);
		m_core->InvokeCallback(&cbData);
		break;
	case TASK_RECV_ADD_MEMBERS: {
		SceInt64 reply;
		sce_paf_memset(&reply, 0, sizeof(reply));
		cbData.result = m_core->m_ipmi->InvokeSync(receiveMethod(cbData.eventType), req,
							   reqSize, &reply, sizeof(reply));
		SceInt64 groupId;
		sce_paf_memset(&groupId, 0, sizeof(groupId));
		groupId = reply;
		cbData.data = &groupId;
		cbData.dataSize = sizeof(groupId);
		m_core->InvokeCallback(&cbData);
		break;
	}
	case TASK_RECV_DOWNLOAD_ATTACHMENT: {
		bool notifyProgress = (*static_cast<SceUInt32 *>(aux) & 1) != 0;
		char reply[24];
		SceInt32 progressReq;
		ProgressReply progress;
		sce_paf_memset(reply, 0, sizeof(reply));
		sce_paf_memset(&progressReq, 0, sizeof(progressReq));
		sce_paf_memset(&progress, 0, sizeof(progress));
		progressReq = *static_cast<SceInt32 *>(req);

		IpmiClient *ipmi = m_core->m_ipmi;
		SceUInt32 timeout = 200000;
		for (int retry = 0;; retry = 1) {
			ScopedLock lock(&ipmi->m_callSema);
			SceInt32 reqId;
			SceInt32 ret = ipmi->InvokeAsync(6, req, 24, &reqId);
			if (ret == 0) {
				SceInt32 progressRet = 0;
				do {
					if (notifyProgress) {
						progressRet = ipmi->InvokeSync(7, &progressReq,
									       sizeof(progressReq),
									       &progress,
									       sizeof(progress));
						if (progressRet == 0 &&
						    cbData.count != progress.progress) {
							cbData.count = progress.progress;
							cbData.result = MSG_API_ERROR_IN_PROGRESS;
							m_core->InvokeCallback(&cbData);
						}
					}
					if (progressRet == MSG_API_ERROR_IPMI ||
					    progressRet == MSG_API_ERROR_IPMI_REQUEST_FAILED) {
						ret = progressRet;
						break;
					}
					timeout = 200000;
					ret = ipmi->WaitAsyncResultLocked(6, reply, sizeof(reply),
									  &reqId, &timeout);
				} while (ret == MSG_API_ERROR_IPMI_WAIT_TIMEOUT);
			}
			if (ret != MSG_API_ERROR_IPMI || retry != 0) {
				if (ret == MSG_API_ERROR_IPMI)
					ret = MSG_API_ERROR_IPMI_REQUEST_FAILED;
				cbData.result = ret;
				m_core->InvokeCallback(&cbData);
				break;
			}
		}
		break;
	}
	case TASK_RECV_UPLOAD_THUMBNAIL: {
		const ThumbnailData *thumbnail = static_cast<const ThumbnailData *>(aux);
		ThumbnailReq *thumbnailReq = static_cast<ThumbnailReq *>(req);
		PathConfig *paths = m_core->m_paths;
		sce_paf_snprintf(thumbnailReq->serverPath, 255, "%s/%llu.jpg",
				 paths->GetServerWorkDir().c_str(), thumbnailReq->msgId);
		cbData.result = 0;
		paf::string path;
		AssignFormat(path, "%s/%llu.jpg", paths->GetWorkDir().c_str(), thumbnailReq->msgId);

		FileStream file;
		if (!file.Open(path.c_str(), FileStream::OPEN_WRITE_NEW)) {
			m_core->InvokeCallback(&cbData);
			break;
		}
		SceInt32 written = file.Write(thumbnail->data, thumbnail->size);
		if (written != static_cast<SceInt32>(thumbnail->size)) {
			cbData.result = MSG_API_ERROR_FILE_IO;
			break;
		}
		file.Close();
		if (written != static_cast<SceInt32>(thumbnail->size)) {
			m_core->InvokeCallback(&cbData);
			break;
		}
		cbData.result = m_core->m_ipmi->InvokeSync(12, thumbnailReq, sizeof(*thumbnailReq),
							   NULL, 0);
		FileRemove(thumbnailReq->serverPath);
		m_core->InvokeCallback(&cbData);
		break;
	}
	default:
		break;
	}
}

/* ---------------- SearchWorker ---------------- */

SearchWorker::SearchWorker(MsgApiCore *core)
	: WorkerBase(core, "SceMsgApiSearch", 0x4000)
{
}

SearchWorker::~SearchWorker()
{
}

void SearchWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cbData;
	sce_paf_memset(&cbData, 0, sizeof(cbData));
	cbData.taskId = task->m_id;
	cbData.eventType = task->m_type;

	void *aux = task->m_auxBuf;
	switch (cbData.eventType) {
	case TASK_SEARCH_GROUPS: {
		const SearchGroupsParam *param = static_cast<const SearchGroupsParam *>(aux);
		cbData.result = m_core->m_db->GetGroups(param->limit, param->filterFlags, &cbData);
		m_core->InvokeCallback(&cbData);
		break;
	}
	case TASK_SEARCH_MESSAGES: {
		const SearchMessagesParam *param = static_cast<const SearchMessagesParam *>(aux);
		SceInt64 kind = param->groupId & GROUP_ID_KIND_MASK;
		if (kind == GROUP_ID_OFFER_MASK || kind == GROUP_ID_INVITE_MASK ||
		    kind == GROUP_ID_LOCAL_MASK || kind == GROUP_ID_SENT_MASK ||
		    kind == GROUP_ID_SMAPS_MASK) {
			cbData.result = m_core->m_db->GetMessagesSpecial(
				param->groupId, param->filterFlags, param->npCommId,
				param->limit, param->offset, &cbData);
		} else {
			cbData.result = m_core->m_db->GetMessagesRegular(
				param->groupId, param->filterFlags, param->npCommId,
				param->limit, param->offset, &cbData);
		}
		m_core->InvokeCallback(&cbData);
		break;
	}
	default:
		break;
	}
}

/* ---------------- SendWorker ---------------- */

SendWorker::SendWorker(MsgApiCore *core)
	: WorkerBase(core, "SceMsgApiSend", 0x8000)
{
}

SendWorker::~SendWorker()
{
}

SceInt32 SendWorker::CancelActiveTask(SceInt32 taskId, SceUInt64 flags)
{
	CancelReq req;
	req.taskId = taskId;
	req.flags = flags;
	return m_core->m_ipmi->InvokeSync(16, &req, sizeof(req), NULL, 0);
}

/* Reply of the send methods 14 and 18 */
struct SendReply {
	char reserved[8];
	SceInt64 groupId;
	char messageId[104];
};

/* Payload of the send completion callback */
struct SendResult {
	SceInt64 groupId;
	char messageId[104];
};

void SendWorker::SendWithProgress(SceUInt32 methodId, const void *reqBuf, SceSize reqSize,
				  MsgApiCallbackData *cbData)
{
	SceInt32 progressReq;
	ProgressReply progress;
	SendReply reply;
	sce_paf_memset(&progressReq, 0, sizeof(progressReq));
	sce_paf_memset(&progress, 0, sizeof(progress));
	IpmiClient *ipmi = m_core->m_ipmi;
	progressReq = cbData->taskId;
	SceUInt32 timeout = 200000;

	ScopedLock lock(&ipmi->m_callSema);
	SceInt32 reqId;
	SceInt32 ret = ipmi->InvokeAsync(methodId, reqBuf, reqSize, &reqId);
	if (ret == 0) {
		do {
			ret = ipmi->InvokeSync(15, &progressReq, sizeof(progressReq),
					       &progress, sizeof(progress));
			if (ret == 0 && cbData->count != progress.progress &&
			    progress.progress > 0 && progress.progress < 100) {
				cbData->count = progress.progress;
				cbData->result = MSG_API_ERROR_IN_PROGRESS;
				m_core->InvokeCallback(cbData);
			}
			if (ret == MSG_API_ERROR_IPMI || ret == MSG_API_ERROR_IPMI_REQUEST_FAILED)
				break;
			timeout = 200000;
			ret = ipmi->WaitAsyncResultLocked(methodId, &reply, sizeof(reply),
							  &reqId, &timeout);
		} while (ret == MSG_API_ERROR_IPMI_WAIT_TIMEOUT);
	}

	SendResult result;
	sce_paf_memset(&result, 0, sizeof(result));
	if (ret == 0) {
		cbData->count = 100;
		cbData->result = MSG_API_ERROR_IN_PROGRESS;
		m_core->InvokeCallback(cbData);
		result.groupId = reply.groupId;
		sce_paf_strncpy(result.messageId, reply.messageId, 101);
		cbData->data = &result;
		cbData->dataSize = sizeof(result);
	}
	cbData->result = ret;
	cbData->count = 0;
	m_core->InvokeCallback(cbData);
}

SceSize SendWorker::GetSourceSize(const MsgApiSendSource *src)
{
	SceSize size = 0;
	switch (src->sourceType) {
	case 1:
		if (!FileExists(src->filePath, &size))
			return 0;
		break;
	case 2:
		size = src->mem.size;
		break;
	default:
		break;
	}
	return size;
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

/* dst is zero-filled by the callers; backspace is written as \f, as Sony does */
void SendWorker::EscapeJsonUtf16(const wchar_t *src, SceSize len, wchar_t *dst)
{
	SceSize out = 0;
	for (SceSize i = 0; i < len; ++i) {
		switch (src[i]) {
		case L'"':
		case L'/':
		case L'\\':
			dst[out++] = L'\\';
			dst[out++] = src[i];
			break;
		case L'\r':
			dst[out++] = L'\\';
			dst[out++] = L'r';
			break;
		case L'\n':
			dst[out++] = L'\\';
			dst[out++] = L'n';
			break;
		case L'\t':
			dst[out++] = L'\\';
			dst[out++] = L't';
			break;
		case L'\f':
			dst[out++] = L'\\';
			dst[out++] = L'f';
			break;
		case L'\b':
			dst[out++] = L'\\';
			dst[out++] = L'f';
			break;
		default:
			dst[out++] = src[i];
			break;
		}
	}
}

static const SceSize MIME_BUFFER_SIZE = 0x4000;
static const SceSize JSON_BUFFER_SIZE = 0xC00;
static const SceSize ESCAPE_BUFFER_LENGTH = 1025;

static inline bool writeText(IStream *stream, const char *text)
{
	return stream->Write(text, sce_paf_strlen(text)) ==
	       static_cast<SceInt32>(sce_paf_strlen(text));
}

/* Copies a source into the request; buf is MIME_BUFFER_SIZE bytes of scratch memory */
static inline bool writeSource(IStream *stream, const MsgApiSendSource *src, char *buf)
{
	switch (src->sourceType) {
	case 1: {
		FileStream file;
		if (file.Open(src->filePath, FileStream::OPEN_READ)) {
			SceInt32 size;
			while ((size = file.Read(buf, MIME_BUFFER_SIZE)) != 0) {
				if (stream->Write(buf, size) != size)
					return false;
			}
		}
		break;
	}
	case 2:
		if (stream->Write(src->mem.ptr, src->mem.size) !=
		    static_cast<SceInt32>(src->mem.size))
			return false;
		break;
	default:
		break;
	}
	return true;
}

SceInt32 SendWorker::BuildGameDataMime(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				       IStream *outStream, const paf::string &selfOnlineId)
{
	(void)selfOnlineId;
	if (req->sendMode != 3)
		return MSG_API_ERROR_INVALID_ARGUMENT;

	char mime[MIME_BUFFER_SIZE] = "";
	char json[JSON_BUFFER_SIZE] = "";
	char *end = json + sizeof(json);
	char *p = json + sce_paf_snprintf(json, sizeof(json), "{\"to\":[");
	bool first = true;
	if (req->target == 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	for (SceUInt32 i = 0; i < req->target; ++i) {
		const char *onlineId = req->recipients.npIds[i];
		if (sce_paf_strlen(onlineId) == 0)
			return MSG_API_ERROR_INVALID_ARGUMENT;
		p += sce_paf_snprintf(p, end - p, first ? "\"%s\"" : ",\"%s\"", onlineId);
		first = false;
	}

	wchar_t escaped[ESCAPE_BUFFER_LENGTH] = L"";
	EscapeJsonUtf16(req->body, sce_paf_wcslen(req->body), escaped);
	paf::string body = Utf16ToUtf8(escaped);
	sce_paf_memset(escaped, 0, sizeof(escaped));
	EscapeJsonUtf16(aux->extra.title.titleName, sce_paf_wcslen(aux->extra.title.titleName), escaped);
	paf::string titleName = Utf16ToUtf8(escaped);
	sce_paf_snprintf(p, end - p,
			 "],\"item\":{\"message\":\"%s\",\"gameDataDetail\":{\"dataName\":\" \","
			 "\"dataDescription\":\" \",\"expireMinutes\":\"%llu\","
			 "\"availablePlatforms\":[\"PSVITA\"],\"npTitleDetail\":{"
			 "\"npTitleId\":\"%s_00\",\"npTitleName\":\"%s\","
			 "\"npCommunicationId\":\"%s\",\"contentId\":\"%s\"}}}}",
			 body.c_str(), aux->extra.expireMinutes, aux->extra.title.titleId,
			 titleName.c_str(), aux->extra.title.npCommId, aux->extra.title.contentId);

	sce_paf_snprintf(mime, sizeof(mime),
			 "--%s\r\nContent-Type: application/json; charset=utf-8\r\n"
			 "Content-Description: message\r\nContent-Length: %u\r\n\r\n%s",
			 req->boundary, sce_paf_strlen(json), json);
	if (!writeText(outStream, mime))
		return MSG_API_ERROR_FILE_IO;

	sce_paf_snprintf(mime, sizeof(mime),
			 "\r\n--%s\r\nContent-Type: application/octet-stream\r\n"
			 "Content-Disposition: attachment\r\n"
			 "Content-Description: game-data-binary-0\r\nContent-Length: %u\r\n\r\n",
			 req->boundary, GetSourceSize(&aux->attachment));
	if (!writeText(outStream, mime))
		return MSG_API_ERROR_FILE_IO;
	if (!writeSource(outStream, &aux->attachment, mime))
		return MSG_API_ERROR_FILE_IO;

	if (aux->indexIcon.sourceType > 0 && aux->indexIcon.sourceType < 3) {
		sce_paf_snprintf(mime, sizeof(mime),
				 "\r\n--%s\r\nContent-Type: %s\r\n"
				 "Content-Disposition: attachment\r\n"
				 "Content-Description: index-icon-0\r\n"
				 "Content-Transfer-Encoding: binary\r\nContent-Length: %u\r\n\r\n",
				 req->boundary, GetMimeType(aux->indexIcon.attachFileType),
				 GetSourceSize(&aux->indexIcon));
		if (!writeText(outStream, mime))
			return MSG_API_ERROR_FILE_IO;
		if (!writeSource(outStream, &aux->indexIcon, mime))
			return MSG_API_ERROR_FILE_IO;
	}

	sce_paf_snprintf(mime, sizeof(mime), "\r\n--%s--\r\n", req->boundary);
	if (!writeText(outStream, mime))
		return MSG_API_ERROR_FILE_IO;
	return 0;
}

SceInt32 SendWorker::BuildInviteMime(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				     IStream *outStream, const paf::string &selfOnlineId)
{
	if (req->sendMode != 3)
		return MSG_API_ERROR_INVALID_ARGUMENT;

	/* only the Party application's invitations also go to PS4 */
	bool isParty = sce_paf_strcasecmp(aux->extra.title.titleId, "NPXS10001") == 0;
	char mime[MIME_BUFFER_SIZE] = "";
	char json[JSON_BUFFER_SIZE] = "";
	char *end = json + sizeof(json);
	char *p = json + sce_paf_snprintf(json, sizeof(json), "{\"to\":[");
	bool first = true;
	if (req->target == 0)
		return MSG_API_ERROR_INVALID_ARGUMENT;
	for (SceUInt32 i = 0; i < req->target; ++i) {
		const char *onlineId = req->recipients.npIds[i];
		if (sce_paf_strcmp(onlineId, selfOnlineId.c_str()) == 0) {
			/* sending to oneself is allowed */
		}
		if (sce_paf_strlen(onlineId) == 0)
			return MSG_API_ERROR_INVALID_ARGUMENT;
		p += sce_paf_snprintf(p, end - p, first ? "\"%s\"" : ",\"%s\"", onlineId);
		first = false;
	}

	wchar_t escaped[ESCAPE_BUFFER_LENGTH] = L"";
	EscapeJsonUtf16(req->body, sce_paf_wcslen(req->body), escaped);
	paf::string body = Utf16ToUtf8(escaped);
	sce_paf_memset(escaped, 0, sizeof(escaped));
	EscapeJsonUtf16(aux->extra.title.titleName, sce_paf_wcslen(aux->extra.title.titleName), escaped);
	paf::string titleName = Utf16ToUtf8(escaped);
	sce_paf_snprintf(p, end - p,
			 "],\"availablePlatforms\":%s,\"message\":\"%s\",\"expiredMinutes\":%llu,"
			 "\"npTitleDetail\":{\"npTitleId\":\"%s_00\",\"npTitleName\":\"%s\","
			 "\"npCommunicationId\":\"%s\",\"contentId\":\"%s\"}}",
			 isParty ? "[\"PSVITA\",\"PS4\"]" : "[\"PSVITA\"]", body.c_str(),
			 aux->extra.expireMinutes, aux->extra.title.titleId, titleName.c_str(),
			 aux->extra.title.npCommId, aux->extra.title.contentId);

	sce_paf_snprintf(mime, sizeof(mime),
			 "--%s\r\nContent-Type: application/json; charset=utf-8\r\n"
			 "Content-Description: invitation-request\r\nContent-Length: %u\r\n\r\n%s",
			 req->boundary, sce_paf_strlen(json), json);
	if (!writeText(outStream, mime))
		return MSG_API_ERROR_FILE_IO;

	sce_paf_snprintf(mime, sizeof(mime),
			 "\r\n--%s\r\nContent-Type: application/octet-stream\r\n"
			 "Content-Description: invitation-data\r\nContent-Length: %u\r\n\r\n",
			 req->boundary, GetSourceSize(&aux->attachment));
	if (!writeText(outStream, mime))
		return MSG_API_ERROR_FILE_IO;
	if (!writeSource(outStream, &aux->attachment, mime))
		return MSG_API_ERROR_FILE_IO;

	if (aux->indexIcon.sourceType > 0 && aux->indexIcon.sourceType < 3) {
		sce_paf_snprintf(mime, sizeof(mime),
				 "\r\n--%s\r\nContent-Type: %s\r\n"
				 "Content-Description: invitation-indexIcon\r\n"
				 "Content-Length: %u\r\n\r\n",
				 req->boundary, GetMimeType(aux->indexIcon.attachFileType),
				 GetSourceSize(&aux->indexIcon));
		if (!writeText(outStream, mime))
			return MSG_API_ERROR_FILE_IO;
		if (!writeSource(outStream, &aux->indexIcon, mime))
			return MSG_API_ERROR_FILE_IO;
	}

	sce_paf_snprintf(mime, sizeof(mime), "\r\n--%s--\r\n", req->boundary);
	if (!writeText(outStream, mime))
		return MSG_API_ERROR_FILE_IO;
	return 0;
}

SceInt32 SendWorker::BuildMessageMime(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
				      IStream *outStream, const paf::string &selfOnlineId)
{
	bool isStoreUrl = false;
	if (req->messageKind == 8) {
		isStoreUrl = true;
		if (req->sendMode != 3)
			return MSG_API_ERROR_INVALID_ARGUMENT;
	}

	char json[JSON_BUFFER_SIZE] = "";
	SceUInt64 fakeUid = req->fakeMessageUid & ~0x4000000000000000ULL;
	wchar_t escaped[ESCAPE_BUFFER_LENGTH] = L"";
	EscapeJsonUtf16(req->body, sce_paf_wcslen(req->body), escaped);
	paf::string body = Utf16ToUtf8(escaped);
	sce_paf_memset(escaped, 0, sizeof(escaped));
	EscapeJsonUtf16(req->groupName, sce_paf_wcslen(req->groupName), escaped);

	switch (req->sendMode) {
	case 1:
		sce_paf_snprintf(json, sizeof(json),
				 "{\"message\":{\"messageKind\":%d, \"fakeMessageUid\":%llu,"
				 "\"body\":\"%s\"}}",
				 req->messageKind, fakeUid, body.c_str());
		break;
	case 2:
	case 3: {
		char *end = json + sizeof(json);
		char *p = json + sce_paf_snprintf(json, sizeof(json), "{\"to\":[");
		SceUInt32 count = 0;
		bool first = true;
		for (SceUInt32 i = 0; i < req->target; ++i) {
			const char *onlineId = (req->sendMode == 2) ?
				req->recipients.onlineIds[i] : req->recipients.npIds[i];
			if (sce_paf_strcmp(onlineId, selfOnlineId.c_str()) == 0)
				continue;
			if (sce_paf_strlen(onlineId) == 0)
				return MSG_API_ERROR_INVALID_ARGUMENT;
			p += sce_paf_snprintf(p, end - p, first ? "\"%s\"" : ",\"%s\"", onlineId);
			first = false;
			count++;
		}
		if (first)
			return MSG_API_ERROR_INVALID_ARGUMENT;

		if (isStoreUrl) {
			sce_paf_memset(escaped, 0, sizeof(escaped));
			EscapeJsonUtf16(aux->extra.title.titleName,
					sce_paf_wcslen(aux->extra.title.titleName), escaped);
			paf::string titleName = Utf16ToUtf8(escaped);
			sce_paf_snprintf(p, end - p,
					 "],\"message\":{\"messageKind\":%u,\"body\":\"%s\","
					 "\"expireMinutes\":%llu,\"npTitleDetail\":{"
					 "\"npTitleId\":\"%s_00\",\"npTitleName\":\"%s\","
					 "\"npCommunicationId\":\"%s\",\"contentId\":\"%s\"}}}",
					 req->messageKind, body.c_str(), aux->extra.expireMinutes,
					 aux->extra.title.titleId, titleName.c_str(),
					 aux->extra.title.npCommId, aux->extra.title.contentId);
		} else {
			paf::string groupName;
			groupName = "";
			if (count > 1) {
				groupName = "\"messageGroupName\":\"";
				groupName.append(Utf16ToUtf8(escaped));
				groupName += "\",";
			}
			sce_paf_snprintf(p, end - p,
					 "],%s\"message\":{\"messageKind\":%u, \"fakeMessageUid\":%llu,"
					 "\"body\":\"%s\"}}",
					 groupName.c_str(), req->messageKind, fakeUid, body.c_str());
		}
		break;
	}
	default:
		break;
	}

	char mime[MIME_BUFFER_SIZE] = "";
	sce_paf_snprintf(mime, sizeof(mime),
			 "--%s\r\nContent-Type: application/json; charset=utf-8\r\n"
			 "Content-Description: message\r\nContent-Length: %u\r\n\r\n%s",
			 req->boundary, sce_paf_strlen(json), json);
	SceInt32 written = outStream->Write(mime, sce_paf_strlen(mime));
	if (written != static_cast<SceInt32>(sce_paf_strlen(mime)))
		return MSG_API_ERROR_FILE_IO;
	SceUInt32 position = written;

	if (aux->attachment.sourceType > 0 && aux->attachment.sourceType < 3) {
		switch (req->messageKind) {
		case 3:
			sce_paf_strncpy(req->attachPartName, "image-data-0", 32);
			break;
		case 8:
			sce_paf_strncpy(req->attachPartName, "store-url-0", 32);
			break;
		case 1011:
			sce_paf_strncpy(req->attachPartName, "voice-data-0", 32);
			break;
		case 1012:
			sce_paf_strncpy(req->attachPartName, "calendar-data-0", 32);
			break;
		default:
			return MSG_API_ERROR_INVALID_ARGUMENT;
		}
		sce_paf_snprintf(req->attachMimeType, 32, "%s",
				 GetMimeType(aux->attachment.attachFileType));
		paf::string extraHeader;
		extraHeader = "";
		if (req->messageKind == 1011)
			AssignFormat(extraHeader, "Content-Voice-Data-Playback-Time: %u\r\n",
				     req->voiceSeconds);
		sce_paf_snprintf(mime, sizeof(mime),
				 "\r\n--%s\r\nContent-Type: %s\r\n"
				 "Content-Disposition: attachment\r\nContent-Description: %s\r\n"
				 "Content-Transfer-Encoding: binary\r\nContent-Length: %u\r\n%s\r\n",
				 req->boundary, req->attachMimeType, req->attachPartName,
				 GetSourceSize(&aux->attachment), extraHeader.c_str());
		written = outStream->Write(mime, sce_paf_strlen(mime));
		if (written != static_cast<SceInt32>(sce_paf_strlen(mime)))
			return MSG_API_ERROR_FILE_IO;
		position += written;

		switch (aux->attachment.sourceType) {
		case 1: {
			req->attachOffset = position;
			FileStream file;
			if (file.Open(aux->attachment.filePath, FileStream::OPEN_READ)) {
				SceInt32 size;
				while ((size = file.Read(mime, sizeof(mime))) != 0) {
					written = outStream->Write(mime, size);
					if (written != size)
						return MSG_API_ERROR_FILE_IO;
					position += written;
				}
			}
			req->attachSize = position - req->attachOffset;
			break;
		}
		case 2:
			req->attachOffset = position;
			written = outStream->Write(aux->attachment.mem.ptr, aux->attachment.mem.size);
			if (written != static_cast<SceInt32>(aux->attachment.mem.size))
				return MSG_API_ERROR_FILE_IO;
			position += written;
			req->attachSize = position - req->attachOffset;
			break;
		default:
			break;
		}

		if (isStoreUrl && aux->indexIcon.sourceType > 0 && aux->indexIcon.sourceType < 3) {
			sce_paf_snprintf(mime, sizeof(mime),
					 "\r\n--%s\r\nContent-Type: %s\r\n"
					 "Content-Disposition: attachment\r\n"
					 "Content-Description: index-icon-0\r\n"
					 "Content-Transfer-Encoding: binary\r\n"
					 "Content-Length: %u\r\n\r\n",
					 req->boundary, GetMimeType(aux->indexIcon.attachFileType),
					 GetSourceSize(&aux->indexIcon));
			if (!writeText(outStream, mime))
				return MSG_API_ERROR_FILE_IO;
			if (!writeSource(outStream, &aux->indexIcon, mime))
				return MSG_API_ERROR_FILE_IO;
		}
	}

	sce_paf_snprintf(mime, sizeof(mime), "\r\n--%s--\r\n", req->boundary);
	if (!writeText(outStream, mime))
		return MSG_API_ERROR_FILE_IO;
	return 0;
}

void SendWorker::ExecuteSend(MsgApiSendIpmiReq *req, const MsgApiSendAuxData *aux,
			     MsgApiCallbackData *cbData)
{
	paf::string path;
	sce_paf_snprintf(req->requestFilePath, 255, "%s/sendRequestData.bin",
			 m_core->m_paths->GetServerWorkDir().c_str());
	AssignFormat(path, "%s/sendRequestData.bin", m_core->m_paths->GetWorkDir().c_str());

	sce_paf_memset(req->boundary, 0, sizeof(req->boundary));
	char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890'+_-.";
	sce_paf_srand(GetCurrentTick());
	for (int i = 0; i < 48; ++i)
		req->boundary[i] = letters[(sceKernelGetProcessTimeLow() + sce_paf_rand()) %
					   (sizeof(letters) - 1)];
	req->boundary[48] = '\0';

	FileStream file;
	if (!file.Open(path.c_str(), FileStream::OPEN_WRITE_NEW)) {
		cbData->result = MSG_API_ERROR_FILE_IO;
		m_core->InvokeCallback(cbData);
		return;
	}

	switch (req->messageKind) {
	case 1:
	case 3:
	case 8:
	case 9:
	case 1011:
	case 1012:
		cbData->result = BuildMessageMime(req, aux, &file, m_core->GetSelfOnlineId());
		if (cbData->result != 0) {
			m_core->InvokeCallback(cbData);
			return;
		}
		break;
	case 4:
		cbData->result = BuildInviteMime(req, aux, &file, m_core->GetSelfOnlineId());
		if (cbData->result != 0) {
			m_core->InvokeCallback(cbData);
			return;
		}
		break;
	case 7:
		cbData->result = BuildGameDataMime(req, aux, &file, m_core->GetSelfOnlineId());
		if (cbData->result != 0) {
			m_core->InvokeCallback(cbData);
			return;
		}
		break;
	default:
		cbData->result = MSG_API_ERROR_INVALID_ARGUMENT;
		m_core->InvokeCallback(cbData);
		return;
	}

	file.Close();
	SendWithProgress(14, req, sizeof(*req), cbData);
}

void SendWorker::ProcessTask(MsgApiTask *task)
{
	MsgApiCallbackData cbData;
	sce_paf_memset(&cbData, 0, sizeof(cbData));
	cbData.taskId = task->m_id;
	cbData.eventType = task->m_type;

	void *aux = task->m_auxBuf;
	void *req = task->m_reqBuf;
	SceSize reqSize = task->m_reqSize;
	*static_cast<SceInt32 *>(req) = cbData.taskId;

	switch (cbData.eventType) {
	case TASK_SEND_MESSAGE:
		ExecuteSend(static_cast<MsgApiSendIpmiReq *>(req),
			    static_cast<const MsgApiSendAuxData *>(aux), &cbData);
		break;
	case TASK_SEND_RETRY:
		SendWithProgress(18, req, reqSize, &cbData);
		break;
	case TASK_SEND_DISCARD:
		cbData.result = m_core->m_ipmi->InvokeSync(19, req, sizeof(SceInt32), NULL, 0);
		m_core->InvokeCallback(&cbData);
		break;
	default:
		break;
	}
}

} /* namespace msg_api */
