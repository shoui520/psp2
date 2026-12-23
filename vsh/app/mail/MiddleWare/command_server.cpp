#include <kernel/processmgr.h>
#include <std/string.h>
#include "command_server.h"
#include "event_manager.h"
#include "mw_util.h"
#include "process_manager.h"
#include "receive_manager.h"
#include "send_manager.h"
#include "server.h"
#include "temp_folder.h"
#include "user_session.h"

extern "C" {
int SceNetCtl_777FE4C2(SceUID processId, SceUID serverProcessId);
int SceNetCtl_8B2FEFAA(SceUID processId, SceUID serverProcessId);
}

namespace msgmw {

CommandServer::CommandServer(Server *server) :
	paf::thread::Thread(0x10000114, 0x8000, "SceMsgMwIPMIEventHandler", NULL), m_ipmi(NULL),
	m_workSize(0), m_server(server), m_lastSessionId(GetCurrentTick())
{
	m_sessionMutex.Create("SceMsgMwCommandServerSession");
	m_resultMutex.Create("SceMsgMwCommandServerResult");
	m_networkMutex.Create("SceMsgMwCommandSeverNetwork");
}

CommandServer::~CommandServer()
{
}

void CommandServer::Term()
{
	if (m_ipmi != NULL)
		m_ipmi->shutdownDispatcher();
	m_proxyEvent.Close();
	Cancel();
	Join();
	m_sessions.clear();
	if (m_ipmi != NULL) {
		m_ipmi->destroy();
		m_ipmi = NULL;
	}
	m_ipmiBuffer.Reset();
}

int CommandServer::Init()
{
	if (m_ipmi != NULL)
		return MSG_ERROR_INIT_FAILED;

	IPMI::Server::Config config;

	sce_paf_memset(config.serviceName, 0, sizeof(config.serviceName) + 1);
	sce_paf_strncpy(config.serviceName, "SceMwIPMIServer", sizeof(config.serviceName));
	config.maxMessageSize = 0xF00;
	config.pEventHandler = this;
	config.maxRequestSize = 0x10;
	m_workSize = IPMI::Server::getWorkBufferSize(&config);
	m_ipmiBuffer = new Buffer(0x100);
	if (IPMI::Server::create(&m_ipmi, &config, this, m_ipmiBuffer->m_data) != 0) {
		Term();
		return MSG_ERROR_OUT_OF_MEMORY;
	}
	m_proxyEvent.Open("ScePsnMailProxy");
	Start();
	return 0;
}

void CommandServer::SetResult(SceUInt8 id, int result, const void *data, SceSize size)
{
	ScopedLock lock(&m_resultMutex);
	IntrusivePtr<Buffer> buffer(new Buffer(size));

	sce_paf_memcpy(buffer->m_data, data, size);

	Result &entry = m_results[id];

	entry.data = buffer;
	entry.result = result;
	m_proxyEvent.Set(1 << id);
}

int CommandServer::UseNetwork(SceUID processId, bool use)
{
	ScopedLock lock(&m_networkMutex);

	if (m_networkUses.find(processId) == m_networkUses.end())
		m_networkUses[processId] = 0;

	int &uses = m_networkUses[processId];

	if (uses == 0)
		SceNetCtl_777FE4C2(processId, sceKernelGetProcessId());
	uses += use ? 1 : -1;
	if (uses == 0)
		SceNetCtl_8B2FEFAA(processId, sceKernelGetProcessId());
	return uses;
}

void CommandServer::RemoveWorkDirectory(SceUInt64 sessionId)
{
	m_server->m_tempFolder->RemoveWorkDirectory(sessionId);
}

void CommandServer::Notify(int userId, int kind, SceUInt64 sessionId)
{
	IntrusivePtr<UserSession> user = m_server->FindSession(userId);

	if (user.Get() == NULL)
		return;

	int count = 0;

	{
		ScopedLock lock(&m_sessionMutex);

		for (SessionMap::iterator it = m_sessions.begin(); it != m_sessions.end(); ++it) {
			CommandSession *session = it->second.Get();

			if (session->IsActive() && session->Notify(kind, 0) &&
			    (sessionId == 0 || sessionId == session->m_id))
				++count;
		}
	}
	if (sessionId != 0)
		return;

	if (kind == CommandSession::NOTIFY_SYNC && count == 0) {
		SyncParam param;

		sce_paf_memset(&param, 0, sizeof(param));
		param.flags = 2;
		param.targets = SYNC_TARGET_ALL;
		user->m_receiveManager->Push(
			new LocalCommandRequest(COMMAND_SYNC, &param, sizeof(param)));
	}
}

void CommandServer::SetAppSuspended(int appId, int suspended)
{
	ScopedLock lock(&m_sessionMutex);

	for (SessionMap::iterator it = m_sessions.begin(); it != m_sessions.end(); ++it) {
		CommandSession *session = it->second.Get();

		if (session->GetAppId() != appId)
			continue;

		int previous = session->m_suspended;

		session->SetSuspended(suspended);
		if (previous != 0 && suspended == 0) {
			session->Notify(CommandSession::NOTIFY_SYNC, 0);
		} else if (previous == 0 && suspended != 0 && session->m_pendingSync != 0) {
			session->SetPendingSync(0);

			IntrusivePtr<UserSession> user = m_server->FindSession(session->m_userId);

			if (user.Get() != NULL) {
				SyncParam param;

				sce_paf_memset(&param, 0, sizeof(param));
				param.flags = 2;
				param.targets = SYNC_TARGET_ALL;
				user->m_receiveManager->Push(new LocalCommandRequest(
					COMMAND_SYNC, &param, sizeof(param)));
			}
		}
	}
}

int CommandServer::onNewClient(IPMI::Server *server, const IPMI::Session::Config *config,
			       const void *param, SceSize paramSize)
{
	if (param == NULL || paramSize != sizeof(ConnectParam))
		return -1;

	const ConnectParam *connect = (const ConnectParam *)param;
	SceUInt64 id = connect->sessionId;
	int type = connect->type;
	int userId = connect->userId;

	if (id == 0)
		id = ++m_lastSessionId;

	IntrusivePtr<CommandSession> session(new CommandSession(this, userId, type, id));
	IPMI::Session *ipmi = NULL;

	if (session->Open(server, config, &ipmi) != 0)
		return -1;

	int err = 0;
	ScopedLock lock(&m_sessionMutex);

	if (m_sessions.find(ipmi) != m_sessions.end())
		return -1;
	m_sessions[ipmi] = session;

	IntrusivePtr<UserSession> user = m_server->FindSession(userId);

	if (user.Get() != NULL) {
		switch (type) {
		case CommandSession::TYPE_APP:
			m_server->m_processManager->AddSession(config->appId, session->m_id);
			break;
		case CommandSession::TYPE_RESIDENT:
			break;
		}
	}
	return err;
}

void CommandServer::Dispatch(IntrusivePtr<CommandRequest> request, int userId)
{
	IntrusivePtr<UserSession> user = m_server->FindSession(userId);

	if (user.Get() == NULL)
		return;

	switch (request->m_method) {
	case COMMAND_CONNECT:
		request->Respond(0, NULL, 0);
		break;
	case 0x02:
	case 0x03:
	case 0x04:
	case 0x05:
	case 0x06:
	case 0x07:
	case 0x08:
	case 0x09:
	case 0x0A:
	case 0x0B:
	case 0x0C:
	case 0x0D:
	case 0x15:
		user->m_receiveManager->Push(request);
		break;
	case 0x0E:
	case 0x0F:
	case 0x10:
	case 0x11:
	case 0x12:
	case 0x13:
	case 0x14:
		user->m_sendManager->Push(request);
		break;
	case COMMAND_GET_WORK_DIRECTORY: {
		Buffer buffer(0xF00);
		TempFolder::WorkDirectory *directory =
			(TempFolder::WorkDirectory *)buffer.m_data;
		int err = m_server->m_tempFolder->CreateWorkDirectory(request->m_sessionId,
								      directory);

		request->Respond(err, directory, sizeof(*directory));
		break;
	}
	case COMMAND_17:
	case COMMAND_GET_SYNC_RESULT:
		request->Respond(0, NULL, 0);
		break;
	case COMMAND_REQUEST_SYNC: {
		const RequestSyncParam *sync = (const RequestSyncParam *)request->m_param->m_data;
		int count = 0;

		for (SessionMap::iterator it = m_sessions.begin(); it != m_sessions.end(); ++it) {
			CommandSession *session = it->second.Get();

			if (session->IsActive() &&
			    session->Notify(CommandSession::NOTIFY_SYNC, sync->targets))
				++count;
		}
		if (count == 0) {
			SyncParam param;

			sce_paf_memset(&param, 0, sizeof(param));
			param.flags = (sync->flags & 1) ? 0 : 2;
			param.targets = sync->targets != 0 ? sync->targets : SYNC_TARGET_ALL;
			user->m_receiveManager->Push(
				new LocalCommandRequest(COMMAND_SYNC, &param, sizeof(param)));
		}
		request->Respond(0, NULL, 0);
		break;
	}
	}
}

void CommandServer::CloseSession(IPMI::Session *ipmi)
{
	ScopedLock lock(&m_sessionMutex);
	SessionMap::iterator it = m_sessions.find(ipmi);

	if (it != m_sessions.end()) {
		int userId = it->second->m_userId;
		IntrusivePtr<UserSession> user = m_server->FindSession(userId);
		IntrusivePtr<CommandSession> session = it->second;

		if (user.Get() != NULL) {
			if (it->second->m_type != CommandSession::TYPE_RESIDENT)
				m_server->m_processManager->RemoveSession(ipmi->getAppId(),
									  it->second->m_id);
			user->m_eventManager->Enqueue(
				new Event(Event::TYPE_SESSION_CLOSED, session->m_id, 0, NULL));
		}
		session->Close();
		m_sessions.erase(it);

		SceUInt32 targets = session->m_pendingSync;

		if (targets != 0) {
			RequestSyncParam param;

			sce_paf_memset(&param, 0, sizeof(param));
			param.targets = targets;
			Dispatch(new LocalCommandRequest(COMMAND_REQUEST_SYNC, &param, sizeof(param)),
				 userId);
		}
	}
}

void CommandServer::onSessionClosedByClient(IPMI::Session *session)
{
	CloseSession(session);
}

void CommandServer::onSessionKilled(IPMI::Session *session)
{
	onSessionClosedByClient(session);
}

void CommandServer::onSyncMethodDispatch(IPMI::Session *ipmi, SceUInt32 methodId, void *in,
					 SceSize inSize, SceUInt32 outCount, void *out,
					 SceSize outSize)
{
	if (methodId == COMMAND_GET_SYNC_RESULT) {
		ScopedLock lock(&m_resultMutex);
		int result = 0;
		ResultMap::iterator it = m_results.find((SceUInt8)((const Ticket *)in)->id);

		if (it != m_results.end()) {
			result = it->second.result;
			m_results.erase(it);
		}
		ipmi->respondToSyncMethodRequest(result, (const void *)NULL, 0);
		return;
	}

	Ticket ticket;

	ticket.id = 0;
	ticket.result = MSG_ERROR_INIT_FAILED;
	{
		ScopedLock lock(&m_resultMutex);

		for (SceUInt8 id = 0; id < CommandSession::MAX_RESULTS; ++id) {
			if (m_results.find(id) == m_results.end()) {
				ticket.id = id;
				m_results[id] = Result();
				ticket.result = 0;
				break;
			}
		}
	}
	ipmi->respondToSyncMethodRequest(ticket.result, &ticket, sizeof(ticket));
	if (ticket.result != 0)
		return;

	IntrusivePtr<CommandSession> session;

	{
		ScopedLock lock(&m_sessionMutex);
		SessionMap::iterator it = m_sessions.find(ipmi);

		if (it == m_sessions.end())
			return;
		session = it->second;
	}

	IntrusivePtr<CommandRequest> request(
		new SyncCommandRequest(session, methodId, in, inSize, ticket.id));

	Dispatch(request, session->m_userId);
}

void CommandServer::onAsyncMethodDispatch(IPMI::Session *ipmi, SceUInt32 requestId,
					  SceUInt32 methodId, void *in, SceSize inSize, void *out,
					  SceSize outSize)
{
	IntrusivePtr<CommandSession> session;

	{
		ScopedLock lock(&m_sessionMutex);
		SessionMap::iterator it = m_sessions.find(ipmi);

		if (it == m_sessions.end())
			return;
		session = it->second;
	}

	IntrusivePtr<CommandRequest> request(
		new AsyncCommandRequest(session, methodId, in, inSize, requestId));

	Dispatch(request, session->m_userId);
}

void CommandServer::EntryFunction()
{
	Buffer buffer(m_workSize);

	m_ipmi->runDispatcher(buffer.m_data, m_workSize);
}

}
