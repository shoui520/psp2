/*
 * SceNpMatching2: the lobby and room events and messages handed to the title's callbacks.
 */

#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"
#include "signaling.h"

EventVisitor::~EventVisitor()
{
}

int EventVisitor::visitCtx(Ctx *ctx)
{
	post(ctx->getContextId());
	return 0;
}

EventData::~EventData()
{
}

void EventData::setServerId(SceNpMatching2ServerId serverId)
{
	m_id = NP_MATCHING2_MAKE_ROOM_ID(serverId, m_worldNumber, m_lobbyNumber, m_roomNumber);
}

EventData::EventData(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	SceNpMatching2RoomNumber roomNumber)
	: m_worldNumber(worldNumber), m_lobbyNumber(lobbyNumber), m_roomNumber(roomNumber), m_id(0)
{
}

RoomDataInternalUpdateEvent::RoomDataInternalUpdateEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
	: EventData(worldNumber, lobbyNumber, roomNumber)
{
	m_prevFlagAttr = 0;
	sceClibMemset(&m_info, 0, sizeof(m_info));
	sceClibMemset(&m_room, 0, sizeof(m_room));
	m_info.newRoomDataInternal = &m_room;
	sceClibMemset(m_newRoomGroup, 0, sizeof(m_newRoomGroup));
	m_info.newRoomGroup = m_newRoomGroup;
}

RoomDataInternalUpdateEvent::~RoomDataInternalUpdateEvent()
{
	npMatching2FreeRoomDataInternal(&m_room, 0);
	if (m_info.newRoomBinAttrInternal != NULL)
		npMatching2Free((void *)m_info.newRoomBinAttrInternal);
}

int RoomDataInternalUpdateEvent::init(const struct NpMatching2RoomDataInternalElement *room,
	List<RoomMemberElementPtr> *member, SceNpMatching2RoomMemberId myMemberId,
	const SceNpMatching2RoomBinAttrInternal *const *newBinAttr, SceUShort16 newBinAttrNum,
	SceNpMatching2FlagAttr prevFlagAttr,
	SceNpMatching2RoomPasswordSlotMask prevPasswordSlotMask, int withPrevPasswordSlotMask)
{
	SceNpMatching2RoomPasswordSlotMask changed;
	SceUInt32 value;
	SceUShort16 i;
	SceUShort16 j;
	SceUInt32 k;
	int ret;

	ret = _sce_np_matching2_alloc_room_data_internal(0, room, &m_room);
	if (ret < 0)
		goto error;
	ret = _sce_np_matching2_alloc_room_member_data_internal_list(member, myMemberId, m_room.roomGroup,
		m_room.roomGroupNum, &m_room.memberList);
	if (ret < 0)
		goto error;
	if (newBinAttrNum > 0) {
		m_info.newRoomBinAttrInternal = (const SceNpMatching2RoomBinAttrInternal **)
			npMatching2Malloc(sizeof(*m_info.newRoomBinAttrInternal) * newBinAttrNum);
		if (m_info.newRoomBinAttrInternal == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto error;
		}
		m_info.newRoomBinAttrInternalNum = newBinAttrNum;
		for (i = 0; i < newBinAttrNum; i++) {
			for (j = 0; j < m_room.roomBinAttrInternalNum; j++) {
				if (newBinAttr[i]->data.id == m_room.roomBinAttrInternal[j].data.id) {
					m_info.newRoomBinAttrInternal[i] = &m_room.roomBinAttrInternal[j];
					break;
				}
			}
		}
	}
	if (prevFlagAttr != room->flagAttr) {
		m_prevFlagAttr = prevFlagAttr;
		m_info.prevFlagAttr = &m_prevFlagAttr;
		m_info.newFlagAttr = &m_room.flagAttr;
	}
	if (withPrevPasswordSlotMask != 0) {
		if (m_room.roomGroup == NULL) {
			m_prevPasswordSlotMask = prevPasswordSlotMask;
			m_info.newRoomPasswordSlotMask = &m_room.passwordSlotMask;
			m_info.prevRoomPasswordSlotMask = &m_prevPasswordSlotMask;
		} else {
			changed = prevPasswordSlotMask ^ m_room.passwordSlotMask;
			value = 0;
			m_info.newRoomGroupNum = 0;
			for (k = 0; k < m_room.roomGroupNum; k++) {
				ret = npMatching2GetSlotBits((const SceUChar8 *)&changed, sizeof(changed), 1,
					m_room.roomGroup[k].groupId, &value);
				if (ret < 0)
					goto error;
				if (value != 0) {
					m_info.newRoomGroup[m_info.newRoomGroupNum] = &m_room.roomGroup[k];
					m_info.newRoomGroupNum++;
				}
			}
		}
	}
	return 0;

error:
	npMatching2FreeRoomDataInternal(&m_room, 0);
	sceClibMemset(&m_room, 0, sizeof(m_room));
	if (m_info.newRoomBinAttrInternal != NULL) {
		npMatching2Free((void *)m_info.newRoomBinAttrInternal);
		m_info.newRoomBinAttrInternal = NULL;
	}
	return ret;
}

const void *RoomDataInternalUpdateEvent::get(void)
{
	m_room.roomId = m_id;
	m_room.serverId = NP_MATCHING2_ID_SERVER(m_id);
	m_room.worldId = m_id >> 32;
	m_room.lobbyId = m_id & ~0xFFFFULL;
	return &m_info;
}

RoomMemberDataInternalUpdateEvent::RoomMemberDataInternalUpdateEvent(
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	SceNpMatching2RoomNumber roomNumber)
	: EventData(worldNumber, lobbyNumber, roomNumber)
{
	m_prevFlagAttr = 0;
	sceClibMemset(&m_info, 0, sizeof(m_info));
	sceClibMemset(&m_member, 0, sizeof(m_member));
	m_info.newRoomMemberDataInternal = &m_member;
}

RoomMemberDataInternalUpdateEvent::~RoomMemberDataInternalUpdateEvent()
{
	npMatching2FreeRoomMemberDataInternal(&m_member, 0, 0);
	if (m_info.newRoomMemberBinAttrInternal != NULL)
		npMatching2Free((void *)m_info.newRoomMemberBinAttrInternal);
}

int RoomMemberDataInternalUpdateEvent::init(
	const struct NpMatching2RoomMemberDataInternalElement *member,
	const SceNpMatching2RoomMemberBinAttrInternal *const *newBinAttr, SceUShort16 newBinAttrNum,
	SceNpMatching2FlagAttr prevFlagAttr, int teamIdUpdated,
	const struct NpMatching2RoomDataInternalElement *room)
{
	SceUShort16 i;
	SceUShort16 j;
	int ret;

	ret = _sce_np_matching2_alloc_room_member_data_internal(member, NULL, &m_member);
	if (ret < 0)
		goto error;
	ret = m_group.init(room->slot, room->group, room->groupLabel, room->groupLabelNum,
		&room->passwordSlotMask);
	if (ret < 0)
		goto error;
	m_member.roomGroup = m_group.find(member->memberId);
	if (newBinAttrNum > 0) {
		m_info.newRoomMemberBinAttrInternal = (const SceNpMatching2RoomMemberBinAttrInternal **)
			npMatching2Malloc(sizeof(*m_info.newRoomMemberBinAttrInternal) * newBinAttrNum);
		if (m_info.newRoomMemberBinAttrInternal == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			goto error;
		}
		m_info.newRoomMemberBinAttrInternalNum = newBinAttrNum;
		for (i = 0; i < newBinAttrNum; i++) {
			for (j = 0; j < m_member.roomMemberBinAttrInternalNum; j++) {
				if (newBinAttr[i]->data.id == m_member.roomMemberBinAttrInternal[j].data.id) {
					m_info.newRoomMemberBinAttrInternal[i] =
						&m_member.roomMemberBinAttrInternal[j];
					break;
				}
			}
		}
	}
	if (prevFlagAttr != 0) {
		m_prevFlagAttr = prevFlagAttr;
		m_info.prevFlagAttr = &m_prevFlagAttr;
		m_info.newFlagAttr = &m_member.flagAttr;
	}
	if (teamIdUpdated != 0)
		m_info.newTeamId = &m_member.teamId;
	return 0;

error:
	npMatching2FreeRoomMemberDataInternal(&m_member, 0, 0);
	sceClibMemset(&m_member, 0, sizeof(m_member));
	if (m_info.newRoomMemberBinAttrInternal != NULL) {
		npMatching2Free((void *)m_info.newRoomMemberBinAttrInternal);
		m_info.newRoomMemberBinAttrInternal = NULL;
	}
	return ret;
}

RoomUpdateEvent::RoomUpdateEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
	: EventData(worldNumber, lobbyNumber, roomNumber)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
}

RoomUpdateEvent::~RoomUpdateEvent()
{
}

int RoomUpdateEvent::init(SceNpMatching2EventCause eventCause, int errorCode,
	const SceNpMatching2PresenceOptionData *optData)
{
	m_info.eventCause = eventCause;
	m_info.errorCode = errorCode;
	if (optData != NULL)
		sceClibMemcpy_safe(&m_info.optData, optData, sizeof(m_info.optData));
	return 0;
}

RoomMemberUpdateEvent::RoomMemberUpdateEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
	: EventData(worldNumber, lobbyNumber, roomNumber)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
	sceClibMemset(&m_member, 0, sizeof(m_member));
	m_info.roomMemberDataInternal = &m_member;
}

RoomMemberUpdateEvent::~RoomMemberUpdateEvent()
{
	npMatching2FreeRoomMemberDataInternal(&m_member, 0, 0);
}

int RoomMemberUpdateEvent::init(SceNpMatching2EventCause eventCause,
	const struct NpMatching2RoomMemberDataInternalElement *member,
	const struct NpMatching2RoomDataInternalElement *room,
	const SceNpMatching2PresenceOptionData *optData)
{
	SceSize len;
	int ret;

	ret = _sce_np_matching2_alloc_room_member_data_internal(member, NULL, &m_member);
	if (ret < 0)
		return ret;
	ret = m_group.init(room->slot, room->group, room->groupLabel, room->groupLabelNum,
		&room->passwordSlotMask);
	if (ret < 0)
		return ret;
	m_member.roomGroup = m_group.find(member->memberId);
	m_info.eventCause = eventCause;
	len = SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_SIZE;
	if (optData->len < SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_SIZE)
		len = optData->len;
	sceClibMemcpy_safe(m_info.optData.data, optData, len);
	m_info.optData.len = optData->len;
	return 0;
}

RoomOwnerUpdateEvent::RoomOwnerUpdateEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
	: EventData(worldNumber, lobbyNumber, roomNumber)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
}

RoomOwnerUpdateEvent::~RoomOwnerUpdateEvent()
{
}

int RoomOwnerUpdateEvent::init(SceNpMatching2EventCause eventCause,
	SceNpMatching2RoomMemberId prevOwner, SceNpMatching2RoomMemberId newOwner, int withPassword,
	const SceNpMatching2SessionPassword *password, const SceNpMatching2PresenceOptionData *optData)
{
	m_info.prevOwner = prevOwner;
	m_info.newOwner = newOwner;
	m_info.eventCause = eventCause;
	if (withPassword != 0) {
		sceClibMemcpy_safe(&m_password, password, sizeof(m_password));
		m_info.roomPassword = &m_password;
	}
	if (optData->len != 0) {
		sceClibMemcpy_safe(&m_info.optData, optData, optData->len);
		m_info.optData.len = optData->len;
	}
	return 0;
}

SignalingOptParamUpdateEvent::SignalingOptParamUpdateEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
	: EventData(worldNumber, lobbyNumber, roomNumber)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
}

SignalingOptParamUpdateEvent::~SignalingOptParamUpdateEvent()
{
}

int SignalingOptParamUpdateEvent::init(const struct NpMatching2RoomOptData *optData)
{
	if (optData->size < sizeof(m_info.newSignalingOptParam))
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	sceClibMemcpy_safe(&m_info.newSignalingOptParam, optData->data,
		sizeof(m_info.newSignalingOptParam));
	return 0;
}

RoomMessageEvent::RoomMessageEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber, SceNpMatching2RoomNumber roomNumber)
	: EventData(worldNumber, lobbyNumber, roomNumber)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
	sceClibMemset(&m_dst, 0, sizeof(m_dst));
	m_info.dst = &m_dst;
}

RoomMessageEvent::~RoomMessageEvent()
{
	npMatching2FreeRoomMessageDestination(&m_dst, m_info.castType, 0);
}

int RoomMessageEvent::init(SceNpMatching2CastType castType,
	SceNpMatching2RoomMemberId unicastTarget, SceNpMatching2TeamId teamId,
	struct NpMatching2RoomMemberDataInternalElement *const *slotMember,
	const SceUChar8 *memberSlotMask, bool filtered, const void *msg, SceSize msgLen,
	const SceNpId *srcMember)
{
	int ret;

	switch (castType) {
	case SCE_NP_MATCHING2_CASTTYPE_BROADCAST:
		break;
	case SCE_NP_MATCHING2_CASTTYPE_UNICAST:
		m_dst.unicastTarget = unicastTarget;
		break;
	case SCE_NP_MATCHING2_CASTTYPE_MULTICAST:
		ret = npMatching2MakeRoomMemberIdList(slotMember, memberSlotMask,
			(SceNpMatching2RoomMemberId **)&m_dst.multicastTarget.memberId,
			&m_dst.multicastTarget.memberIdNum);
		if (ret < 0)
			return ret;
		break;
	case SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM:
		m_dst.multicastTargetTeamId = teamId;
		break;
	default:
		return NP_MATCHING2_ERROR_FAILED;
	}
	m_info.castType = castType;
	m_info.filtered = filtered;
	m_info.srcMember = srcMember;
	m_info.msg = msg;
	m_info.msgLen = msgLen;
	return 0;
}

LobbyUpdateEvent::LobbyUpdateEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber)
	: EventData(worldNumber, lobbyNumber, 0)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
}

LobbyUpdateEvent::~LobbyUpdateEvent()
{
}

int LobbyUpdateEvent::init(SceNpMatching2EventCause eventCause, int errorCode)
{
	m_info.errorCode = errorCode;
	m_info.eventCause = eventCause;
	return 0;
}

LobbyMemberUpdateEvent::LobbyMemberUpdateEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber)
	: EventData(worldNumber, lobbyNumber, 0)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
	sceClibMemset(&m_member, 0, sizeof(m_member));
	m_info.lobbyMemberDataInternal = &m_member;
}

LobbyMemberUpdateEvent::~LobbyMemberUpdateEvent()
{
	npMatching2FreeLobbyMemberDataInternal(&m_member, 0);
}

int LobbyMemberUpdateEvent::init(SceNpMatching2EventCause eventCause,
	const struct NpMatching2LobbyMemberDataInternalElement *member,
	const SceNpMatching2PresenceOptionData *optData)
{
	SceNpMatching2JoinedSessionInfo *session;
	const struct NpMatching2JoinedSessionElement *joined;
	SceSize len;

	m_member.flagAttr = member->flagAttr;
	m_member.joinDate = member->joinDate;
	m_member.memberId = member->memberId;
	m_member.npId = member->npId;
	if (member->joinedSession != NULL) {
		m_member.joinedSessionInfo = (SceNpMatching2JoinedSessionInfo *)npMatching2Malloc(
			sizeof(SceNpMatching2JoinedSessionInfo));
		if (m_member.joinedSessionInfo == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		m_member.joinedSessionInfo->joinDate = member->joinedSession->joinDate;
		joined = member->joinedSession;
		session = m_member.joinedSessionInfo;
		session->lobbyId = joined->lobbyNumber;
		session->roomId = joined->roomNumber;
		session->serverId = joined->serverId;
		session->sessionType = joined->sessionType;
		session->worldId = joined->worldNumber;
		m_member.joinedSessionInfoNum = 1;
	}
	m_info.eventCause = eventCause;
	len = SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_SIZE;
	if (optData->len < SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_SIZE)
		len = optData->len;
	sceClibMemcpy_safe(m_info.optData.data, optData, len);
	m_info.optData.len = optData->len;
	return 0;
}

LobbyMessageEvent::LobbyMessageEvent(SceNpMatching2WorldNumber worldNumber,
	SceNpMatching2LobbyNumber lobbyNumber)
	: EventData(worldNumber, lobbyNumber, 0)
{
	sceClibMemset(&m_info, 0, sizeof(m_info));
	sceClibMemset(&m_dst, 0, sizeof(m_dst));
	m_info.dst = &m_dst;
}

LobbyMessageEvent::~LobbyMessageEvent()
{
	npMatching2FreeLobbyMessageDestination(&m_dst, m_info.castType, 0);
}

int LobbyMessageEvent::init(SceNpMatching2CastType castType,
	SceNpMatching2LobbyMemberId unicastTarget, const void *multicastTarget, bool filtered,
	const void *msg, SceSize msgLen, const SceNpId *srcMember)
{
	switch (castType) {
	case SCE_NP_MATCHING2_CASTTYPE_BROADCAST:
		break;
	case SCE_NP_MATCHING2_CASTTYPE_UNICAST:
		m_dst.unicastTarget = unicastTarget;
		break;
	case SCE_NP_MATCHING2_CASTTYPE_MULTICAST:
		break;
	default:
		return NP_MATCHING2_ERROR_FAILED;
	}
	m_info.castType = castType;
	m_info.filtered = filtered;
	m_info.srcMember = srcMember;
	m_info.msg = msg;
	m_info.msgLen = msgLen;
	return 0;
}

LobbyEventVisitor::LobbyEventVisitor(SceNpMatching2Event event, EventData *data,
	SceNpMatching2LobbyEventCallback callback, void *arg)
	: m_event(event), m_data(data), m_arg(arg), m_callback(callback)
{
}

int LobbyEventVisitor::visitServer(Server *server)
{
	m_data->setServerId(server->getServerId());
	return 0;
}

int LobbyEventVisitor::post(SceNpMatching2ContextId ctxId)
{
	if (m_callback != NULL)
		m_callback(ctxId, m_data->m_id, m_event, m_data->get(), m_arg);
	return 0;
}

LobbyMessageVisitor::LobbyMessageVisitor(SceUChar8 source, SceNpMatching2LobbyMemberId srcMemberId,
	SceNpMatching2Event event, EventData *data, SceNpMatching2LobbyMessageCallback callback,
	void *arg)
	: m_source(source), m_srcMemberId(srcMemberId), m_event(event), m_data(data), m_arg(arg),
	  m_callback(callback)
{
}

int LobbyMessageVisitor::visitServer(Server *server)
{
	m_data->setServerId(server->getServerId());
	return 0;
}

int LobbyMessageVisitor::post(SceNpMatching2ContextId ctxId)
{
	if (m_callback != NULL)
		m_callback(ctxId, m_data->m_id, m_srcMemberId, m_event, m_data->get(), m_arg);
	return 0;
}

RoomEventVisitor::RoomEventVisitor(SceNpMatching2Event event, EventData *data,
	SceNpMatching2RoomEventCallback callback, void *arg)
	: m_event(event), m_data(data), m_arg(arg), m_callback(callback)
{
}

int RoomEventVisitor::visitServer(Server *server)
{
	m_data->setServerId(server->getServerId());
	return 0;
}

int RoomEventVisitor::post(SceNpMatching2ContextId ctxId)
{
	npMatching2SignalingNotifyRoomEvent(ctxId, m_data->m_id, m_event, m_data->get());
	if (m_callback != NULL)
		m_callback(ctxId, m_data->m_id, m_event, m_data->get(), m_arg);
	return 0;
}

RoomMessageVisitor::RoomMessageVisitor(SceUChar8 source, SceNpMatching2RoomMemberId srcMemberId,
	SceNpMatching2Event event, EventData *data, SceNpMatching2RoomMessageCallback callback,
	void *arg)
	: m_source(source), m_srcMemberId(srcMemberId), m_event(event), m_data(data), m_arg(arg),
	  m_callback(callback)
{
}

int RoomMessageVisitor::visitServer(Server *server)
{
	m_data->setServerId(server->getServerId());
	return 0;
}

int RoomMessageVisitor::post(SceNpMatching2ContextId ctxId)
{
	npMatching2SignalingNotifyRoomMessage(m_source, ctxId, m_data->m_id, m_srcMemberId, m_event,
		m_data->get());
	if ((m_source == NP_MATCHING2_REQUEST_SOURCE_TITLE ||
	     m_source == NP_MATCHING2_REQUEST_SOURCE_SHARED) && m_callback != NULL)
		m_callback(ctxId, m_data->m_id, m_srcMemberId, m_event, m_data->get(), m_arg);
	return 0;
}
