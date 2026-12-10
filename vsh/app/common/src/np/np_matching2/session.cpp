/*
 * SceNpMatching2: a lobby or room joined on a matching server, with its own connection.
 */

#include <libkernel/libkernel.h>
#include <np/np_error.h>
#include "np_matching2_internal.h"
#include "connection.h"

/* how often a session's connection pings the server, in microseconds */
#define SESSION_PING_INTERVAL		8000000

AbstractSession::~AbstractSession()
{
}

Session::~Session()
{
}

int Session::init(const HostList *hostList)
{
	int ret;

	ret = m_connection.init(hostList);
	if (ret < 0)
		return ret;
	m_connection.setPingInterval(SESSION_PING_INTERVAL);
	m_connection.m_persistent = true;
	m_connection.m_pinging = true;
	return 0;
}

void Session::abort(int errorCode, SceUChar8 cause)
{
	if (m_active != 0)
		notifyDestroyed(cause, errorCode);
	m_connection.close(errorCode);
}

int Session::update(void)
{
	int ret;

	ret = m_connection.update();
	if (ret < 0) {
		detach();
		abort(ret, m_connection.m_errorCause);
		return ret;
	}
	if (m_leaveError != 0) {
		m_connection.close(m_leaveError);
		return m_leaveError;
	}
	return 0;
}

void Session::cancel(void)
{
	m_connection.abort();
}

int Session::setSessionKey(const NpMatching2ServerData *key,
	const NpMatching2ServerData *sessionKey)
{
	return npMatching2DecryptServerData(key, sessionKey, &m_sessionKey);
}

void Session::leaveFailed(int errorCode)
{
	if (getReplyType() == getRequestType())
		detach();
	notifyDestroyed(SCE_NP_MATCHING2_EVENT_CAUSE_LEAVE_ACTION, errorCode);
	leave(SCE_NP_MATCHING2_ERROR_SESSION_DESTROYED);
}

void Session::detach(void)
{
	DetachVisitor visitor(this);

	acceptParent(&visitor);
}

int Session::handleGetHostListReply(const void *data, SceSize size)
{
	struct NpMatching2NamedIdList host;
	int ret;

	sceClibMemset(&host, 0, sizeof(host));
	ret = npMatching2DecodeGetHostListReply(data, size, &host);
	if (ret >= 0) {
		/* a named id is laid out as a host: the name, then the port */
		ret = m_connection.setHostList((const HostList *)&host);
		if (host.array != NULL)
			npMatching2Free(host.array);
	}
	return ret;
}

Session::Session(SceUChar8 kind, SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
	: m_handlerFactory(this), m_connection(&m_handlerFactory), m_active(0), m_leaveError(0),
	m_kind(kind), m_worldNumber(worldNumber), m_lobbyNumber(lobbyNumber),
	m_roomNumber(roomNumber), m_notifyType(0), m_replyType(0), m_requestType(0)
{
	sceClibMemset(&m_sessionKey, 0, sizeof(m_sessionKey));
}

void Session::leave(int errorCode)
{
	sceAtomicExchange32AcqRel(&m_active, 0);
	m_leaveError = errorCode;
}
