/*
 * SceNpMatching2: the message of a JoinLobby or JoinRoom request. Its reply makes the lobby or
 * room session; the session's connection then gets its hosts, connects, enters and reports back
 * through the same message (file name ours).
 */

#include "np_matching2_internal.h"

/* the GetHostList request a session connection starts with */
static AutoPtr<Transaction> makeGetHostListTransaction(SceUShort16 event, SceUChar8 kind,
	AutoPtr<Transaction> &parent, JoinMessage *message, MessageContext *context)
{
	ReplyHandler *getHostList = new GetHostListHandler(kind, event, message, context);

	if (getHostList == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> handler(getHostList);
	AutoPtr<TransactionSender> sender(new SessionTransactionSender(message));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	Transaction *transaction = new Transaction(sender, parent, handler);

	if (transaction == NULL)
		return AutoPtr<Transaction>();
	return AutoPtr<Transaction>(transaction);
}

JoinMessage::JoinMessage(void)
{
	m_connectLobby = false;
	m_kind = 0;
	m_worldNumber = 0;
	m_lobbyNumber = 0;
	m_roomNumber = 0;
	m_serverData = NULL;
	m_notifyType = 0;
	sceClibMemset(&m_sessionKey, 0, sizeof(m_sessionKey));
}

JoinMessage::~JoinMessage()
{
}

int JoinMessage::sendToSession(AutoPtr<Transaction> &transaction)
{
	if (m_connectLobby) {
		AutoPtr<Transaction> getHostList(makeGetHostListTransaction(
			SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_LOBBY, SESSION_KIND_LOBBY, transaction, this,
			this));

		if (getHostList.get() == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		m_connectLobby = false;
		return Message::sendToSession(getHostList);
	}
	return Message::sendToSession(transaction);
}

int JoinMessage::joinRoom(const void *data, SceSize size, SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
{
	SceNpMatching2RoomNumber joinedRoom = 0;
	SceUShort16 port;
	int withEntitlementId;
	const char *hostName;
	struct NpMatching2NamedIdList host;
	SceNpEntitlementId entitlementId;
	struct NpMatching2AddressElement address;
	Room *room;
	int ret;

	sceClibMemset(&address, 0, sizeof(address));
	sceClibMemset(&host, 0, sizeof(host));

	HostList hostList;

	sceClibMemset(&entitlementId, 0, sizeof(entitlementId));
	withEntitlementId = 0;
	ret = npMatching2DecodeJoinRoomReply(data, size, &joinedRoom, &address, &m_sessionKey, &host,
		&entitlementId, &withEntitlementId);
	if (ret < 0)
		goto out;
	if (address.family != 0) {
		port = address.id;
		hostName = address.name;
		ret = hostList.init(&hostName, 1, &port, 1);
		if (ret < 0)
			goto out;
		joinedRoom = roomNumber;
		m_notifyType = address.port;
	} else {
		/* a named id is laid out as a host: the name, then the port */
		ret = hostList.copy((const HostList *)&host);
		if (ret < 0)
			goto out;
	}
	room = new Room(worldNumber, lobbyNumber, joinedRoom);
	if (room == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error;
	}
	ret = room->init(&hostList);
	if (ret < 0)
		goto error;
	ret = m_server->addSession(room);
	if (ret < 0)
		goto error;
	setTarget(room);
	m_worldNumber = worldNumber;
	m_lobbyNumber = lobbyNumber;
	m_roomNumber = joinedRoom;
	m_kind = SESSION_KIND_ROOM;
	if (host.array != NULL)
		npMatching2Free(host.array);
	return 0;

error:
	if (room != NULL)
		delete room;
out:
	if (host.array != NULL)
		npMatching2Free(host.array);
	return ret;
}

int JoinMessage::joinLobby(const void *data, SceSize size, SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber)
{
	SceNpMatching2LobbyNumber joinedLobby = 0;
	SceUShort16 port;
	int withEntitlementId;
	const char *hostName;
	struct NpMatching2NamedIdList host;
	SceNpEntitlementId entitlementId;
	struct NpMatching2AddressElement address;
	Lobby *lobby;
	int ret;

	sceClibMemset(&address, 0, sizeof(address));
	sceClibMemset(&host, 0, sizeof(host));

	HostList hostList;

	sceClibMemset(&entitlementId, 0, sizeof(entitlementId));
	withEntitlementId = 0;
	ret = npMatching2DecodeJoinLobbyReply(data, size, &joinedLobby, &address, &m_sessionKey,
		&host, &entitlementId, &withEntitlementId);
	if (ret < 0)
		goto out;
	if (address.family != 0) {
		port = address.id;
		hostName = address.name;
		ret = hostList.init(&hostName, 1, &port, 1);
		if (ret < 0)
			goto out;
		joinedLobby = lobbyNumber;
		m_notifyType = address.port;
	} else {
		ret = hostList.copy((const HostList *)&host);
		if (ret < 0)
			goto out;
		m_connectLobby = true;
	}
	lobby = new Lobby(worldNumber, joinedLobby);
	if (lobby == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		goto error;
	}
	ret = lobby->init(&hostList);
	if (ret < 0)
		goto error;
	ret = m_server->addSession(lobby);
	if (ret < 0)
		goto error;
	setTarget(lobby);
	m_worldNumber = worldNumber;
	m_lobbyNumber = joinedLobby;
	m_kind = SESSION_KIND_LOBBY;
	if (host.array != NULL)
		npMatching2Free(host.array);
	return 0;

error:
	if (lobby != NULL)
		delete lobby;
out:
	if (host.array != NULL)
		npMatching2Free(host.array);
	return ret;
}

int JoinMessage::handleGetHostListReply(const void *data, SceSize size)
{
	if (m_target == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	return m_target->handleGetHostListReply(data, size);
}

int JoinMessage::handleCreateJoinReply(const void *data, SceSize size)
{
	AbstractSession *target = m_target;

	if (target == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	return target->handleCreateJoinReply(data, size, m_server->getSessionKey(), m_serverData);
}

int JoinMessage::handleConnectReply(const void *data, SceSize size, SceNpMatching2ServerId serverId,
	void **roomData, void **lobbyData)
{
	if (m_target == NULL || m_server == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	return m_target->handleConnectReply(data, size, serverId, roomData, lobbyData);
}

int JoinMessage::handleEnterReply(const void *data, SceSize size, void **roomData,
	void **lobbyData)
{
	AbstractSession *target = m_target;

	if (target == NULL || m_server == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	return target->handleEnterReply(data, size, m_server->getSessionKey(),
		m_server->getServerId(), roomData, lobbyData, m_serverData);
}

void JoinMessage::abortSession(int errorCode)
{
	AbstractServer *server = m_server;
	Session *session;

	if (server == NULL)
		return;
	server->sendSessionUpdate(m_kind, m_worldNumber, m_lobbyNumber, m_roomNumber);
	session = NULL;
	server->findSession(m_worldNumber, m_lobbyNumber, m_roomNumber, &session);
	if (session != NULL)
		session->abort(errorCode, SCE_NP_MATCHING2_EVENT_CAUSE_CONNECTION_ERROR);
	server->removeSession(m_worldNumber, m_lobbyNumber, m_roomNumber);
}

void JoinMessage::closeSession(void)
{
	AbstractServer *server = m_server;

	if (server == NULL)
		return;
	server->sendSessionUpdate(m_kind, m_worldNumber, m_lobbyNumber, m_roomNumber);
	server->removeSession(m_worldNumber, m_lobbyNumber, m_roomNumber);
}

void JoinMessage::removeSession(void)
{
	AbstractServer *server = m_server;
	AbstractSession *target = m_target;

	server->removeSession(target->getWorldNumber(), target->getLobbyNumber(),
		target->getRoomNumber());
}
