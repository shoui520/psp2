/*
 * SceNpMatching2: the reply handlers, one for each request. A handler encodes its request
 * with what the message knows, decodes the reply into the structure the title's callback gets,
 * and hands that to its transaction (file name ours).
 */

#include "np_matching2_internal.h"

inline SceNpMatching2LobbyId npMatching2MakeLobbyId(SceNpMatching2ServerId serverId,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber)
{
	return ((SceUInt64)serverId << 48) | ((SceUInt64)(SceUShort16)worldNumber << 32) |
		(SceUInt32)(lobbyNumber << 16);
}

GetLobbyInfoListHandler::GetLobbyInfoListHandler(SceNpMatching2ServerId serverId,
	SceNpMatching2WorldNumber worldNumber, AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_LOBBY_INFO_LIST), m_serverId(serverId),
	m_worldNumber(worldNumber), m_message(message), m_context(context)
{
	sceClibMemset(&m_range, 0, sizeof(m_range));
}

GetLobbyInfoListHandler::~GetLobbyInfoListHandler()
{
}

bool GetLobbyInfoListHandler::setParam(const SceNpMatching2GetLobbyInfoListRequest *param)
{
	m_range.startIndex = param->rangeFilter.startIndex;
	m_range.max = param->rangeFilter.max;
	return true;
}

int GetLobbyInfoListHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetLobbyInfoListRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getServerSessionKey(), m_worldNumber, &m_range,
		NULL, 0);
}

int GetLobbyInfoListHandler::decode(const void *data, SceSize size)
{
	struct NpMatching2LobbyInfoElement *info = NULL;
	int withEntitlementId;
	SceUInt32 value;
	SceNpMatching2GetLobbyInfoListResponse response;
	SceNpEntitlementId entitlementId;
	struct NpMatching2LobbyInfoElement *lobby;
	SceNpMatching2LobbyDataExternal *external;
	SceUInt32 i;
	SceUInt32 slot;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeGetLobbyInfoListReply(data, size, &response.range.startIndex,
		&response.range.total, &response.range.resultCount, &info, &entitlementId,
		&withEntitlementId, m_serverId, NULL);
	if (ret < 0)
		return ret;
	if (response.range.resultCount != 0) {
		ret = npMatching2AllocZero(response.range.resultCount * sizeof(*external),
			(void **)&response.lobbyDataExternal);
		lobby = info;
		for (i = 0; ret >= 0 && i < response.range.resultCount; i++) {
			external = &response.lobbyDataExternal[i];
			external->flagAttr = lobby->flagAttr;
			external->maxSlot = lobby->maxSlot;
			external->worldId = (m_serverId << 16) | m_worldNumber;
			external->serverId = m_serverId;
			external->lobbyId = npMatching2MakeLobbyId(m_serverId, m_worldNumber,
				lobby->lobbyNumber);
			/* the members are the slots taken */
			for (slot = 1; slot <= lobby->maxSlot; slot++) {
				ret = npMatching2GetSlotBits(lobby->slot, sizeof(lobby->slot), 2, slot,
					&value);
				if (ret < 0)
					break;
				if (value != 0)
					response.lobbyDataExternal[i].curMemberNum++;
			}
			lobby++;
		}
		if (ret >= 0) {
			external = response.lobbyDataExternal;
			for (i = 1; i < response.range.resultCount; i++) {
				external->next = &response.lobbyDataExternal[i];
				external = &response.lobbyDataExternal[i];
			}
		}
	}
	if (ret >= 0)
		complete(&response);
	npMatching2FreeLobbyInfoListResponse(&response, 0);
	if (info != NULL)
		npMatching2Free(info);
	return ret;
}

JoinLobbyHandler::JoinLobbyHandler(SceUShort16 event, LinkedPtr<JoinMessage> &message,
	MessageContext *context)
	: RequestHandler(event), m_worldNumber(0), m_lobbyNumber(0), m_type(event),
	m_message(message), m_context(context)
{
}

JoinLobbyHandler::~JoinLobbyHandler()
{
}

int JoinLobbyHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeJoinLobbyRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), m_worldNumber, m_lobbyNumber);
}

int JoinLobbyHandler::decode(const void *data, SceSize size)
{
	return m_message->joinLobby(data, size, m_worldNumber, m_lobbyNumber);
}

GetRoomDataExternalListHandler::GetRoomDataExternalListHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_DATA_EXTERNAL_LIST),
	m_worldNumber(0), m_message(message), m_context(context)
{
}

GetRoomDataExternalListHandler::~GetRoomDataExternalListHandler()
{
}

bool GetRoomDataExternalListHandler::setParam(
	const SceNpMatching2GetRoomDataExternalListRequest *param)
{
	SceUInt32 i;

	m_worldNumber = (SceNpMatching2WorldNumber)(param->roomId[0] >> 32);
	m_roomNumber.set(param->roomId, param->roomIdNum);
	for (i = 0; i < param->attrIdNum; i++) {
		if (m_attrId.add(param->attrId[i]) < 0)
			return false;
	}
	if (m_attrId.add(NP_MATCHING2_ATTRIBUTE_ID_ROOM_LIST) < 0)
		return false;
	return true;
}

int GetRoomDataExternalListHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetRoomDataExternalListRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getServerSessionKey(), m_worldNumber,
		m_roomNumber.m_data, m_roomNumber.m_num, m_attrId.m_attrId, m_attrId.m_num);
}

int GetRoomDataExternalListHandler::decode(const void *data, SceSize size)
{
	SceUShort16 roomNum = 0;
	struct NpMatching2RoomDataExternalElement *room = NULL;
	SceNpMatching2GetRoomDataExternalListResponse response;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeGetRoomDataExternalListReply(data, size, &roomNum, &room);
	if (ret < 0)
		return ret;
	ret = npMatching2MakeRoomDataExternalList(room, roomNum, m_attrId.m_attrId, m_attrId.m_num,
		&response.roomDataExternal, m_context->getServerId());
	if (ret >= 0) {
		response.roomDataExternalNum = roomNum;
		complete(&response);
	}
	npMatching2FreeRoomDataExternalListResponse(&response, 0);
	if (room != NULL)
		npMatching2FreeRoomDataExternalArray(room, roomNum);
	return ret;
}

AttributeIdSet::AttributeIdSet(void)
{
	m_num = 0;
	sceClibMemset(m_attrId, 0, sizeof(m_attrId));
}

AttributeIdSet::~AttributeIdSet()
{
}

int AttributeIdSet::add(SceNpMatching2AttributeId attrId)
{
	if (m_num >= NP_MATCHING2_ATTRIBUTE_ID_SET_MAX)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	m_attrId[m_num] = attrId;
	m_num++;
	return 0;
}

JoinRoomHandler::JoinRoomHandler(SceUShort16 event, LinkedPtr<JoinMessage> &message,
	MessageContext *context)
	: RequestHandler(event), m_worldNumber(0), m_lobbyNumber(0), m_roomNumber(0),
	m_type(event), m_message(message), m_context(context)
{
}

JoinRoomHandler::~JoinRoomHandler()
{
}

int JoinRoomHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeJoinRoomRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), m_worldNumber, m_lobbyNumber, m_roomNumber);
}

int JoinRoomHandler::decode(const void *data, SceSize size)
{
	return m_message->joinRoom(data, size, m_worldNumber, m_lobbyNumber, m_roomNumber);
}

GetRoomMemberDataExternalListHandler::GetRoomMemberDataExternalListHandler(
	AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_MEMBER_DATA_EXTERNAL_LIST),
	m_worldNumber(0), m_roomNumber(0), m_message(message), m_context(context)
{
}

GetRoomMemberDataExternalListHandler::~GetRoomMemberDataExternalListHandler()
{
}

bool GetRoomMemberDataExternalListHandler::setParam(
	const SceNpMatching2GetRoomMemberDataExternalListRequest *param)
{
	m_worldNumber = NP_MATCHING2_ID_WORLD(param->roomId);
	m_roomNumber = NP_MATCHING2_ID_ROOM(param->roomId);
	return true;
}

int GetRoomMemberDataExternalListHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetRoomMemberDataExternalListRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getServerSessionKey(), m_worldNumber, m_roomNumber,
		NULL, 0);
}

int GetRoomMemberDataExternalListHandler::decode(const void *data, SceSize size)
{
	SceUShort16 memberNum;
	SceNpMatching2RoomMemberDataExternal *member;
	SceNpMatching2GetRoomMemberDataExternalListResponse response;
	int ret;

	member = NULL;
	memberNum = 0;
	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeGetRoomMemberDataExternalListReply(data, size, &memberNum, &member);
	if (ret < 0)
		return ret;
	ret = npMatching2MakeRoomMemberDataExternalList(member, memberNum,
		&response.roomMemberDataExternal);
	if (ret >= 0) {
		response.roomMemberDataExternalNum = memberNum;
		complete(&response);
	}
	npMatching2FreeRoomMemberDataExternalListResponse(&response, 0);
	if (member != NULL)
		npMatching2FreeRoomMemberDataExternalArray(member, memberNum);
	return ret;
}

GetRoomPeerAddrHandler::GetRoomPeerAddrHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(NP_MATCHING2_REQUEST_EVENT_GET_ROOM_PEER_ADDR), m_worldNumber(0),
	  m_roomNumber(0), m_attrId(0), m_message(message), m_context(context)
{
}

GetRoomPeerAddrHandler::~GetRoomPeerAddrHandler()
{
}

bool GetRoomPeerAddrHandler::setParam(SceNpMatching2RoomId roomId)
{
	m_worldNumber = NP_MATCHING2_ID_WORLD(roomId);
	m_roomNumber = NP_MATCHING2_ID_ROOM(roomId);
	m_attrId = NP_MATCHING2_ELEMENT_ROOM_OPT_DATA;
	return true;
}

int GetRoomPeerAddrHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetRoomDataExternalListRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getServerSessionKey(), m_worldNumber, &m_roomNumber, 1,
		&m_attrId, 1);
}

int GetRoomPeerAddrHandler::decode(const void *data, SceSize size)
{
	struct NpMatching2RoomDataExternalElement *room = NULL;
	SceUShort16 roomNum = 0;
	int ret;

	ret = npMatching2DecodeGetRoomDataExternalListReply(data, size, &roomNum, &room);
	if (ret >= 0) {
		if (roomNum != 0)
			complete(&room->optData);
		else
			complete(NULL);
		if (room != NULL)
			npMatching2FreeRoomDataExternalArray(room, roomNum);
	}
	return ret;
}

GetUserInfoListHandler::GetUserInfoListHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_USER_INFO_LIST), m_message(message),
	  m_context(context)
{
}

GetUserInfoListHandler::~GetUserInfoListHandler()
{
}

bool GetUserInfoListHandler::setParam(const SceNpMatching2GetUserInfoListRequest *param)
{
	if (m_onlineId.set(param->npId, param->npIdNum) < 0)
		return false;
	return m_attrId.set(param->attrId, param->attrIdNum);
}

int GetUserInfoListHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetUserInfoListRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getPassphrase(), m_context->getCommunicationId(),
		m_context->getServerId(), m_onlineId.m_onlineId, m_onlineId.m_num, m_attrId.m_attrId,
		m_attrId.m_num);
}

int GetUserInfoListHandler::decode(const void *data, SceSize size)
{
	struct NpMatching2UserInfoElement *user = NULL;
	SceUShort16 userNum = 0;
	SceNpMatching2GetUserInfoListResponse response;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeGetUserInfoListReply(data, size, &userNum, &user);
	if (ret >= 0) {
		response.userInfoNum = userNum;
		if (userNum > 0) {
			SceSize userSize = sizeof(SceNpMatching2UserInfo) * userNum;
			SceNpMatching2UserInfo *prev;
			SceUShort16 i;

			response.userInfo = (SceNpMatching2UserInfo *)npMatching2Malloc(userSize);
			if (response.userInfo == NULL)
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			else
				sceClibMemset(response.userInfo, 0, userSize);
			prev = NULL;
			for (i = 0; ret >= 0 && i < userNum; i++) {
				SceUInt32 sessionNum = user[i].joinedSessionNum;
				SceNpMatching2UserInfo *info;

				response.userInfo[i].joinedSessionInfoNum = sessionNum;
				if (sessionNum != 0) {
					SceSize sessionSize = sizeof(SceNpMatching2JoinedSessionInfo) * sessionNum;
					SceUShort16 j;

					response.userInfo[i].joinedSessionInfo =
						(SceNpMatching2JoinedSessionInfo *)npMatching2Malloc(sessionSize);
					if (response.userInfo[i].joinedSessionInfo == NULL) {
						ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
						break;
					}
					sceClibMemset(response.userInfo[i].joinedSessionInfo, 0, sessionSize);
					for (j = 0; j < user[i].joinedSessionNum; j++) {
						SceNpMatching2ServerId serverId = m_context->getServerId();
						const struct NpMatching2JoinedSessionElement *session =
							&user[i].joinedSession[j];
						SceNpMatching2WorldNumber worldNumber = session->worldNumber;
						SceNpMatching2LobbyNumber lobbyNumber = session->lobbyNumber;
						SceNpMatching2RoomNumber roomNumber = session->roomNumber;
						SceNpMatching2JoinedSessionInfo *joined =
							&response.userInfo[i].joinedSessionInfo[j];

						joined->joinDate = session->joinDate;
						joined->serverId = serverId;
						joined->worldId = ((SceNpMatching2WorldId)serverId << 16) | worldNumber;
						joined->lobbyId = ((SceNpMatching2LobbyId)(((SceUInt32)serverId << 16) |
							worldNumber) << 32) | ((SceUInt32)lobbyNumber << 16);
						joined->roomId = ((SceNpMatching2RoomId)(((SceUInt32)serverId << 16) |
							worldNumber) << 32) | (((SceUInt32)lobbyNumber << 16) | roomNumber);
						joined->sessionType = session->sessionType;
					}
				}
				sceClibMemcpy_safe(&response.userInfo[i].npId, &user[i].npId, sizeof(SceNpId));
				if (user[i].userBinAttr.ptr != NULL) {
					ret = npMatching2CopyBinAttrList(&response.userInfo[i].userBinAttr,
						&response.userInfo[i].userBinAttrNum,
						(const SceNpMatching2BinAttr *)&user[i].userBinAttr, 1, NULL);
					if (ret < 0)
						break;
				}
				info = &response.userInfo[i];
				if (prev != NULL)
					prev->next = info;
				prev = info;
			}
		}
		if (ret >= 0)
			complete(&response);
	}
	if (user != NULL)
		npMatching2FreeUserInfoArray(user, userNum);
	if (response.userInfo != NULL)
		npMatching2FreeUserInfoListResponse(&response, 0);
	return ret;
}

GetWorldInfoListHandler::GetWorldInfoListHandler(SceNpMatching2ServerId serverId,
	AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_WORLD_INFO_LIST), m_serverId(serverId),
	m_message(message), m_context(context)
{
}

GetWorldInfoListHandler::~GetWorldInfoListHandler()
{
}

int GetWorldInfoListHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetWorldInfoListRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getServerSessionKey());
}

int GetWorldInfoListHandler::decode(const void *data, SceSize size)
{
	struct NpMatching2WorldInfo *info = NULL;
	SceNpMatching2GetWorldInfoListResponse response;
	SceUInt32 i;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeGetWorldInfoListReply(data, size, &response.worldNum, &info,
		m_serverId);
	if (ret < 0)
		return ret;
	if (response.worldNum == 0 ||
		(ret = npMatching2AllocZero(response.worldNum * sizeof(SceNpMatching2World),
		(void **)&response.world)) >= 0) {
		struct NpMatching2WorldInfo *node = info;
		SceNpMatching2World *world;

		for (i = 0; i < response.worldNum; i++) {
			world = &response.world[i];
			world->curNumOfTotalLobbyMember = node->curNumOfTotalLobbyMember;
			world->curNumOfRoom = node->curNumOfRoom;
			world->curNumOfTotalRoomMember = node->curNumOfTotalRoomMember;
			world->entitlementId = node->entitlementId;
			world->numOfLobby = node->numOfLobby;
			world->maxNumOfTotalLobbyMember = node->maxNumOfTotalLobbyMember;
			world->withEntitlementId = node->withEntitlementId != 0;
			world->worldId = (m_serverId << 16) | node->worldNumber;
			node = node->next;
		}
		world = response.world;
		for (i = 1; i < response.worldNum; i++) {
			world->next = world + 1;
			world = world->next;
		}
		complete(&response);
	}
	npMatching2FreeWorldInfoListResponse(&response, 0);
	if (info != NULL)
		npMatching2Free(info);
	return ret;
}

SessionUpdateHandler::SessionUpdateHandler(SceUShort16 command,
	LinkedPtr<SessionMessage> &message, MessageContext *context)
	: RequestHandler(0), m_command(command), m_message(message), m_context(context)
{
}

SessionUpdateHandler::~SessionUpdateHandler()
{
}

int SessionUpdateHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	switch (m_command) {
	case NP_MATCHING2_COMMAND_ROOM_CLOSED:
		return npMatching2EncodeRoomClosedRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getSessionKey());
	case NP_MATCHING2_COMMAND_ROOM_LEFT:
		return npMatching2EncodeRoomLeftRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getSessionKey());
	case NP_MATCHING2_COMMAND_ROOM_UPDATED:
		return npMatching2EncodeRoomUpdatedRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getSessionKey());
	case NP_MATCHING2_COMMAND_ROOM_JOINED:
		return npMatching2EncodeRoomJoinedRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getSessionKey());
	case NP_MATCHING2_COMMAND_LOBBY_CLOSED:
		return npMatching2EncodeLobbyClosedRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getTargetData());
	case NP_MATCHING2_COMMAND_LOBBY_LEFT:
		return npMatching2EncodeLobbyLeftRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getTargetData());
	case NP_MATCHING2_COMMAND_LOBBY_UPDATED:
		return npMatching2EncodeLobbyUpdatedRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getTargetData());
	case NP_MATCHING2_COMMAND_LOBBY_JOINED:
		return npMatching2EncodeLobbyJoinedRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(),
			m_message->m_data->getTargetData());
	default:
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	}
}

int SessionUpdateHandler::decode(const void *data, SceSize size)
{
	switch (m_command) {
	case NP_MATCHING2_COMMAND_ROOM_CLOSED:
		return npMatching2DecodeRoomClosedReply();
	case NP_MATCHING2_COMMAND_ROOM_LEFT:
		return npMatching2DecodeRoomLeftReply();
	case NP_MATCHING2_COMMAND_ROOM_UPDATED:
		return npMatching2DecodeRoomUpdatedReply();
	case NP_MATCHING2_COMMAND_ROOM_JOINED:
		return npMatching2DecodeRoomJoinedReply();
	case NP_MATCHING2_COMMAND_LOBBY_CLOSED:
		return npMatching2DecodeLobbyClosedReply();
	case NP_MATCHING2_COMMAND_LOBBY_LEFT:
		return npMatching2DecodeLobbyLeftReply();
	case NP_MATCHING2_COMMAND_LOBBY_UPDATED:
		return npMatching2DecodeLobbyUpdatedReply();
	case NP_MATCHING2_COMMAND_LOBBY_JOINED:
		return npMatching2DecodeLobbyJoinedReply();
	default:
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	}
}

ConnectRoomHandler::ConnectRoomHandler(LinkedPtr<JoinMessage> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_CREATE_JOIN_ROOM), m_message(message),
	  m_context(context)
{
	sceClibMemset(&m_peerAddr, 0, sizeof(m_peerAddr));
}

ConnectRoomHandler::~ConnectRoomHandler()
{
}

bool ConnectRoomHandler::setParam(const SceNpMatching2IntAttr *intAttr, SceUInt32 intAttrNum,
	const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
	const SceNpMatching2BinAttr *searchableBinAttr, SceUInt32 searchableBinAttrNum)
{
	if (!m_intAttr.set(intAttr, intAttrNum))
		return false;
	if (searchableBinAttrNum + binAttrNum != 0) {
		if (!m_binAttr.reserve(searchableBinAttrNum + binAttrNum))
			return false;
		if (binAttrNum != 0) {
			if (!m_binAttr.set(binAttr, binAttrNum))
				return false;
		}
		if (searchableBinAttrNum != 0) {
			if (!m_binAttr.append(searchableBinAttr, searchableBinAttrNum))
				return false;
		}
	}
	return true;
}

int ConnectRoomHandler::encode(void *buf, SceSize size)
{
	struct NpMatching2PeerAddr *peerAddr = (struct NpMatching2PeerAddr *)m_peerAddr.data;
	SceNetCtlInfo info;

	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_context->getMappedAddr() != NULL) {
		peerAddr->addr = *m_context->getMappedAddr();
		peerAddr->port = 0;
		m_peerAddr.size = sizeof(*peerAddr);
	}
	if (sceNetCtlInetGetInfo(SCE_NET_CTL_INFO_IP_ADDRESS, &info) == 0) {
		sceNetInetPton(SCE_NET_AF_INET, info.ip_address, &peerAddr->mappedAddr);
		peerAddr->mappedPort = 0;
		m_peerAddr.size = sizeof(*peerAddr);
	}
	return npMatching2EncodeConnectRoomRequest(buf, size, getRequestId(), m_message->getUserId(),
		m_message->getServerSessionKey(), &m_sessionKey.m_data, m_intAttr.m_data,
		m_intAttr.m_num, m_binAttr.m_data, m_binAttr.m_num,
		m_peerAddr.size != 0 ? &m_peerAddr : NULL);
}

int ConnectRoomHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2RoomDataInternal *room = NULL;
	SceNpMatching2CreateJoinRoomResponse response;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = m_message->handleConnectReply(data, size, m_context->getServerId(), (void **)&room,
		NULL);
	if (ret < 0)
		return ret;
	response.roomDataInternal = room;
	complete(&response);
	if (room != NULL)
		npMatching2FreeRoomDataInternal(room, 1);
	return 0;
}

void ConnectRoomHandler::fail(int errorCode)
{
	m_message->closeSession();
}

ConnectLobbyHandler::ConnectLobbyHandler(LinkedPtr<JoinMessage> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_LOBBY), m_message(message),
	  m_context(context)
{
}

ConnectLobbyHandler::~ConnectLobbyHandler()
{
}

int ConnectLobbyHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_message->getNotifyType() != 0)
		return npMatching2EncodeLobbyJoinedRequest(buf, size, getRequestId(),
			m_context->getUserId(), m_context->getServerSessionKey(), &m_ticket.m_data);
	return npMatching2EncodeConnectLobbyRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), &m_ticket.m_data, NULL, 0);
}

int ConnectLobbyHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2LobbyDataInternal *lobby = NULL;
	SceNpMatching2JoinLobbyResponse response;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	if (m_message->getNotifyType() != 0) {
		ret = npMatching2DecodeLobbyJoinedReply();
		if (ret >= 0)
			return 0;
	} else {
		ret = m_message->handleConnectReply(data, size, m_context->getServerId(), NULL,
			(void **)&lobby);
		if (ret >= 0) {
			response.lobbyDataInternal = lobby;
			complete(&response);
			if (lobby != NULL)
				npMatching2FreeLobbyDataInternal(lobby, 1);
		}
	}
	return ret;
}

void ConnectLobbyHandler::fail(int errorCode)
{
	if (m_message->getNotifyType() == 0)
		m_message->closeSession();
	else
		m_message->abortSession(errorCode);
}

RoomJoinedHandler::RoomJoinedHandler(LinkedPtr<JoinMessage> &message, MessageContext *context)
	: RequestHandler(0), m_message(message), m_context(context)
{
}

RoomJoinedHandler::~RoomJoinedHandler()
{
}

int RoomJoinedHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeRoomJoinedRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), &m_sessionKey.m_data);
}

int RoomJoinedHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = npMatching2DecodeRoomJoinedReply();
	if (ret < 0)
		return ret;
	return 0;
}

void RoomJoinedHandler::fail(int errorCode)
{
	m_message->abortSession(errorCode);
}

CreateJoinRoomHandler::CreateJoinRoomHandler(LinkedPtr<JoinMessage> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_CREATE_JOIN_ROOM), m_flagAttr(0), m_maxSlot(0),
	  m_hasGroup(false), m_hasPassword(false), m_groupConfig(NULL), m_groupConfigNum(0),
	  m_teamId(0), m_hasJoinGroupLabel(false), m_message(message), m_context(context)
{
	sceClibMemset(m_groupSlot, 0, sizeof(m_groupSlot));
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
	sceClibMemset(&m_mappedAddr, 0, sizeof(m_mappedAddr));
	sceClibMemset(&m_joinGroupLabel, 0, sizeof(m_joinGroupLabel));
	sceClibMemset(&m_passwordSlotMask, 0, sizeof(m_passwordSlotMask));
}

CreateJoinRoomHandler::~CreateJoinRoomHandler()
{
	if (m_groupConfig != NULL)
		npMatching2Free(m_groupConfig);
}

int CreateJoinRoomHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_context->getMappedAddr() != NULL) {
		sceClibMemcpy_safe(m_mappedAddr.data, m_context->getMappedAddr(), sizeof(SceNetInAddr));
		m_mappedAddr.size = sizeof(SceNetInAddr);
	}
	return npMatching2EncodeCreateJoinRoomRequest(buf, size, getRequestId(),
		m_message->getUserId(), m_message->getServerSessionKey(), m_message->getSessionData(),
		m_message->getKeepAliveData(), &m_message->m_sessionKey, m_flagAttr, 1, m_maxSlot,
		m_hasGroup ? m_groupSlot : NULL, m_binAttr.m_data, m_binAttr.m_num,
		m_hasPassword ? &m_password : NULL, m_hasPassword ? &m_passwordSlotMask : NULL,
		(const struct NpMatching2GroupConfigElement *)m_groupConfig, m_groupConfigNum,
		m_allowedUser.m_onlineId, m_allowedUser.m_num, m_blockedUser.m_onlineId,
		m_blockedUser.m_num, m_optData.size != 0 ? &m_optData : NULL, m_teamId,
		m_context->getNatType(), m_memberBinAttr.m_num != 0 ? m_memberBinAttr.m_data : NULL,
		m_mappedAddr.size != 0 ? &m_mappedAddr : NULL,
		m_hasJoinGroupLabel ? &m_joinGroupLabel : NULL);
}

int CreateJoinRoomHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = m_message->handleCreateJoinReply(data, size);
	if (ret < 0)
		return ret;
	return 0;
}

bool CreateJoinRoomHandler::setParam(const SceNpMatching2CreateJoinRoomRequest *param)
{
	m_flagAttr = param->flagAttr;
	m_maxSlot = param->maxSlot;
	if (!m_binAttr.set(param->roomBinAttrInternal, param->roomBinAttrInternalNum))
		return false;
	if (param->roomPassword != NULL) {
		sceClibMemcpy_safe(&m_password, param->roomPassword, sizeof(m_password));
		m_hasPassword = true;
	}
	if (param->passwordSlotMask != NULL)
		sceClibMemcpy_safe(&m_passwordSlotMask, param->passwordSlotMask,
			sizeof(m_passwordSlotMask));
	if (param->groupConfig != NULL && param->groupConfigNum != 0) {
		if (npMatching2MakeRoomGroupConfig(param->groupConfig, param->groupConfigNum, m_groupSlot,
			&m_passwordSlotMask, &m_groupConfig, &m_groupConfigNum) < 0)
			return false;
		m_hasGroup = true;
	}
	if (!m_allowedUser.set(param->allowedUser, param->allowedUserNum))
		return false;
	if (!m_blockedUser.set(param->blockedUser, param->blockedUserNum))
		return false;
	if (param->sigOptParam != NULL) {
		sceClibMemcpy_safe(m_optData.data, param->sigOptParam, sizeof(*param->sigOptParam));
		m_optData.size = sizeof(*param->sigOptParam);
	}
	m_teamId = param->teamId;
	if (!m_memberBinAttr.set(param->roomMemberBinAttrInternal,
		param->roomMemberBinAttrInternalNum))
		return false;
	if (param->joinRoomGroupLabel != NULL) {
		sceClibMemcpy_safe(&m_joinGroupLabel, param->joinRoomGroupLabel,
			sizeof(m_joinGroupLabel));
		m_hasJoinGroupLabel = true;
	}
	return true;
}

void CreateJoinRoomHandler::fail(int errorCode)
{
	m_message->removeSession();
}

SearchRoomHandler::SearchRoomHandler(AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_SEARCH_ROOM), m_option(0), m_worldNumber(0),
	  m_lobbyNumber(0), m_flagFilter(0), m_flagAttr(0), m_message(message), m_context(context)
{
	sceClibMemset(&m_range, 0, sizeof(m_range));
}

SearchRoomHandler::~SearchRoomHandler()
{
}

bool SearchRoomHandler::setParam(const SceNpMatching2SearchRoomRequest *param)
{
	SceUInt32 i;

	m_option = param->option;
	m_worldNumber = (SceNpMatching2WorldNumber)param->worldId;
	m_lobbyNumber = NP_MATCHING2_ID_LOBBY(param->lobbyId);
	m_range.startIndex = (SceUShort16)param->rangeFilter.startIndex;
	m_range.max = (SceUShort16)param->rangeFilter.max;
	m_flagFilter = param->flagFilter;
	m_flagAttr = param->flagAttr;
	if ((param->option & SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_NAT_TYPE_FILTER) != 0 &&
		m_context->getNatType() == 3) {
		/* a type 3 NAT reaches only rooms whose owner is behind another kind */
		SceNpMatching2IntSearchFilter
			filter[SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_NUM + 1];
		SceUInt32 filterNum = param->intFilterNum;

		if (filterNum != 0)
			sceClibMemcpy_safe(filter, param->intFilter, sizeof(filter[0]) * filterNum);
		filter[filterNum].attr.id = NP_MATCHING2_ELEMENT_NAT_TYPE;
		filter[filterNum].searchOperator = SCE_NP_MATCHING2_OPERATOR_LT;
		filter[filterNum].attr.num = 3;
		if (!m_intFilter.set(filter, filterNum + 1))
			return false;
	} else {
		if (!m_intFilter.set(param->intFilter, param->intFilterNum))
			return false;
	}
	if (!m_binFilter.set(param->binFilter, param->binFilterNum))
		return false;
	for (i = 0; i < param->attrIdNum; i++)
		m_attrId.add(param->attrId[i]);
	return true;
}

int SearchRoomHandler::encode(void *buf, SceSize size)
{
	SceUShort16 command;

	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	m_attrId.add(NP_MATCHING2_ATTRIBUTE_ID_ROOM_LIST);
	command = NP_MATCHING2_COMMAND_SEARCH_ROOM;
	if ((m_option & SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_RANDOM) != 0)
		command = NP_MATCHING2_COMMAND_SEARCH_ROOM_RANDOM;
	return npMatching2EncodeSearchRoomRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), command, m_worldNumber, m_lobbyNumber, &m_range,
		m_flagFilter, m_flagAttr, m_intFilter.m_data, m_intFilter.m_num, m_binFilter.m_data,
		m_binFilter.m_num, m_attrId.m_attrId, m_attrId.m_num);
}

int SearchRoomHandler::decode(const void *data, SceSize size)
{
	struct NpMatching2RoomDataExternalElement *room = NULL;
	SceNpMatching2SearchRoomResponse response;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeSearchRoomReply(data, size, &response.range.startIndex,
		&response.range.total, &response.range.resultCount, &room);
	if (ret < 0)
		return ret;
	ret = npMatching2MakeRoomDataExternalList(room, (SceUShort16)response.range.resultCount,
		m_attrId.m_attrId, m_attrId.m_num, &response.roomDataExternal, m_context->getServerId());
	if (ret >= 0)
		complete(&response);
	npMatching2FreeSearchRoomResponse(&response, 0);
	if (room != NULL)
		npMatching2FreeRoomDataExternalArray(room, (SceUShort16)response.range.resultCount);
	return ret;
}

SearchRoomHandler::AttributeIdSet::AttributeIdSet(void)
{
	m_num = 0;
	sceClibMemset(m_attrId, 0, sizeof(m_attrId));
}

SearchRoomHandler::AttributeIdSet::~AttributeIdSet()
{
}

int SearchRoomHandler::AttributeIdSet::add(SceNpMatching2AttributeId attrId)
{
	if (m_num >= MAX)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	m_attrId[m_num] = attrId;
	m_num++;
	return 0;
}

SetRoomDataExternalHandler::SetRoomDataExternalHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_SET_ROOM_DATA_EXTERNAL), m_worldNumber(0),
	  m_roomNumber(0), m_message(message), m_context(context)
{
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

SetRoomDataExternalHandler::~SetRoomDataExternalHandler()
{
}

bool SetRoomDataExternalHandler::setParam(const SceNpMatching2SetRoomDataExternalRequest *param)
{
	SceUInt32 binAttrNum;

	m_worldNumber = NP_MATCHING2_ID_WORLD(param->roomId);
	m_roomNumber = NP_MATCHING2_ID_ROOM(param->roomId);
	if (!m_intAttr.set(param->roomSearchableIntAttrExternal,
			param->roomSearchableIntAttrExternalNum))
		return false;
	binAttrNum = param->roomSearchableBinAttrExternalNum + param->roomBinAttrExternalNum;
	if (binAttrNum != 0) {
		if (!m_binAttr.reserve(binAttrNum))
			return false;
		if (param->roomSearchableBinAttrExternalNum != 0) {
			if (!m_binAttr.set(param->roomSearchableBinAttrExternal,
					param->roomSearchableBinAttrExternalNum))
				return false;
		}
		if (param->roomBinAttrExternalNum != 0)
			return m_binAttr.append(param->roomBinAttrExternal, param->roomBinAttrExternalNum);
	}
	return true;
}

int SetRoomDataExternalHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeSetRoomDataExternalRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getServerSessionKey(), m_worldNumber, m_roomNumber,
		m_intAttr.m_data, m_intAttr.m_num, m_binAttr.m_data, m_binAttr.m_num,
		m_optData.size != 0 ? &m_optData : NULL);
}

int SetRoomDataExternalHandler::decode(const void *data, SceSize size)
{
	int ret = npMatching2DecodeSetRoomDataExternalReply();

	if (ret >= 0)
		complete(NULL);
	return ret;
}

SetUserInfoHandler::SetUserInfoHandler(AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_SET_USER_INFO), m_message(message), m_context(context)
{
}

SetUserInfoHandler::~SetUserInfoHandler()
{
}

bool SetUserInfoHandler::setParam(const SceNpMatching2SetUserInfoRequest *param)
{
	return m_userBinAttr.set(param->userBinAttr, param->userBinAttrNum);
}

int SetUserInfoHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeSetUserInfoRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), m_userBinAttr.m_data);
}

int SetUserInfoHandler::decode(const void *data, SceSize size)
{
	int ret = npMatching2DecodeSetUserInfoReply();

	if (ret >= 0)
		complete(NULL);
	return ret;
}

GetRoomDataInternalHandler::GetRoomDataInternalHandler(SceNpMatching2RoomId roomId,
	AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_DATA_INTERNAL), m_roomId(roomId),
	  m_message(message), m_context(context)
{
}

GetRoomDataInternalHandler::~GetRoomDataInternalHandler()
{
}

bool GetRoomDataInternalHandler::setParam(const SceNpMatching2GetRoomDataInternalRequest *param)
{
	SceUInt32 i;

	for (i = 0; i < param->attrIdNum; i++) {
		if (m_attrId.add(param->attrId[i]) < 0)
			return false;
	}
	return true;
}

int GetRoomDataInternalHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetRoomDataInternalRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_attrId.m_attrId, m_attrId.m_num);
}

int GetRoomDataInternalHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2GetRoomDataInternalResponse response;
	NpMatching2RoomDataInternalElement room;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	sceClibMemset(&room, 0, sizeof(room));
	ret = npMatching2DecodeGetRoomDataInternalReply(data, size, &room);
	if (ret < 0)
		return ret;
	ret = npMatching2CreateRoomDataInternal(m_roomId, &room, &response.roomDataInternal);
	if (ret >= 0)
		complete(&response);
	npMatching2FreeRoomDataInternal(&room);
	npMatching2FreeRoomDataInternalResponse(&response, 0);
	return ret;
}

GetRoomDataInternalHandler::AttributeIdSet::AttributeIdSet(void)
{
	m_num = 0;
	sceClibMemset(m_attrId, 0, sizeof(m_attrId));
}

GetRoomDataInternalHandler::AttributeIdSet::~AttributeIdSet()
{
}

int GetRoomDataInternalHandler::AttributeIdSet::add(SceNpMatching2AttributeId attrId)
{
	if (m_num >= MAX)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	m_attrId[m_num] = attrId;
	m_num++;
	return 0;
}

GetRoomMemberDataInternalHandler::GetRoomMemberDataInternalHandler(
	const NpMatching2RoomDataInternalElement *room, AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_ROOM_MEMBER_DATA_INTERNAL), m_room(room),
	  m_memberId(0), m_message(message), m_context(context)
{
}

GetRoomMemberDataInternalHandler::~GetRoomMemberDataInternalHandler()
{
}

bool GetRoomMemberDataInternalHandler::setParam(
	const SceNpMatching2GetRoomMemberDataInternalRequest *param)
{
	SceUInt32 i;

	for (i = 0; i < param->attrIdNum; i++) {
		if (m_attrId.add(param->attrId[i]) < 0)
			return false;
	}
	m_memberId = param->memberId;
	return true;
}

int GetRoomMemberDataInternalHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetRoomMemberDataInternalRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_memberId, m_attrId.m_attrId, m_attrId.m_num);
}

int GetRoomMemberDataInternalHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2GetRoomMemberDataInternalResponse response;
	NpMatching2RoomMemberDataInternalElement member;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	sceClibMemset(&member, 0, sizeof(member));
	ret = npMatching2DecodeGetRoomMemberDataInternalReply(data, size, &member);
	if (ret >= 0) {
		SceNpMatching2RoomGroup *group = NULL;
		SceUInt32 groupNum = 0;
		SceNpMatching2RoomGroup *memberGroup = NULL;

		ret = npMatching2MakeRoomGroupList(m_room->slot, m_room->group, m_room->groupLabel,
			m_room->groupLabelNum, m_room->passwordSlotMask, &group, &groupNum);
		if (ret >= 0) {
			ret = npMatching2FindRoomGroup(group, groupNum, member.memberId, &memberGroup);
			if (ret >= 0) {
				response.roomMemberDataInternal = (SceNpMatching2RoomMemberDataInternal *)
					npMatching2Malloc(sizeof(*response.roomMemberDataInternal));
				if (response.roomMemberDataInternal != NULL) {
					sceClibMemset(response.roomMemberDataInternal, 0,
						sizeof(*response.roomMemberDataInternal));
					ret = npMatching2SetRoomMemberDataInternal(&member, memberGroup,
						response.roomMemberDataInternal);
					if (ret >= 0)
						complete(&response);
				} else {
					ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				}
			}
		}
		npMatching2FreeRoomMemberDataInternal(&member);
		npMatching2FreeRoomMemberDataInternalResponse(&response, 0, 0);
		if (group != NULL)
			npMatching2Free(group);
	}
	return ret;
}

GetRoomMemberDataInternalHandler::AttributeIdSet::AttributeIdSet(void)
{
	m_num = 0;
	sceClibMemset(m_attrId, 0, sizeof(m_attrId));
}

GetRoomMemberDataInternalHandler::AttributeIdSet::~AttributeIdSet()
{
}

int GetRoomMemberDataInternalHandler::AttributeIdSet::add(SceNpMatching2AttributeId attrId)
{
	if (m_num >= MAX)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	m_attrId[m_num] = attrId;
	m_num++;
	return 0;
}

GrantRoomOwnerHandler::GrantRoomOwnerHandler(AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GRANT_ROOM_OWNER), m_newOwner(0),
	  m_message(message), m_context(context)
{
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

GrantRoomOwnerHandler::~GrantRoomOwnerHandler()
{
}

bool GrantRoomOwnerHandler::setParam(const SceNpMatching2GrantRoomOwnerRequest *param)
{
	m_newOwner = param->newOwner;
	sceClibMemcpy_safe(&m_optData, &param->optData, sizeof(m_optData));
	return true;
}

int GrantRoomOwnerHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGrantRoomOwnerRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_newOwner, &m_optData);
}

int GrantRoomOwnerHandler::decode(const void *data, SceSize size)
{
	int ret = npMatching2DecodeGrantRoomOwnerReply();

	if (ret >= 0)
		complete(NULL);
	return ret;
}

EnterLobbyHandler::EnterLobbyHandler(LinkedPtr<JoinMessage> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_LOBBY), m_hasJoinedSession(false),
	  m_message(message), m_context(context)
{
	sceClibMemset(&m_joinedSession, 0, sizeof(m_joinedSession));
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

EnterLobbyHandler::~EnterLobbyHandler()
{
}

int EnterLobbyHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_message->getNotifyType() != 0)
		return npMatching2EncodeReenterLobbyRequest(buf, size, getRequestId(),
			m_context->getNotifyType(), m_context->getServerSessionKey(),
			m_context->getSessionData(), m_context->getKeepAliveData(), NULL, m_binAttr.m_data,
			NULL, &m_message->m_sessionKey, &m_optData);
	return npMatching2EncodeEnterLobbyRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), m_context->getSessionData(),
		m_context->getKeepAliveData(), &m_message->m_sessionKey, 0, 0, 0, NULL, 0,
		m_binAttr.m_data, m_hasJoinedSession ? &m_joinedSession : NULL);
}

int EnterLobbyHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2LobbyDataInternal *lobby = NULL;
	SceNpMatching2JoinLobbyResponse response;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	if (m_message->getNotifyType() == 0)
		return m_message->handleCreateJoinReply(data, size);
	ret = m_message->handleEnterReply(data, size, NULL, (void **)&lobby);
	if (ret < 0)
		return ret;
	response.lobbyDataInternal = lobby;
	complete(&response);
	if (lobby != NULL)
		npMatching2FreeLobbyDataInternal(lobby, 1);
	return 0;
}

bool EnterLobbyHandler::setParam(const SceNpMatching2JoinLobbyRequest *param)
{
	const SceNpMatching2JoinedSessionInfo *joined;

	if (!m_binAttr.set(param->lobbyMemberBinAttrInternal, param->lobbyMemberBinAttrInternalNum))
		return false;
	joined = param->joinedSessionInfo;
	if (joined != NULL) {
		m_joinedSession.joinDate = joined->joinDate;
		m_joinedSession.lobbyNumber = NP_MATCHING2_ID_LOBBY(joined->lobbyId);
		m_joinedSession.roomNumber = NP_MATCHING2_ID_ROOM(joined->roomId);
		m_joinedSession.serverId = joined->serverId;
		m_joinedSession.worldNumber = (SceNpMatching2WorldNumber)joined->worldId;
		m_joinedSession.sessionType = joined->sessionType;
		m_hasJoinedSession = true;
	}
	sceClibMemcpy_safe(&m_optData, &param->optData, sizeof(m_optData));
	return true;
}

EnterRoomHandler::EnterRoomHandler(LinkedPtr<JoinMessage> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_JOIN_ROOM), m_hasPassword(false),
	  m_teamId(0), m_hasGroupLabel(false), m_message(message), m_context(context)
{
	sceClibMemset(&m_mappedAddr, 0, sizeof(m_mappedAddr));
	sceClibMemset(&m_groupLabel, 0, sizeof(m_groupLabel));
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

EnterRoomHandler::~EnterRoomHandler()
{
}

int EnterRoomHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeEnterRoomRequest(buf, size, getRequestId(), m_context->getNotifyType(),
		m_context->getServerSessionKey(), m_context->getSessionData(),
		m_context->getKeepAliveData(), NULL, m_teamId, m_context->getNatType(), m_binAttr.m_data,
		m_mappedAddr.size != 0 ? &m_mappedAddr : NULL, m_hasPassword ? &m_password : NULL,
		m_hasGroupLabel ? &m_groupLabel : NULL, &m_message->m_sessionKey, &m_optData,
		m_blockedUser.m_onlineId, m_blockedUser.m_num);
}

int EnterRoomHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2RoomDataInternal *room = NULL;
	SceNpMatching2JoinRoomResponse response;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = m_message->handleEnterReply(data, size, (void **)&room, NULL);
	if (ret < 0)
		return ret;
	response.roomDataInternal = room;
	complete(&response);
	if (room != NULL)
		npMatching2FreeRoomDataInternal(room, 1);
	return 0;
}

bool EnterRoomHandler::setParam(const SceNpMatching2JoinRoomRequest *param)
{
	if (param->roomPassword != NULL) {
		sceClibMemcpy_safe(&m_password, param->roomPassword, sizeof(m_password));
		m_hasPassword = true;
	}
	if (!m_blockedUser.set(param->blockedUser, param->blockedUserNum))
		return false;
	m_teamId = param->teamId;
	if (!m_binAttr.set(param->roomMemberBinAttrInternal, param->roomMemberBinAttrInternalNum))
		return false;
	sceClibMemcpy_safe(m_mappedAddr.data, m_context->getMappedAddr(), sizeof(SceNetInAddr));
	m_mappedAddr.size = sizeof(SceNetInAddr);
	if (param->joinRoomGroupLabel != NULL) {
		sceClibMemcpy_safe(&m_groupLabel, param->joinRoomGroupLabel, sizeof(m_groupLabel));
		m_hasGroupLabel = true;
	}
	sceClibMemcpy_safe(&m_optData, &param->optData, sizeof(m_optData));
	return true;
}

void EnterRoomHandler::fail(int errorCode)
{
	m_message->removeSession();
}

KickoutRoomMemberHandler::KickoutRoomMemberHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_KICKOUT_ROOM_MEMBER), m_target(0),
	  m_blockKickFlag(0), m_message(message), m_context(context)
{
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

KickoutRoomMemberHandler::~KickoutRoomMemberHandler()
{
}

bool KickoutRoomMemberHandler::setParam(const SceNpMatching2KickoutRoomMemberRequest *param)
{
	m_target = param->target;
	sceClibMemcpy_safe(&m_optData, &param->optData, sizeof(m_optData));
	m_blockKickFlag = param->blockKickFlag;
	return true;
}

int KickoutRoomMemberHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeKickoutRoomMemberRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_target, m_blockKickFlag, m_blockKickFlag == SCE_NP_MATCHING2_BLOCKKICKFLAG_NG,
		&m_optData);
}

int KickoutRoomMemberHandler::decode(const void *data, SceSize size)
{
	int ret = npMatching2DecodeKickoutRoomMemberReply();

	if (ret >= 0)
		complete(NULL);
	return ret;
}

LeaveLobbyHandler::LeaveLobbyHandler(SceNpMatching2LobbyId lobbyId, LinkedPtr<SessionMessage> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_LOBBY), m_lobbyId(lobbyId),
	  m_message(message), m_context(context)
{
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

LeaveLobbyHandler::~LeaveLobbyHandler()
{
}

bool LeaveLobbyHandler::setParam(const SceNpMatching2PresenceOptionData *optData)
{
	sceClibMemcpy_safe(&m_optData, optData, sizeof(m_optData));
	return true;
}

int LeaveLobbyHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeLeaveLobbyRequest(buf, size, getRequestId(), m_context->getNotifyType(),
		m_context->getReplyType(), m_context->getSessionKey(), &m_optData);
}

int LeaveLobbyHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = m_message->handleLeaveReply(data, size);
	if (ret < 0)
		return ret;
	complete(NULL);
	return 0;
}

void LeaveLobbyHandler::fail(int errorCode)
{
	m_message->leaveFailed(errorCode);
}

LeaveRoomHandler::LeaveRoomHandler(SceNpMatching2RoomId roomId, LinkedPtr<SessionMessage> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_ROOM), m_roomId(roomId),
	  m_message(message), m_context(context)
{
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

LeaveRoomHandler::~LeaveRoomHandler()
{
}

bool LeaveRoomHandler::setParam(const SceNpMatching2PresenceOptionData *optData)
{
	sceClibMemcpy_safe(&m_optData, optData, sizeof(m_optData));
	return true;
}

int LeaveRoomHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeLeaveRoomRequest(buf, size, getRequestId(), m_context->getNotifyType(),
		m_context->getReplyType(), m_context->getSessionKey(), &m_optData);
}

int LeaveRoomHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2LeaveRoomResponse response;
	int ret;

	ret = m_message->handleLeaveReply(data, size);
	if (ret < 0)
		return ret;
	sceClibMemset(&response, 0, sizeof(response));
	response.roomId = m_roomId;
	complete(&response);
	return 0;
}

void LeaveRoomHandler::fail(int errorCode)
{
	m_message->leaveFailed(errorCode);
}

SendLobbyChatMessageHandler::SendLobbyChatMessageHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_SEND_LOBBY_CHAT_MESSAGE), m_msg(NULL),
	  m_msgLen(0), m_message(message), m_context(context)
{
	sceClibMemset(m_memberSlotMask, 0, sizeof(m_memberSlotMask));
	sceClibMemset(&m_option, 0, sizeof(m_option));
}

SendLobbyChatMessageHandler::~SendLobbyChatMessageHandler()
{
	if (m_msg != NULL)
		npMatching2Free(m_msg);
}

int SendLobbyChatMessageHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeSendLobbyChatMessageRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_option.data != SCE_NP_MATCHING2_CASTTYPE_BROADCAST ? m_memberSlotMask : NULL, m_msg,
		m_msgLen, &m_option);
}

int SendLobbyChatMessageHandler::decode(const void *data, SceSize size)
{
	SceUChar8 filtered = 0;
	SceNpMatching2SendLobbyChatMessageResponse response;
	struct NpMatching2LobbyMessageDestination destination;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeSendLobbyChatMessageReply(data, size, &destination, &filtered);
	if (ret >= 0) {
		if (filtered == 2)
			response.filtered = true;
		else
			response.filtered = false;
		complete(&response);
	}
	return ret;
}

bool SendLobbyChatMessageHandler::setParam(const SceNpMatching2SendLobbyChatMessageRequest *param)
{
	if (npMatching2MakeLobbyMessageSlotMask(param->castType, &param->dst, m_memberSlotMask) < 0)
		return false;
	if (param->msg != NULL) {
		m_msg = npMatching2Malloc(param->msgLen);
		if (m_msg == NULL)
			return false;
		sceClibMemcpy_safe(m_msg, param->msg, param->msgLen);
		m_msgLen = param->msgLen;
	}
	m_option.data = param->castType;
	if ((param->option & SCE_NP_MATCHING2_SEND_MSG_OPTION_WITH_NPID) != 0) {
		m_option.withNpId = 1;
		sceClibMemcpy_safe(&m_option.npId, m_context->getNpId(), sizeof(m_option.npId));
	}
	return true;
}

SendRoomChatMessageHandler::SendRoomChatMessageHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_SEND_ROOM_CHAT_MESSAGE), m_msg(NULL),
	  m_msgLen(0), m_message(message), m_context(context)
{
	sceClibMemset(m_memberSlotMask, 0, sizeof(m_memberSlotMask));
	sceClibMemset(&m_option, 0, sizeof(m_option));
}

SendRoomChatMessageHandler::~SendRoomChatMessageHandler()
{
	if (m_msg != NULL)
		npMatching2Free(m_msg);
}

int SendRoomChatMessageHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeSendRoomChatMessageRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_option.data != SCE_NP_MATCHING2_CASTTYPE_BROADCAST ? m_memberSlotMask : NULL, m_msg,
		m_msgLen, &m_option);
}

int SendRoomChatMessageHandler::decode(const void *data, SceSize size)
{
	SceUChar8 filtered = 0;
	SceNpMatching2SendRoomChatMessageResponse response;
	struct NpMatching2RoomMessageDestination destination;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeSendRoomChatMessageReply(data, size, &destination, &filtered);
	if (ret >= 0) {
		if (filtered == 2)
			response.filtered = true;
		else
			response.filtered = false;
		complete(&response);
	}
	return ret;
}

bool SendRoomChatMessageHandler::setParam(const SceNpMatching2SendRoomChatMessageRequest *param,
	List<RoomMemberElementPtr> *member)
{
	if (npMatching2MakeRoomMessageSlotMask(member, param->castType, &param->dst,
			m_memberSlotMask) < 0)
		return false;
	if (param->msg != NULL) {
		m_msg = npMatching2Malloc(param->msgLen);
		if (m_msg == NULL)
			return false;
		sceClibMemcpy_safe(m_msg, param->msg, param->msgLen);
		m_msgLen = param->msgLen;
	}
	m_option.data = param->castType;
	if ((param->option & SCE_NP_MATCHING2_SEND_MSG_OPTION_WITH_NPID) != 0) {
		m_option.withNpId = 1;
		sceClibMemcpy_safe(&m_option.npId, m_context->getNpId(), sizeof(m_option.npId));
	}
	return true;
}

SendRoomMessageHandler::SendRoomMessageHandler(SceUInt8 internal, AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_SEND_ROOM_MESSAGE), m_internal(internal),
	  m_msg(NULL), m_msgLen(0), m_message(message), m_context(context)
{
	sceClibMemset(m_memberSlotMask, 0, sizeof(m_memberSlotMask));
	sceClibMemset(&m_option, 0, sizeof(m_option));
}

SendRoomMessageHandler::~SendRoomMessageHandler()
{
	if (m_msg != NULL)
		npMatching2Free(m_msg);
}

bool SendRoomMessageHandler::setParam(const SceNpMatching2SendRoomMessageRequest *param,
	List<RoomMemberElementPtr> *member)
{
	if (npMatching2MakeRoomMessageSlotMask(member, param->castType, &param->dst,
			m_memberSlotMask) < 0)
		return false;
	if (param->msg != NULL) {
		m_msg = npMatching2Malloc(param->msgLen);
		if (m_msg == NULL)
			return false;
		sceClibMemcpy_safe(m_msg, param->msg, param->msgLen);
		m_msgLen = param->msgLen;
	}
	m_option.data = param->castType;
	if ((param->option & SCE_NP_MATCHING2_SEND_MSG_OPTION_WITH_NPID) != 0) {
		m_option.withNpId = 1;
		sceClibMemcpy_safe(&m_option.npId, m_context->getNpId(), sizeof(m_option.npId));
	}
	return true;
}

int SendRoomMessageHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeSendRoomMessageRequest(buf, size,
		m_internal != NP_MATCHING2_REQUEST_SOURCE_TITLE, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_option.data != SCE_NP_MATCHING2_CASTTYPE_BROADCAST ? m_memberSlotMask : NULL, m_msg,
		m_msgLen, &m_option);
}

int SendRoomMessageHandler::decode(const void *data, SceSize size)
{
	struct NpMatching2RoomMessageDestination destination;
	int ret = npMatching2DecodeSendRoomMessageReply(data, size, &destination);

	if (ret >= 0)
		complete(NULL);
	return ret;
}

SetRoomDataInternalHandler::SetRoomDataInternalHandler(SceNpMatching2Event event,
	LinkedPtr<SessionMessage> &message, MessageContext *context)
	: RequestHandler(event), m_hasPasswordSlotMask(false), m_message(message), m_context(context)
{
	sceClibMemset(&m_optData, 0, sizeof(m_optData));
}

SetRoomDataInternalHandler::~SetRoomDataInternalHandler()
{
}

bool SetRoomDataInternalHandler::setParam(const SceNpMatching2SetRoomDataInternalRequest *param)
{
	m_flagFilter = param->flagFilter;
	m_flagAttr = param->flagAttr;
	if (!m_binAttr.set(param->roomBinAttrInternal, param->roomBinAttrInternalNum))
		return false;
	if (!m_ownerPrivilegeRank.set(param->ownerPrivilegeRank, param->ownerPrivilegeRankNum))
		return false;
	if (param->passwordSlotMask != NULL) {
		sceClibMemcpy_safe(&m_passwordSlotMask, param->passwordSlotMask,
			sizeof(m_passwordSlotMask));
		m_hasPasswordSlotMask = true;
	} else {
		m_hasPasswordSlotMask = false;
	}
	if (param->passwordConfig != NULL && param->passwordConfigNum != 0) {
		if (npMatching2MakeGroupPasswordSlotMask(param->passwordConfig, param->passwordConfigNum,
			&m_passwordSlotMask) < 0)
			return false;
		m_hasPasswordSlotMask = true;
	}
	return true;
}

bool SetRoomDataInternalHandler::setParam(const SceNpMatching2SetSignalingOptParamRequest *param)
{
	sceClibMemcpy_safe(m_optData.data, &param->sigOptParam, sizeof(param->sigOptParam));
	m_optData.size = sizeof(param->sigOptParam);
	return true;
}

int SetRoomDataInternalHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeSetRoomDataInternalRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		m_flagFilter, m_flagAttr, m_binAttr.m_data, m_binAttr.m_num,
		m_hasPasswordSlotMask ? &m_passwordSlotMask : NULL,
		m_optData.size != 0 ? &m_optData : NULL, 1, m_ownerPrivilegeRank.m_memberId,
		m_ownerPrivilegeRank.m_num);
}

int SetRoomDataInternalHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = m_message->handleSetDataInternalReply(data, size, m_binAttr.m_data, m_binAttr.m_num);
	if (ret < 0)
		return ret;
	complete(NULL);
	return 0;
}

SetRoomMemberDataInternalHandler::SetRoomMemberDataInternalHandler(AutoPtr<Message> &message,
	MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_SET_ROOM_MEMBER_DATA_INTERNAL), m_flagFilter(0),
	  m_flagAttr(0), m_memberId(0), m_teamId(0), m_natType(0), m_message(message),
	  m_context(context)
{
	sceClibMemset(&m_mappedAddr, 0, sizeof(m_mappedAddr));
}

SetRoomMemberDataInternalHandler::~SetRoomMemberDataInternalHandler()
{
}

bool SetRoomMemberDataInternalHandler::setParam(
	const SceNpMatching2SetRoomMemberDataInternalRequest *param)
{
	m_flagFilter = param->flagFilter;
	m_flagAttr = param->flagAttr;
	m_memberId = param->memberId;
	m_teamId = param->teamId;
	return m_binAttr.set(param->roomMemberBinAttrInternal, param->roomMemberBinAttrInternalNum);
}

int SetRoomMemberDataInternalHandler::encode(void *buf, SceSize size)
{
	SceNpMatching2RoomMemberId memberId;

	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	memberId = m_memberId;
	if (memberId == 0)
		memberId = m_context->getReplyType();
	return npMatching2EncodeSetRoomMemberDataInternalRequest(buf, size, getRequestId(),
		m_context->getNotifyType(), m_context->getReplyType(), m_context->getSessionKey(),
		memberId, m_flagFilter, m_flagAttr, m_teamId, m_natType, m_binAttr.m_data,
		m_mappedAddr.size != 0 ? &m_mappedAddr : NULL, 1);
}

int SetRoomMemberDataInternalHandler::decode(const void *data, SceSize size)
{
	SceRtcTick updateDate;
	int ret;

	sceClibMemset(&updateDate, 0, sizeof(updateDate));
	ret = npMatching2DecodeSetRoomMemberDataInternalReply(data, size, &updateDate);
	if (ret < 0)
		return ret;
	complete(NULL);
	return 0;
}

GetHostListHandler::GetHostListHandler(SceUChar8 kind, SceUShort16 event, JoinMessage *message,
	MessageContext *context)
	: RequestHandler(event), m_kind(kind), m_type(event), m_message(message), m_context(context)
{
}

GetHostListHandler::~GetHostListHandler()
{
}

int GetHostListHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetHostListRequest(buf, size, getRequestId(), m_message->getUserId(),
		m_message->getServerSessionKey(), m_message->getSessionData(),
		m_message->getKeepAliveData(), m_kind);
}

int GetHostListHandler::decode(const void *data, SceSize size)
{
	int ret = m_message->handleGetHostListReply(data, size);

	if (ret < 0)
		return ret;
	return 0;
}

TransactionListener::~TransactionListener()
{
}

ReplyHandler::~ReplyHandler()
{
}

RequestHandler::~RequestHandler()
{
}

RequestHandler::RequestHandler(SceUShort16 event)
{
	m_event = event;
	m_listener = NULL;
	m_requestId = 0;
}

void RequestHandler::complete(const void *data)
{
	if (m_listener != NULL)
		m_listener->complete(data);
}

MessageContext::~MessageContext()
{
}

void npMatching2FreeNpId(SceNpId *npId, int freeSelf)
{
	if (npId != NULL && freeSelf == 1)
		npMatching2Free(npId);
}

/* nothing in an attribute of numbers is allocated */
void npMatching2FreeIntAttr(SceNpMatching2IntAttr *attr)
{
}

void npMatching2FreeIntAttrList(SceNpMatching2IntAttr *attr, int attrNum)
{
	int i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++)
		npMatching2FreeIntAttr(&attr[i]);
	npMatching2Free(attr);
}

void npMatching2FreeBinAttr(SceNpMatching2BinAttr *attr, int freeSelf)
{
	if (attr == NULL)
		return;
	if (attr->ptr != NULL)
		npMatching2Free((void *)attr->ptr);
	if (freeSelf == 1)
		npMatching2Free(attr);
}

void npMatching2FreeBinAttrList(SceNpMatching2BinAttr *attr, int attrNum)
{
	int i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++)
		npMatching2FreeBinAttr(&attr[i], 0);
	npMatching2Free(attr);
}

void npMatching2FreeRoomBinAttrInternal(SceNpMatching2RoomBinAttrInternal *attr, int freeSelf)
{
	if (attr == NULL)
		return;
	npMatching2FreeBinAttr(&attr->data, 0);
	if (freeSelf == 1)
		npMatching2Free(attr);
}

void npMatching2FreeRoomBinAttrInternalList(SceNpMatching2RoomBinAttrInternal *attr, int attrNum)
{
	int i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++)
		npMatching2FreeRoomBinAttrInternal(&attr[i], 0);
	npMatching2Free(attr);
}

void npMatching2FreeRoomMemberBinAttrInternal(SceNpMatching2RoomMemberBinAttrInternal *attr,
	int freeSelf)
{
	if (attr == NULL)
		return;
	npMatching2FreeBinAttr(&attr->data, 0);
	if (freeSelf == 1)
		npMatching2Free(attr);
}

void npMatching2FreeRoomMemberBinAttrInternalList(SceNpMatching2RoomMemberBinAttrInternal *attr,
	int attrNum)
{
	int i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++)
		npMatching2FreeRoomMemberBinAttrInternal(&attr[i], 0);
	npMatching2Free(attr);
}

/* nothing in a group is allocated */
void npMatching2FreeRoomGroup(SceNpMatching2RoomGroup *group)
{
}

void npMatching2FreeRoomGroupList(SceNpMatching2RoomGroup *group, int groupNum)
{
	int i;

	if (group == NULL)
		return;
	for (i = 0; i < groupNum; i++)
		npMatching2FreeRoomGroup(&group[i]);
	npMatching2Free(group);
}

/* nothing in a session's information is allocated */
void npMatching2FreeJoinedSessionInfo(SceNpMatching2JoinedSessionInfo *info)
{
}

void npMatching2FreeJoinedSessionInfoList(SceNpMatching2JoinedSessionInfo *info, int infoNum)
{
	int i;

	if (info == NULL)
		return;
	for (i = 0; i < infoNum; i++)
		npMatching2FreeJoinedSessionInfo(&info[i]);
	npMatching2Free(info);
}

void npMatching2FreeUserInfo(SceNpMatching2UserInfo *user, int freeSelf)
{
	if (user == NULL)
		return;
	npMatching2FreeNpId(&user->npId, 0);
	if (user->userBinAttr != NULL)
		npMatching2FreeBinAttrList(user->userBinAttr, user->userBinAttrNum);
	if (user->joinedSessionInfo != NULL)
		npMatching2FreeJoinedSessionInfoList(user->joinedSessionInfo,
			user->joinedSessionInfoNum);
	if (freeSelf == 1)
		npMatching2Free(user);
}

/* each user in a block of its own */
void npMatching2FreeUserInfoList(SceNpMatching2UserInfo *user)
{
	SceNpMatching2UserInfo *next;

	if (user == NULL)
		return;
	do {
		next = user->next;
		npMatching2FreeUserInfo(user, 1);
		user = next;
	} while (next != NULL);
}

void npMatching2FreeRoomDataExternal(SceNpMatching2RoomDataExternal *room, int freeSelf)
{
	if (room == NULL)
		return;
	if (room->owner != NULL)
		npMatching2FreeNpId(room->owner, 1);
	if (room->roomGroup != NULL)
		npMatching2FreeRoomGroupList(room->roomGroup, room->roomGroupNum);
	if (room->roomSearchableIntAttrExternal != NULL)
		npMatching2FreeIntAttrList(room->roomSearchableIntAttrExternal,
			room->roomSearchableIntAttrExternalNum);
	if (room->roomSearchableBinAttrExternal != NULL)
		npMatching2FreeBinAttrList(room->roomSearchableBinAttrExternal,
			room->roomSearchableBinAttrExternalNum);
	if (room->roomBinAttrExternal != NULL)
		npMatching2FreeBinAttrList(room->roomBinAttrExternal, room->roomBinAttrExternalNum);
	if (freeSelf == 1)
		npMatching2Free(room);
}

/* the rooms are one array, linked through next */
void npMatching2FreeRoomDataExternalList(SceNpMatching2RoomDataExternal *room)
{
	SceNpMatching2RoomDataExternal *node;
	SceNpMatching2RoomDataExternal *next;

	if (room == NULL)
		return;
	node = room;
	do {
		next = node->next;
		npMatching2FreeRoomDataExternal(node, 0);
		node = next;
	} while (next != NULL);
	npMatching2Free(room);
}

void npMatching2FreeRoomMemberDataExternal(SceNpMatching2RoomMemberDataExternal *member,
	int freeSelf)
{
	if (member == NULL)
		return;
	npMatching2FreeNpId(&member->npId, 0);
	if (freeSelf == 1)
		npMatching2Free(member);
}

/* the members are one array, linked through next */
void npMatching2FreeRoomMemberDataExternalList(SceNpMatching2RoomMemberDataExternal *member,
	int memberNum)
{
	int i;

	if (member == NULL)
		return;
	for (i = 0; i < memberNum; i++)
		npMatching2FreeRoomMemberDataExternal(&member[i], 0);
	npMatching2Free(member);
}

void npMatching2FreeLobbyBinAttrInternal(SceNpMatching2LobbyBinAttrInternal *attr, int freeSelf)
{
	if (attr == NULL)
		return;
	npMatching2FreeBinAttr(&attr->data, 0);
	if (freeSelf == 1)
		npMatching2Free(attr);
}

void npMatching2FreeLobbyBinAttrInternalList(SceNpMatching2LobbyBinAttrInternal *attr,
	int attrNum)
{
	int i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++)
		npMatching2FreeLobbyBinAttrInternal(&attr[i], 0);
	npMatching2Free(attr);
}

void npMatching2FreeLobbyDataExternal(SceNpMatching2LobbyDataExternal *lobby, int freeSelf)
{
	if (lobby == NULL)
		return;
	if (lobby->lobbySearchableIntAttrExternal != NULL)
		npMatching2FreeIntAttrList(lobby->lobbySearchableIntAttrExternal,
			lobby->lobbySearchableIntAttrExternalNum);
	if (lobby->lobbySearchableBinAttrExternal != NULL)
		npMatching2FreeBinAttrList(lobby->lobbySearchableBinAttrExternal,
			lobby->lobbySearchableBinAttrExternalNum);
	if (lobby->lobbyBinAttrExternal != NULL)
		npMatching2FreeBinAttrList(lobby->lobbyBinAttrExternal, lobby->lobbyBinAttrExternalNum);
	if (freeSelf == 1)
		npMatching2Free(lobby);
}

/* the lobbies are one array, linked through next */
void npMatching2FreeLobbyDataExternalList(SceNpMatching2LobbyDataExternal *lobby)
{
	SceNpMatching2LobbyDataExternal *node;
	SceNpMatching2LobbyDataExternal *next;

	if (lobby == NULL)
		return;
	node = lobby;
	do {
		next = node->next;
		npMatching2FreeLobbyDataExternal(node, 0);
		node = next;
	} while (next != NULL);
	npMatching2Free(lobby);
}

void npMatching2FreeLobbyMemberBinAttrInternal(SceNpMatching2LobbyMemberBinAttrInternal *attr,
	int freeSelf)
{
	if (attr == NULL)
		return;
	npMatching2FreeBinAttr(&attr->data, 0);
	if (freeSelf == 1)
		npMatching2Free(attr);
}

void npMatching2FreeLobbyMemberBinAttrInternalList(
	SceNpMatching2LobbyMemberBinAttrInternal *attr, int attrNum)
{
	int i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++)
		npMatching2FreeLobbyMemberBinAttrInternal(&attr[i], 0);
	npMatching2Free(attr);
}

void npMatching2FreeLobbyDataInternal(SceNpMatching2LobbyDataInternal *lobby, int freeSelf)
{
	if (lobby == NULL)
		return;
	if (lobby->memberIdList.memberId != NULL)
		npMatching2Free(lobby->memberIdList.memberId);
	if (lobby->lobbyBinAttrInternal != NULL)
		npMatching2FreeLobbyBinAttrInternalList(lobby->lobbyBinAttrInternal,
			lobby->lobbyBinAttrInternalNum);
	if (freeSelf == 1)
		npMatching2Free(lobby);
}

/* Sony frees one member attribute whatever their number */
void npMatching2FreeLobbyMemberDataInternal(SceNpMatching2LobbyMemberDataInternal *member,
	int freeSelf)
{
	if (member == NULL)
		return;
	npMatching2FreeNpId(&member->npId, 0);
	if (member->joinedSessionInfo != NULL)
		npMatching2FreeJoinedSessionInfoList(member->joinedSessionInfo,
			member->joinedSessionInfoNum);
	if (member->lobbyMemberBinAttrInternal != NULL)
		npMatching2FreeLobbyMemberBinAttrInternalList(member->lobbyMemberBinAttrInternal, 1);
	if (freeSelf == 1)
		npMatching2Free(member);
}

/* the group is the room's own unless freeGroup is 1; Sony frees one member attribute */
void npMatching2FreeRoomMemberDataInternal(SceNpMatching2RoomMemberDataInternal *member,
	int freeGroup, int freeSelf)
{
	if (member == NULL)
		return;
	npMatching2FreeNpId(&member->npId, 0);
	if (member->roomGroup != NULL && freeGroup == 1)
		npMatching2Free(member->roomGroup);
	if (member->roomMemberBinAttrInternal != NULL)
		npMatching2FreeRoomMemberBinAttrInternalList(member->roomMemberBinAttrInternal, 1);
	if (freeSelf == 1)
		npMatching2Free(member);
}

/* each member in a block of its own */
void npMatching2FreeRoomMemberDataInternalList(SceNpMatching2RoomMemberDataInternal *member,
	int freeGroup)
{
	SceNpMatching2RoomMemberDataInternal *next;

	if (member == NULL)
		return;
	do {
		next = member->next;
		npMatching2FreeRoomMemberDataInternal(member, freeGroup, 1);
		member = next;
	} while (next != NULL);
}

void npMatching2FreeRoomDataInternal(SceNpMatching2RoomDataInternal *room, int freeSelf)
{
	if (room == NULL)
		return;
	if (room->memberList.members != NULL)
		npMatching2FreeRoomMemberDataInternalList(room->memberList.members, 0);
	if (room->roomGroup != NULL)
		npMatching2FreeRoomGroupList(room->roomGroup, room->roomGroupNum);
	if (room->roomBinAttrInternal != NULL)
		npMatching2FreeRoomBinAttrInternalList(room->roomBinAttrInternal,
			room->roomBinAttrInternalNum);
	if (freeSelf == 1)
		npMatching2Free(room);
}

void npMatching2FreeWorldInfoListResponse(SceNpMatching2GetWorldInfoListResponse *response,
	int freeSelf)
{
	if (response == NULL)
		return;
	if (response->world != NULL)
		npMatching2Free(response->world);
	if (freeSelf == 1)
		npMatching2Free(response);
}

void npMatching2FreeUserInfoListResponse(SceNpMatching2GetUserInfoListResponse *response,
	int freeSelf)
{
	if (response == NULL)
		return;
	if (response->userInfo != NULL)
		npMatching2FreeUserInfoList(response->userInfo);
	if (freeSelf == 1)
		npMatching2Free(response);
}

void npMatching2FreeSearchRoomResponse(SceNpMatching2SearchRoomResponse *response, int freeSelf)
{
	if (response == NULL)
		return;
	if (response->roomDataExternal != NULL)
		npMatching2FreeRoomDataExternalList(response->roomDataExternal);
	if (freeSelf == 1)
		npMatching2Free(response);
}

void npMatching2FreeRoomDataInternalResponse(SceNpMatching2GetRoomDataInternalResponse *response,
	int freeSelf)
{
	if (response == NULL)
		return;
	npMatching2FreeRoomDataInternal(response->roomDataInternal, 1);
	if (freeSelf == 1)
		npMatching2Free(response);
}

void npMatching2FreeRoomMemberDataInternalResponse(
	SceNpMatching2GetRoomMemberDataInternalResponse *response, int freeGroup, int freeSelf)
{
	if (response == NULL)
		return;
	npMatching2FreeRoomMemberDataInternal(response->roomMemberDataInternal, freeGroup, 1);
	if (freeSelf == 1)
		npMatching2Free(response);
}

void npMatching2FreeRoomDataExternalListResponse(
	SceNpMatching2GetRoomDataExternalListResponse *response, int freeSelf)
{
	if (response == NULL)
		return;
	if (response->roomDataExternal != NULL)
		npMatching2FreeRoomDataExternalList(response->roomDataExternal);
	if (freeSelf == 1)
		npMatching2Free(response);
}

void npMatching2FreeRoomMemberDataExternalListResponse(
	SceNpMatching2GetRoomMemberDataExternalListResponse *response, int freeSelf)
{
	if (response == NULL)
		return;
	if (response->roomMemberDataExternal != NULL)
		npMatching2FreeRoomMemberDataExternalList(response->roomMemberDataExternal,
			response->roomMemberDataExternalNum);
	if (freeSelf == 1)
		npMatching2Free(response);
}

void npMatching2FreeLobbyInfoListResponse(SceNpMatching2GetLobbyInfoListResponse *response,
	int freeSelf)
{
	if (response == NULL)
		return;
	if (response->lobbyDataExternal != NULL)
		npMatching2FreeLobbyDataExternalList(response->lobbyDataExternal);
	if (freeSelf == 1)
		npMatching2Free(response);
}

/* only a multicast destination holds an array */
void npMatching2FreeRoomMessageDestination(SceNpMatching2RoomMessageDestination *dst,
	SceNpMatching2CastType castType, int freeSelf)
{
	if (dst == NULL)
		return;
	if (castType == SCE_NP_MATCHING2_CASTTYPE_MULTICAST &&
	    dst->multicastTarget.memberId != NULL)
		npMatching2Free((void *)dst->multicastTarget.memberId);
	if (freeSelf == 1)
		npMatching2Free(dst);
}

void npMatching2FreeLobbyMessageDestination(SceNpMatching2LobbyMessageDestination *dst,
	SceNpMatching2CastType castType, int freeSelf)
{
	if (dst == NULL)
		return;
	if (castType == SCE_NP_MATCHING2_CASTTYPE_MULTICAST &&
	    dst->multicastTarget.memberId != NULL)
		npMatching2Free((void *)dst->multicastTarget.memberId);
	if (freeSelf == 1)
		npMatching2Free(dst);
}

/*
 * A copy of src into dst, when dst is not NULL; the bytes it takes, its data padded to 4 bytes
 * in *padding.
 */
int npMatching2CopyBinAttr(SceNpMatching2BinAttr *dst, const SceNpMatching2BinAttr *src,
	SceSize *padding)
{
	SceSize size = 0;
	SceSize pad = 0;

	if (dst != NULL) {
		dst->id = src->id;
		dst->size = src->size;
	}
	if (src->ptr != NULL && src->size != 0) {
		if (dst != NULL) {
			void *data = npMatching2Malloc(src->size);

			dst->ptr = data;
			if (data == NULL)
				return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			sceClibMemset(data, 0, src->size);
			sceClibMemcpy_safe((void *)dst->ptr, src->ptr, src->size);
		}
		size = src->size;
		if (padding != NULL) {
			if ((size & 3) != 0)
				pad = 4 - (size & 3);
			*padding += pad;
		}
	}
	return size + sizeof(SceNpMatching2BinAttr);
}

int npMatching2CopyBinAttrList(SceNpMatching2BinAttr **dst, SceUInt32 *dstNum,
	const SceNpMatching2BinAttr *src, int srcNum, SceSize *padding)
{
	SceNpMatching2BinAttr *attr = NULL;
	int total = 0;
	int ret;
	int i;

	if (src == NULL || srcNum == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (dst != NULL) {
		attr = (SceNpMatching2BinAttr *)npMatching2Malloc(srcNum * sizeof(*attr));
		if (attr == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		sceClibMemset(attr, 0, srcNum * sizeof(*attr));
	}
	for (i = 0; i < srcNum; i++) {
		ret = npMatching2CopyBinAttr(dst != NULL ? &attr[i] : NULL, &src[i], padding);
		if (ret < 0) {
			if (attr != NULL)
				npMatching2FreeBinAttrList(attr, srcNum);
			return ret;
		}
		total += ret;
	}
	if (dst != NULL)
		*dst = attr;
	if (dstNum != NULL)
		*dstNum = srcNum;
	return total;
}

KeepAliveHandler::KeepAliveHandler(AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SERVER_EVENT_KEEP_ALIVE), m_worldNumber(NULL), m_worldNum(0), m_keepAliveData(NULL),
	m_message(message), m_context(context)
{
}

KeepAliveHandler::~KeepAliveHandler()
{
	if (m_worldNumber != NULL)
		npMatching2Free(m_worldNumber);
}

int KeepAliveHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeKeepAliveRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), m_worldNumber, m_worldNum);
}

/* the reply is the keep-alive data, kept for the server; the callback gets nothing */
int KeepAliveHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = npMatching2DecodeKeepAliveReply(data, size, m_keepAliveData);
	if (ret >= 0)
		complete(NULL);
	return ret;
}

void KeepAliveHandler::setKeepAliveData(NpMatching2ServerData *keepAliveData)
{
	m_keepAliveData = keepAliveData;
}

/* a copy; without memory the keep-alive goes without the worlds */
bool KeepAliveHandler::setWorldNumbers(const SceNpMatching2WorldNumber *worldNumber,
	SceUShort16 worldNum)
{
	SceSize size = worldNum * sizeof(*worldNumber);

	if (m_worldNumber != NULL)
		npMatching2Free(m_worldNumber);
	m_worldNumber = (SceNpMatching2WorldNumber *)npMatching2Malloc(size);
	if (m_worldNumber != NULL) {
		sceClibMemcpy_safe(m_worldNumber, worldNumber, size);
		m_worldNum = worldNum;
	}
	return true;
}

LoginHandler::LoginHandler(SceNpMatching2ServerId serverId, const char *environment,
	const SceNpCommunicationId *commId, const SceNpId *npId,
	const SceNpCommunicationPassphrase *passPhrase, const char *reserved, SceUInt32 *userId,
	NpMatching2ServerData *sessionKey, NpMatching2ServerData *sessionData,
	NpMatching2ServerData *keepAliveData, SceUShort16 *keepAliveInterval)
	: RequestHandler(SERVER_EVENT_LOGIN), m_serverId(serverId), m_environment(environment),
	m_commId(commId), m_npId(npId), m_passPhrase(passPhrase), m_reserved(reserved),
	m_userId(userId), m_sessionKey(sessionKey), m_sessionData(sessionData),
	m_keepAliveData(keepAliveData), m_keepAliveInterval(keepAliveInterval)
{
	sceClibMemset(m_ticket, 0, sizeof(m_ticket));
}

LoginHandler::~LoginHandler()
{
}

/* the request carries an NP ticket for the user */
int LoginHandler::encode(void *buf, SceSize size)
{
	SceSize ticketSize;
	int ret;

	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_commId == NULL || m_passPhrase == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	ticketSize = sizeof(m_ticket);
	ret = NpAdapter::create()->getTicket(m_npId->handle.data, m_ticket, &ticketSize);
	if (ret < 0)
		return ret;
	return npMatching2EncodeLoginRequest(buf, size, getRequestId(), m_environment, m_commId,
		m_serverId, m_npId, m_passPhrase, m_ticket, ticketSize, m_reserved);
}

int LoginHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = npMatching2DecodeLoginReply(data, size, m_userId, m_sessionData, m_sessionKey,
		m_keepAliveData, m_keepAliveInterval);
	if (ret >= 0)
		complete(NULL);
	return ret;
}

UpdateSessionHandler::UpdateSessionHandler(SceUInt32 userId, NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber)
	: RequestHandler(0), m_userId(userId), m_sessionKey(sessionKey), m_worldNumber(worldNumber),
	m_roomNumber(0), m_lobbyNumber(0)
{
}

UpdateSessionHandler::~UpdateSessionHandler()
{
}

int UpdateSessionHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_roomNumber != 0)
		return npMatching2EncodeUpdateRoomSessionRequest(buf, size, getRequestId(), m_userId,
			m_sessionKey, m_worldNumber, m_roomNumber);
	if (m_lobbyNumber != 0)
		return npMatching2EncodeUpdateLobbySessionRequest(buf, size, getRequestId(), m_userId,
			m_sessionKey, m_worldNumber, m_lobbyNumber);
	return NP_MATCHING2_ERROR_NULL_OUTPUT;
}

int UpdateSessionHandler::decode(const void *data, SceSize size)
{
	int ret;

	if (m_roomNumber != 0)
		ret = npMatching2DecodeUpdateRoomSessionReply();
	else if (m_lobbyNumber != 0)
		ret = npMatching2DecodeUpdateLobbySessionReply();
	else
		ret = NP_MATCHING2_ERROR_NOT_HANDLED;
	if (ret >= 0)
		complete(NULL);
	return ret;
}

ConnectHandler::ConnectHandler(SceNpMatching2ServerId serverId,
	const SceNpCommunicationId *commId, const SceNpCommunicationPassphrase *passPhrase)
	: RequestHandler(SERVER_EVENT_CONNECT), m_serverId(serverId), m_commId(commId),
	m_passPhrase(passPhrase)
{
}

ConnectHandler::~ConnectHandler()
{
}

int ConnectHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_commId == NULL || m_passPhrase == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	return npMatching2EncodeConnectRequest(buf, size, getRequestId(), m_passPhrase, m_commId,
		m_serverId);
}

int ConnectHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2Server server;
	SceNpMatching2ServerId serverId;
	SceNpMatching2ServerStatus status;
	int ret;

	sceClibMemset(&server, 0, sizeof(server));
	ret = npMatching2DecodeConnectReply(data, size, &serverId, &status);
	if (ret >= 0) {
		server.serverId = m_serverId;
		server.status = status;
		complete(&server);
	}
	return ret;
}
