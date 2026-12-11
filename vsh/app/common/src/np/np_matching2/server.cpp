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

int Server::sendSessionUpdate(SceUChar8 kind, SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
{
	UpdateSessionHandler *handler = new UpdateSessionHandler(getUserId(), getSessionKey(),
		worldNumber);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (kind == SESSION_KIND_ROOM)
		handler->m_roomNumber = roomNumber;
	else
		handler->m_lobbyNumber = lobbyNumber;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	/* the library's own request: no callback, timeout, context or request id */
	transaction->setCallback(NULL);
	transaction->setCallbackArg(NULL);
	transaction->setTimeout(0);
	transaction->setContextId(0);
	transaction->setRequestId(0);
	return m_connection.send(transaction);
}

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

int Server::acceptTarget(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber,
	CtxVisitor *visitor)
{
	Session *session = NULL;
	int ret;

	ret = lookupSession(worldNumber, lobbyNumber, roomNumber, &session);
	if (ret >= 0)
		ret = session->visit(visitor);
	return ret;
}

int Server::accept(CtxVisitor *visitor)
{
	return visitor->visitServer(this);
}

/* a keep-alive that failed stops the server with the context error */
static void keepAliveCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId reqId,
	SceNpMatching2Event event, int errorCode, const void *data, void *arg)
{
	Server *server = (Server *)arg;

	if (errorCode < 0) {
		server->m_failure.errorCode = errorCode;
		server->m_failure.cause = SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ERROR;
	}
}

/* the answers to the connect and login requests move the server on */
static void serverCallback(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId reqId,
	SceNpMatching2Event event, int errorCode, const void *data, void *arg)
{
	Server *server = (Server *)arg;

	if (server == NULL)
		return;
	switch (event) {
	case SERVER_EVENT_CONNECT:
		if (errorCode < 0) {
			server->m_failure.errorCode = errorCode;
			server->m_failure.cause = SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ERROR;
		} else if (data == NULL) {
			server->m_failure.errorCode = NP_MATCHING2_ERROR_FAILED;
			server->m_failure.cause = SCE_NP_MATCHING2_EVENT_CAUSE_SYSTEM_ERROR;
		} else {
			server->m_state = SERVER_STATE_CONNECTED;
			server->m_status = ((const SceNpMatching2Server *)data)->status;
		}
		break;
	case SERVER_EVENT_LOGIN:
		if (errorCode < 0) {
			server->m_failure.errorCode = errorCode;
			server->m_failure.cause = SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ERROR;
		} else {
			server->m_state = SERVER_STATE_LOGGED_IN;
			/* keep alive at four fifths of the server's interval */
			server->m_keepAliveInterval = server->m_keepAliveInterval / 10 * 8;
			server->m_keepAliveTimer.startSeconds(server->m_keepAliveInterval);
		}
		break;
	default:
		server->m_failure.errorCode = NP_MATCHING2_ERROR_FAILED;
		server->m_failure.cause = SCE_NP_MATCHING2_EVENT_CAUSE_SYSTEM_ERROR;
		break;
	}
}

/* sends the connect request, the first the server answers */
int Server::sendConnect(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId requestId,
	const SceNpMatching2RequestOptParam *optParam)
{
	AutoPtr<ReplyHandler> handler(new ConnectHandler(m_serverId, m_commId, m_passPhrase));

	if (handler.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), handler));
	int ret;

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (optParam != NULL) {
		transaction->setCallback(optParam->cbFunc);
		transaction->setCallbackArg(optParam->cbFuncArg);
		transaction->setTimeout(optParam->timeout);
	}
	transaction->setContextId(ctxId);
	transaction->setRequestId(requestId);
	ret = m_connection.send(transaction);
	if (ret < 0)
		return ret;
	m_state = SERVER_STATE_CONNECTING;
	return 0;
}

/* logs the user in over SSL with an NP ticket; the reply fills the server's session data */
int Server::sendLogin(SceNpMatching2ContextId ctxId, SceNpMatching2RequestId requestId,
	const char *environment, const SceNpCommunicationId *commId, const SceNpId *npId,
	const SceNpCommunicationPassphrase *passPhrase, const char *reserved)
{
	int ret;

	if (m_state != SERVER_STATE_LOGIN)
		return 0;
	if (npId == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;

	AutoPtr<ReplyHandler> handler(new LoginHandler(m_serverId, environment, commId, npId,
		passPhrase, reserved, &m_userId, &m_sessionKey, &m_sessionData, &m_keepAliveData,
		&m_keepAliveInterval));

	if (handler.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), handler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	transaction->setCallback(serverCallback);
	transaction->setCallbackArg(this);
	transaction->setTimeout(SERVER_LOGIN_TIMEOUT);
	transaction->setContextId(ctxId);
	transaction->setRequestId(requestId);
	ret = m_sslConnection.send(transaction);
	if (ret < 0)
		return ret;
	m_state = SERVER_STATE_LOGGING_IN;
	return 0;
}

int Server::requestConnect(void)
{
	SceNpMatching2RequestOptParam optParam;

	sceClibMemset(&optParam, 0, sizeof(optParam));
	optParam.cbFunc = serverCallback;
	optParam.cbFuncArg = this;
	return sendConnect(0, 0, &optParam);
}

int Server::requestLogin(void)
{
	NpAdapter *adapter = NpAdapter::create();

	return sendLogin(0, 0, adapter->m_environment, m_commId, m_npId, m_passPhrase,
		adapter->m_reserved);
}

/*
 * Each time the keep-alive timer runs out: tells the server which worlds the idle sessions are
 * in, the library's own request, answered into the keep-alive data.
 */
int Server::updateKeepAlive(void)
{
	SceNpMatching2WorldNumber worldNumber[NP_MATCHING2_SESSION_MAX];
	SceUShort16 worldNum;
	int i;
	int ret;

	if (m_state != SERVER_STATE_READY)
		return 0;
	if (!m_keepAliveTimer.isExpired())
		return 0;
	worldNum = 0;
	for (i = 0; i < NP_MATCHING2_SESSION_MAX; i++) {
		if (m_session[i] != NULL &&
			m_session[i]->getReplyType() == m_session[i]->getRequestType()) {
			worldNumber[worldNum] = m_session[i]->getWorldNumber();
			worldNum++;
		}
	}

	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->setServer(this);

	KeepAliveHandler *keepAlive = new KeepAliveHandler(message, message.get());
	AutoPtr<ReplyHandler> handler(keepAlive);

	if (keepAlive == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!keepAlive->setWorldNumbers(worldNumber, worldNum))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	keepAlive->setKeepAliveData(&m_keepAliveData);

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), handler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	transaction->setContextId(0);
	transaction->setRequestId(0);
	transaction->setCallback(keepAliveCallback);
	transaction->setCallbackArg(this);
	ret = m_connection.send(transaction);
	if (ret < 0)
		return ret;
	m_keepAliveTimer.restart();
	return 0;
}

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
