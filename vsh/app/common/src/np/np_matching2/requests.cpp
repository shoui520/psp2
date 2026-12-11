/*
 * SceNpMatching2: the requests to the matching server, one class each. A request keeps the
 * parameters the title passed (the title's structure, not a copy: it runs before the export
 * returns) and builds its transaction when a RequestQuery runs it.
 */

#include <skeleton.h>
#include "np_matching2_internal.h"

CreateJoinRoomRequest::CreateJoinRoomRequest(const SceNpMatching2CreateJoinRoomRequest *param)
{
	m_param = param;
}

CreateJoinRoomRequest::~CreateJoinRoomRequest()
{
}

GetLobbyInfoListRequest::GetLobbyInfoListRequest(const SceNpMatching2GetLobbyInfoListRequest *param)
{
	m_param = param;
}

GetLobbyInfoListRequest::~GetLobbyInfoListRequest()
{
}

SignalingGetPingInfoRequest::SignalingGetPingInfoRequest(SceNpMatching2RoomId roomId)
{
	m_roomId = roomId;
}

SignalingGetPingInfoRequest::~SignalingGetPingInfoRequest()
{
}

GetRoomDataInternalRequest::GetRoomDataInternalRequest(const SceNpMatching2GetRoomDataInternalRequest *param)
{
	m_param = param;
}

GetRoomDataInternalRequest::~GetRoomDataInternalRequest()
{
}

GetRoomDataExternalListRequest::GetRoomDataExternalListRequest(const SceNpMatching2GetRoomDataExternalListRequest *param)
{
	m_param = param;
}

GetRoomDataExternalListRequest::~GetRoomDataExternalListRequest()
{
}

GetRoomMemberDataInternalRequest::GetRoomMemberDataInternalRequest(const SceNpMatching2GetRoomMemberDataInternalRequest *param)
{
	m_param = param;
}

GetRoomMemberDataInternalRequest::~GetRoomMemberDataInternalRequest()
{
}

GetRoomMemberDataExternalListRequest::GetRoomMemberDataExternalListRequest(const SceNpMatching2GetRoomMemberDataExternalListRequest *param)
{
	m_param = param;
}

GetRoomMemberDataExternalListRequest::~GetRoomMemberDataExternalListRequest()
{
}

GetRoomPeerAddrRequest::GetRoomPeerAddrRequest(SceNpMatching2RoomId roomId)
{
	m_roomId = roomId;
}

GetRoomPeerAddrRequest::~GetRoomPeerAddrRequest()
{
}

GetUserInfoListRequest::GetUserInfoListRequest(const SceNpMatching2GetUserInfoListRequest *param)
{
	m_param = param;
}

GetUserInfoListRequest::~GetUserInfoListRequest()
{
}

GetWorldInfoListRequest::GetWorldInfoListRequest(void)
{
}

GetWorldInfoListRequest::~GetWorldInfoListRequest()
{
}

GrantRoomOwnerRequest::GrantRoomOwnerRequest(const SceNpMatching2GrantRoomOwnerRequest *param)
{
	m_param = param;
}

GrantRoomOwnerRequest::~GrantRoomOwnerRequest()
{
}

JoinLobbyRequest::JoinLobbyRequest(const SceNpMatching2JoinLobbyRequest *param)
{
	m_param = param;
}

JoinLobbyRequest::~JoinLobbyRequest()
{
}

JoinRoomRequest::JoinRoomRequest(const SceNpMatching2JoinRoomRequest *param)
{
	m_param = param;
}

JoinRoomRequest::~JoinRoomRequest()
{
}

KickoutRoomMemberRequest::KickoutRoomMemberRequest(const SceNpMatching2KickoutRoomMemberRequest *param)
{
	m_param = param;
}

KickoutRoomMemberRequest::~KickoutRoomMemberRequest()
{
}

LeaveLobbyRequest::LeaveLobbyRequest(const SceNpMatching2LeaveLobbyRequest *param)
{
	m_param = param;
}

LeaveLobbyRequest::~LeaveLobbyRequest()
{
}

LeaveRoomRequest::LeaveRoomRequest(const SceNpMatching2LeaveRoomRequest *param)
{
	m_param = param;
}

LeaveRoomRequest::~LeaveRoomRequest()
{
}

SearchRoomRequest::SearchRoomRequest(const SceNpMatching2SearchRoomRequest *param)
{
	m_param = param;
}

SearchRoomRequest::~SearchRoomRequest()
{
}

SendLobbyChatMessageRequest::SendLobbyChatMessageRequest(const SceNpMatching2SendLobbyChatMessageRequest *param)
{
	m_param = param;
}

SendLobbyChatMessageRequest::~SendLobbyChatMessageRequest()
{
}

SendRoomChatMessageRequest::SendRoomChatMessageRequest(const SceNpMatching2SendRoomChatMessageRequest *param)
{
	m_param = param;
}

SendRoomChatMessageRequest::~SendRoomChatMessageRequest()
{
}

SendRoomMessageRequest::SendRoomMessageRequest(const SceNpMatching2SendRoomMessageRequest *param)
{
	m_param = param;
}

SendRoomMessageRequest::~SendRoomMessageRequest()
{
}

SetRoomDataInternalRequest::SetRoomDataInternalRequest(const SceNpMatching2SetRoomDataInternalRequest *param,
	const SceNpMatching2SetSignalingOptParamRequest *sigOptParam)
{
	m_param = param;
	m_sigOptParam = sigOptParam;
}

SetRoomDataInternalRequest::~SetRoomDataInternalRequest()
{
}

SetRoomDataExternalRequest::SetRoomDataExternalRequest(const SceNpMatching2SetRoomDataExternalRequest *param)
{
	m_param = param;
}

SetRoomDataExternalRequest::~SetRoomDataExternalRequest()
{
}

SetRoomMemberDataInternalRequest::SetRoomMemberDataInternalRequest(const SceNpMatching2SetRoomMemberDataInternalRequest *param)
{
	m_param = param;
}

SetRoomMemberDataInternalRequest::~SetRoomMemberDataInternalRequest()
{
}

SetUserInfoRequest::SetUserInfoRequest(const SceNpMatching2SetUserInfoRequest *param)
{
	m_param = param;
}

SetUserInfoRequest::~SetUserInfoRequest()
{
}

int CreateJoinRoomRequest::run(void)
{
	LinkedPtr<JoinMessage> message(new JoinMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	MessageContext *context = message.get();
	AutoPtr<Transaction> connect(makeConnectTransaction(message, context));

	if (connect.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> create(makeCreateTransaction(message, context, connect));

	if (create.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> getHostList(makeGetHostListTransaction(message, context, create));

	if (getHostList.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> join(makeJoinTransaction(message, context, getHostList));

	if (join.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return m_server->send(join);
}

AutoPtr<Transaction> CreateJoinRoomRequest::makeConnectTransaction(
	LinkedPtr<JoinMessage> &message, MessageContext *context)
{
	ConnectRoomHandler *handler = new ConnectRoomHandler(message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	if (!handler->setParam(m_param->roomSearchableIntAttrExternal,
		m_param->roomSearchableIntAttrExternalNum, m_param->roomBinAttrExternal,
		m_param->roomBinAttrExternalNum, m_param->roomSearchableBinAttrExternal,
		m_param->roomSearchableBinAttrExternalNum))
		return AutoPtr<Transaction>();

	/* the reply's session key is what the room is connected to with */
	message->m_serverData = &handler->m_sessionKey;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	setupTransaction(transaction);
	return transaction;
}

AutoPtr<Transaction> CreateJoinRoomRequest::makeCreateTransaction(
	LinkedPtr<JoinMessage> &message, MessageContext *context, AutoPtr<Transaction> &parent)
{
	CreateJoinRoomHandler *handler = new CreateJoinRoomHandler(message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	if (!handler->setParam(m_param))
		return AutoPtr<Transaction>();

	MessageSender *messageSender = message.get();
	AutoPtr<TransactionSender> sender(new ServerTransactionSender(messageSender));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	Transaction *transaction = new Transaction(sender, parent, replyHandler);

	if (transaction == NULL)
		return AutoPtr<Transaction>();
	return AutoPtr<Transaction>(transaction);
}

AutoPtr<Transaction> CreateJoinRoomRequest::makeGetHostListTransaction(
	LinkedPtr<JoinMessage> &message, MessageContext *context, AutoPtr<Transaction> &parent)
{
	GetHostListHandler *handler = new GetHostListHandler(SESSION_KIND_ROOM,
		SCE_NP_MATCHING2_REQUEST_EVENT_CREATE_JOIN_ROOM, message.get(), context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);
	MessageSender *messageSender = message.get();
	AutoPtr<TransactionSender> sender(new SessionTransactionSender(messageSender));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	Transaction *transaction = new Transaction(sender, parent, replyHandler);

	if (transaction == NULL)
		return AutoPtr<Transaction>();
	return AutoPtr<Transaction>(transaction);
}

AutoPtr<Transaction> CreateJoinRoomRequest::makeJoinTransaction(LinkedPtr<JoinMessage> &message,
	MessageContext *context, AutoPtr<Transaction> &parent)
{
	JoinRoomHandler *handler = new JoinRoomHandler(SCE_NP_MATCHING2_REQUEST_EVENT_CREATE_JOIN_ROOM,
		message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	/* the room number is not known before the reply */
	handler->m_worldNumber = (SceNpMatching2WorldNumber)m_param->worldId;
	handler->m_lobbyNumber = NP_MATCHING2_ID_LOBBY(m_param->lobbyId);
	handler->m_roomNumber = 0;

	MessageSender *messageSender = message.get();
	AutoPtr<TransactionSender> sender(new SessionTransactionSender(messageSender));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	Transaction *transaction = new Transaction(sender, parent, replyHandler);

	if (transaction == NULL)
		return AutoPtr<Transaction>();
	return AutoPtr<Transaction>(transaction);
}
int GetLobbyInfoListRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GetLobbyInfoListHandler *handler =
		new GetLobbyInfoListHandler(m_server->getServerId(),
			(SceNpMatching2WorldNumber)m_param->worldId, message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
int GetRoomDataInternalRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GetRoomDataInternalHandler *handler =
		new GetRoomDataInternalHandler(m_param->roomId, message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int GetRoomDataExternalListRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GetRoomDataExternalListHandler *handler =
		new GetRoomDataExternalListHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
int GetRoomMemberDataInternalRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	Room *room = static_cast<Room *>(m_target);

	GetRoomMemberDataInternalHandler *handler =
		new GetRoomMemberDataInternalHandler(&room->m_room,
			message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}

int GetRoomMemberDataExternalListRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GetRoomMemberDataExternalListHandler *handler =
		new GetRoomMemberDataExternalListHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
int GetRoomPeerAddrRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GetRoomPeerAddrHandler *handler =
		new GetRoomPeerAddrHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_roomId))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
int GetUserInfoListRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GetUserInfoListHandler *handler =
		new GetUserInfoListHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
int GrantRoomOwnerRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GrantRoomOwnerHandler *handler =
		new GrantRoomOwnerHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int JoinLobbyRequest::run(void)
{
	LinkedPtr<JoinMessage> message(new JoinMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	MessageContext *context = message.get();
	AutoPtr<Transaction> first(makeConnectTransaction(message, context));

	if (first.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> enter(makeEnterTransaction(message, context, first));

	if (enter.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> join(makeJoinTransaction(message, context, enter));

	if (join.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return m_server->send(join);
}

AutoPtr<Transaction> JoinLobbyRequest::makeConnectTransaction(LinkedPtr<JoinMessage> &message,
	MessageContext *context)
{
	ConnectLobbyHandler *handler = new ConnectLobbyHandler(message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	/* the reply's ticket is what the session is entered with */
	message->m_serverData = &handler->m_ticket;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	setupTransaction(transaction);
	return transaction;
}

AutoPtr<Transaction> JoinLobbyRequest::makeEnterTransaction(LinkedPtr<JoinMessage> &message,
	MessageContext *context, AutoPtr<Transaction> &parent)
{
	EnterLobbyHandler *handler = new EnterLobbyHandler(message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	if (!handler->setParam(m_param))
		return AutoPtr<Transaction>();

	MessageSender *messageSender = message.get();
	AutoPtr<TransactionSender> sender(new ServerTransactionSender(messageSender));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	Transaction *transaction = new Transaction(sender, parent, replyHandler);

	if (transaction == NULL)
		return AutoPtr<Transaction>();
	return AutoPtr<Transaction>(transaction);
}

AutoPtr<Transaction> JoinLobbyRequest::makeJoinTransaction(LinkedPtr<JoinMessage> &message,
	MessageContext *context, AutoPtr<Transaction> &parent)
{
	JoinLobbyHandler *handler = new JoinLobbyHandler(SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_LOBBY,
		message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	handler->m_worldNumber = NP_MATCHING2_ID_WORLD(m_param->lobbyId);
	handler->m_lobbyNumber = NP_MATCHING2_ID_LOBBY(m_param->lobbyId);

	MessageSender *messageSender = message.get();
	AutoPtr<TransactionSender> sender(new SessionTransactionSender(messageSender));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	Transaction *transaction = new Transaction(sender, parent, replyHandler);

	if (transaction == NULL)
		return AutoPtr<Transaction>();
	return AutoPtr<Transaction>(transaction);
}
int JoinRoomRequest::run(void)
{
	LinkedPtr<JoinMessage> message(new JoinMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	MessageContext *context = message.get();
	AutoPtr<Transaction> first(makeJoinedTransaction(message, context));

	if (first.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> enter(makeEnterTransaction(message, context, first));

	if (enter.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> join(makeJoinTransaction(message, context, enter));

	if (join.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return m_server->send(join);
}

AutoPtr<Transaction> JoinRoomRequest::makeJoinedTransaction(LinkedPtr<JoinMessage> &message,
	MessageContext *context)
{
	RoomJoinedHandler *handler = new RoomJoinedHandler(message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	/* the reply's session key is what the session is entered with */
	message->m_serverData = &handler->m_sessionKey;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	return transaction;
}

AutoPtr<Transaction> JoinRoomRequest::makeEnterTransaction(LinkedPtr<JoinMessage> &message,
	MessageContext *context, AutoPtr<Transaction> &parent)
{
	EnterRoomHandler *handler = new EnterRoomHandler(message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	if (!handler->setParam(m_param))
		return AutoPtr<Transaction>();

	MessageSender *messageSender = message.get();
	AutoPtr<TransactionSender> sender(new ServerTransactionSender(messageSender));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<Transaction> transaction(new Transaction(sender, parent, replyHandler));

	if (transaction.get() == NULL)
		return AutoPtr<Transaction>();
	setupTransaction(transaction);
	return transaction;
}

AutoPtr<Transaction> JoinRoomRequest::makeJoinTransaction(LinkedPtr<JoinMessage> &message,
	MessageContext *context, AutoPtr<Transaction> &parent)
{
	JoinRoomHandler *handler = new JoinRoomHandler(SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_ROOM,
		message, context);

	if (handler == NULL)
		return AutoPtr<Transaction>();

	AutoPtr<ReplyHandler> replyHandler(handler);

	handler->m_worldNumber = NP_MATCHING2_ID_WORLD(m_param->roomId);
	handler->m_lobbyNumber = NP_MATCHING2_ID_LOBBY(m_param->roomId);
	handler->m_roomNumber = NP_MATCHING2_ID_ROOM(m_param->roomId);

	MessageSender *messageSender = message.get();
	AutoPtr<TransactionSender> sender(new SessionTransactionSender(messageSender));

	if (sender.get() == NULL)
		return AutoPtr<Transaction>();

	Transaction *transaction = new Transaction(sender, parent, replyHandler);

	if (transaction == NULL)
		return AutoPtr<Transaction>();
	return AutoPtr<Transaction>(transaction);
}
int KickoutRoomMemberRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	KickoutRoomMemberHandler *handler =
		new KickoutRoomMemberHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int LeaveLobbyRequest::run(void)
{
	/* a lobby is left with its ticket */
	AutoPtr<ServerDataSet> data(new Ticket);

	if (data.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	LinkedPtr<SessionMessage> message(new SessionMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->m_data = data;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	LeaveLobbyHandler *handler = new LeaveLobbyHandler(m_param->lobbyId, message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(&m_param->optData))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int LeaveRoomRequest::run(void)
{
	AutoPtr<ServerDataSet> data(new SessionKeyData);

	if (data.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	LinkedPtr<SessionMessage> message(new SessionMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->m_data = data;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	LeaveRoomHandler *handler = new LeaveRoomHandler(m_param->roomId, message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(&m_param->optData))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int SearchRoomRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	SearchRoomHandler *handler =
		new SearchRoomHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
int SendLobbyChatMessageRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	SendLobbyChatMessageHandler *handler =
		new SendLobbyChatMessageHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int SendRoomChatMessageRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	SendRoomChatMessageHandler *handler =
		new SendRoomChatMessageHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param, &static_cast<Room *>(m_target)->m_member))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int SendRoomMessageRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	SendRoomMessageHandler *handler =
		new SendRoomMessageHandler(m_internal, message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param, &static_cast<Room *>(m_target)->m_member))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int SetRoomDataInternalRequest::run(void)
{
	AutoPtr<ServerDataSet> data(new SessionKeyData);

	if (data.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	LinkedPtr<SessionMessage> message(new SessionMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->m_data = data;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	/* the room update first: its reply brings the server data the set is decoded with */
	AutoPtr<ReplyHandler> updateHandler(new SessionUpdateHandler(NP_MATCHING2_COMMAND_ROOM_UPDATED,
		message, context));

	if (updateHandler.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> update(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), updateHandler));

	if (update.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<TransactionSender> sender(new ServerTransactionSender(message.get()));

	if (sender.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (m_param == NULL && m_sigOptParam == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;

	SetRoomDataInternalHandler *handler = new SetRoomDataInternalHandler(
		SCE_NP_MATCHING2_REQUEST_EVENT_SET_ROOM_DATA_INTERNAL, message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (m_param != NULL) {
		if (!handler->setParam(m_param))
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	} else {
		if (!handler->setParam(m_sigOptParam))
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	}

	AutoPtr<Transaction> transaction(new Transaction(sender, update, replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int SetRoomDataExternalRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	SetRoomDataExternalHandler *handler =
		new SetRoomDataExternalHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
int SetRoomMemberDataInternalRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	SetRoomMemberDataInternalHandler *handler =
		new SetRoomMemberDataInternalHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return static_cast<AbstractSession *>(m_target)->send(transaction);
}
int SetUserInfoRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	SetUserInfoHandler *handler =
		new SetUserInfoHandler(message, context);
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (!handler->setParam(m_param))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}

/* the ping information comes from the peer address queue, not from the server */
int SignalingGetPingInfoRequest::run(void)
{
	SceNpMatching2ContextId ctxId;
	SceNpMatching2RoomId roomId;
	SceNpMatching2RequestOptParam optParam;

	ctxId = m_ctx->getContextId();
	roomId = m_roomId;
	sceClibMemset(&optParam, 0, sizeof(optParam));
	resolveOptParam(&optParam);
	return npMatching2PeerAddrRequestPingInfo(ctxId, roomId, getRequestId(), &optParam);
}

/*
 * A request's run(): its message, the reply handler that encodes it and decodes the reply, the
 * transaction that carries both, numbered by the context and queued on the server.
 */
int GetWorldInfoListRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	MessageContext *context = message.get();

	message->setCtx(m_ctx);
	message->setServer(m_server);
	/* the lobby or room the query found, as a session */
	message->setTarget(static_cast<AbstractSession *>(m_target));

	AutoPtr<ReplyHandler> handler(new GetWorldInfoListHandler(m_server->getServerId(), message,
		context));

	if (handler.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), handler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
