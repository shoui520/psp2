#include <std/string.h>
#include "command_request.h"

namespace msgmw {

CommandRequest::CommandRequest(IntrusivePtr<CommandSession> session, int method,
			       const void *param, SceSize size)
	: m_session(session),
	  m_sessionId(session.Get() != NULL ? session->m_id : 0),
	  m_method(method),
	  m_param(new Buffer(size)),
	  m_usesNetwork(false)
{
	if (m_param->m_data != NULL)
		sce_paf_memcpy(m_param->m_data, param, size);
}

CommandRequest::~CommandRequest()
{
	if (m_usesNetwork)
		m_session->UseNetwork(false);
}

void CommandRequest::BeginNetwork()
{
	if (!m_usesNetwork) {
		m_usesNetwork = true;
		m_session->UseNetwork(true);
	}
}

bool CommandRequest::IsSessionActive()
{
	if (m_session.Get() != NULL)
		return m_session->IsActive();
	return false;
}

void CommandRequest::ClearPendingSync(SceUInt32 targets)
{
	if (m_session.Get() != NULL)
		m_session->SetPendingSync(m_session->m_pendingSync & ~targets);
}

AsyncCommandRequest::AsyncCommandRequest(IntrusivePtr<CommandSession> session, int method,
					 const void *param, SceSize size, int requestId)
	: CommandRequest(session, method, param, size), m_requestId(requestId)
{
}

void AsyncCommandRequest::Respond(int result, const void *data, SceSize size)
{
	if (m_requestId != -1) {
		m_session->Respond(m_method, m_requestId, result, data, size);
		m_requestId = -1;
	}
}

AsyncCommandRequest::~AsyncCommandRequest()
{
	Respond(MSG_ERROR_INIT_FAILED, NULL, 0);
}

SyncCommandRequest::SyncCommandRequest(IntrusivePtr<CommandSession> session, int method,
				       const void *param, SceSize size, SceUInt8 resultId)
	: CommandRequest(session, method, param, size), m_resultId(resultId)
{
}

void SyncCommandRequest::Respond(int result, const void *data, SceSize size)
{
	if (m_resultId < CommandSession::MAX_RESULTS) {
		m_session->SetResult(m_resultId, result, data, size);
		m_resultId = CommandSession::MAX_RESULTS;
	}
}

SyncCommandRequest::~SyncCommandRequest()
{
	Respond(MSG_ERROR_INIT_FAILED, NULL, 0);
}

LocalCommandRequest::LocalCommandRequest(int method, const void *param, SceSize size)
	: CommandRequest(IntrusivePtr<CommandSession>(), method, param, size)
{
}

LocalCommandRequest::~LocalCommandRequest()
{
}

void LocalCommandRequest::Respond(int, const void *, SceSize)
{
}

}
