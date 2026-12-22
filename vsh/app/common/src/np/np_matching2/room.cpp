/*
 * SceNpMatching2: a room the title joined.
 */

#include "np_matching2_internal.h"

/* the title's room callbacks, one for all contexts */
SceNpMatching2RoomEventCallback Room::s_eventCallback = NULL;
void *Room::s_eventCallbackArg = NULL;
SceNpMatching2RoomMessageCallback Room::s_messageCallback = NULL;
void *Room::s_messageCallbackArg = NULL;

Room::Room(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	SceNpMatching2RoomNumber roomNumber)
	: Session(SESSION_KIND_ROOM, worldNumber, lobbyNumber, roomNumber), m_password(NULL)
{
	sceClibMemset(m_slotMember, 0, sizeof(m_slotMember));
	sceClibMemset(&m_room, 0, sizeof(m_room));
}

Room::~Room()
{
	if (m_password != NULL)
		npMatching2Free(m_password);
	npMatching2FreeRoomDataInternal(&m_room);
}

int Room::visit(CtxVisitor *visitor)
{
	return visitor->visitRoom(this);
}

int Room::accept(CtxVisitor *visitor)
{
	return visitor->visitRoom(this);
}

int Room::handleDataInternalUpdated(const void *data, SceSize size)
{
	SessionKeyData *key = new SessionKeyData;
	int ret;

	if (key == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(key);
	SceNpMatching2FlagAttr flagFilter = 0;
	SceNpMatching2FlagAttr flagAttr = 0;
	SceUShort16 updatedNum = 0;
	SceNpMatching2RoomBinAttrInternal *updated[SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM];
	int withOptData;
	int withPasswordSlotMask;
	SceNpMatching2FlagAttr prevFlagAttr = 0;
	SceNpMatching2RoomPasswordSlotMask prevPasswordSlotMask;

	sceClibMemset(updated, 0, sizeof(updated));
	withOptData = 0;
	withPasswordSlotMask = 0;
	prevPasswordSlotMask = m_room.passwordSlotMask;
	ret = _sceNpMatching2ParsePushRoomDataPresence(data, size, key->getTargetSessionKey(),
		&flagFilter, &flagAttr, SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM, m_room.binAttr,
		&m_room.binAttrNum, updated, &updatedNum, &m_room.optData, &withOptData,
		&m_room.passwordSlotMask, &withPasswordSlotMask);
	if (ret < 0)
		return ret;
	if (key->getTargetSessionKey()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_ROOM_UPDATED, serverData);

		acceptParent(&visitor);
	}
	if (withOptData != 0) {
		ret = postSignalingOptParamUpdated(&m_room.optData);
		if (ret < 0)
			return ret;
	}
	if (flagFilter != 0) {
		prevFlagAttr = m_room.flagAttr;
		m_room.flagAttr = (flagAttr & flagFilter) | (prevFlagAttr & ~flagFilter);
	}
	if (updatedNum > 0 || withPasswordSlotMask != 0 || flagFilter != 0) {
		RoomDataInternalUpdateEvent event(getWorldNumber(), getLobbyNumber(), getRoomNumber());

		ret = event.init(&m_room, &m_member, getReplyType(), updated, updatedNum, prevFlagAttr,
			prevPasswordSlotMask, withPasswordSlotMask);
		if (ret < 0)
			return ret;

		RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_ROOM_DATA_INTERNAL, &event,
			s_eventCallback, s_eventCallbackArg);

		acceptParent(&visitor);
	}
	return 0;
}

int Room::handleMemberDataInternalUpdated(const void *data, SceSize size)
{
	SceNpMatching2FlagAttr flagFilter = 0;
	SceNpMatching2FlagAttr flagAttr = 0;
	SceNpMatching2RoomMemberId memberId = 0;
	SceNpMatching2RoomMemberBinAttrInternal binAttr[SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_NUM];
	SceUShort16 binAttrNum;
	const SceNpMatching2RoomMemberBinAttrInternal *updated[SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_NUM];
	struct NpMatching2MappedAddrElement mappedAddr;
	List<RoomMemberElementPtr>::Node *node;
	SceNpMatching2TeamId teamId;
	SceNpMatching2NatType natType;
	SceNpMatching2FlagAttr prevFlagAttr;
	SceUShort16 i;
	int ret;

	sceClibMemset(binAttr, 0, sizeof(binAttr));
	binAttrNum = 0;
	sceClibMemset(updated, 0, sizeof(updated));
	sceClibMemset(&mappedAddr, 0, sizeof(mappedAddr));
	node = m_member.m_head;
	teamId = 0;
	natType = 0;
	ret = _sceNpMatching2ParsePushRoomMemberDataPresence(data, size, &memberId, &flagFilter,
		&flagAttr, &teamId, &natType, binAttr, &binAttrNum, &mappedAddr);
	if (ret < 0)
		goto error;
	for (; node != NULL; node = node->m_next) {
		if (node->m_value.m_object->memberId == memberId)
			break;
	}
	if (node == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_ROOM_MEMBER_NOT_FOUND;
		goto error;
	}
	for (i = 0; i < binAttrNum; i++) {
		if (binAttr[i].data.id == node->m_value.m_object->binAttr.data.id ||
			node->m_value.m_object->binAttr.data.id == 0) {
			if (node->m_value.m_object->binAttr.data.ptr != NULL)
				npMatching2Free((void *)node->m_value.m_object->binAttr.data.ptr);
			sceClibMemcpy_safe(&node->m_value.m_object->binAttr, &binAttr[i],
				sizeof(binAttr[i]));
			sceClibMemset(&binAttr[i], 0, sizeof(binAttr[i]));
			updated[i] = &node->m_value.m_object->binAttr;
		}
	}
	prevFlagAttr = 0;
	if (flagFilter != 0) {
		prevFlagAttr = node->m_value.m_object->flagAttr;
		node->m_value.m_object->flagAttr = (flagAttr & flagFilter) | (prevFlagAttr & ~flagFilter);
	}
	if (teamId != 0)
		node->m_value.m_object->teamId = teamId;
	if (binAttrNum > 0 || flagFilter != 0 || teamId != 0) {
		RoomMemberDataInternalUpdateEvent event(getWorldNumber(), getLobbyNumber(),
			getRoomNumber());

		ret = event.init(node->m_value.m_object, updated, binAttrNum, prevFlagAttr, teamId != 0,
			&m_room);
		if (ret < 0)
			goto error;

		RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_ROOM_MEMBER_DATA_INTERNAL,
			&event, s_eventCallback, s_eventCallbackArg);

		acceptParent(&visitor);
	}
	return 0;

error:
	npMatching2FreeRoomMemberBinAttrInternalArray(binAttr, binAttrNum);
	return ret;
}

int Room::handleMemberJoined(const void *data, SceSize size)
{
	struct NpMatching2RoomMemberDataInternalElement *element =
		(struct NpMatching2RoomMemberDataInternalElement *)npMatching2Malloc(sizeof(*element));
	SceUInt32 i;
	int ret;

	if (element == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	RoomMemberElementPtr member(element);
	SessionKeyData *key = new SessionKeyData;

	if (key == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(key);
	int withGroupConfig = 0;
	SceNpMatching2PresenceOptionData optData;
	struct NpMatching2GroupConfigElement groupConfig;

	sceClibMemset(&optData, 0, sizeof(optData));
	ret = _sceNpMatching2ParsePushRoomMemberJoinPresence(data, size, element,
		key->getTargetSessionKey(), &groupConfig, &withGroupConfig, &optData);
	if (ret < 0)
		return ret;
	/* the group the member joined has its label now */
	if (withGroupConfig != 0) {
		for (i = 0; i < m_room.groupLabelNum; i++) {
			if (m_room.groupLabel[i].groupId == groupConfig.slotNum) {
				sceClibMemcpy_safe(&m_room.groupLabel[i], &groupConfig,
					sizeof(m_room.groupLabel[i]));
				break;
			}
		}
	}
	if (key->getTargetSessionKey()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_ROOM_JOINED, serverData);

		acceptParent(&visitor);
	}
	return joinMember(member, &optData);
}

int Room::handleMemberLeft(const void *data, SceSize size)
{
	SceUInt32 i;
	int ret;
	SessionKeyData *key = new SessionKeyData;

	if (key == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(key);
	SceNpMatching2RoomMemberId memberId = 0;
	SceNpMatching2EventCause cause = 0;
	int withGroupConfig = 0;
	SceNpMatching2PresenceOptionData optData;
	struct NpMatching2GroupConfigElement groupConfig;
	SceNpId npId;

	sceClibMemset(&optData, 0, sizeof(optData));
	ret = _sceNpMatching2ParsePushRoomMemberLeavePresence(data, size, &memberId, &npId, &cause,
		key->getTargetSessionKey(), &optData, &groupConfig, &withGroupConfig);
	if (ret < 0)
		return ret;
	if (withGroupConfig != 0) {
		for (i = 0; i < m_room.groupLabelNum; i++) {
			if (m_room.groupLabel[i].groupId == groupConfig.slotNum) {
				sceClibMemcpy_safe(&m_room.groupLabel[i], &groupConfig,
					sizeof(m_room.groupLabel[i]));
				break;
			}
		}
	}
	if (key->getTargetSessionKey()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_ROOM_LEFT, serverData);

		acceptParent(&visitor);
	}
	/* the title itself was made to leave */
	if (memberId == getReplyType())
		return kickedOut(cause, &optData);
	return removeMember(memberId, cause, &optData);
}

int Room::handleOwnerChanged(const void *data, SceSize size)
{
	int ret;
	SessionKeyData *key = new SessionKeyData;

	if (key == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(key);
	SceNpMatching2RoomMemberId memberId = 0;
	int withPassword = 0;
	SceNpMatching2EventCause cause;
	SceNpMatching2SessionPassword password;
	SceNpMatching2PresenceOptionData optData;
	SceNpId npId;

	sceClibMemset(&optData, 0, sizeof(optData));
	ret = _sceNpMatching2ParsePushRoomChangeOwnerPresence(data, size, &memberId, &npId, &cause,
		key->getTargetSessionKey(), &password, &withPassword, &optData);
	if (ret < 0)
		goto error;
	if (withPassword != 0) {
		SceNpMatching2SessionPassword *roomPassword = m_password;

		if (roomPassword == NULL) {
			roomPassword = (SceNpMatching2SessionPassword *)npMatching2Malloc(
				sizeof(*roomPassword));
			m_password = roomPassword;
			if (roomPassword == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				goto error;
			}
		}
		sceClibMemcpy_safe(roomPassword, &password, sizeof(*roomPassword));
	}
	if (key->getTargetSessionKey()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_ROOM_LEFT, serverData);

		acceptParent(&visitor);
	}
	return changeOwner(memberId, cause, &password, withPassword, &optData);

error:
	return ret;
}

int Room::handleMessage(const void *data, SceSize size, SceUShort16 type, SceUChar8 option)
{
	SceUChar8 filtered = 0;
	struct NpMatching2OptionElement element;
	int withDestination;
	SceNpMatching2RoomMemberId memberId;
	void *msg;
	SceSize msgLen;
	SceUChar8 destination[64];
	int ret;

	sceClibMemset(&element, 0, sizeof(element));
	sceClibMemset(&element, 0, sizeof(element));
	withDestination = 0;
	memberId = 0;
	msg = NULL;
	msgLen = 0;
	switch (type) {
	case NP_MATCHING2_COMMAND_ROOM_CHAT_MESSAGE:
		ret = _sceNpMatching2ParsePushRoomChatMessage(data, size, &memberId, destination,
			&withDestination, &msg, &msgLen, &element, &filtered);
		if (ret >= 0)
			ret = postMessage(memberId, element.withNpId != 0 ? &element.npId : NULL,
				SCE_NP_MATCHING2_ROOM_MSG_EVENT_CHAT_MESSAGE, element.data, destination,
				filtered == 2, msg, msgLen, option);
		break;
	case NP_MATCHING2_COMMAND_ROOM_MESSAGE:
		ret = _sceNpMatching2ParsePushRoomMessage(data, size, &memberId, destination,
			&withDestination, &msg, &msgLen, &element);
		if (ret >= 0)
			ret = postMessage(memberId, element.withNpId != 0 ? &element.npId : NULL,
				SCE_NP_MATCHING2_ROOM_MSG_EVENT_MESSAGE, element.data, destination, false,
				msg, msgLen, option);
		break;
	default:
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	}
	if (msg != NULL)
		npMatching2Free(msg);
	return ret;
}

int Room::handleDestroyed(const void *data, SceSize size)
{
	int ret;
	SessionKeyData *key = new SessionKeyData;

	if (key == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(key);
	SceNpMatching2EventCause cause = 0;
	SceNpMatching2PresenceOptionData optData;

	sceClibMemset(&optData, 0, sizeof(optData));
	ret = _sceNpMatching2ParsePushRoomDeletePresence(data, size, &cause, key->getTargetSessionKey(),
		&optData);
	if (ret < 0)
		return ret;
	if (key->getTargetSessionKey()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_ROOM_CLOSED, serverData);

		acceptParent(&visitor);
	}
	leave(SCE_NP_MATCHING2_ERROR_SESSION_DESTROYED);
	return postDestroyed(cause, SCE_NP_MATCHING2_ERROR_SESSION_DESTROYED, &optData);
}

int Room::joinMember(RoomMemberElementPtr &member, const SceNpMatching2PresenceOptionData *optData)
{
	struct NpMatching2RoomMemberDataInternalElement *element = member.m_object;
	int ret = insertMember(member);

	if (ret >= 0 && s_eventCallback != NULL) {
		RoomMemberUpdateEvent event(getWorldNumber(), getLobbyNumber(), getRoomNumber());

		ret = event.init(0, element, &m_room, optData);
		if (ret >= 0) {
			RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_MEMBER_JOINED, &event,
				s_eventCallback, s_eventCallbackArg);

			acceptParent(&visitor);
		}
	}
	return ret;
}

int Room::removeMember(SceNpMatching2RoomMemberId memberId, SceNpMatching2EventCause cause,
	const SceNpMatching2PresenceOptionData *optData)
{
	List<RoomMemberElementPtr>::Node *node = m_member.m_head;
	int ret;

	if (node == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	ret = 0;
	for (; node != NULL; node = node->m_next) {
		if (node->m_value.m_object->memberId == memberId)
			break;
	}
	if (node == NULL)
		return SCE_NP_MATCHING2_ERROR_ROOM_MEMBER_NOT_FOUND;

	RoomMemberElementPtr member(node->m_value);

	clearSlotMember((memberId >> 4) - 1);
	m_member.erase(node);
	if (s_eventCallback != NULL) {
		RoomMemberUpdateEvent event(getWorldNumber(), getLobbyNumber(), getRoomNumber());

		ret = event.init(cause, member.m_object, &m_room, optData);
		if (ret >= 0) {
			RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_MEMBER_LEFT, &event,
				s_eventCallback, s_eventCallbackArg);

			acceptParent(&visitor);
		}
	}
	return ret;
}

int Room::changeOwner(SceNpMatching2RoomMemberId newOwner, SceNpMatching2EventCause cause,
	const SceNpMatching2SessionPassword *password, int withPassword,
	const SceNpMatching2PresenceOptionData *optData)
{
	List<RoomMemberElementPtr>::Node *node = m_member.m_head;
	List<RoomMemberElementPtr>::Node *owner = NULL;
	List<RoomMemberElementPtr>::Node *prevOwner = NULL;
	int ret = 0;

	m_requestType = newOwner;
	for (; node != NULL; node = node->m_next) {
		if (node->m_value.m_object->memberId == newOwner)
			owner = node;
		else if (node->m_value.m_object->flagAttr & SCE_NP_MATCHING2_ROOMMEMBER_FLAG_ATTR_OWNER)
			prevOwner = node;
		if (owner != NULL && prevOwner != NULL)
			break;
	}
	if (owner == NULL)
		return NP_MATCHING2_ERROR_FAILED;
	prevOwner->m_value.m_object->flagAttr &= ~SCE_NP_MATCHING2_ROOMMEMBER_FLAG_ATTR_OWNER;
	owner->m_value.m_object->flagAttr |= SCE_NP_MATCHING2_ROOMMEMBER_FLAG_ATTR_OWNER;
	if (s_eventCallback != NULL) {
		RoomOwnerUpdateEvent event(getWorldNumber(), getLobbyNumber(), getRoomNumber());

		ret = event.init(cause, prevOwner->m_value.m_object->memberId, newOwner, withPassword,
			password, optData);
		if (ret < 0)
			return ret;

		RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_ROOM_OWNER_CHANGED, &event,
			s_eventCallback, s_eventCallbackArg);

		acceptParent(&visitor);
	}
	return ret;
}

int Room::getMemberIdNum(void)
{
	return m_member.m_count;
}

void Room::getMemberIdList(SceNpMatching2RoomMemberId *memberId, SceUInt32 memberIdNum,
	int sortMethod)
{
	List<RoomMemberElementPtr>::Node *node;
	SceUInt32 num;
	SceUInt32 i;

	if (memberId == NULL)
		return;
	if (sortMethod == SCE_NP_MATCHING2_SORT_METHOD_JOIN_DATE) {
		num = 0;
		for (node = m_member.m_head; node != NULL; node = node->m_next) {
			num++;
			*memberId++ = node->m_value.m_object->memberId;
			if (num >= memberIdNum)
				break;
		}
	} else if (sortMethod == SCE_NP_MATCHING2_SORT_METHOD_SLOT_NUMBER) {
		num = 0;
		for (i = 0; i < NP_MATCHING2_ROOM_SLOT_MAX; i++) {
			if (m_slotMember[i] != NULL) {
				num++;
				*memberId++ = m_slotMember[i]->memberId;
				if (num >= memberIdNum)
					break;
			}
		}
	}
}

int Room::postMessage(SceNpMatching2RoomMemberId srcMemberId, const SceNpId *srcMember,
	SceNpMatching2Event event, SceNpMatching2CastType castType, const SceUChar8 *memberSlotMask,
	bool filtered, const void *msg, SceSize msgLen, SceUChar8 source)
{
	SceNpMatching2TeamId teamId;
	int ret;

	if (s_messageCallback != NULL || source != 0) {
		RoomMessageEvent message(getWorldNumber(), getLobbyNumber(), getRoomNumber());

		teamId = 0;
		/* a team message goes to the team of the title's own member */
		if (castType == SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM &&
			m_slotMember[((SceUShort16)getReplyType() >> 4) - 1] != NULL)
			teamId = m_slotMember[((SceUShort16)getReplyType() >> 4) - 1]->teamId;
		ret = message.init(castType, getReplyType(), teamId, m_slotMember, memberSlotMask,
			filtered, msg, msgLen, srcMember);
		if (ret < 0)
			return ret;

		RoomMessageVisitor visitor(source, srcMemberId, event, &message, s_messageCallback,
			s_messageCallbackArg);

		acceptParent(&visitor);
	}
	return 0;
}

int Room::postSignalingOptParamUpdated(const struct NpMatching2RoomOptData *optData)
{
	int ret;
	SignalingOptParamUpdateEvent event(getWorldNumber(), getLobbyNumber(), getRoomNumber());

	ret = event.init(optData);
	if (ret < 0)
		return ret;

	RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_UPDATED_SIGNALING_OPT_PARAM, &event,
		s_eventCallback, s_eventCallbackArg);

	acceptParent(&visitor);
	return 0;
}

int Room::setBinAttr(SceNpMatching2AttributeId id, const void *ptr, SceSize size,
	SceNpMatching2RoomMemberId memberId, const SceRtcTick *updateDate)
{
	SceNpMatching2RoomBinAttrInternal *attr = NULL;
	SceUInt32 i;

	for (i = 0; i < SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM; i++) {
		if (m_room.binAttr[i].data.id == id) {
			attr = &m_room.binAttr[i];
			break;
		}
	}
	/* a new attribute takes a free entry */
	if (attr == NULL) {
		for (i = 0; i < SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM; i++) {
			if (m_room.binAttr[i].data.id == 0) {
				attr = &m_room.binAttr[i];
				break;
			}
		}
		if (attr == NULL)
			return NP_MATCHING2_ERROR_NOT_HANDLED;
	}
	if (attr->data.ptr != NULL)
		npMatching2Free((void *)attr->data.ptr);
	attr->data.id = id;
	attr->data.ptr = ptr;
	attr->data.size = size;
	attr->updateDate = *updateDate;
	attr->updateMemberId = memberId;
	return 0;
}

int Room::handleCreateJoinReply(const void *data, SceSize size, const NpMatching2ServerData *key,
	ServerDataSet *serverData)
{
	struct NpMatching2RoomMemberDataInternalElement *element =
		(struct NpMatching2RoomMemberDataInternalElement *)npMatching2Malloc(sizeof(*element));
	NpMatching2ServerData sessionKey;
	NpMatching2ServerData targetData;
	int ret;

	if (element == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	RoomMemberElementPtr member(element);

	sceClibMemset(&sessionKey, 0, sizeof(sessionKey));
	ret = _sceNpMatching2ParseCreateAndJoinRoom(data, size, &sessionKey,
		serverData != NULL ? serverData->getTargetSessionKey() : NULL, &targetData, &m_room,
		element);
	if (ret >= 0) {
		ret = setSessionKey(key, &sessionKey);
		if (ret >= 0) {
			m_replyType = member.m_object->memberId;
			m_requestType = member.m_object->memberId;
			ret = insertMember(member);
			if (ret >= 0)
				m_notifyType = m_room.notifyType;
		}
	}
	return ret;
}

int Room::handleEnterReply(const void *data, SceSize size, const NpMatching2ServerData *key,
	SceNpMatching2ServerId serverId, void **roomData, void **lobbyData,
	ServerDataSet *serverData)
{
	SceNpMatching2RoomDataInternal *room = NULL;
	struct NpMatching2RoomMemberDataInternalElement *member = NULL;
	SceUShort16 memberNum = 0;
	SceNpMatching2RoomMemberId memberId = 0;
	NpMatching2ServerData sessionKey;
	NpMatching2ServerData targetData;
	SceUChar8 signalingOpt[8];
	SceNpMatching2RoomId roomId;
	SceUShort16 i;
	int ret;

	sceClibMemset(&sessionKey, 0, sizeof(sessionKey));
	sceClibMemset(signalingOpt, 0, sizeof(signalingOpt));
	roomId = getRoomNumber() | ((SceUInt64)getLobbyNumber() << 16) |
		((SceUInt64)serverId << 48) | ((SceUInt64)(getWorldNumber() & 0xFFFF) << 32);
	ret = npMatching2DecodeEnterRoomReply(data, size, &memberId, &sessionKey,
		serverData != NULL ? serverData->getTargetSessionKey() : NULL, &targetData, &m_room,
		&memberNum, &member);
	if (ret >= 0) {
		ret = setSessionKey(key, &sessionKey);
		if (ret >= 0) {
			if (m_room.optData.size >= sizeof(signalingOpt))
				sceClibMemcpy_safe(signalingOpt, m_room.optData.data, sizeof(signalingOpt));
			m_replyType = memberId;
			for (i = 0; i < memberNum; i++) {
				if (member[i].flagAttr & SCE_NP_MATCHING2_ROOMMEMBER_FLAG_ATTR_OWNER)
					m_requestType = member[i].memberId;
				ret = addMember(&member[i]);
				if (ret < 0)
					break;
			}
			if (ret >= 0) {
				m_notifyType = m_room.notifyType;
				ret = npMatching2CreateRoomDataInternal(roomId, &m_room, &room);
				if (ret >= 0) {
					ret = _sce_np_matching2_alloc_room_member_data_internal_list(&m_member,
						getReplyType(), room->roomGroup, room->roomGroupNum,
						&room->memberList);
					if (ret >= 0) {
						if (roomData != NULL) {
							*roomData = room;
							room = NULL;
							sceAtomicExchange32AcqRel(&m_active, 1);
						} else {
							ret = NP_MATCHING2_ERROR_NULL_POINTER;
						}
					}
				}
			}
		}
	}
	if (room != NULL)
		npMatching2FreeRoomDataInternal(room, 1);
	if (member != NULL)
		npMatching2FreeRoomMemberDataInternalArray(member, memberNum);
	return ret;
}

int Room::handleConnectReply(const void *data, SceSize size, SceNpMatching2ServerId serverId,
	void **roomData, void **lobbyData)
{
	SceNpMatching2RoomDataInternal *room = NULL;
	struct NpMatching2AddressElement address;
	int withAddress;
	SceNpMatching2RoomId roomId;
	int ret;

	sceClibMemset(&address, 0, sizeof(address));
	withAddress = 0;
	roomId = getRoomNumber() | ((SceUInt64)getLobbyNumber() << 16) |
		((SceUInt64)serverId << 48) | ((SceUInt64)(getWorldNumber() & 0xFFFF) << 32);
	ret = npMatching2DecodeConnectRoomReply(data, size, &address, &withAddress);
	if (ret >= 0) {
		ret = npMatching2CreateRoomDataInternal(roomId, &m_room, &room);
		if (ret >= 0) {
			ret = _sce_np_matching2_alloc_room_member_data_internal_list(&m_member, getReplyType(),
				room->roomGroup, room->roomGroupNum, &room->memberList);
			if (ret >= 0) {
				if (roomData != NULL) {
					*roomData = room;
					room = NULL;
					sceAtomicExchange32AcqRel(&m_active, 1);
					return 0;
				}
				ret = NP_MATCHING2_ERROR_NULL_POINTER;
			}
		}
	}
	if (room != NULL)
		npMatching2FreeRoomDataInternal(room, 1);
	return ret;
}

int Room::handleJoinedReply(const void *data, SceSize size)
{
	int ret = npMatching2DecodeRoomJoinedReply();

	if (ret < 0)
		return ret;
	return 0;
}

int Room::handleLeaveReply(const void *data, SceSize size, ServerDataSet *serverData)
{
	int ret;
	SessionKeyData *key = new SessionKeyData;

	if (key == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> leaveData(key);

	ret = _sceNpMatching2ParseLeaveRoom(data, size, key->getTargetSessionKey());
	if (ret < 0)
		return ret;
	if (key->getTargetSessionKey()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_ROOM_CLOSED, leaveData);

		acceptParent(&visitor);
	}
	leave(SCE_NP_MATCHING2_ERROR_SESSION_DESTROYED);
	return 0;
}

/* the attributes set are the room's now; param keeps no data of its own */
int Room::handleSetDataInternalReply(const void *data, SceSize size, void *param,
	SceUInt32 paramNum, ServerDataSet *serverData)
{
	SceNpMatching2BinAttr *attr = (SceNpMatching2BinAttr *)param;
	SceRtcTick updateDate;
	SceUInt32 i;
	int ret;

	sceClibMemset(&updateDate, 0, sizeof(updateDate));
	ret = _sceNpMatching2ParseSetRoomData(data, size,
		serverData != NULL ? serverData->getTargetSessionKey() : NULL, &updateDate);
	if (ret < 0)
		return ret;
	ret = 0;
	for (i = 0; i < paramNum; i++, attr++) {
		ret = setBinAttr(attr->id, attr->ptr, attr->size, getReplyType(), &updateDate);
		if (ret < 0)
			break;
		attr->ptr = NULL;
		attr->size = 0;
	}
	return ret;
}

void Room::registerEventCallback(SceNpMatching2RoomEventCallback cbFunc, void *cbFuncArg)
{
	s_eventCallback = cbFunc;
	s_eventCallbackArg = cbFuncArg;
}

void Room::registerMessageCallback(SceNpMatching2RoomMessageCallback cbFunc, void *cbFuncArg)
{
	s_messageCallback = cbFunc;
	s_messageCallbackArg = cbFuncArg;
}

int Room::kickedOut(SceNpMatching2EventCause cause, const SceNpMatching2PresenceOptionData *optData)
{
	int ret = 0;

	if (s_eventCallback != NULL) {
		RoomUpdateEvent event(getWorldNumber(), getLobbyNumber(), getRoomNumber());

		ret = event.init(cause, 0, optData);
		if (ret < 0)
			return ret;

		RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_KICKEDOUT, &event,
			s_eventCallback, s_eventCallbackArg);

		acceptParent(&visitor);
	}
	leave(SCE_NP_MATCHING2_ERROR_DESTINATION_DISAPPEARED);
	return ret;
}

int Room::insertMember(RoomMemberElementPtr &member)
{
	struct NpMatching2RoomMemberDataInternalElement *element = member.m_object;

	if (element == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (!m_member.pushBack(member))
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return setSlotMember((element->memberId >> 4) - 1, element);
}

/* a copy of the member's data, its binary attribute in a block of its own */
int Room::addMember(const struct NpMatching2RoomMemberDataInternalElement *member)
{
	RoomMemberElementPtr copy(new NpMatching2RoomMemberDataInternalElement(*member));

	if (copy.m_object == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (member->binAttr.data.ptr != NULL) {
		void *ptr = npMatching2Malloc(member->binAttr.data.size);

		copy.m_object->binAttr.data.ptr = ptr;
		if (ptr == NULL) {
			copy.m_object->binAttr.data.size = 0;
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		}
		sceClibMemcpy_safe(ptr, member->binAttr.data.ptr, member->binAttr.data.size);
	}
	return insertMember(copy);
}

int Room::setSlotMember(SceUInt32 index, struct NpMatching2RoomMemberDataInternalElement *member)
{
	if (index >= NP_MATCHING2_ROOM_SLOT_MAX)
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	if (member == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	m_slotMember[index] = member;
	return 0;
}

int Room::clearSlotMember(SceUInt32 index)
{
	if (index >= NP_MATCHING2_ROOM_SLOT_MAX)
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	m_slotMember[index] = NULL;
	return 0;
}

int Room::notifyDestroyed(SceUChar8 cause, int errorCode)
{
	if (m_active == 1)
		return postDestroyed(cause, errorCode, NULL);
	return 0;
}

int Room::postDestroyed(SceNpMatching2EventCause cause, int errorCode,
	const SceNpMatching2PresenceOptionData *optData)
{
	int ret;
	RoomUpdateEvent event(getWorldNumber(), getLobbyNumber(), getRoomNumber());

	ret = event.init(cause, errorCode, optData);
	if (ret >= 0 && s_eventCallback != NULL) {
		RoomEventVisitor visitor(SCE_NP_MATCHING2_ROOM_EVENT_ROOM_DESTROYED, &event,
			s_eventCallback, s_eventCallbackArg);

		acceptParent(&visitor);
	}
	return ret;
}

/* the bits from bit `first` up to `first + num`, as far as they lie in one byte */
static SceUInt32 byteBitMask(SceUInt32 first, SceUInt32 num)
{
	SceUInt32 end = first + num;
	SceUInt32 mask = 0;

	for (; first < 8 && first < end; first++)
		mask |= 1 << first;
	return mask;
}

/* the bits from bit `first` up to bit `end` */
static SceUInt32 bitMask(SceUInt32 first, SceUInt32 end)
{
	SceUInt32 mask = 0;

	for (; first < end; first++)
		mask |= 1 << first;
	return mask;
}

int npMatching2SetSlotBits(SceUInt32 value, SceUInt32 bitNum, SceUInt32 index, SceUChar8 *mask,
	SceSize size)
{
	int ret = 0;
	SceUInt32 bit = index * bitNum;
	SceUInt32 offset = bit >> 3;
	SceUInt32 shift;
	SceUChar8 byte;

	if ((bit & 7) == 0)
		offset--;
	if (offset >= size)
		return NP_MATCHING2_ERROR_SLOT_RANGE;
	shift = 8 - (bit & 7);
	if (shift == 8)
		shift = ret;
	byte = mask[offset] & ~byteBitMask(shift, bitNum);
	mask[offset] = byte;
	mask[offset] = byte | ((value << shift) & byteBitMask(shift, bitNum));
	if (shift + bitNum > 8) {
		SceUInt32 done = 8 - shift;
		SceUChar8 *next = &mask[offset];

		bitNum -= done;
		byte = next[-1] & ~bitMask(0, bitNum);
		next[-1] = byte;
		next[-1] = byte | (bitMask(0, bitNum) & (value >> done));
	}
	return ret;
}

int npMatching2GetSlotBits(const SceUChar8 *mask, SceSize size, SceUInt32 bitNum, SceUInt32 index,
	SceUInt32 *value)
{
	int ret = 0;
	SceUInt32 bit;
	SceUInt32 offset;
	SceUInt32 shift;
	SceUInt32 rest;
	SceUInt32 num;
	SceUInt32 low;

	if (index == 0)
		return NP_MATCHING2_ERROR_SLOT_RANGE;
	bit = index * bitNum;
	offset = bit >> 3;
	if ((bit & 7) == 0)
		offset--;
	if (offset >= size)
		return NP_MATCHING2_ERROR_SLOT_RANGE;
	*value = ret;
	shift = 8 - (bit & 7);
	if (shift == 8)
		shift = ret;
	rest = 8 - shift;
	num = bitNum;
	if (rest < num)
		num = rest;
	low = ((int)mask[offset] >> shift) & bitMask(0, num);
	*value = low;
	if (shift + bitNum > 8)
		*value = (bitMask(rest, bitNum) & (mask[offset - 1] << rest)) | low;
	return ret;
}

int _sce_np_matching2_create_roomgroup(const SceUChar8 *memberSlotMask, const SceUChar8 *groupSlotMask,
	const struct NpMatching2GroupLabelElement *label, SceUInt32 labelNum,
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask,
	SceNpMatching2RoomGroup **group, SceUInt32 *groupNum)
{
	SceUChar8 noGroup[32];
	SceUShort16 slotNum[15];
	SceUShort16 memberNum[15];
	SceNpMatching2RoomGroup *list;
	SceUInt32 value;
	SceUChar8 groupId;
	SceUChar8 prevGroupId;
	SceUInt32 maxGroupId;
	SceUInt32 slot;
	SceUInt32 i;
	SceUInt32 j;
	int ret;

	sceClibMemset(noGroup, 0, sizeof(noGroup));
	if (groupSlotMask == NULL || sceClibMemcmp(groupSlotMask, noGroup, sizeof(noGroup)) == 0) {
		*group = NULL;
		*groupNum = 0;
		return 0;
	}
	prevGroupId = 0;
	sceClibMemset(slotNum, 0, sizeof(slotNum));
	sceClibMemset(memberNum, 0, sizeof(memberNum));
	maxGroupId = 0;
	for (slot = 1; slot <= 64; slot++) {
		ret = npMatching2GetSlotBits(groupSlotMask, 32, 4, slot, &value);
		if (ret < 0)
			break;
		groupId = value;
		if (groupId == 0)
			break;
		if (prevGroupId != groupId && prevGroupId + 1 != groupId) {
			ret = SCE_NP_MATCHING2_ERROR_INVALID_SLOTGROUP;
			break;
		}
		slotNum[groupId - 1]++;
		ret = npMatching2GetSlotBits(memberSlotMask, 16, 2, slot, &value);
		if (ret < 0)
			break;
		if (value != 0)
			memberNum[groupId - 1]++;
		if (maxGroupId < groupId)
			maxGroupId = groupId;
		prevGroupId = groupId;
	}
	if (ret < 0)
		return ret;
	list = (SceNpMatching2RoomGroup *)npMatching2Malloc(sizeof(*list) * maxGroupId);
	if (list == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(list, 0, sizeof(*list) * maxGroupId);
	for (i = 0; i < maxGroupId; i++) {
		list[i].groupId = i + 1;
		list[i].slotNum = slotNum[i];
		list[i].curGroupMemberNum = memberNum[i];
		for (j = 0; labelNum > j; j++) {
			if ((SceUChar8)(i + 1) == label[j].groupId)
				break;
		}
		if (j != labelNum) {
			if (!label[j].withLabel) {
				list[i].withLabel = false;
			} else {
				sceClibMemcpy_safe(&list[i].label, &label[j].label, sizeof(list[i].label));
				list[i].withLabel = true;
			}
		} else {
			list[i].withLabel = false;
		}
		if ((passwordSlotMask & (1ULL << (63 - i))) != 0)
			list[i].withPassword = true;
		else
			list[i].withPassword = false;
	}
	*group = list;
	*groupNum = maxGroupId;
	return ret;
}

int _sce_np_matching2_search_room_group(SceNpMatching2RoomGroup *group, SceUInt32 groupNum,
	SceUShort16 memberId, SceNpMatching2RoomGroup **found)
{
	SceUInt32 slot;
	SceUInt32 i;
	SceUInt32 slotSum;

	if (found == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	slot = memberId >> 4;
	if (group == NULL) {
		*found = NULL;
		return 0;
	}
	slotSum = 0;
	for (i = 0; i < groupNum; i++) {
		slotSum += group[i].slotNum;
		if ((int)slotSum >= (int)slot)
			break;
	}
	if (i == groupNum)
		return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
	*found = &group[i];
	return 0;
}

int _sce_np_matching2_roomslotjoin2membernum(const SceUChar8 *memberSlotMask, SceUShort16 *memberNum)
{
	SceUInt32 value;
	SceUInt32 slot;
	int ret;

	*memberNum = 0;
	for (slot = 1; slot <= 64; slot++) {
		ret = npMatching2GetSlotBits(memberSlotMask, 16, 2, slot, &value);
		if (ret < 0)
			break;
		if (value != 0)
			(*memberNum)++;
	}
	return ret;
}

int _sce_np_matching2_alloc_room_member_data_external(const SceNpMatching2RoomMemberDataExternal *member,
	SceUShort16 memberNum, SceNpMatching2RoomMemberDataExternal **list)
{
	SceNpMatching2RoomMemberDataExternal *array;
	SceNpMatching2RoomMemberDataExternal *prev;
	SceUShort16 i;

	if (member == NULL)
		return 0;
	array = (SceNpMatching2RoomMemberDataExternal *)npMatching2Malloc(sizeof(*array) * memberNum);
	if (array == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(array, 0, sizeof(*array) * memberNum);
	prev = NULL;
	for (i = 0; i < memberNum; i++) {
		array[i].joinDate = member[i].joinDate;
		array[i].role = member[i].role;
		sceClibMemcpy_safe(&array[i].npId, &member[i].npId, sizeof(SceNpId));
		if (prev != NULL)
			prev->next = &array[i];
		prev = &array[i];
	}
	if (list != NULL)
		*list = array;
	return 0;
}

int _sce_np_matching2_alloc_room_data_external(struct NpMatching2RoomDataExternalElement *room,
	SceUShort16 roomNum, const SceNpMatching2AttributeId *attrId, SceUShort16 attrIdNum,
	SceNpMatching2RoomDataExternal **list, SceNpMatching2ServerId serverId)
{
	SceNpMatching2RoomDataExternal *array;
	SceNpMatching2RoomDataExternal *prev;
	SceNpMatching2AttributeId id;
	SceUInt32 num;
	SceUInt32 i;
	SceUInt32 j;
	SceUInt32 k;
	int ret = 0;

	if (room == NULL)
		return 0;
	array = (SceNpMatching2RoomDataExternal *)npMatching2Malloc(sizeof(*array) * roomNum);
	if (array == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(array, 0, sizeof(*array) * roomNum);
	prev = NULL;
	for (i = 0; i < roomNum; i++) {
		array[i].serverId = serverId;
		array[i].worldId = room[i].worldNumber | (serverId << 16);
		array[i].lobbyId = NP_MATCHING2_MAKE_LOBBY_ID(serverId, room[i].worldNumber, room[i].lobbyNumber);
		array[i].roomId = NP_MATCHING2_MAKE_ROOM_ID(serverId, room[i].worldNumber, room[i].lobbyNumber,
			room[i].roomNumber);
		array[i].flagAttr = room[i].flagAttr;
		array[i].maxSlot = room[i].maxSlot;
		ret = _sce_np_matching2_roomslotjoin2membernum(room[i].slot, &array[i].curMemberNum);
		if (ret < 0)
			break;
		ret = _sce_np_matching2_create_roomgroup(room[i].slot, room[i].group, NULL, 0, room[i].passwordSlotMask,
			&array[i].roomGroup, &array[i].roomGroupNum);
		if (ret < 0)
			break;
		if (array[i].roomGroup == NULL) {
			array[i].passwordSlotMask = room[i].passwordSlotMask;
			ret = _sce_np_matching2_convert_room_slot_info(room[i].slot, room[i].passwordSlotMask, room[i].maxSlot,
				&array[i].publicSlotNum, &array[i].privateSlotNum, &array[i].openPublicSlotNum,
				&array[i].openPrivateSlotNum, &array[i].joinedSlotMask);
			if (ret < 0)
				break;
		}

		num = 0;
		for (id = SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID;
			id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID + 1; id++) {
			for (j = 0; j < attrIdNum; j++) {
				if (attrId[j] == id)
					num++;
			}
		}
		if (num != 0) {
			array[i].roomSearchableIntAttrExternal =
				(SceNpMatching2IntAttr *)npMatching2Malloc(sizeof(SceNpMatching2IntAttr) * num);
			if (array[i].roomSearchableIntAttrExternal == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				break;
			}
			array[i].roomSearchableIntAttrExternalNum = num;
			sceClibMemset(array[i].roomSearchableIntAttrExternal, 0,
				sizeof(SceNpMatching2IntAttr) * num);
			k = 0;
			for (id = SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID;
				id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID + 1; id++) {
				for (j = 0; j < attrIdNum; j++) {
					if (attrId[j] == id)
						array[i].roomSearchableIntAttrExternal[k++].id = id;
				}
			}
			for (j = 0; j < SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_NUM; j++) {
				if (room[i].searchableIntAttr[j].id == 0)
					continue;
				for (k = 0; k < array[i].roomSearchableIntAttrExternalNum; k++) {
					if (array[i].roomSearchableIntAttrExternal[k].id ==
						room[i].searchableIntAttr[j].id)
						break;
				}
				if (k != array[i].roomSearchableIntAttrExternalNum)
					array[i].roomSearchableIntAttrExternal[k].num = room[i].searchableIntAttr[j].num;
			}
		}

		num = 0;
		for (id = SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID;
			id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID + 1; id++) {
			for (j = 0; j < attrIdNum; j++) {
				if (attrId[j] == id)
					num++;
			}
		}
		if (num != 0) {
			array[i].roomSearchableBinAttrExternal =
				(SceNpMatching2BinAttr *)npMatching2Malloc(sizeof(SceNpMatching2BinAttr) * num);
			if (array[i].roomSearchableBinAttrExternal == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				break;
			}
			array[i].roomSearchableBinAttrExternalNum = num;
			sceClibMemset(array[i].roomSearchableBinAttrExternal, 0,
				sizeof(SceNpMatching2BinAttr) * num);
			k = 0;
			for (id = SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID;
				id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID + 1; id++) {
				for (j = 0; j < attrIdNum; j++) {
					if (attrId[j] == id)
						array[i].roomSearchableBinAttrExternal[k++].id = id;
				}
			}
			if (room[i].searchableBinAttr.id != 0) {
				for (k = 0; k < array[i].roomSearchableBinAttrExternalNum; k++) {
					if (array[i].roomSearchableBinAttrExternal[k].id == room[i].searchableBinAttr.id)
						break;
				}
				if (k != array[i].roomSearchableBinAttrExternalNum) {
					sceClibMemcpy_safe(&array[i].roomSearchableBinAttrExternal[k],
						&room[i].searchableBinAttr, sizeof(SceNpMatching2BinAttr));
					sceClibMemset(&room[i].searchableBinAttr, 0, sizeof(room[i].searchableBinAttr));
				}
			}
		}

		num = 0;
		for (id = SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID;
			id < SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID + 1; id++) {
			for (j = 0; j < attrIdNum; j++) {
				if (attrId[j] == id)
					num++;
			}
		}
		if (num != 0) {
			array[i].roomBinAttrExternal =
				(SceNpMatching2BinAttr *)npMatching2Malloc(sizeof(SceNpMatching2BinAttr) * num);
			if (array[i].roomBinAttrExternal == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				break;
			}
			array[i].roomBinAttrExternalNum = num;
			sceClibMemset(array[i].roomBinAttrExternal, 0, sizeof(SceNpMatching2BinAttr) * num);
			k = 0;
			for (id = SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID;
				id < SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID + 1; id++) {
				for (j = 0; j < attrIdNum; j++) {
					if (attrId[j] == id)
						array[i].roomBinAttrExternal[k++].id = id;
				}
			}
			for (j = 0; j < SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_NUM; j++) {
				if (room[i].binAttr[j].id == 0)
					continue;
				for (k = 0; k < array[i].roomBinAttrExternalNum; k++) {
					if (array[i].roomBinAttrExternal[k].id == room[i].binAttr[j].id)
						break;
				}
				if (k != array[i].roomBinAttrExternalNum) {
					sceClibMemcpy_safe(&array[i].roomBinAttrExternal[k], &room[i].binAttr[j],
						sizeof(SceNpMatching2BinAttr));
					sceClibMemset(&room[i].binAttr[j], 0, sizeof(room[i].binAttr[j]));
				}
			}
		}

		if (room[i].owner != NULL) {
			array[i].owner = (SceNpId *)npMatching2Malloc(sizeof(SceNpId));
			if (array[i].owner == NULL) {
				ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
				break;
			}
			sceClibMemset(array[i].owner, 0, sizeof(SceNpId));
			sceClibMemcpy_safe(array[i].owner, room[i].owner, sizeof(SceNpId));
		}
		if (prev != NULL)
			prev->next = &array[i];
		prev = &array[i];
	}
	if (ret < 0) {
		npMatching2DestroyRoomDataExternalArray(array, roomNum);
		return ret;
	}
	if (list != NULL)
		*list = array;
	return 0;
}

int npMatching2DestroyBinAttrArray(SceNpMatching2BinAttr *attr, SceUInt32 attrNum)
{
	SceUInt32 i;

	if (attr == NULL)
		return 0;
	for (i = 0; i < attrNum; i++) {
		if (attr[i].ptr != NULL)
			npMatching2Free((void *)attr[i].ptr);
	}
	npMatching2Free(attr);
	return 0;
}

void npMatching2DestroyRoomDataExternalArray(SceNpMatching2RoomDataExternal *room,
	SceUShort16 roomNum)
{
	SceUInt32 i;

	if (room == NULL)
		return;
	for (i = 0; i < roomNum; i++) {
		if (room[i].roomGroup != NULL)
			npMatching2Free(room[i].roomGroup);
		if (room[i].roomSearchableIntAttrExternal != NULL)
			npMatching2Free(room[i].roomSearchableIntAttrExternal);
		if (room[i].roomSearchableBinAttrExternal != NULL)
			npMatching2DestroyBinAttrArray(room[i].roomSearchableBinAttrExternal,
				room[i].roomSearchableBinAttrExternalNum);
		if (room[i].roomBinAttrExternal != NULL)
			npMatching2DestroyBinAttrArray(room[i].roomBinAttrExternal,
				room[i].roomBinAttrExternalNum);
		if (room[i].owner != NULL)
			npMatching2Free(room[i].owner);
	}
	npMatching2Free(room);
}

int _sce_np_matching2_convert_room_slot_info(const SceUChar8 *memberSlotMask,
	SceNpMatching2RoomPasswordSlotMask passwordSlotMask, SceUShort16 maxSlot,
	SceUShort16 *publicSlotNum, SceUShort16 *privateSlotNum, SceUShort16 *openPublicSlotNum,
	SceUShort16 *openPrivateSlotNum, SceNpMatching2RoomJoinedSlotMask *joinedSlotMask)
{
	int ret = 0;
	SceUShort16 publicNum = 0;
	SceUShort16 privateNum = 0;
	SceUShort16 openPublicNum = 0;
	SceUShort16 openPrivateNum = 0;
	SceUInt32 slot = 1;
	SceNpMatching2RoomJoinedSlotMask joined = 0;
	SceUInt32 value;
	SceUInt32 member;
	SceUInt64 isPrivate;

	for (; slot <= maxSlot; slot++) {
		ret = npMatching2GetSlotBits(memberSlotMask, 16, 2, slot, &value);
		member = value;
		if (ret < 0)
			return ret;
		isPrivate = (passwordSlotMask >> (64 - slot)) & 1;
		if (isPrivate != 0)
			privateNum++;
		else
			publicNum++;
		if (member != 0)
			joined |= 1ULL << (64 - slot);
		else if (isPrivate != 0)
			openPrivateNum++;
		else
			openPublicNum++;
	}
	if (publicSlotNum != NULL)
		*publicSlotNum = publicNum;
	if (privateSlotNum != NULL)
		*privateSlotNum = privateNum;
	if (openPublicSlotNum != NULL)
		*openPublicSlotNum = openPublicNum;
	if (openPrivateSlotNum != NULL)
		*openPrivateSlotNum = openPrivateNum;
	if (joinedSlotMask != NULL)
		*joinedSlotMask = joined;
	return ret;
}

void npMatching2ClearRoomMemberBinAttrInternalArray(SceNpMatching2RoomMemberBinAttrInternal *attr,
	SceUInt32 attrNum)
{
	SceUInt32 i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++) {
		if (attr[i].data.ptr != NULL)
			npMatching2Free((void *)attr[i].data.ptr);
		attr[i].data.ptr = NULL;
		attr[i].data.size = 0;
		attr[i].updateDate.tick = 0;
	}
}

void npMatching2DestroyRoomMemberDataInternal(SceNpMatching2RoomMemberDataInternal *member)
{
	if (member == NULL)
		return;
	if (member->roomMemberBinAttrInternal != NULL) {
		npMatching2ClearRoomMemberBinAttrInternalArray(member->roomMemberBinAttrInternal,
			member->roomMemberBinAttrInternalNum);
		npMatching2Free(member->roomMemberBinAttrInternal);
	}
	if (member->roomGroup != NULL)
		npMatching2Free(member->roomGroup);
}

int _sce_np_matching2_alloc_room_member_data_internal(const struct NpMatching2RoomMemberDataInternalElement *element,
	SceNpMatching2RoomGroup *group, SceNpMatching2RoomMemberDataInternal *member)
{
	SceNpMatching2RoomMemberBinAttrInternal *attr;

	sceClibMemcpy_safe(&member->npId, &element->npId, sizeof(SceNpId));
	member->joinDate = element->joinDate;
	member->memberId = element->memberId;
	member->natType = element->natType;
	member->teamId = element->teamId;
	member->flagAttr = element->flagAttr;
	member->roomGroup = group;
	if (element->binAttr.data.id != 0) {
		member->roomMemberBinAttrInternal = (SceNpMatching2RoomMemberBinAttrInternal *)
			npMatching2Malloc(sizeof(SceNpMatching2RoomMemberBinAttrInternal));
		if (member->roomMemberBinAttrInternal == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		sceClibMemset(member->roomMemberBinAttrInternal, 0,
			sizeof(SceNpMatching2RoomMemberBinAttrInternal));
		sceClibMemcpy_safe(&member->roomMemberBinAttrInternal->updateDate,
			&element->binAttr.updateDate, sizeof(SceRtcTick));
		attr = member->roomMemberBinAttrInternal;
		if (element->binAttr.data.ptr != NULL) {
			member->roomMemberBinAttrInternal->data.ptr =
				npMatching2Malloc(element->binAttr.data.size);
			if (member->roomMemberBinAttrInternal->data.ptr == NULL)
				return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			sceClibMemcpy_safe((void *)member->roomMemberBinAttrInternal->data.ptr,
				element->binAttr.data.ptr, element->binAttr.data.size);
			attr = member->roomMemberBinAttrInternal;
			attr->data.size = element->binAttr.data.size;
		}
		attr->data.id = SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID;
		member->roomMemberBinAttrInternalNum = 1;
	}
	return 0;
}

/* in slot order */
int _sce_np_matching2_add_room_member_to_list(SceNpMatching2RoomMemberDataInternal *member,
	SceNpMatching2RoomMemberDataInternalList *list)
{
	SceNpMatching2RoomMemberDataInternal *prev = NULL;
	SceNpMatching2RoomMemberDataInternal *node;
	SceUShort16 slot = NP_MATCHING2_MEMBER_ID_SLOT(member->memberId);
	int ret = 0;

	for (node = list->members; node != NULL; node = node->next) {
		if (slot < NP_MATCHING2_MEMBER_ID_SLOT(node->memberId))
			break;
		prev = node;
	}
	if (prev == NULL) {
		member->next = list->members;
		list->members = member;
	} else {
		member->next = node;
		prev->next = member;
	}
	list->membersNum++;
	return ret;
}

int _sce_np_matching2_add_member_to_list(const struct NpMatching2RoomMemberDataInternalElement *element,
	SceNpMatching2RoomMemberId myMemberId, SceNpMatching2RoomGroup *group,
	SceNpMatching2RoomMemberDataInternalList *list)
{
	SceNpMatching2RoomMemberDataInternal *member;
	int ret;

	member = (SceNpMatching2RoomMemberDataInternal *)npMatching2Malloc(sizeof(*member));
	if (member == NULL) {
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	} else {
		sceClibMemset(member, 0, sizeof(*member));
		ret = _sce_np_matching2_alloc_room_member_data_internal(element, group, member);
		if (ret >= 0) {
			ret = _sce_np_matching2_add_room_member_to_list(member, list);
			if (ret >= 0) {
				if (element->memberId == myMemberId)
					list->me = member;
				if ((int)member->flagAttr < 0)
					list->owner = member;
				return 0;
			}
		}
	}
	if (member != NULL)
		npMatching2DestroyRoomMemberDataInternal(member);
	return ret;
}

int _sce_np_matching2_alloc_room_member_data_internal_list(List<RoomMemberElementPtr> *member,
	SceNpMatching2RoomMemberId myMemberId, SceNpMatching2RoomGroup *group, SceUInt32 groupNum,
	SceNpMatching2RoomMemberDataInternalList *list)
{
	List<RoomMemberElementPtr>::Node *node;
	struct NpMatching2RoomMemberDataInternalElement *element;
	int ret;

	if (list == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	for (node = member->m_head; node != NULL; node = node->m_next) {
		SceNpMatching2RoomGroup *found;

		element = node->m_value.m_object;
		found = NULL;
		ret = _sce_np_matching2_search_room_group(group, groupNum, element->memberId, &found);
		if (ret < 0)
			break;
		ret = _sce_np_matching2_add_member_to_list(element, myMemberId, found, list);
		if (ret < 0)
			break;
	}
	if (node != NULL) {
		npMatching2FreeRoomMemberDataInternalList(list->members, 0);
		return ret;
	}
	return 0;
}

int _sce_np_matching2_alloc_room_data_internal(SceNpMatching2RoomId roomId,
	const struct NpMatching2RoomDataInternalElement *room, SceNpMatching2RoomDataInternal *data)
{
	SceNpMatching2RoomBinAttrInternal *attr;
	const SceNpMatching2RoomBinAttrInternal *src;
	SceUShort16 maxSlot;
	SceNpMatching2FlagAttr flagAttr;
	SceUInt32 i;
	int ret;

	if (data == NULL || room == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	sceClibMemset(data, 0, sizeof(*data));
	data->serverId = NP_MATCHING2_ID_SERVER(roomId);
	data->worldId = roomId >> 32;
	maxSlot = room->maxSlot;
	flagAttr = room->flagAttr;
	if (NP_MATCHING2_ID_LOBBY(roomId) != 0)
		data->lobbyId = roomId & ~0xFFFFULL;
	data->roomId = roomId;
	data->maxSlot = maxSlot;
	data->flagAttr = flagAttr;
	ret = _sce_np_matching2_create_roomgroup(room->slot, room->group, room->groupLabel,
		room->groupLabelNum, room->passwordSlotMask, &data->roomGroup, &data->roomGroupNum);
	if (ret < 0)
		return ret;
	if (data->roomGroup == NULL) {
		data->passwordSlotMask = room->passwordSlotMask;
		ret = _sce_np_matching2_convert_room_slot_info(room->slot, room->passwordSlotMask, room->maxSlot,
			&data->publicSlotNum, &data->privateSlotNum, &data->openPublicSlotNum,
			&data->openPrivateSlotNum, &data->joinedSlotMask);
		if (ret < 0)
			return ret;
	}
	data->flagAttr = room->flagAttr;
	if (data->roomBinAttrInternal != NULL) {
		SceUShort16 num = data->roomBinAttrInternalNum;

		for (i = 0; i < num; i++) {
			attr = &data->roomBinAttrInternal[i];
			if (attr->data.ptr != NULL)
				npMatching2Free((void *)attr->data.ptr);
			attr->data.ptr = NULL;
			attr->data.size = 0;
			attr->updateMemberId = 0;
			attr->updateDate.tick = 0;
		}
		npMatching2Free(data->roomBinAttrInternal);
	}
	if (room->binAttrNum != 0) {
		data->roomBinAttrInternal = (SceNpMatching2RoomBinAttrInternal *)npMatching2Malloc(
			sizeof(SceNpMatching2RoomBinAttrInternal) * room->binAttrNum);
		if (data->roomBinAttrInternal == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		sceClibMemset(data->roomBinAttrInternal, 0,
			sizeof(SceNpMatching2RoomBinAttrInternal) * room->binAttrNum);
		data->roomBinAttrInternalNum = room->binAttrNum;
	}
	for (i = 0; (SceUShort16)i < room->binAttrNum; i = (SceUShort16)(i + 1)) {
		src = &room->binAttr[i];
		if (src->data.id == 0)
			continue;
		attr = &data->roomBinAttrInternal[i];
		attr->updateDate = src->updateDate;
		attr->updateMemberId = src->updateMemberId;
		attr->data.id = src->data.id;
		if (attr->data.ptr != NULL)
			npMatching2Free((void *)attr->data.ptr);
		if (src->data.size != 0) {
			attr->data.ptr = npMatching2Malloc(src->data.size);
			if (attr->data.ptr == NULL)
				return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			sceClibMemcpy_safe((void *)attr->data.ptr, src->data.ptr, src->data.size);
			attr->data.size = src->data.size;
		}
	}
	return ret;
}

int npMatching2CreateRoomDataInternal(SceNpMatching2RoomId roomId,
	const struct NpMatching2RoomDataInternalElement *room, SceNpMatching2RoomDataInternal **data)
{
	SceNpMatching2RoomDataInternal *internal;
	int ret;

	if (data == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	internal = (SceNpMatching2RoomDataInternal *)npMatching2Malloc(sizeof(*internal));
	if (internal == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	ret = _sce_np_matching2_alloc_room_data_internal(roomId, room, internal);
	if (ret < 0) {
		npMatching2FreeRoomDataInternal(internal, 1);
		return ret;
	}
	*data = internal;
	return 0;
}

int npMatching2SetMemberSlot(SceNpMatching2RoomMemberId memberId, SceUChar8 *memberSlotMask)
{
	return npMatching2SetSlotBits(memberId & 0xF, 2, memberId >> 4, memberSlotMask, 16);
}

int _sce_np_matching2_get_roomslotmask(List<RoomMemberElementPtr> *member, SceUChar8 castType,
	const SceNpMatching2RoomMessageDestination *dst, SceUChar8 *memberSlotMask)
{
	int ret = 0;
	List<RoomMemberElementPtr>::Node *node = member->m_head;
	SceUInt32 i;

	sceClibMemset(memberSlotMask, 0, 16);
	switch (castType) {
	case SCE_NP_MATCHING2_CASTTYPE_BROADCAST:
		return ret;
	case SCE_NP_MATCHING2_CASTTYPE_UNICAST:
		return npMatching2SetMemberSlot(dst->unicastTarget, memberSlotMask);
	case SCE_NP_MATCHING2_CASTTYPE_MULTICAST:
		for (i = 0; i < dst->multicastTarget.memberIdNum; i++) {
			ret = npMatching2SetMemberSlot(dst->multicastTarget.memberId[i], memberSlotMask);
			if (ret < 0)
				break;
		}
		return ret;
	case SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM:
		for (; node != NULL; node = node->m_next) {
			struct NpMatching2RoomMemberDataInternalElement *element = node->m_value.m_object;

			if (element->teamId == dst->multicastTargetTeamId) {
				ret = npMatching2SetMemberSlot(element->memberId, memberSlotMask);
				if (ret < 0)
					return ret;
			}
		}
		return 0;
	default:
		return SCE_NP_MATCHING2_ERROR_INVALID_CASTTYPE;
	}
}

int npMatching2MakeRoomMemberIdList(
	struct NpMatching2RoomMemberDataInternalElement *const *slotMember,
	const SceUChar8 *memberSlotMask, SceNpMatching2RoomMemberId **memberId, SceUInt32 *memberIdNum)
{
	SceNpMatching2RoomMemberId *list;
	SceUInt32 value;
	SceUInt32 count;
	SceUInt32 num;
	SceUInt32 slot;
	int ret;

	if (memberId == NULL || memberIdNum == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	count = 0;
	value = 0;
	for (slot = 1; slot <= 64; slot++) {
		ret = npMatching2GetSlotBits(memberSlotMask, 16, 2, slot, &value);
		if (ret < 0)
			return ret;
		if (value != 0)
			count++;
	}
	list = (SceNpMatching2RoomMemberId *)npMatching2Malloc(sizeof(*list) * count);
	if (list == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(list, 0, sizeof(*list) * count);
	num = 0;
	for (slot = 0; slot < 64; slot++) {
		ret = npMatching2GetSlotBits(memberSlotMask, 16, 2, slot + 1, &value);
		if (ret < 0)
			return ret;
		if (value != 0 && slotMember[slot] != NULL)
			list[num++] = slotMember[slot]->memberId;
	}
	*memberId = list;
	*memberIdNum = num;
	return ret;
}

int npMatching2MakeRoomGroupConfig(const SceNpMatching2RoomGroupConfig *config, int configNum,
	SceUChar8 *groupSlotMask, SceNpMatching2RoomPasswordSlotMask *passwordSlotMask,
	struct NpMatching2GroupLabelElement **label, int *labelNum)
{
	struct NpMatching2GroupLabelElement *array;
	SceUChar8 *p;
	SceUChar8 byte = 0;
	SceUChar8 bit = 0;
	SceUChar8 groupId;
	int i;
	int j;

	if (config == NULL || configNum == 0 || groupSlotMask == NULL || passwordSlotMask == NULL)
		return NP_MATCHING2_ERROR_SERVER_STATUS_NONE;
	sceClibMemset(groupSlotMask, 0, 32);
	*passwordSlotMask = 0;
	array = (struct NpMatching2GroupLabelElement *)npMatching2Malloc(sizeof(*array) * configNum);
	if (array == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(array, 0, sizeof(*array) * configNum);
	p = groupSlotMask;
	groupId = 1;
	for (i = 0; i < configNum; i++) {
		for (j = 0; j < (int)config[i].slotNum; j++) {
			*p |= (groupId & 0xF) << (4 - bit);
			bit += 4;
			if (bit > 4) {
				byte++;
				p = &groupSlotMask[byte];
				bit = 0;
			}
		}
		if (config[i].withPassword == 1)
			*passwordSlotMask |= 1ULL << (64 - groupId);
		array[i].groupId = groupId;
		array[i].withLabel = config[i].withLabel == 1;
		sceClibMemcpy_safe(&array[i].label, &config[i].label, sizeof(array[i].label));
		groupId++;
	}
	if (label != NULL)
		*label = array;
	if (labelNum != NULL)
		*labelNum = configNum;
	return 0;
}

int npMatching2MakeGroupPasswordSlotMask(const SceNpMatching2RoomGroupPasswordConfig *config,
	int configNum, SceNpMatching2RoomPasswordSlotMask *passwordSlotMask)
{
	int i;

	for (i = 0; i < configNum; i++) {
		if (config[i].withPassword == 1)
			*passwordSlotMask |= 1ULL << (64 - config[i].groupId);
	}
	return 0;
}
