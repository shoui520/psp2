/*
 * SceNpMatching2: the queries the exports send down a context. The local ones read what the
 * context already holds about a room or its servers; RequestQuery hands a request to the server,
 * lobby or room it is for and runs it there.
 */

#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"

Query::~Query()
{
}

RoomMemberIdListQuery::RoomMemberIdListQuery(SceNpMatching2RoomId roomId, int sortMethod,
	SceNpMatching2RoomMemberId *memberId, SceUInt32 memberIdNum)
{
	m_roomId = roomId;
	m_sortMethod = sortMethod;
	m_memberId = memberId;
	m_memberIdNum = memberIdNum;
	m_result = 0;
}

RoomMemberIdListQuery::~RoomMemberIdListQuery()
{
}

int RoomMemberIdListQuery::visitCtx(Ctx *ctx)
{
	return ctx->acceptServer(NP_MATCHING2_ID_SERVER(m_roomId), this);
}

int RoomMemberIdListQuery::visitServer(Server *server)
{
	return server->acceptTarget(NP_MATCHING2_ID_WORLD(m_roomId), NP_MATCHING2_ID_LOBBY(m_roomId),
		NP_MATCHING2_ID_ROOM(m_roomId), this);
}

int RoomMemberIdListQuery::visitLobby(Lobby *lobby)
{
	return NP_MATCHING2_ERROR_NOT_HANDLED;
}

int RoomMemberIdListQuery::visitRoom(Room *room)
{
	room->getMemberIdList(m_memberId, m_memberIdNum, m_sortMethod);
	m_result = room->getMemberIdNum();
	return 0;
}

RoomPasswordQuery::RoomPasswordQuery(SceNpMatching2RoomId roomId)
{
	m_roomId = roomId;
	m_password = NULL;
}

RoomPasswordQuery::~RoomPasswordQuery()
{
}

int RoomPasswordQuery::visitCtx(Ctx *ctx)
{
	return ctx->acceptServer(NP_MATCHING2_ID_SERVER(m_roomId), this);
}

int RoomPasswordQuery::visitServer(Server *server)
{
	return server->acceptTarget(NP_MATCHING2_ID_WORLD(m_roomId), NP_MATCHING2_ID_LOBBY(m_roomId),
		NP_MATCHING2_ID_ROOM(m_roomId), this);
}

int RoomPasswordQuery::visitLobby(Lobby *lobby)
{
	return NP_MATCHING2_ERROR_NOT_HANDLED;
}

int RoomPasswordQuery::visitRoom(Room *room)
{
	m_password = room->m_password;
	return 0;
}

ServerIdListQuery::ServerIdListQuery(SceNpMatching2ServerId *serverId, SceUShort16 serverIdNum)
{
	m_serverId = serverId;
	m_serverIdNum = serverIdNum;
	m_result = 0;
}

ServerIdListQuery::~ServerIdListQuery()
{
}

int ServerIdListQuery::visitCtx(Ctx *ctx)
{
	m_result = ctx->getServerIdList(m_serverId, m_serverIdNum);
	return 0;
}

int ServerIdListQuery::visitServer(Server *server)
{
	return NP_MATCHING2_ERROR_NOT_HANDLED;
}

int ServerIdListQuery::visitLobby(Lobby *lobby)
{
	return NP_MATCHING2_ERROR_NOT_HANDLED;
}

int ServerIdListQuery::visitRoom(Room *room)
{
	return NP_MATCHING2_ERROR_NOT_HANDLED;
}

SignalingOptParamQuery::SignalingOptParamQuery(SceNpMatching2RoomId roomId,
	SceNpMatching2SignalingOptParam *signalingOptParam)
{
	m_roomId = roomId;
	m_signalingOptParam = signalingOptParam;
}

SignalingOptParamQuery::~SignalingOptParamQuery()
{
}

int SignalingOptParamQuery::visitCtx(Ctx *ctx)
{
	return ctx->acceptServer(NP_MATCHING2_ID_SERVER(m_roomId), this);
}

int SignalingOptParamQuery::visitServer(Server *server)
{
	return server->acceptTarget(NP_MATCHING2_ID_WORLD(m_roomId), NP_MATCHING2_ID_LOBBY(m_roomId),
		NP_MATCHING2_ID_ROOM(m_roomId), this);
}

int SignalingOptParamQuery::visitLobby(Lobby *lobby)
{
	return NP_MATCHING2_ERROR_NOT_HANDLED;
}

/* the signaling option the room's internal data carries */
int SignalingOptParamQuery::visitRoom(Room *room)
{
	if (m_signalingOptParam == NULL)
		return 0;
	sceClibMemcpy_safe(m_signalingOptParam, room->m_room.optData.data,
		sizeof(*m_signalingOptParam));
	return 0;
}

RequestQuery::RequestQuery(Request *request)
{
	m_request = request;
	m_serverId = SCE_NP_MATCHING2_INVALID_SERVER_ID;
	m_worldNumber = 0;
	m_lobbyNumber = 0;
	m_roomNumber = 0;
}

RequestQuery::~RequestQuery()
{
}

int RequestQuery::visitCtx(Ctx *ctx)
{
	if (!m_request->setCtx(ctx))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return ctx->acceptServer(m_serverId, this);
}

int RequestQuery::visitServer(Server *server)
{
	if (!m_request->setServer(server))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (m_roomNumber != 0 || m_lobbyNumber != 0)
		return server->acceptTarget(m_worldNumber, m_lobbyNumber, m_roomNumber, this);
	return m_request->run();
}

int RequestQuery::visitLobby(Lobby *lobby)
{
	if (!m_request->setTarget(lobby))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return m_request->run();
}

int RequestQuery::visitRoom(Room *room)
{
	if (!m_request->setTarget(room))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return m_request->run();
}
