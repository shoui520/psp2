#include <std/string.h>
#include "command_request.h"
#include "command_server.h"
#include "command_session.h"

namespace msgmw {

CommandSession::CommandSession(CommandServer *server, int userId, int type, SceUInt64 id)
	: m_server(server), m_session(NULL), m_type(type), m_processId(-1), m_userId(userId),
	  m_id(id), m_suspended(0), m_pendingSync(0)
{
	m_mutex.Create("SceMsgMwCommandSessionCommand");
}

void CommandSession::Close()
{
	ScopedLock lock(&m_mutex);

	m_processId = -1;
	if (m_session != NULL) {
		m_session->destroy();
		m_session = NULL;
		m_buffer.Reset();
	}
}

CommandSession::~CommandSession()
{
	Close();
	m_server->RemoveWorkDirectory(m_id);
}

int CommandSession::Open(IPMI::Server *server, const IPMI::Session::Config *config,
			 IPMI::Session **session)
{
	m_buffer = new Buffer(config->bufferSize);

	void *data = m_buffer->m_data;

	if (data == NULL)
		return MSG_ERROR_OUT_OF_MEMORY;

	*session = NULL;
	if (server->createSession(&m_session, this, data) == 0) {
		*session = m_session;
		m_processId = m_session->getProcessId();
		return 0;
	}
	return MSG_ERROR_INIT_FAILED;
}

void CommandSession::UseNetwork(bool use)
{
	ScopedLock lock(&m_mutex);

	if (m_processId == -1)
		return;
	m_server->UseNetwork(m_processId, use);
}

void CommandSession::Respond(SceUInt32, int requestId, int result, const void *data, SceSize size)
{
	ScopedLock lock(&m_mutex);

	if (m_session != NULL)
		m_session->respondToAsyncMethodRequest(requestId, result, data, size);
}

void CommandSession::SetResult(SceUInt8 id, int result, const void *data, SceSize size)
{
	ScopedLock lock(&m_mutex);

	m_server->SetResult(id, result, data, size);
}

bool CommandSession::Notify(int kind, SceUInt32 targets)
{
	struct {
		int kind;
		SceUInt32 targets;
	} message;

	if (m_type != TYPE_APP)
		return false;

	sce_paf_memset(&message, 0, sizeof(message));
	switch (kind) {
	case NOTIFY_SYNC:
		message.kind = NOTIFY_SYNC;
		if (targets != 0) {
			message.targets |= targets;
			m_pendingSync |= targets;
		} else {
			message.targets = SYNC_TARGET_ALL;
			m_pendingSync |= SYNC_TARGET_ALL;
		}
		break;
	case NOTIFY_2:
		message.kind = NOTIFY_2;
		break;
	default:
		return false;
	}

	SceUInt32 timeout = 16000;
	if (m_session->sendMsg(0, &message, sizeof(message), &timeout) != 0)
		return false;
	return true;
}

void CommandSession::SetSuspended(int suspended)
{
	m_suspended = suspended;
}

void CommandSession::SetPendingSync(SceUInt32 targets)
{
	m_pendingSync = targets;
}

}
