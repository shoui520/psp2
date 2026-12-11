/*
 * SceNpMatching2: the handler factory of a server's connections.
 */

#include "np_matching2_internal.h"

ServerHandlerFactory::ServerHandlerFactory(Server *server)
{
	m_server = server;
}

ServerHandlerFactory::~ServerHandlerFactory()
{
}

/* a server's own connections get no notification worth handling */
Handler *ServerHandlerFactory::create(SceUShort16 type, SceUChar8 option)
{
	return new NullHandler;
}

SessionHandlerFactory::SessionHandlerFactory(Session *session)
{
	m_session = session;
}

SessionHandlerFactory::~SessionHandlerFactory()
{
}

/* a lobby's and a room's notifications go to the same session methods */
Handler *SessionHandlerFactory::create(SceUShort16 type, SceUChar8 option)
{
	switch (type) {
	case NP_MATCHING2_COMMAND_LOBBY_CHAT_MESSAGE:
	case NP_MATCHING2_COMMAND_ROOM_CHAT_MESSAGE:
		return new ChatMessageHandler(m_session, type);
	case NP_MATCHING2_COMMAND_LOBBY_MESSAGE:
	case NP_MATCHING2_COMMAND_ROOM_MESSAGE:
		return new RoomMessageHandler(m_session, option);
	case NP_MATCHING2_COMMAND_LOBBY_LEFT_NOTIFY:
	case NP_MATCHING2_COMMAND_ROOM_OWNER_CHANGED:
		return new OwnerChangedHandler(m_session);
	case NP_MATCHING2_COMMAND_LOBBY_DATA_INTERNAL_UPDATED:
	case NP_MATCHING2_COMMAND_ROOM_DATA_INTERNAL_UPDATED:
		return new DataInternalUpdatedHandler(m_session);
	case NP_MATCHING2_COMMAND_LOBBY_DESTROYED:
	case NP_MATCHING2_COMMAND_ROOM_DESTROYED:
		return new DestroyedHandler(m_session);
	case NP_MATCHING2_COMMAND_LOBBY_MEMBER_DATA_INTERNAL_UPDATED:
	case NP_MATCHING2_COMMAND_ROOM_MEMBER_DATA_INTERNAL_UPDATED:
		return new MemberDataInternalUpdatedHandler(m_session);
	case NP_MATCHING2_COMMAND_LOBBY_MEMBER_JOINED:
	case NP_MATCHING2_COMMAND_ROOM_MEMBER_JOINED:
		return new MemberJoinedHandler(m_session);
	case NP_MATCHING2_COMMAND_LOBBY_MEMBER_LEFT:
	case NP_MATCHING2_COMMAND_ROOM_MEMBER_LEFT:
		return new MemberLeftHandler(m_session);
	default:
		return new NullHandler;
	}
}

Handler::~Handler()
{
}

OwnerChangedHandler::OwnerChangedHandler(Session *session) : SessionHandler(session)
{
}

OwnerChangedHandler::~OwnerChangedHandler()
{
}

int OwnerChangedHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleOwnerChanged(data, size);
	if (ret < 0)
		return ret;
	return 0;
}

ChatMessageHandler::ChatMessageHandler(Session *session, SceUShort16 type) : SessionHandler(session)
{
	m_type = type;
}

ChatMessageHandler::~ChatMessageHandler()
{
}

int ChatMessageHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleMessage(data, size, m_type, 0);
	if (ret < 0)
		return ret;
	return 0;
}

DataInternalUpdatedHandler::DataInternalUpdatedHandler(Session *session) : SessionHandler(session)
{
}

DataInternalUpdatedHandler::~DataInternalUpdatedHandler()
{
}

int DataInternalUpdatedHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleDataInternalUpdated(data, size);
	if (ret < 0)
		return ret;
	return 0;
}

DestroyedHandler::DestroyedHandler(Session *session) : SessionHandler(session)
{
}

DestroyedHandler::~DestroyedHandler()
{
}

int DestroyedHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleDestroyed(data, size);
	if (ret < 0)
		return ret;
	return 0;
}

MemberDataInternalUpdatedHandler::MemberDataInternalUpdatedHandler(Session *session) : SessionHandler(session)
{
}

MemberDataInternalUpdatedHandler::~MemberDataInternalUpdatedHandler()
{
}

int MemberDataInternalUpdatedHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleMemberDataInternalUpdated(data, size);
	if (ret < 0)
		return ret;
	return 0;
}

MemberJoinedHandler::MemberJoinedHandler(Session *session) : SessionHandler(session)
{
}

MemberJoinedHandler::~MemberJoinedHandler()
{
}

int MemberJoinedHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleMemberJoined(data, size);
	if (ret < 0)
		return ret;
	return 0;
}

MemberLeftHandler::MemberLeftHandler(Session *session) : SessionHandler(session)
{
}

MemberLeftHandler::~MemberLeftHandler()
{
}

int MemberLeftHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleMemberLeft(data, size);
	if (ret < 0)
		return ret;
	return 0;
}

RoomMessageHandler::RoomMessageHandler(Session *session, SceUChar8 option) : SessionHandler(session)
{
	m_option = option;
}

RoomMessageHandler::~RoomMessageHandler()
{
}

int RoomMessageHandler::handleNotify(const void *data, SceSize size)
{
	int ret;

	ret = m_session->handleMessage(data, size, NP_MATCHING2_COMMAND_ROOM_MESSAGE, m_option);
	if (ret < 0)
		return ret;
	return 0;
}

SessionHandler::SessionHandler(Session *session)
{
	m_session = session;
}

SessionHandler::~SessionHandler()
{
}

int SessionHandler::handle(const void *data, SceSize size)
{
	return handleNotify(data, size);
}
