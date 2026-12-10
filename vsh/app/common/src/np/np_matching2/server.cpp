/*
 * SceNpMatching2: a matching server of a context. It connects, logs the user in over SSL, keeps
 * the connection alive and holds the lobbies and rooms joined on it.
 */

#include <skeleton.h>
#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"
#include "connection.h"

AbstractServer::~AbstractServer()
{
}

Server::Server(void)
	: m_commId(NULL), m_passPhrase(NULL), m_npId(NULL), m_serverId(0),
	m_status(SCE_NP_MATCHING2_SERVER_STATUS_NONE), m_state(SERVER_STATE_NONE), m_userId(0),
	m_keepAliveInterval(0), m_handlerFactory(this), m_connection(&m_handlerFactory),
	m_sslConnection(&m_handlerFactory)
{
	sceClibMemset(&m_failure, 0, sizeof(m_failure));
	sceClibMemset(m_session, 0, sizeof(m_session));
	sceClibMemset(m_leftSession, 0, sizeof(m_leftSession));
	sceClibMemset(&m_sessionKey, 0, sizeof(m_sessionKey));
	sceClibMemset(&m_sessionData, 0, sizeof(m_sessionData));
	sceClibMemset(&m_keepAliveData, 0, sizeof(m_keepAliveData));
}

Server::~Server()
{
	deleteSessions();
}

int Server::init(SceNpMatching2ServerId serverId, SceNpMatching2ServerStatus status,
	const SceNpCommunicationId *commId, const SceNpCommunicationPassphrase *passPhrase,
	const SceNpId *npId, const HostList *hostList, WorkBuffer *sendBuffer,
	WorkBuffer *recvBuffer)
{
	int ret;

	ret = m_connection.init(hostList);
	if (ret < 0)
		return ret;
	m_connection.setPingInterval(CONNECTION_PING_INTERVAL_DEFAULT);
	m_connection.m_sendBuffer = sendBuffer;
	m_connection.m_recvBuffer = recvBuffer;
	m_connection.m_pinging = true;
	ret = m_sslConnection.init(hostList);
	if (ret < 0)
		return ret;
	m_sslConnection.setPort(443);
	m_sslConnection.setPingInterval(CONNECTION_PING_INTERVAL_DEFAULT);
	m_sslConnection.m_pinging = true;
	m_sslConnection.m_sendBuffer = sendBuffer;
	m_sslConnection.m_recvBuffer = recvBuffer;
	m_serverId = serverId;
	m_status = status;
	m_commId = commId;
	m_passPhrase = passPhrase;
	m_npId = npId;
	sceClibMemset(&m_failure, 0, sizeof(m_failure));
	return ret;
}

int Server::connect(SceNpMatching2ServerStatus *status)
{
	int ret;

	if (m_state == SERVER_STATE_NONE)
		m_state = SERVER_STATE_CONNECT;
	ret = update();
	if (ret < 0)
		return ret;
	if (status != NULL)
		*status = m_status;
	return 0;
}

int Server::send(AutoPtr<Transaction> &transaction)
{
	int ret;

	ret = m_connection.send(transaction);
	if (ret < 0)
		return ret;
	if (m_state == SERVER_STATE_CONNECTED || m_state == SERVER_STATE_NONE) {
		m_status = SCE_NP_MATCHING2_SERVER_STATUS_AVAILABLE;
		m_state = SERVER_STATE_LOGIN;
	}
	return 0;
}

int Server::update(void)
{
	bool idle = false;
	int ret;
	int i;

	if (m_serverId == SCE_NP_MATCHING2_INVALID_SERVER_ID)
		return 0;
	if (m_state == SERVER_STATE_NONE)
		return 0;
	if (m_state == SERVER_STATE_CONNECT) {
		ret = requestConnect();
		if (ret < 0)
			goto system_error;
	}
	if (m_state == SERVER_STATE_CONNECTING) {
		ret = m_connection.update();
		if (ret < 0)
			goto connection_error;
		ret = m_failure.errorCode;
		if (ret < 0)
			goto server_error;
	}
	if (m_status != SCE_NP_MATCHING2_SERVER_STATUS_AVAILABLE)
		return 0;
	if (m_state == SERVER_STATE_CONNECTED)
		m_state = SERVER_STATE_LOGIN;
	if (m_state == SERVER_STATE_LOGIN) {
		ret = requestLogin();
		if (ret < 0)
			goto system_error;
	}
	if (m_state == SERVER_STATE_LOGGING_IN) {
		ret = m_sslConnection.update();
		if (ret < 0)
			goto login_error;
		ret = m_failure.errorCode;
		if (ret < 0)
			goto server_error;
	}
	if (m_state == SERVER_STATE_LOGGED_IN) {
		m_sslConnection.close(SCE_NP_MATCHING2_ERROR_ABORTED);
		m_state = SERVER_STATE_READY;
	} else if (m_state != SERVER_STATE_READY) {
		return 0;
	}
	ret = updateKeepAlive();
	if (ret < 0)
		goto system_error;
	ret = m_connection.update();
	if (ret < 0)
		goto connection_error;
	ret = m_failure.errorCode;
	if (ret < 0)
		goto server_error;
	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] == NULL)
			continue;
		if (m_session[i]->m_replyType == m_session[i]->m_requestType)
			idle = true;
		if (m_session[i]->update() < 0) {
			if (m_session[i] != NULL)
				delete m_session[i];
			m_session[i] = NULL;
		}
	}
	deleteLeftSessions();
	if (idle) {
		if (!m_connection.m_persistent)
			m_connection.m_persistent = true;
	} else if (m_connection.m_persistent == true) {
		m_connection.m_persistent = false;
	}
	return 0;

server_error:
	abort(ret, m_failure.cause);
	return ret;
connection_error:
	abort(ret, m_connection.m_errorCause);
	return ret;
login_error:
	abort(ret, m_sslConnection.m_errorCause);
	return ret;
system_error:
	abort(ret, SCE_NP_MATCHING2_EVENT_CAUSE_SYSTEM_ERROR);
	return ret;
}

int Server::addSession(Session *session)
{
	int i;

	if (session == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] != NULL &&
			m_session[i]->getWorldNumber() == session->getWorldNumber() &&
			m_session[i]->getLobbyNumber() == session->getLobbyNumber() &&
			m_session[i]->getRoomNumber() == session->getRoomNumber())
			return SCE_NP_MATCHING2_ERROR_ALREADY_JOINED;
	}
	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] == NULL) {
			m_session[i] = session;
			break;
		}
	}
	if (i == NP_MATCHING2_SESSION_MAX)
		return SCE_NP_MATCHING2_ERROR_JOINED_SESSION_MAX;
	session->m_connection.m_sendBuffer = m_sslConnection.m_sendBuffer;
	session->m_connection.m_recvBuffer = m_sslConnection.m_recvBuffer;
	session->setParent(this);
	return 0;
}

int Server::removeSession(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
{
	int i;
	int j;

	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] != NULL && m_session[i]->getWorldNumber() == worldNumber &&
			m_session[i]->getLobbyNumber() == lobbyNumber &&
			m_session[i]->getRoomNumber() == roomNumber)
			break;
	}
	if (i == NP_MATCHING2_SESSION_MAX)
		return SCE_NP_MATCHING2_ERROR_SESSION_NOT_FOUND;
	for (j = 0; m_leftSession[j] != NULL; ) {
		if (++j >= NP_MATCHING2_SESSION_MAX)
			return 0;
	}
	m_leftSession[j] = m_session[i];
	m_session[i] = NULL;
	return 0;
}

STUB_FUNC(int, Server::sendSessionUpdate, (SceUChar8 kind,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	SceNpMatching2RoomNumber roomNumber))

void Server::abort(int errorCode, SceUChar8 cause)
{
	int i;

	m_connection.close(errorCode);
	m_connection.resume();
	m_sslConnection.m_pinging = false;
	m_sslConnection.close(errorCode);
	m_sslConnection.resume();
	sceClibMemset(&m_failure, 0, sizeof(m_failure));
	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] != NULL)
			m_session[i]->abort(errorCode, cause);
	}
	deleteSessions();
	m_state = SERVER_STATE_NONE;
}

void Server::cancel(void)
{
	int i;

	m_sslConnection.abort();
	m_connection.abort();
	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] != NULL)
			m_session[i]->cancel();
	}
}

int Server::acceptServer(CtxVisitor *visitor)
{
	return visitor->visitServer(this);
}

/* waits for the lobby and room classes, whose accept is a slot of the session's own vtable */
STUB_FUNC(int, Server::acceptTarget, (SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber,
	CtxVisitor *visitor))

int Server::accept(CtxVisitor *visitor)
{
	return visitor->visitServer(this);
}

STUB_FUNC(int, Server::requestConnect, (void))
STUB_FUNC(int, Server::requestLogin, (void))
STUB_FUNC(int, Server::updateKeepAlive, (void))

int Server::lookupSession(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber,
	Session **session)
{
	int i;

	if (session == NULL)
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	for (i = 0; ; ) {
		if (m_session[i] != NULL && m_session[i]->getWorldNumber() == worldNumber &&
			m_session[i]->getLobbyNumber() == lobbyNumber &&
			m_session[i]->getRoomNumber() == roomNumber)
			break;
		if (++i >= NP_MATCHING2_SESSION_MAX)
			return SCE_NP_MATCHING2_ERROR_SESSION_NOT_FOUND;
	}
	if (m_session[i] == NULL)
		return SCE_NP_MATCHING2_ERROR_SESSION_NOT_FOUND;
	*session = m_session[i];
	return 0;
}

void Server::deleteLeftSessions(void)
{
	int i;

	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_leftSession[i] != NULL) {
			delete m_leftSession[i];
			m_leftSession[i] = NULL;
		}
	}
}

void Server::deleteSessions(void)
{
	int i;

	deleteLeftSessions();
	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] != NULL) {
			delete m_session[i];
			m_session[i] = NULL;
		}
	}
}

/* the matching XML of the title over HTTP */
STUB_FUNC(int, npMatching2ServerListCreate, (const SceNpCommunicationId *commId,
	const char *environment, struct NpMatching2ServerList *list))
STUB_FUNC(int, npMatching2ServerListAbort, (struct NpMatching2ServerList *list))
STUB_FUNC(int, npMatching2ServerListDestroy, (struct NpMatching2ServerList *list))
STUB_FUNC(int, npMatching2ServerListLoad, (struct NpMatching2ServerList *list))
