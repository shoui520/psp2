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

STUB_FUNC(int, CreateJoinRoomRequest::run, (void))
STUB_FUNC(int, GetLobbyInfoListRequest::run, (void))
STUB_FUNC(int, GetRoomDataInternalRequest::run, (void))
STUB_FUNC(int, GetRoomDataExternalListRequest::run, (void))
STUB_FUNC(int, GetRoomMemberDataInternalRequest::run, (void))

int GetRoomMemberDataExternalListRequest::run(void)
{
	AutoPtr<Message> message(new RequestMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	GetRoomMemberDataExternalListHandler *handler =
		new GetRoomMemberDataExternalListHandler(message, message.get());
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
STUB_FUNC(int, GetRoomPeerAddrRequest::run, (void))
STUB_FUNC(int, GetUserInfoListRequest::run, (void))
STUB_FUNC(int, GrantRoomOwnerRequest::run, (void))
STUB_FUNC(int, JoinLobbyRequest::run, (void))
STUB_FUNC(int, JoinRoomRequest::run, (void))
STUB_FUNC(int, KickoutRoomMemberRequest::run, (void))
STUB_FUNC(int, LeaveLobbyRequest::run, (void))
STUB_FUNC(int, LeaveRoomRequest::run, (void))
STUB_FUNC(int, SearchRoomRequest::run, (void))
STUB_FUNC(int, SendLobbyChatMessageRequest::run, (void))
STUB_FUNC(int, SendRoomChatMessageRequest::run, (void))
STUB_FUNC(int, SendRoomMessageRequest::run, (void))
STUB_FUNC(int, SetRoomDataInternalRequest::run, (void))
STUB_FUNC(int, SetRoomDataExternalRequest::run, (void))
STUB_FUNC(int, SetRoomMemberDataInternalRequest::run, (void))
STUB_FUNC(int, SetUserInfoRequest::run, (void))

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
	message->setCtx(m_ctx);
	message->setServer(m_server);
	/* the lobby or room the query found, as a session */
	message->setTarget(static_cast<AbstractSession *>(m_target));

	AutoPtr<ReplyHandler> handler(new GetWorldInfoListHandler(m_server->getServerId(), message,
		message.get()));

	if (handler.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), handler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	setupTransaction(transaction);
	return m_server->send(transaction);
}
