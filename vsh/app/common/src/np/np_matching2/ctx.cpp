/*
 * SceNpMatching2Ctx: one context of the title, the servers it knows and what the title joined on
 * them.
 */

#include <libkernel/libkernel.h>
#include <libnet/netinternal.h>
#include "np_matching2_internal.h"

SceNpMatching2ContextCallback Ctx::s_callback = NULL;
void *Ctx::s_callbackArg = NULL;

AbstractCtx::~AbstractCtx()
{
}

Ctx::Ctx(SceNpMatching2ContextId ctxId, const SceNpId *npId, const SceNpCommunicationId *commId,
	const SceNpCommunicationPassphrase *passPhrase)
{
	m_ctxId = ctxId;
	m_commId = *commId;
	m_passPhrase = *passPhrase;
	m_npId = *npId;
	m_defaultOptParam = NULL;
	m_signalingCallback = NULL;
	m_signalingCallbackArg = NULL;
	m_requestSerial = 1;
	m_state = CTX_STATE_NONE;
	m_flags = 0;
	m_serverIndex = 0;
	m_serverNum = 0;
	sceClibMemset(&m_serverList, 0, sizeof(m_serverList));
}

Ctx::~Ctx()
{
	if (m_state != CTX_STATE_NONE) {
		term();
		m_updateMutex.destroy();
	}
	if (m_defaultOptParam != NULL)
		delete m_defaultOptParam;
}

int Ctx::init(void)
{
	int ret;
	int i;

	for (i = 0; i < CTX_SERVER_MAX; i++)
		m_server[i].setParent(this);
	if (m_sendBuffer.init(m_sendArea, sizeof(m_sendArea)) != WORK_BUFFER_OK)
		return NP_MATCHING2_ERROR_FAILED;
	if (m_recvBuffer.init(m_recvArea, sizeof(m_recvArea)) != WORK_BUFFER_OK)
		return NP_MATCHING2_ERROR_FAILED;
	ret = m_mutex.create("SceNpMatching2Ctx", SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE);
	if (ret < 0)
		return ret;
	ret = m_updateMutex.create("SceNpMatching2Ctx", SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE);
	if (ret < 0) {
		m_mutex.destroy();
		return ret;
	}
	m_state = CTX_STATE_STOPPED;
	return 0;
}

int Ctx::start(SceUInt64 timeout)
{
	int ret = 0;

	m_mutex.lock();
	if (m_state == CTX_STATE_STARTED) {
		ret = SCE_NP_MATCHING2_ERROR_CONTEXT_ALREADY_STARTED;
	} else if (m_state == CTX_STATE_STOPPED) {
		m_state = CTX_STATE_STARTING;
		m_startTimer.start(timeout);
	} else {
		ret = SCE_NP_MATCHING2_ERROR_BUSY;
	}
	m_mutex.unlock();
	return ret;
}

int Ctx::stop(void)
{
	int ret = 0;

	m_mutex.lock();
	if (m_state == CTX_STATE_STOPPED) {
		ret = SCE_NP_MATCHING2_ERROR_CONTEXT_NOT_STARTED;
	} else if (m_state == CTX_STATE_STOPPING || m_state == CTX_STATE_STOP_REQUESTED) {
		ret = SCE_NP_MATCHING2_ERROR_BUSY;
	} else if (m_state == CTX_STATE_CONNECTING || m_state == CTX_STATE_STARTING) {
		ret = SCE_NP_MATCHING2_ERROR_CONTEXT_NOT_STARTED;
	} else {
		m_state = CTX_STATE_STOP_REQUESTED;
		m_startTimer.start(2000000);
		m_flags = 0;
	}
	m_mutex.unlock();
	return ret;
}

int Ctx::abortStart(void)
{
	int i;

	NpAdapter::create()->abort();
	abortServerList();
	setFlag(CTX_FLAG_ABORT);
	for (i = 0; i < CTX_SERVER_MAX; i++)
		m_server[i].cancel();
	return 0;
}

int Ctx::getServerLocal(SceNpMatching2Server *server)
{
	int ret;

	if (server == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	ret = 0;
	m_mutex.lock();
	if (m_state == CTX_STATE_STARTED) {
		if (m_serverIndex < CTX_SERVER_MAX && m_serverIndex < m_serverNum) {
			server->serverId = m_server[m_serverIndex].m_serverId;
			server->status = m_server[m_serverIndex].m_status;
		} else {
			ret = SCE_NP_MATCHING2_ERROR_SERVER_NOT_FOUND;
		}
	} else {
		ret = SCE_NP_MATCHING2_ERROR_CONTEXT_NOT_STARTED;
	}
	m_mutex.unlock();
	return ret;
}

int Ctx::getServerIdList(SceNpMatching2ServerId *serverId, SceUShort16 serverIdNum)
{
	SceUShort16 i;

	m_mutex.lock();
	for (i = 0; i < m_serverNum && i < serverIdNum; i++)
		serverId[i] = m_server[i].m_serverId;
	m_mutex.unlock();
	return i;
}

int Ctx::getWorldIdList(const SceNpMatching2World *world, SceNpMatching2WorldId *worldId,
	SceUInt32 *worldIdNum)
{
	const SceNpMatching2World *entry;
	SceUInt32 num;
	SceUInt32 i;

	if (worldId == NULL || worldIdNum == NULL || world == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (m_server[m_serverIndex].m_status != SCE_NP_MATCHING2_SERVER_STATUS_AVAILABLE)
		return SCE_NP_MATCHING2_ERROR_SERVER_NOT_AVAILABLE;
	num = 0;
	for (i = 0; i < m_serverNum; i++) {
		for (entry = world; entry != NULL; entry = entry->next) {
			if (num == *worldIdNum)
				break;
			worldId[num++] = (SceUShort16)entry->worldId |
				(m_server[i].getServerId() << 16);
		}
	}
	*worldIdNum = num;
	return 0;
}

void Ctx::term(void)
{
	int i;

	if (m_state == CTX_STATE_NONE)
		return;
	abortStart();
	for (i = 0; i < CTX_SERVER_MAX; i++)
		m_server[i].cancel();
	m_updateMutex.lock();
	if (getState() != CTX_STATE_STOPPED)
		notifyStopped();
	m_state = CTX_STATE_NONE;
	m_updateMutex.unlock();
	m_mutex.destroy();
}

bool Ctx::isFor(const SceNpId *npId, const SceNpCommunicationId *commId)
{
	return sceClibMemcmp(&m_commId, commId, sizeof(m_commId)) == 0 &&
		sceClibMemcmp(&m_npId, npId, sizeof(m_npId)) == 0;
}

void Ctx::registerCallback(SceNpMatching2ContextCallback cbFunc, void *cbFuncArg)
{
	s_callback = cbFunc;
	s_callbackArg = cbFuncArg;
}

void Ctx::setSignalingCallback(SceNpMatching2SignalingCallback cbFunc)
{
	m_mutex.lock();
	m_signalingCallback = cbFunc;
	m_mutex.unlock();
}

void Ctx::setSignalingCallbackArg(void *cbFuncArg)
{
	m_mutex.lock();
	m_signalingCallbackArg = cbFuncArg;
	m_mutex.unlock();
}

int Ctx::queueSignalingEvent(SceNpMatching2RoomId roomId,
	SceNpMatching2RoomMemberId peerMemberId, SceNpMatching2Event event, int errorCode)
{
	struct NpMatching2SignalingEvent signalingEvent;
	int ret = 0;

	sceClibMemset(&signalingEvent, 0, sizeof(signalingEvent));
	signalingEvent.roomId = roomId;
	signalingEvent.peerMemberId = peerMemberId;
	signalingEvent.event = event;
	signalingEvent.errorCode = errorCode;
	m_mutex.lock();
	if (!m_signalingEvent.pushBack(signalingEvent))
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	m_mutex.unlock();
	return ret;
}

int Ctx::setDefaultRequestOptParam(const SceNpMatching2RequestOptParam *optParam)
{
	if (m_defaultOptParam != NULL) {
		delete m_defaultOptParam;
		m_defaultOptParam = NULL;
	}
	if (optParam != NULL) {
		m_defaultOptParam = new SceNpMatching2RequestOptParam(*optParam);
		if (m_defaultOptParam == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		if (m_defaultOptParam->timeout == 0)
			m_defaultOptParam->timeout = CTX_REQUEST_TIMEOUT_DEFAULT;
	}
	return 0;
}

void Ctx::setupTransaction(const SceNpMatching2RequestOptParam *optParam, SceUInt8 internal,
	SceNpMatching2RequestId *requestId, AutoPtr<Transaction> &transaction)
{
	SceUShort16 appReqId = 0;
	SceNpMatching2RequestCallback cbFunc = NULL;
	void *cbFuncArg = NULL;
	SceUInt32 timeout = 0;
	SceNpMatching2RequestId id;

	if (optParam != NULL) {
		appReqId = optParam->appReqId;
		cbFunc = optParam->cbFunc;
		cbFuncArg = optParam->cbFuncArg;
		timeout = optParam->timeout;
	} else if (m_defaultOptParam != NULL) {
		appReqId = m_defaultOptParam->appReqId;
		cbFunc = m_defaultOptParam->cbFunc;
		cbFuncArg = m_defaultOptParam->cbFuncArg;
		timeout = m_defaultOptParam->timeout;
	}
	if (cbFunc == NULL && m_defaultOptParam != NULL) {
		cbFunc = m_defaultOptParam->cbFunc;
		cbFuncArg = m_defaultOptParam->cbFuncArg;
	}
	if (timeout == 0)
		timeout = CTX_REQUEST_TIMEOUT_DEFAULT;
	id = makeRequestId(internal, appReqId);
	transaction->setContextId(m_ctxId);
	transaction->setRequestId(id);
	transaction->setCallback(cbFunc);
	transaction->setCallbackArg(cbFuncArg);
	transaction->setTimeout(timeout);
	if (requestId != NULL)
		*requestId = (id >> 16) | (id << 16);
}

void Ctx::resolveOptParam(const SceNpMatching2RequestOptParam *optParam,
	SceNpMatching2RequestId *requestId, SceNpMatching2RequestOptParam *resolved)
{
	SceUShort16 appReqId = 0;
	SceNpMatching2RequestCallback cbFunc = NULL;
	void *cbFuncArg = NULL;
	SceUInt32 timeout = 0;
	SceNpMatching2RequestId id;

	if (optParam != NULL) {
		appReqId = optParam->appReqId;
		cbFunc = optParam->cbFunc;
		cbFuncArg = optParam->cbFuncArg;
		timeout = optParam->timeout;
	} else if (m_defaultOptParam != NULL) {
		appReqId = m_defaultOptParam->appReqId;
		cbFunc = m_defaultOptParam->cbFunc;
		cbFuncArg = m_defaultOptParam->cbFuncArg;
		timeout = m_defaultOptParam->timeout;
	}
	if (cbFunc == NULL && m_defaultOptParam != NULL) {
		cbFunc = m_defaultOptParam->cbFunc;
		cbFuncArg = m_defaultOptParam->cbFuncArg;
	}
	if (timeout == 0)
		timeout = CTX_REQUEST_TIMEOUT_DEFAULT;
	id = makeRequestId(NP_MATCHING2_REQUEST_SOURCE_TITLE, appReqId);
	resolved->cbFunc = cbFunc;
	resolved->cbFuncArg = cbFuncArg;
	resolved->timeout = timeout;
	if (requestId != NULL)
		*requestId = (id >> 16) | (id << 16);
}

int Ctx::update(void)
{
	int ret;

	m_updateMutex.lock();
	if (m_state == CTX_STATE_NONE) {
		m_updateMutex.unlock();
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	}
	ret = run();
	m_updateMutex.unlock();
	return ret;
}

int Ctx::accept(CtxVisitor *visitor)
{
	return visitor->visitCtx(this);
}

int Ctx::acceptServer(SceNpMatching2ServerId serverId, CtxVisitor *visitor)
{
	Server *server;
	int ret;

	if (serverId == SCE_NP_MATCHING2_INVALID_SERVER_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_SERVER_ID;
	server = NULL;
	m_mutex.lock();
	ret = findServer(serverId, &server);
	if (ret >= 0)
		ret = server->acceptServer(visitor);
	m_mutex.unlock();
	return ret;
}

int Ctx::acceptFromChild(ChildNode *child, CtxVisitor *visitor)
{
	return visit(visitor);
}

int Ctx::visit(CtxVisitor *visitor)
{
	return visitor->visitCtx(this);
}

int Ctx::run(void)
{
	struct NpMatching2SignalingEvent signalingEvent;
	bool expired;
	bool done;
	int ret = 0;
	int i;

	switch (getState()) {
	case CTX_STATE_STOPPED:
		return 0;
	case CTX_STATE_STARTING:
		ret = NpAdapter::create()->updateEnvironment();
		if (ret >= 0) {
			int setupRet = setupServers();

			if (setupRet < 0)
				ret = setupRet;
		}
		if (testFlag(CTX_FLAG_ABORT)) {
			clearFlag(CTX_FLAG_ABORT);
			ret = SCE_NP_MATCHING2_ERROR_ABORTED;
		}
		if (ret < 0) {
			notifyError(SCE_NP_MATCHING2_CONTEXT_EVENT_START_OVER,
				SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ERROR, ret);
			return 0;
		}
		setState(CTX_STATE_CONNECTING);
		/* FALLTHROUGH */
	case CTX_STATE_CONNECTING:
		ret = connectServer();
		if (ret == 0) {
			m_mutex.lock();
			expired = m_startTimer.isExpired();
			m_mutex.unlock();
			if (expired) {
				ret = SCE_NP_MATCHING2_ERROR_TIMEDOUT;
			} else if (testFlag(CTX_FLAG_ABORT)) {
				ret = SCE_NP_MATCHING2_ERROR_ABORTED;
				clearFlag(CTX_FLAG_ABORT);
			}
		}
		if (ret < 0)
			notifyError(SCE_NP_MATCHING2_CONTEXT_EVENT_START_OVER,
				SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ERROR, ret);
		return 0;
	case CTX_STATE_STARTED:
		done = false;
		m_mutex.lock();
		if (m_signalingEvent.isEmpty())
			done = true;
		m_mutex.unlock();
		while (!done) {
			m_mutex.lock();
			signalingEvent = m_signalingEvent.front();
			m_signalingEvent.popFront();
			if (m_signalingEvent.isEmpty())
				done = true;
			m_mutex.unlock();
			if (m_signalingCallback != NULL)
				m_signalingCallback(m_ctxId, signalingEvent.roomId,
					signalingEvent.peerMemberId, signalingEvent.event,
					signalingEvent.errorCode, m_signalingCallbackArg);
		}
		for (i = 0; i < CTX_SERVER_MAX; i++)
			m_server[i].update();
		return 0;
	case CTX_STATE_STOPPING:
		m_mutex.lock();
		expired = m_startTimer.isExpired();
		m_mutex.unlock();
		if (expired)
			notifyStopped();
		return 0;
	case CTX_STATE_STOP_REQUESTED:
		if (disconnect() < 0)
			notifyStopped();
		else
			setState(CTX_STATE_STOPPING);
		return 0;
	default:
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	}
}

void Ctx::notifyStopped(void)
{
	int i;

	for (i = 0; i < CTX_SERVER_MAX; i++)
		m_server[i].abort(SCE_NP_MATCHING2_ERROR_CONTEXT_STOPPED,
			SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ERROR);
	setState(CTX_STATE_STOPPED);
	if (s_callback != NULL)
		s_callback(m_ctxId, SCE_NP_MATCHING2_CONTEXT_EVENT_STOPPED,
			SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ACTION, 0, s_callbackArg);
}

void Ctx::notifyError(SceNpMatching2Event event, SceUChar8 cause, int errorCode)
{
	int i;

	for (i = 0; i < CTX_SERVER_MAX; i++)
		m_server[i].abort(errorCode, cause);
	setState(CTX_STATE_STOPPED);
	if (s_callback != NULL)
		s_callback(m_ctxId, event, cause, errorCode, s_callbackArg);
}

int Ctx::getState(void)
{
	int state;

	m_mutex.lock();
	state = m_state;
	m_mutex.unlock();
	return state;
}

void Ctx::setState(int state)
{
	m_mutex.lock();
	m_state = state;
	m_mutex.unlock();
}

bool Ctx::testFlag(int flag)
{
	bool set;

	m_mutex.lock();
	set = (m_flags & flag) != 0;
	m_mutex.unlock();
	return set;
}

void Ctx::setFlag(int flag)
{
	m_mutex.lock();
	m_flags |= flag;
	m_mutex.unlock();
}

void Ctx::clearFlag(int flag)
{
	m_mutex.lock();
	m_flags &= ~flag;
	m_mutex.unlock();
}

int Ctx::setupServers(void)
{
	HostList hostList;
	struct NpMatching2ServerEntry *entry;
	SceNpMatching2ServerStatus status;
	const char *hostName;
	SceUShort16 port;
	SceUShort16 serverNum = 0;
	SceUShort16 index;
	unsigned int random = 0;
	int ret;

	m_mutex.lock();
	ret = npMatching2ServerListCreate(&m_commId, NpAdapter::create()->m_environment,
		&m_serverList);
	m_mutex.unlock();
	if (ret >= 0)
		ret = npMatching2ServerListLoad(&m_serverList);
	for (entry = m_serverList.entry; ret >= 0 && entry != NULL &&
		serverNum < CTX_SERVER_MAX; entry = entry->next) {
		switch (entry->status) {
		case 3:
			status = SCE_NP_MATCHING2_SERVER_STATUS_NONE;
			break;
		case 4:
			status = SCE_NP_MATCHING2_SERVER_STATUS_MAINTENANCE;
			break;
		default:
			ret = NP_MATCHING2_ERROR_FAILED;
			break;
		}
		if (ret < 0)
			break;
		port = entry->port;
		hostName = entry->hostName;
		ret = hostList.init(&hostName, 1, &port, 1);
		if (ret < 0)
			break;
		m_mutex.lock();
		ret = m_server[serverNum].init(entry->serverId, status, &m_commId, &m_passPhrase,
			&m_npId, &hostList, &m_sendBuffer, &m_recvBuffer);
		m_mutex.unlock();
		if (ret < 0)
			break;
		serverNum++;
	}
	if (ret >= 0) {
		SceNetInternal_689B9D7D(&random);
		m_mutex.lock();
		m_serverNum = serverNum;
		m_serverIndex = random % serverNum;
		index = m_serverIndex;
		if (m_server[index].m_status != SCE_NP_MATCHING2_SERVER_STATUS_NONE) {
			m_serverIndex = 0;
			for (index = 0; index < serverNum; m_serverIndex = ++index) {
				if (m_server[index].m_status == SCE_NP_MATCHING2_SERVER_STATUS_NONE)
					break;
			}
			if (index == serverNum) {
				index = 0;
				m_serverIndex = 0;
			}
		}
		status = m_server[index].m_status;
		m_mutex.unlock();
		if (status == SCE_NP_MATCHING2_SERVER_STATUS_MAINTENANCE)
			ret = SCE_NP_COMMUNITY_SERVER_ERROR_MATCHING_MAINTENANCE;
	}
	m_mutex.lock();
	npMatching2ServerListDestroy(&m_serverList);
	m_mutex.unlock();
	return ret;
}

void Ctx::abortServerList(void)
{
	m_mutex.lock();
	npMatching2ServerListAbort(&m_serverList);
	m_mutex.unlock();
}

int Ctx::connectServer(void)
{
	SceNpMatching2ServerStatus status = SCE_NP_MATCHING2_SERVER_STATUS_NONE;
	int ret;

	ret = m_server[m_serverIndex].connect(&status);
	if (ret < 0)
		return nextServer() < 0 ? ret : 0;
	if (status == SCE_NP_MATCHING2_SERVER_STATUS_NONE)
		return 0;
	if (status != SCE_NP_MATCHING2_SERVER_STATUS_AVAILABLE && nextServer() < 0) {
		switch (m_server[m_serverIndex].m_status) {
		case SCE_NP_MATCHING2_SERVER_STATUS_NONE:
			return NP_MATCHING2_ERROR_SERVER_STATUS_NONE;
		case SCE_NP_MATCHING2_SERVER_STATUS_UNAVAILABLE:
		case SCE_NP_MATCHING2_SERVER_STATUS_MAINTENANCE:
			return SCE_NP_MATCHING2_SERVER_ERROR_SERVICE_UNAVAILABLE;
		case SCE_NP_MATCHING2_SERVER_STATUS_BUSY:
			return SCE_NP_MATCHING2_SERVER_ERROR_BUSY;
		default:
			break;
		}
	}
	if (testFlag(CTX_FLAG_ABORT))
		return SCE_NP_MATCHING2_ERROR_ABORTED;
	setState(CTX_STATE_STARTED);
	if (s_callback != NULL)
		s_callback(m_ctxId, SCE_NP_MATCHING2_CONTEXT_EVENT_STARTED,
			SCE_NP_MATCHING2_EVENT_CAUSE_CONTEXT_ACTION, 0, s_callbackArg);
	return 0;
}

int Ctx::nextServer(void)
{
	if (m_serverNum == 0)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	for (m_serverIndex++; m_serverIndex < m_serverNum; m_serverIndex++) {
		if (m_server[m_serverIndex].m_status == SCE_NP_MATCHING2_SERVER_STATUS_NONE ||
			m_server[m_serverIndex].m_status == SCE_NP_MATCHING2_SERVER_STATUS_AVAILABLE)
			break;
	}
	if (m_serverIndex >= m_serverNum) {
		m_serverIndex = 0;
		return NP_MATCHING2_ERROR_NO_MORE_SERVER;
	}
	return 0;
}

int Ctx::disconnect(void)
{
	return 0;
}

SceNpMatching2RequestId Ctx::makeRequestId(SceUInt8 internal, SceUShort16 appReqId)
{
	SceNpMatching2RequestId id;
	SceUChar8 serial;

	m_mutex.lock();
	serial = m_requestSerial++;
	id = appReqId | (serial << 16) | (internal << 28);
	if (m_requestSerial == 255)
		m_requestSerial = 1;
	m_mutex.unlock();
	return id;
}

int Ctx::findServer(SceNpMatching2ServerId serverId, Server **server)
{
	Server *found = NULL;
	int i;

	if (server == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (serverId == SCE_NP_MATCHING2_INVALID_SERVER_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_SERVER_ID;
	for (i = 0; i < CTX_SERVER_MAX; i++) {
		if (m_server[i].m_serverId == serverId) {
			found = &m_server[i];
			break;
		}
	}
	if (found == NULL)
		return SCE_NP_MATCHING2_ERROR_SERVER_NOT_FOUND;
	*server = found;
	return 0;
}
