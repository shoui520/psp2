/* The thread that sends messages. */
#include <stddef.h>
#include <scetypes.h>
#include <std/list>
#include <std/stdio.h>
#include <std/string>
#include <std/string.h>
#include "app.h"
#include "live_area.h"
#include "message_data.h"
#include "messages_db.h"
#include "mw_buffer.h"
#include "mw_util.h"
#include "send_manager.h"
#include "user_session.h"
#include "user_storage.h"

namespace msgmw {

SendManager::SendManager(UserSession *session) :
	paf::thread::Thread(0x10000114, 0x10000, "SceMsgMwSendManager", NULL), m_session(session)
{
	m_cancelMutex.Create("SceMsgMwCancel");
	m_functionMutex.Create("SceMsgMwSendFunction");
	m_taskMutex.Create("SceMsgMwSendManager");
	m_taskSemaphore.Create("SceMsgMwSendManager", 0, 0x7FFFFFFF);
}

SendManager::~SendManager()
{
}

int SendManager::Init()
{
	Start();
	return 0;
}

void SendManager::Term()
{
	Cancel();
	m_taskSemaphore.Signal();
	m_webApi.Abort();
	Join();
	m_tasks.clear();
	m_webApi.Term();
}

void SendManager::CancelAll()
{
	ScopedLock lock(&m_taskMutex);

	for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); it++)
		(*it)->m_request->Respond(MSG_ERROR_INIT_FAILED, NULL, 0);
}

void SendManager::Push(IntrusivePtr<CommandRequest> request)
{
	SceUInt32 method = request->m_method;

	switch (method) {
	case COMMAND_SEND:
	case COMMAND_FLUSH_SENT:
	case COMMAND_RESEND:
	case COMMAND_DISCARD_UNSENT:
	case COMMAND_RESET: {
		IntrusivePtr<SendTask> task(new SendTask(request));
		Buffer *param = request->m_param.Get();

		if (param->m_data != NULL && param->m_size >= sizeof(int))
			task->m_id = *(const int *)param->m_data;
		if (method == COMMAND_SEND) {
			const SendParam *send = (const SendParam *)request->m_param->m_data;

			if (send != NULL && (send->flags & SendParam::FLAG_RESPOND_NOW) != 0) {
				SendResult result;

				sce_paf_memset(&result, 0, sizeof(result));
				result.id = send->id;
				request->Respond(0, &result, sizeof(result));
			}
		}

		ScopedLock lock(&m_taskMutex);

		m_tasks.push_back(task);
		m_taskSemaphore.Signal();
		break;
	}
	case COMMAND_CANCEL_SEND:
		if (request->m_param->m_size == sizeof(CancelParam)) {
			const CancelParam *param = (const CancelParam *)request->m_param->m_data;
			SceUInt64 sessionId = request->m_sessionId;

			{
				ScopedLock lock(&m_taskMutex);

				for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
					SendTask *task = it->Get();

					if (task->m_request->m_sessionId == sessionId &&
					    task->m_id == param->id) {
						if ((param->flags & CancelParam::FLAG_DETACH) != 0) {
							task->m_request->Respond(MSG_ERROR_CANCELED, NULL, 0);
							request->Respond(0, NULL, 0);
							return;
						}
						task->m_canceled = true;
						if ((param->flags & CancelParam::FLAG_RESPOND_NOW) != 0) {
							task->m_request->Respond(MSG_ERROR_CANCELED, NULL, 0);
							request->Respond(0, NULL, 0);
						}
						if (task->m_running) {
							request->Respond(m_webApi.Abort(), NULL, 0);
						} else {
							request->Respond(0, NULL, 0);
							task->m_request->Respond(MSG_ERROR_CANCELED, NULL, 0);
						}
						return;
					}
				}
			}

			/* the request may still come */
			ScopedLock lock(&m_cancelMutex);

			m_canceled.push_back(CancelEntry(sessionId, param->id));
		}
		break;
	case COMMAND_GET_SEND_PROGRESS:
		if (request->m_param->m_size == sizeof(int)) {
			const int *id = (const int *)request->m_param->m_data;
			ProgressResult result;

			sce_paf_memset(&result, 0, sizeof(result));
			result.id = *id;

			ScopedLock lock(&m_taskMutex);
			SceUInt64 sessionId = request->m_sessionId;

			for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
				SendTask *task = it->Get();

				if (task->m_request->m_sessionId == sessionId && task->m_id == *id &&
				    task->m_running) {
					result.progress = m_webApi.GetProgress(0);
					request->Respond(0, &result, sizeof(result));
				}
			}
		}
		break;
	case COMMAND_FIND_SEND: {
		/* whether another client is sending */
		ScopedLock lock(&m_taskMutex);

		for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
			CommandRequest *other = (*it)->m_request.Get();

			if (other->m_sessionId != request->m_sessionId) {
				switch (other->m_method) {
				case COMMAND_SEND:
				case COMMAND_RESEND:
					request->Respond(0, NULL, 0);
					return;
				}
			}
		}
		request->Respond(MSG_ERROR_NOT_FOUND, NULL, 0);
		break;
	}
	}
}

int SendManager::OnEvent(IntrusivePtr<Event> event)
{
	switch (event->m_type) {
	case Event::TYPE_NETWORK_RESET:
		m_webApi.Abort();
		Push(new LocalCommandRequest(COMMAND_RESET, NULL, 0));
		break;
	case Event::TYPE_SESSION_CLOSED: {
		SceUInt64 sessionId = event->m_id;
		ScopedLock lock(&m_taskMutex);

		for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end(); ++it) {
			SendTask *task = it->Get();

			if (task->m_request->m_sessionId == sessionId) {
				task->m_canceled = true;
				if (task->m_running)
					m_webApi.Abort();
			}
		}
		break;
	}
	case Event::TYPE_SENT: {
		IntrusivePtr<SendTask> task = GetEventData<SendTask>(event->m_data);

		if (task.Get() != NULL)
			task->m_request->Respond(0, NULL, 0);
		break;
	}
	}
	return 0;
}

/* removes what is kept of the message that could not be sent */
inline void RemoveUnsent(UserSession *session)
{
	UserStorage *storage = session->m_storage;

	FileRemove(storage->GetResendListPath());
	FileRemove(storage->GetResendDataPath());
}

int SendManager::DiscardUnsent()
{
	ScopedLock lock(&m_functionMutex);

	RemoveUnsent(m_session);
	m_session->m_db->DeleteUnsent();
	return 0;
}

int SendManager::Send(const SendParam *param, const paf::string &onlineId, int flags,
		      SendResult *result)
{
	MessagesDb *db = m_session->m_db;
	paf::string groupId;

	if (param->target == SendParam::TARGET_GROUP) {
		int err = db->GetServerGroupId(param->groupId, &groupId);

		if (err != 0)
			return err;
		if (groupId.length() == 0)
			return MSG_ERROR_NOT_FOUND;
	}

	paf::string sentMessageId;
	int err = m_webApi.SendMessage(param, &groupId, &sentMessageId, onlineId);

	if (err == 0) {
		if (param->groupId < 0x8000000000000000ULL && groupId.length() != 0) {
			SceUInt32 type = 0;

			sce_paf_snprintf(result->sentMessageId, sizeof(result->sentMessageId), "%s",
					 sentMessageId.c_str());
			if (param->target == SendParam::TARGET_ONLINE_IDS) {
				SceUInt32 count = 0;

				for (SceUInt32 i = 0; i < param->groupId; ++i) {
					if (!(param->users[i] == onlineId))
						++count;
				}
				type = count > 1;
			}
			db->StoreSentMessage(groupId, type, onlineId, param, flags, &result->groupId,
					     sentMessageId.c_str());
			switch (param->kind) {
			case MESSAGE_KIND_IMAGE:
			case MESSAGE_KIND_VOICE:
			case MESSAGE_KIND_CALENDAR: {
				SceUInt32 size = param->dataSize;
				SceUInt64 localId = result->groupId;
				SceUInt64 serialId = param->fakeUid;

				{
					IntrusivePtr<FileStream> stream;

					err = db->CreateAttachment(localId, serialId, param->dataName,
								   param->dataType, size, &stream);
					if (err != 0)
						return err;

					Buffer buffer(0x20000);
					void *data = buffer.m_data;
					FileStream file;

					if (file.Open(param->path, FileStream::OPEN_READ)) {
						file.Seek(param->dataOffset, Stream::SEEK_BEGIN);

						SceUInt32 rest = size;
						SceUInt32 blockCount =
							(size - size % 0x20000 + 0x20000) / 0x20000;

						for (SceUInt32 i = 0; i < blockCount; ++i) {
							SceUInt32 chunk = rest > 0x20000 ? 0x20000 : rest;

							if (file.Read(data, chunk) < 0)
								return MSG_ERROR_FILE;
							if (stream->Write(data, chunk) != chunk)
								return MSG_ERROR_FILE;
							rest -= chunk;
						}
					} else {
						return MSG_ERROR_FILE;
					}
				}
				err = db->FinishAttachment(localId, serialId, param->dataName, size);
				if (err != 0)
					return err;
				break;
			}
			}
		}
		FileRemove(param->path);
	}
	return err;
}

/* the sum of all bytes before the sum itself */
inline int GetChecksum(const SendParam *param)
{
	const char *end = (const char *)&param->checksum;
	int sum = 0;

	for (const char *byte = (const char *)param; byte != end; ++byte)
		sum += *byte;
	return sum;
}

int SendManager::LoadUnsent(SendParam *param)
{
	int err = MSG_ERROR_FILE;
	paf::string path = m_session->m_storage->GetResendListPath();
	FileStream file;

	if (file.Open(path.c_str(), FileStream::OPEN_READ)) {
		if (file.Read(param, sizeof(*param)) == sizeof(*param)) {
			if (param->checksum == GetChecksum(param))
				err = 0;
		}
	}
	return err;
}

int SendManager::Resend(const paf::string &onlineId, SendResult *result)
{
	SendParam param;

	if (LoadUnsent(&param) != 0) {
		RemoveUnsent(m_session);
		m_session->m_db->DeleteUnsent();
		return MSG_ERROR_FILE;
	}

	paf::string path = m_session->m_storage->GetResendListPath();
	int err = Send(&param, onlineId, MessagesDb::STORE_FLAG_DELETE_UNSENT, result);

	if (err == 0)
		FileRemove(path);
	return err;
}

int SendManager::StoreUnsent(const SendParam *param, const paf::string &onlineId)
{
	UserStorage *storage = m_session->m_storage;
	MessagesDb *db = m_session->m_db;
	paf::string groupId;
	SceUInt64 localId;

	if (param->target == SendParam::TARGET_GROUP) {
		localId = param->groupId;
	} else {
		localId = LOCAL_GROUP_SENDING + 1;

		int err = db->FindGroup(param, onlineId, &localId);

		if (err != 0)
			return err;
	}
	db->StoreSentMessage(groupId, 261, onlineId, param,
			     MessagesDb::STORE_FLAG_UNSENT | MessagesDb::STORE_FLAG_DELETE_UNSENT,
			     &localId, "resend@dummy");

	paf::string dataPath = storage->GetResendDataPath();
	SendParam unsent = *param;

	{
		FileStream in;
		FileStream out;

		if (in.Open(param->path, FileStream::OPEN_READ) &&
		    out.Open(dataPath.c_str(), FileStream::OPEN_WRITE_NEW)) {
			Buffer buffer(0x20000);
			void *data = buffer.m_data;
			SceSize size = buffer.m_size;
			int count;

			while ((count = in.Read(data, size)) != 0) {
				if (out.Write(data, count) != count)
					return MSG_ERROR_FILE;
			}
		} else {
			return MSG_ERROR_FILE;
		}
	}
	FileRemove(param->path);
	sce_paf_strncpy(unsent.path, dataPath.c_str(), sizeof(unsent.path) - 1);
	unsent.checksum = GetChecksum(&unsent);

	FileStream list;

	if (list.Open(storage->GetResendListPath().c_str(), FileStream::OPEN_WRITE_NEW)) {
		if (list.Write(&unsent, sizeof(unsent)) != sizeof(unsent))
			return MSG_ERROR_FILE;
	}
	return 0;
}

/* writes src to dst as the inside of a JSON string */
static void EscapeJson(const wchar_t *src, SceSize length, wchar_t *dst)
{
	SceSize used = 0;

	for (SceSize i = 0; i < length; ++i, ++src) {
		switch (*src) {
		case L'"':
		case L'/':
		case L'\\':
			dst[used++] = L'\\';
			dst[used++] = *src;
			break;
		case L'\r':
			dst[used++] = L'\\';
			dst[used++] = L'r';
			break;
		case L'\n':
			dst[used++] = L'\\';
			dst[used++] = L'n';
			break;
		case L'\t':
			dst[used++] = L'\\';
			dst[used++] = L't';
			break;
		case L'\f':
			dst[used++] = L'\\';
			dst[used++] = L'f';
			break;
		case L'\b':
			dst[used++] = L'\\';
			dst[used++] = L'f';	/* sic */
			break;
		default:
			dst[used++] = *src;
			break;
		}
	}
}

/* writes the request's text: the message as JSON, and its attachment from the file of the param */
static int WriteRequest(SendParam *param, Stream *stream, const paf::string &onlineId)
{
	if (param->kind == MESSAGE_KIND_8 && param->target != SendParam::TARGET_NP_IDS)
		return MSG_ERROR_INVALID_TEXT;

	char json[0xC00] = { 0 };

	{
		wchar_t escaped[1025] = { 0 };

		EscapeJson(param->body, sce_paf_wcslen(param->body), escaped);

		paf::string body = Utf16ToUtf8(escaped);
		SceUInt64 fakeUid = param->fakeUid & ~0x4000000000000000ULL;

		switch (param->target) {
		case SendParam::TARGET_GROUP:
			sce_paf_snprintf(json, sizeof(json),
				"{\"message\":{\"messageKind\":%d, \"fakeMessageUid\":%llu,\"body\":\"%s\"}}",
				param->kind, fakeUid, body.c_str());
			break;
		case SendParam::TARGET_ONLINE_IDS:
		case SendParam::TARGET_NP_IDS: {
			char *cur = json;
			char *end = json + sizeof(json);
			bool isFirst = true;

			cur += sce_paf_snprintf(json, sizeof(json), "{\"to\":[");
			for (SceUInt32 i = 0; i < param->groupId; ++i) {
				const char *user;

				if (param->target == SendParam::TARGET_ONLINE_IDS)
					user = param->users[i];
				else
					user = param->npIds[i];
				if (user == onlineId)
					continue;
				if (sce_paf_strlen(user) == 0)
					return MSG_ERROR_INVALID_TEXT;
				cur += sce_paf_snprintf(cur, end - cur, isFirst ? "\"%s\"" : ",\"%s\"",
							user);
				isFirst = false;
			}
			if (isFirst)
				return MSG_ERROR_INVALID_TEXT;
			sce_paf_snprintf(cur, end - cur,
				"],\"message\":{\"messageKind\":%u, \"fakeMessageUid\":%llu,\"body\":\"%s\"}}",
				param->kind, fakeUid, body.c_str());
			break;
		}
		default:
			return MSG_ERROR_INIT_FAILED;
		}
	}

	char text[0x4000] = { 0 };

	sce_paf_snprintf(text, sizeof(text),
			 "--%s\r\n"
			 "Content-Type: application/json; charset=utf-8\r\n"
			 "Content-Description: message\r\n"
			 "Content-Length: %u\r\n"
			 "\r\n"
			 "%s", param->boundary, sce_paf_strlen(json), json);

	int offset = stream->Write(text, sce_paf_strlen(text));

	if (offset != sce_paf_strlen(text))
		return MSG_ERROR_FILE;

	bool hasData = true;

	switch (param->kind) {
	case MESSAGE_KIND_TEXT:
		hasData = false;
		break;
	case MESSAGE_KIND_IMAGE:
		sce_paf_strncpy(param->dataName, "image-data-0", sizeof(param->dataName) - 1);
		break;
	case MESSAGE_KIND_VOICE:
		sce_paf_strncpy(param->dataName, "voice-data-0", sizeof(param->dataName) - 1);
		break;
	case MESSAGE_KIND_CALENDAR:
		sce_paf_strncpy(param->dataName, "calendar-data-0", sizeof(param->dataName) - 1);
		break;
	default:
		return MSG_ERROR_INVALID_TEXT;
	}
	if (hasData) {
		paf::string header("");

		if (param->kind == MESSAGE_KIND_VOICE)
			AssignFormat(&header, "Content-Voice-Data-Playback-Time: %u\r\n",
				     param->voiceSeconds);
		sce_paf_snprintf(text, sizeof(text),
				 "\r\n"
				 "--%s\r\n"
				 "Content-Type: %s\r\n"
				 "Content-Disposition: attachment\r\n"
				 "Content-Description: %s\r\n"
				 "Content-Transfer-Encoding: binary\r\n"
				 "Content-Length: %u\r\n"
				 "%s\r\n", param->boundary, param->dataType, param->dataName,
				 param->dataSize, header.c_str());

		int written = stream->Write(text, sce_paf_strlen(text));

		if (written != sce_paf_strlen(text))
			return MSG_ERROR_FILE;

		FileStream file;

		if (file.Open(param->path, FileStream::OPEN_READ)) {
			SceUInt32 done = 0;

			file.Seek(param->dataOffset, Stream::SEEK_BEGIN);
			/* where the new request has it */
			param->dataOffset = offset + written;
			for (;;) {
				SceUInt32 chunk = param->dataSize - done;

				if (chunk >= sizeof(text))
					chunk = sizeof(text);

				int count = file.Read(text, chunk);

				if (count == 0)
					break;
				written = stream->Write(text, count);
				if (written != count)
					return MSG_ERROR_FILE;
				done += written;
			}
		}
	}
	sce_paf_snprintf(text, sizeof(text), "\r\n--%s--\r\n", param->boundary);

	int count = stream->Write(text, sce_paf_strlen(text));

	if (count != sce_paf_strlen(text))
		return MSG_ERROR_FILE;
	return 0;
}

void SendManager::EntryFunction()
{
	/* until the session has started */
	{
		ScopedLock lock(&m_session->m_startSemaphore);
	}

	IntrusivePtr<Buffer> reply(new Buffer(0xF00));
	IntrusivePtr<SendTask> task;
	int err = 0;
	SceSize replySize = 0;

	for (;;) {
		if (task.Get() != NULL) {
			ScopedLock lock(&m_taskMutex);
			int result = err;

			if (task->m_canceled && result != 0)
				result = MSG_ERROR_CANCELED;
			task->m_request->Respond(result, reply->m_data, replySize);
			m_webApi.ResetProgress();
			m_tasks.pop_front();
			task.Reset();
			if (err == MSG_ERROR_DB) {
				RemoveUnsent(m_session);
				m_session->m_db->DeleteUnsent();
				m_session->m_db->Flush();
				m_session->Notify(CommandSession::NOTIFY_2, 0);
			}
			/* what waits would fail, too */
			if (result != 0 && result != MSG_ERROR_CANCELED) {
				ScopedLock taskLock(&m_taskMutex);

				for (TaskList::iterator it = m_tasks.begin(); it != m_tasks.end();) {
					CommandRequest *request = (*it)->m_request.Get();

					if (request->m_method == COMMAND_SEND) {
						request->Respond(result, reply->m_data, replySize);
						it = m_tasks.erase(it);
					} else {
						++it;
					}
				}
			}
		}
		m_taskSemaphore.Wait(NULL);
		if (IsCanceled())
			break;
		replySize = 0;
		{
			ScopedLock lock(&m_taskMutex);

			if (m_tasks.size() == 0)
				continue;
			task = m_tasks.front();
		}
		if (task->m_canceled) {
			err = MSG_ERROR_CANCELED;
		} else {
			task->m_running = true;
			err = 0;
			sce_paf_memset(reply->m_data, 0, reply->m_size);
			{
				SceUInt64 sessionId = task->m_request->m_sessionId;
				ScopedLock lock(&m_cancelMutex);

				for (CancelList::iterator it = m_canceled.begin();
				     it != m_canceled.end(); ++it) {
					if (it->m_sessionId == sessionId && it->m_id == task->m_id) {
						m_canceled.erase(it);
						err = MSG_ERROR_CANCELED;
						break;
					}
				}
			}
			if (err != MSG_ERROR_CANCELED) {
				int method = task->m_request->m_method;
				const paf::string &onlineId = m_session->GetOnlineId();

				if (onlineId.length() == 0) {
					err = MSG_ERROR_NOT_SIGNED_IN;
				} else {
					if (method == COMMAND_RESET) {
						m_webApi.Term();
					} else if (!m_webApi.m_initialized) {
						if (m_session->IsNetworkAllowed())
							err = m_webApi.Init(&m_session->m_npOnlineId,
									    m_session->GetWebApiContext(1));
						else
							err = MSG_ERROR_INIT_FAILED;
					}
					if (err == 0) {
						void *param = task->m_request->m_param->m_data;
						SceSize size = task->m_request->m_param->m_size;

						if (param == NULL) {
							err = MSG_ERROR_INVALID_TEXT;
						} else {
							ScopedLock lock(&m_functionMutex);

							switch (method) {
							case COMMAND_SEND:
								if (size == sizeof(SendParam)) {
									SendParam *send = (SendParam *)param;
									SendResult *result = (SendResult *)reply->m_data;
									SendParam unsent;
									bool isResent = false;

									task->m_request->BeginNetwork();
									AcquirePowerTick();
									sce_paf_memset(&unsent, 0, sizeof(unsent));
									/* to the group of the message that could not be sent: that one's receivers */
									if (send->target == SendParam::TARGET_GROUP &&
									    (send->groupId & ~0xFFFFULL) == LOCAL_GROUP_SENDING) {
										if (LoadUnsent(&unsent) != 0) {
											DiscardUnsent();
											err = MSG_ERROR_FILE;
											ReleasePowerTick();
											break;
										}
										send->target = unsent.target;
										sce_paf_memcpy(send->users, unsent.users, sizeof(send->users));
										send->groupId = unsent.groupId;

										paf::string path;

										AssignFormat(&path, "%s%s", send->path, "-new");

										FileStream file;

										if (file.Open(path.c_str(), FileStream::OPEN_WRITE_NEW)) {
											WriteRequest(send, &file, onlineId);
											file.Close();
											sce_paf_snprintf(send->path, sizeof(send->path), "%s", path.c_str());
										}
										GetChecksum(send);
										isResent = true;
									}
									err = Send(send, onlineId, 0, result);
									replySize = sizeof(SendResult);
									if (err == 0) {
										if (!task->m_request->IsSessionActive())
											m_session->m_liveArea->NotifySent(result->sentMessageId);
										if (isResent) {
											/* the message that could not be sent goes to the same group now */
											unsent.target = SendParam::TARGET_GROUP;
											unsent.groupId = result->groupId;
											GetChecksum(&unsent);

											FileStream file;
											paf::string path = m_session->m_storage->GetResendDataPath() + "-new";

											if (file.Open(path.c_str(), FileStream::OPEN_WRITE_NEW)) {
												WriteRequest(&unsent, &file, onlineId);
												file.Close();
												sce_paf_snprintf(unsent.path, sizeof(unsent.path), "%s",
														 path.c_str());
												StoreUnsent(&unsent, onlineId);
											}
										}
									} else if (!task->m_canceled) {
										m_session->m_liveArea->NotifySendFailed(result->sentMessageId);
									}
									result->id = send->id;
									ReleasePowerTick();
								}
								break;
							case COMMAND_RESEND: {
								SendResult *result = (SendResult *)reply->m_data;

								err = Resend(onlineId, result);
								replySize = sizeof(SendResult);
								if (err == 0) {
									if (!task->m_request->IsSessionActive())
										m_session->m_liveArea->NotifySent(result->sentMessageId);
								} else if (!task->m_canceled) {
									m_session->m_liveArea->NotifySendFailed(result->sentMessageId);
								}
								break;
							}
							case COMMAND_DISCARD_UNSENT:
								RemoveUnsent(m_session);
								m_session->m_db->DeleteUnsent();
								err = 0;
								break;
							case COMMAND_FLUSH_SENT: {
								/* what came before it is done when the listeners hear of it */
								err = 0;
								m_session->m_eventManager->Enqueue(new Event(Event::TYPE_SENT, 0, 0, task));
								task.Reset();

								ScopedLock taskLock(&m_taskMutex);

								m_tasks.pop_front();
								break;
							}
							}
						}
					}
				}
			}
		}
	}
}

}
