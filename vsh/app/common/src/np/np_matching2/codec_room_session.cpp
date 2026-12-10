/*
 * SceNpMatching2: the codec of the requests on a room's own connection to the room server and
 * of the notifications the room server sends on it: creating, entering and leaving the room, its
 * internal data and its members', chat and binary messages, the owner, and its members coming,
 * going and the room closing (file name ours).
 */

#include <libkernel/libkernel.h>
#include <net/inet.h>
#include "np_matching2_internal.h"

static int decodeRoomDataInternal(const void *data, SceUShort16 size,
	struct NpMatching2RoomDataInternalElement *room, int required);
static int decodeRoomMemberDataInternal(const void *data, SceUShort16 size,
	struct NpMatching2RoomMemberDataInternalElement *member, int required);
static int decodeCreateJoinRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeEnterRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeLeaveRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeGetRoomDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeSetRoomDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeSetRoomMemberDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeGetRoomMemberDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeSendRoomChatMessageReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomChatMessageNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeSendRoomMessageReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomMessageNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomMemberJoinedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomMemberDataInternalUpdatedNotifyElement(
	const struct NpMatching2ElementSpec *spec, const void *data, SceUShort16 size, void *arg);
static int decodeRoomDataInternalUpdatedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomMemberLeftNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomOwnerChangedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomDestroyedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);

int npMatching2EncodeCreateJoinRoomRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	const NpMatching2ServerData *targetKey, SceNpMatching2FlagAttr flagAttr, int withFlagAttr,
	SceUInt32 maxSlot, const SceUChar8 *group, const SceNpMatching2BinAttr *binAttr,
	SceUInt32 binAttrNum, const SceNpMatching2SessionPassword *password,
	const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask,
	const struct NpMatching2GroupConfigElement *groupConfig, SceUInt32 groupConfigNum,
	const SceNpOnlineId *allowedUser, SceUInt32 allowedUserNum, const SceNpOnlineId *blockedUser,
	SceUInt32 blockedUserNum, const struct NpMatching2RoomOptData *optData,
	SceNpMatching2TeamId teamId, SceNpMatching2NatType natType,
	const SceNpMatching2BinAttr *memberBinAttr, const struct NpMatching2MappedAddrElement *mappedAddr,
	const SceNpMatching2GroupLabel *groupLabel)
{
	SceNpMatching2TeamId team;
	SceNpMatching2NatType nat;
	SceUShort16 value;
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	SceSize rest;
	int length;
	int ret;

	if (maxSlot > SCE_NP_MATCHING2_ROOM_MAX_SLOT)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	nat = natType;
	team = teamId;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_SESSION_DATA, sessionData->size, sessionData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA, keepAliveData->size, keepAliveData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_TARGET_KEY, targetKey->size, targetKey->data);
	if (ret < 0)
		return ret;
	p += ret;
	rest = size - (p - (SceUChar8 *)buf);
	if (withFlagAttr == 1) {
		ret = npMatching2EncodeUInt32(p, rest, NP_MATCHING2_ELEMENT_ROOM_FLAG_ATTR, flagAttr);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (maxSlot != 0) {
		value = sceNetHtons(maxSlot);
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_MAX_SLOT, sizeof(value),
			&value);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (group != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_GROUP, 32, group);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (binAttr != NULL && binAttrNum != 0) {
		ret = npMatching2EncodeMemberBinAttrsInternal(p, rest, binAttr, binAttrNum);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (password != NULL) {
		SceNpMatching2RoomPasswordSlotMask mask;

		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_PASSWORD,
			sizeof(*password), password);
		if (ret < 0)
			return ret;
		p += ret;
		mask = sceNetHtonll(*passwordSlotMask);
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_PASSWORD_SLOT_MASK, sizeof(mask), &mask);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (groupConfig != NULL && groupConfigNum != 0) {
		ret = npMatching2EncodeGroupConfigs(p, rest, groupConfig, groupConfigNum);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (allowedUser != NULL && allowedUserNum != 0) {
		ret = npMatching2EncodeOnlineIds(p, rest, NP_MATCHING2_ELEMENT_ALLOWED_USER, allowedUser,
			allowedUserNum);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (blockedUser != NULL && blockedUserNum != 0) {
		ret = npMatching2EncodeOnlineIds(p, rest, NP_MATCHING2_ELEMENT_BLOCKED_USER, blockedUser,
			blockedUserNum);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA,
			optData->size, optData->data);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (team != 0) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_TEAM_ID, sizeof(team),
			&team);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_NAT_TYPE, sizeof(nat), &nat);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (memberBinAttr != NULL) {
		ret = npMatching2EncodeBinAttrInternal(p, size - length, memberBinAttr);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (mappedAddr != NULL) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_MAPPED_ADDR,
			mappedAddr->size, mappedAddr->data);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (groupLabel != NULL) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_GROUP_LABEL,
			sizeof(*groupLabel), groupLabel);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_CREATE_JOIN_ROOM, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_createJoinRoomReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 1 },
	{ NP_MATCHING2_ELEMENT_TARGET_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_DATA_INTERNAL, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL, 1 },
};

static const struct NpMatching2ElementSpec s_roomDataInternalSpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_GROUP, 1 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID, 0 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID, 0 },
	{ NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA, 0 },
	{ NP_MATCHING2_ELEMENT_LIST, 0 },
};

static const struct NpMatching2ElementSpec s_roomDataInternalRequiredSpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_GROUP, 1 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID, 1 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_LIST, 1 },
};

static const struct NpMatching2ElementSpec s_roomMemberDataInternalSpec[] = {
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ONLINE_NAME, 0 },
	{ NP_MATCHING2_ELEMENT_AVATAR_URL, 0 },
	{ SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID, 0 },
	{ NP_MATCHING2_ELEMENT_MAPPED_ADDR, 0 },
};

static const struct NpMatching2ElementSpec s_roomMemberDataInternalRequiredSpec[] = {
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ONLINE_NAME, 1 },
	{ NP_MATCHING2_ELEMENT_AVATAR_URL, 1 },
	{ SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID, 1 },
	{ NP_MATCHING2_ELEMENT_MAPPED_ADDR, 1 },
};

/* where a CreateJoinRoom reply goes */
struct CreateJoinRoomTarget {
	NpMatching2ServerData *targetSessionKey;
	NpMatching2ServerData *ticket;
	NpMatching2ServerData *targetData;
	struct NpMatching2RoomDataInternalElement *room;
	struct NpMatching2RoomMemberDataInternalElement *member;
};

int npMatching2DecodeCreateJoinRoomReply(const void *data, SceSize size,
	NpMatching2ServerData *targetSessionKey, NpMatching2ServerData *ticket,
	NpMatching2ServerData *targetData, struct NpMatching2RoomDataInternalElement *room,
	struct NpMatching2RoomMemberDataInternalElement *member)
{
	struct CreateJoinRoomTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.targetSessionKey = targetSessionKey;
	targetSessionKey->size = 0;
	ticket->size = 0;
	target.ticket = ticket;
	target.targetData = targetData;
	targetData->size = 0;
	target.room = room;
	sceClibMemset(room, 0, sizeof(*room));
	target.member = member;
	sceClibMemset(member, 0, sizeof(*member));
	ret = npMatching2DecodeElements(data, size, s_createJoinRoomReplySpec, 5,
		decodeCreateJoinRoomReplyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeRoomDataInternal(room);
	npMatching2FreeRoomMemberDataInternal(member);
	return ret;
}

void npMatching2FreeRoomBinAttrInternalArray(SceNpMatching2RoomBinAttrInternal *attr,
	SceUShort16 attrNum)
{
	SceUInt32 i;

	for (i = 0; i < attrNum; i++) {
		if (attr->data.ptr != NULL)
			npMatching2Free((void *)attr->data.ptr);
		attr->data.ptr = NULL;
		attr->data.size = 0;
		attr->updateMemberId = 0;
		attr->updateDate.tick = 0;
		attr++;
	}
}

void npMatching2FreeRoomDataInternal(struct NpMatching2RoomDataInternalElement *room)
{
	npMatching2FreeRoomBinAttrInternalArray(room->binAttr, SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM);
	if (room->groupConfig != NULL)
		npMatching2Free(room->groupConfig);
	room->groupConfig = NULL;
}

int npMatching2EncodeEnterRoomRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUShort16 notifyType, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	const NpMatching2ServerData *targetData, SceNpMatching2TeamId teamId,
	SceNpMatching2NatType natType, const SceNpMatching2BinAttr *memberBinAttr,
	const struct NpMatching2MappedAddrElement *mappedAddr,
	const SceNpMatching2SessionPassword *password, const SceNpMatching2GroupLabel *groupLabel,
	const NpMatching2ServerData *targetKey, const SceNpMatching2PresenceOptionData *optData,
	const SceNpOnlineId *blockedUser, SceUInt32 blockedUserNum)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	SceSize rest;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	value = notifyType;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_SESSION_DATA, sessionData->size, sessionData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA, keepAliveData->size, keepAliveData->data);
	if (ret < 0)
		return ret;
	p += ret;
	rest = size - (p - (SceUChar8 *)buf);
	if (targetData != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_TARGET_DATA,
			targetData->size, targetData->data);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_NOTIFY_TYPE, sizeof(value),
		&value);
	if (ret < 0)
		return ret;
	p += ret;
	rest = size - (p - (SceUChar8 *)buf);
	if (teamId != 0) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_TEAM_ID, sizeof(teamId),
			&teamId);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_NAT_TYPE, sizeof(natType),
		&natType);
	if (ret < 0)
		return ret;
	p += ret;
	rest = size - (p - (SceUChar8 *)buf);
	if (memberBinAttr != NULL) {
		ret = npMatching2EncodeBinAttrInternal(p, rest, memberBinAttr);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (mappedAddr != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_MAPPED_ADDR,
			mappedAddr->size, mappedAddr->data);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (password != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_PASSWORD,
			sizeof(*password), password);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	if (groupLabel != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_GROUP_LABEL,
			sizeof(*groupLabel), groupLabel);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_TARGET_KEY, targetKey->size,
		targetKey->data);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA,
			optData->len, optData->data);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (blockedUser != NULL && blockedUserNum != 0) {
		ret = npMatching2EncodeOnlineIds(p, size - length, NP_MATCHING2_ELEMENT_BLOCKED_USER,
			blockedUser, blockedUserNum);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = value;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_ENTER_ROOM, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_enterRoomReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 1 },
	{ NP_MATCHING2_ELEMENT_TARGET_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_DATA_INTERNAL, 1 },
	{ NP_MATCHING2_ELEMENT_LIST, 1 },
};

/* where an EnterRoom reply goes */
struct EnterRoomTarget {
	SceNpMatching2RoomMemberId *memberId;
	NpMatching2ServerData *targetSessionKey;
	NpMatching2ServerData *ticket;
	NpMatching2ServerData *targetData;
	struct NpMatching2RoomDataInternalElement *room;
	SceUShort16 *memberNum;
	struct NpMatching2RoomMemberDataInternalElement **member;
};

int npMatching2DecodeEnterRoomReply(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, NpMatching2ServerData *targetSessionKey,
	NpMatching2ServerData *ticket, NpMatching2ServerData *targetData,
	struct NpMatching2RoomDataInternalElement *room, SceUShort16 *memberNum,
	struct NpMatching2RoomMemberDataInternalElement **member)
{
	struct EnterRoomTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.targetSessionKey = targetSessionKey;
	targetSessionKey->size = 0;
	target.ticket = ticket;
	ticket->size = 0;
	target.targetData = targetData;
	targetData->size = 0;
	target.room = room;
	sceClibMemset(room, 0, sizeof(*room));
	target.memberNum = memberNum;
	*memberNum = 0;
	target.member = member;
	*member = NULL;
	ret = npMatching2DecodeElements(data, size, s_enterRoomReplySpec, 6,
		decodeEnterRoomReplyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeRoomDataInternal(room);
	if (*member != NULL)
		npMatching2FreeRoomMemberDataInternalArray(*member, *memberNum);
	*member = NULL;
	*memberNum = 0;
	return ret;
}

void npMatching2FreeRoomMemberDataInternalArray(struct NpMatching2RoomMemberDataInternalElement *member,
	SceUShort16 memberNum)
{
	SceUInt32 i;

	if (member == NULL)
		return;
	for (i = 0; i < memberNum; i++)
		npMatching2FreeRoomMemberDataInternal(&member[i]);
	npMatching2Free(member);
}

int npMatching2EncodeLeaveRoomRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUShort16 notifyType, SceUShort16 requestType, const NpMatching2ServerData *sessionKey,
	const SceNpMatching2PresenceOptionData *optData)
{
	union NpMatching2MessageUser user;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	length = NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (optData != NULL) {
		ret = npMatching2EncodeElement((SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE,
			size - NP_MATCHING2_REQUEST_HEADER_SIZE, NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA,
			optData->len, optData->data);
		if (ret < 0)
			return ret;
		length = ret + NP_MATCHING2_REQUEST_HEADER_SIZE;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_LEAVE_ROOM, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_leaveRoomReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 0 },
};

/* where a LeaveRoom reply goes */
struct LeaveRoomTarget {
	NpMatching2ServerData *ticket;
};

int npMatching2DecodeLeaveRoomReply(const void *data, SceSize size, NpMatching2ServerData *ticket)
{
	struct LeaveRoomTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.ticket = ticket;
	ticket->size = 0;
	return npMatching2DecodeElements(data, size, s_leaveRoomReplySpec, 1,
		decodeLeaveRoomReplyElement, &target);
}

int npMatching2EncodeGetRoomDataInternalRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const SceNpMatching2AttributeId *attrId,
	SceUInt32 attrIdNum)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeAttributeIds(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE, attrId,
		attrIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	user.half[1] = requestType;
	user.half[0] = notifyType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_ROOM_DATA_INTERNAL, 0, 0, requestId, &user,
		p - (SceUChar8 *)buf, sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = p - (SceUChar8 *)buf;
	return ret;
}

static const struct NpMatching2ElementSpec s_getRoomDataInternalReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_DATA_INTERNAL, 1 },
};

/* where a GetRoomDataInternal reply goes */
struct GetRoomDataInternalTarget {
	struct NpMatching2RoomDataInternalElement *room;
};

int npMatching2DecodeGetRoomDataInternalReply(const void *data, SceSize size,
	struct NpMatching2RoomDataInternalElement *room)
{
	struct GetRoomDataInternalTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.room = room;
	sceClibMemset(room, 0, sizeof(*room));
	ret = npMatching2DecodeElements(data, size, s_getRoomDataInternalReplySpec, 1,
		decodeGetRoomDataInternalReplyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeRoomDataInternal(room);
	return ret;
}

int npMatching2EncodeSetRoomDataInternalRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2FlagAttr flagFilter,
	SceNpMatching2FlagAttr flagAttr, const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
	const SceNpMatching2RoomPasswordSlotMask *passwordSlotMask,
	const struct NpMatching2RoomOptData *optData, SceUChar8 updateNotify,
	const SceNpMatching2RoomMemberId *ownerPrivilegeRank, SceUInt32 ownerPrivilegeRankNum)
{
	SceUChar8 notify = updateNotify;
	SceNpMatching2RoomPasswordSlotMask mask;
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	length = NP_MATCHING2_REQUEST_HEADER_SIZE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (flagFilter != 0) {
		ret = npMatching2EncodeFlagFilter(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE, flagFilter,
			NP_MATCHING2_ELEMENT_ROOM_FLAG_ATTR, flagAttr);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (binAttr != NULL && binAttrNum != 0) {
		ret = npMatching2EncodeMemberBinAttrsInternal(p, size - length, binAttr, binAttrNum);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (passwordSlotMask != NULL) {
		mask = sceNetNtohll(*passwordSlotMask);
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_PASSWORD_SLOT_MASK,
			sizeof(mask), &mask);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, size - length,
			NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA, optData->size, optData->data);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (notify != 0) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_UPDATE_NOTIFY,
			sizeof(notify), &notify);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (ownerPrivilegeRank != NULL && ownerPrivilegeRankNum != 0) {
		ret = npMatching2EncodeMemberIds(p, size - length, ownerPrivilegeRank,
			ownerPrivilegeRankNum);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_SET_ROOM_DATA_INTERNAL, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_setRoomDataInternalReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_UPDATE_DATE, 1 },
};

/* where a SetRoomDataInternal reply goes */
struct SetRoomDataInternalTarget {
	NpMatching2ServerData *ticket;
	SceRtcTick *updateDate;
};

int npMatching2DecodeSetRoomDataInternalReply(const void *data, SceSize size,
	NpMatching2ServerData *ticket, SceRtcTick *updateDate)
{
	struct SetRoomDataInternalTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.ticket = ticket;
	target.updateDate = updateDate;
	ticket->size = 0;
	return npMatching2DecodeElements(data, size, s_setRoomDataInternalReplySpec, 2,
		decodeSetRoomDataInternalReplyElement, &target);
}

int npMatching2EncodeSetRoomMemberDataInternalRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId memberId,
	SceNpMatching2FlagAttr flagFilter, SceNpMatching2FlagAttr flagAttr,
	SceNpMatching2TeamId teamId, SceNpMatching2NatType natType,
	const SceNpMatching2BinAttr *memberBinAttr, const struct NpMatching2MappedAddrElement *mappedAddr,
	SceUChar8 updateNotify)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	value = sceNetHtons(memberId);
	ret = npMatching2EncodeElement((SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE,
		size - NP_MATCHING2_REQUEST_HEADER_SIZE, NP_MATCHING2_ELEMENT_MEMBER_ID, sizeof(value),
		&value);
	if (ret < 0)
		return ret;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE + ret;
	length = ret + NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (flagFilter != 0) {
		ret = npMatching2EncodeFlagFilter(p, size - length, flagFilter,
			NP_MATCHING2_ELEMENT_MEMBER_FLAG_ATTR, flagAttr);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (teamId != 0) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_TEAM_ID,
			sizeof(teamId), &teamId);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (natType != 0) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_NAT_TYPE,
			sizeof(natType), &natType);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (memberBinAttr != NULL) {
		ret = npMatching2EncodeBinAttrInternal(p, size - length, memberBinAttr);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (mappedAddr != NULL) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_MAPPED_ADDR,
			mappedAddr->size, mappedAddr->data);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (updateNotify != 0) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_UPDATE_NOTIFY,
			sizeof(updateNotify), &updateNotify);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_SET_ROOM_MEMBER_DATA_INTERNAL, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_setRoomMemberDataInternalReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_UPDATE_DATE, 1 },
};

/* where a SetRoomMemberDataInternal reply goes */
struct SetRoomMemberDataInternalTarget {
	SceRtcTick *updateDate;
};

int npMatching2DecodeSetRoomMemberDataInternalReply(const void *data, SceSize size,
	SceRtcTick *updateDate)
{
	struct SetRoomMemberDataInternalTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.updateDate = updateDate;
	return npMatching2DecodeElements(data, size, s_setRoomMemberDataInternalReplySpec, 1,
		decodeSetRoomMemberDataInternalReplyElement, &target);
}

int npMatching2EncodeGetRoomMemberDataInternalRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId memberId,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	value = sceNetHtons(memberId);
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_MEMBER_ID, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeAttributeIds(p, size - (p - (SceUChar8 *)buf), attrId, attrIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_ROOM_MEMBER_DATA_INTERNAL, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_getRoomMemberDataInternalReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL, 1 },
};

/* where a GetRoomMemberDataInternal reply goes */
struct GetRoomMemberDataInternalTarget {
	struct NpMatching2RoomMemberDataInternalElement *member;
};

int npMatching2DecodeGetRoomMemberDataInternalReply(const void *data, SceSize size,
	struct NpMatching2RoomMemberDataInternalElement *member)
{
	struct GetRoomMemberDataInternalTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.member = member;
	sceClibMemset(member, 0, sizeof(*member));
	ret = npMatching2DecodeElements(data, size, s_getRoomMemberDataInternalReplySpec, 1,
		decodeGetRoomMemberDataInternalReplyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeRoomMemberDataInternal(member);
	return ret;
}

void npMatching2FreeRoomMemberDataInternal(struct NpMatching2RoomMemberDataInternalElement *member)
{
	npMatching2FreeRoomMemberBinAttrInternalArray(&member->binAttr, 1);
}

int npMatching2EncodeSendRoomChatMessageRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const void *destination, const void *msg,
	SceUShort16 msgLen, const struct NpMatching2OptionElement *option)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	SceSize rest;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	rest = size - NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (destination != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION,
			NP_MATCHING2_ROOM_MESSAGE_DESTINATION_SIZE, destination);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_MESSAGE, msgLen, msg);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (option != NULL) {
		ret = npMatching2EncodeOption(p, size - length, option);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_SEND_ROOM_CHAT_MESSAGE, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_sendRoomChatMessageReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION, 1 },
	{ NP_MATCHING2_ELEMENT_MESSAGE_FILTERED, 1 },
};

/* where a SendRoomChatMessage reply goes */
struct SendRoomChatMessageTarget {
	void *destination;
	bool *filtered;
};

int npMatching2DecodeSendRoomChatMessageReply(const void *data, SceSize size, void *destination,
	bool *filtered)
{
	struct SendRoomChatMessageTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.destination = destination;
	target.filtered = filtered;
	ret = npMatching2DecodeElements(data, size, s_sendRoomChatMessageReplySpec, 2,
		decodeSendRoomChatMessageReplyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_roomChatMessageNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION, 0 },
	{ NP_MATCHING2_ELEMENT_MESSAGE, 1 },
	{ NP_MATCHING2_ELEMENT_OPTION, 0 },
	{ NP_MATCHING2_ELEMENT_MESSAGE_FILTERED, 1 },
};

/* where a room chat message goes */
struct RoomChatMessageTarget {
	SceNpMatching2RoomMemberId *memberId;
	void *destination;
	int *withDestination;
	void **msg;
	SceSize *msgLen;
	struct NpMatching2OptionElement *option;
	bool *filtered;
};

int npMatching2DecodeRoomChatMessageNotify(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, void *destination, int *withDestination, void **msg,
	SceSize *msgLen, struct NpMatching2OptionElement *option, bool *filtered)
{
	struct RoomChatMessageTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.destination = destination;
	target.withDestination = withDestination;
	*withDestination = 0;
	target.msg = msg;
	*msg = NULL;
	target.msgLen = msgLen;
	*msgLen = 0;
	target.option = option;
	sceClibMemset(option, 0, sizeof(*option));
	target.filtered = filtered;
	ret = npMatching2DecodeElements(data, size, s_roomChatMessageNotifySpec, 5,
		decodeRoomChatMessageNotifyElement, &target);
	if (ret >= 0)
		return 0;
	if (*msg != NULL)
		npMatching2Free(*msg);
	*msg = NULL;
	*msgLen = 0;
	return ret;
}

int npMatching2EncodeSendRoomMessageRequest(void *buf, SceSize size, bool flag,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, const void *destination, const void *msg,
	SceUShort16 msgLen, const struct NpMatching2OptionElement *option)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	SceSize rest;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	rest = size - NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (destination != NULL) {
		ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION,
			NP_MATCHING2_ROOM_MESSAGE_DESTINATION_SIZE, destination);
		if (ret < 0)
			return ret;
		p += ret;
		rest = size - (p - (SceUChar8 *)buf);
	}
	ret = npMatching2EncodeElement(p, rest, NP_MATCHING2_ELEMENT_ROOM_MESSAGE, msgLen, msg);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (option != NULL) {
		ret = npMatching2EncodeOption(p, size - length, option);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_SEND_ROOM_MESSAGE, flag, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_sendRoomMessageReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION, 1 },
};

/* where a SendRoomMessage reply goes */
struct SendRoomMessageTarget {
	void *destination;
};

int npMatching2DecodeSendRoomMessageReply(const void *data, SceSize size, void *destination)
{
	struct SendRoomMessageTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.destination = destination;
	ret = npMatching2DecodeElements(data, size, s_sendRoomMessageReplySpec, 1,
		decodeSendRoomMessageReplyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_roomMessageNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION, 0 },
	{ NP_MATCHING2_ELEMENT_ROOM_MESSAGE, 1 },
	{ NP_MATCHING2_ELEMENT_OPTION, 0 },
};

/* where a room message goes */
struct RoomMessageTarget {
	SceNpMatching2RoomMemberId *memberId;
	void *destination;
	int *withDestination;
	void **msg;
	SceSize *msgLen;
	struct NpMatching2OptionElement *option;
};

int npMatching2DecodeRoomMessageNotify(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, void *destination, int *withDestination, void **msg,
	SceSize *msgLen, struct NpMatching2OptionElement *option)
{
	struct RoomMessageTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.destination = destination;
	target.withDestination = withDestination;
	*withDestination = 0;
	target.msg = msg;
	*msg = NULL;
	target.msgLen = msgLen;
	*msgLen = 0;
	target.option = option;
	sceClibMemset(option, 0, sizeof(*option));
	ret = npMatching2DecodeElements(data, size, s_roomMessageNotifySpec, 4,
		decodeRoomMessageNotifyElement, &target);
	if (ret >= 0)
		return 0;
	if (*msg != NULL)
		npMatching2Free(*msg);
	*msg = NULL;
	*msgLen = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_roomMemberJoinedNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_GROUP_CONFIG, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
};

/* where a member joined notification goes */
struct RoomMemberJoinedTarget {
	struct NpMatching2RoomMemberDataInternalElement *member;
	NpMatching2ServerData *ticket;
	struct NpMatching2GroupConfigElement *groupConfig;
	int *withGroupConfig;
	SceNpMatching2PresenceOptionData *optData;
};

int npMatching2DecodeRoomMemberJoinedNotify(const void *data, SceSize size,
	struct NpMatching2RoomMemberDataInternalElement *member, NpMatching2ServerData *ticket,
	struct NpMatching2GroupConfigElement *groupConfig, int *withGroupConfig,
	SceNpMatching2PresenceOptionData *optData)
{
	struct RoomMemberJoinedTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.member = member;
	sceClibMemset(member, 0, sizeof(*member));
	target.ticket = ticket;
	ticket->size = 0;
	target.groupConfig = groupConfig;
	target.withGroupConfig = withGroupConfig;
	*withGroupConfig = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	ret = npMatching2DecodeElements(data, size, s_roomMemberJoinedNotifySpec, 4,
		decodeRoomMemberJoinedNotifyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeRoomMemberDataInternal(member);
	return ret;
}

static const struct NpMatching2ElementSpec s_roomMemberDataInternalUpdatedNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_FLAG_FILTER, 0 },
	{ NP_MATCHING2_ELEMENT_TEAM_ID, 0 },
	{ NP_MATCHING2_ELEMENT_NAT_TYPE, 0 },
	{ SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID, 0 },
	{ NP_MATCHING2_ELEMENT_MAPPED_ADDR, 0 },
};

/* where a member's data updated notification goes */
struct RoomMemberDataInternalUpdatedTarget {
	SceNpMatching2RoomMemberId *memberId;
	SceNpMatching2FlagAttr *flagFilter;
	SceNpMatching2FlagAttr *flagAttr;
	SceNpMatching2TeamId *teamId;
	SceNpMatching2NatType *natType;
	SceNpMatching2RoomMemberBinAttrInternal *binAttr;
	SceUShort16 *binAttrNum;
	struct NpMatching2MappedAddrElement *mappedAddr;
};

int npMatching2DecodeRoomMemberDataInternalUpdatedNotify(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, SceNpMatching2FlagAttr *flagFilter,
	SceNpMatching2FlagAttr *flagAttr, SceNpMatching2TeamId *teamId,
	SceNpMatching2NatType *natType, SceNpMatching2RoomMemberBinAttrInternal *binAttr,
	SceUShort16 *binAttrNum, struct NpMatching2MappedAddrElement *mappedAddr)
{
	struct RoomMemberDataInternalUpdatedTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.flagFilter = flagFilter;
	*flagFilter = 0;
	target.flagAttr = flagAttr;
	target.teamId = teamId;
	*teamId = 0;
	target.natType = natType;
	*natType = 0;
	target.binAttr = binAttr;
	sceClibMemset(binAttr, 0, sizeof(*binAttr));
	target.binAttrNum = binAttrNum;
	target.mappedAddr = mappedAddr;
	mappedAddr->size = 0;
	ret = npMatching2DecodeElements(data, size, s_roomMemberDataInternalUpdatedNotifySpec, 6,
		decodeRoomMemberDataInternalUpdatedNotifyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeRoomMemberBinAttrInternalArray(binAttr, 1);
	return ret;
}

void npMatching2FreeRoomMemberBinAttrInternalArray(SceNpMatching2RoomMemberBinAttrInternal *attr,
	SceUInt32 attrNum)
{
	SceUInt32 i;

	if (attr == NULL)
		return;
	for (i = 0; i < attrNum; i++) {
		if (attr->data.ptr != NULL)
			npMatching2Free((void *)attr->data.ptr);
		attr->data.ptr = NULL;
		attr->data.size = 0;
		attr->updateDate.tick = 0;
		attr++;
	}
}

static const struct NpMatching2ElementSpec s_roomDataInternalUpdatedNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_FLAG_FILTER, 0 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID, 0 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID, 0 },
	{ NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA, 0 },
	{ NP_MATCHING2_ELEMENT_PASSWORD_SLOT_MASK, 0 },
};

/* where a room data updated notification goes */
struct RoomDataInternalUpdatedTarget {
	NpMatching2ServerData *ticket;
	SceNpMatching2FlagAttr *flagFilter;
	SceNpMatching2FlagAttr *flagAttr;
	SceUShort16 attrNum;
	SceNpMatching2RoomBinAttrInternal *attr;
	SceUShort16 *binAttrNum;
	SceNpMatching2RoomBinAttrInternal **updated;
	SceUShort16 *updatedNum;
	struct NpMatching2RoomOptData *optData;
	int *withOptData;
	SceNpMatching2RoomPasswordSlotMask *passwordSlotMask;
	int *withPasswordSlotMask;
};

int npMatching2DecodeRoomDataInternalUpdatedNotify(const void *data, SceSize size,
	NpMatching2ServerData *ticket, SceNpMatching2FlagAttr *flagFilter,
	SceNpMatching2FlagAttr *flagAttr, SceUShort16 attrNum, SceNpMatching2RoomBinAttrInternal *attr,
	SceUShort16 *binAttrNum, SceNpMatching2RoomBinAttrInternal **updated,
	SceUShort16 *updatedNum, struct NpMatching2RoomOptData *optData, int *withOptData,
	SceNpMatching2RoomPasswordSlotMask *passwordSlotMask, int *withPasswordSlotMask)
{
	struct RoomDataInternalUpdatedTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.ticket = ticket;
	target.flagFilter = flagFilter;
	target.flagAttr = flagAttr;
	target.attrNum = attrNum;
	target.attr = attr;
	target.binAttrNum = binAttrNum;
	target.updated = updated;
	target.updatedNum = updatedNum;
	target.optData = optData;
	target.withOptData = withOptData;
	target.passwordSlotMask = passwordSlotMask;
	target.withPasswordSlotMask = withPasswordSlotMask;
	if (withOptData != NULL)
		*withOptData = 0;
	if (withPasswordSlotMask != NULL)
		*withPasswordSlotMask = 0;
	ret = npMatching2DecodeElements(data, size, s_roomDataInternalUpdatedNotifySpec, 6,
		decodeRoomDataInternalUpdatedNotifyElement, &target);
	if (ret >= 0)
		return 0;
	npMatching2FreeRoomBinAttrInternalArray(attr, attrNum);
	return ret;
}

static const struct NpMatching2ElementSpec s_roomMemberLeftNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_EVENT_CAUSE, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
	{ NP_MATCHING2_ELEMENT_GROUP_CONFIG, 0 },
};

/* where a member left notification goes */
struct RoomMemberLeftTarget {
	SceNpMatching2RoomMemberId *memberId;
	SceNpId *npId;
	SceNpMatching2EventCause *cause;
	NpMatching2ServerData *ticket;
	SceNpMatching2PresenceOptionData *optData;
	struct NpMatching2GroupConfigElement *groupConfig;
	int *withGroupConfig;
};

int npMatching2DecodeRoomMemberLeftNotify(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, SceNpId *npId, SceNpMatching2EventCause *cause,
	NpMatching2ServerData *ticket, SceNpMatching2PresenceOptionData *optData,
	struct NpMatching2GroupConfigElement *groupConfig, int *withGroupConfig)
{
	struct RoomMemberLeftTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.npId = npId;
	target.cause = cause;
	target.ticket = ticket;
	ticket->size = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	target.groupConfig = groupConfig;
	target.withGroupConfig = withGroupConfig;
	*withGroupConfig = 0;
	return npMatching2DecodeElements(data, size, s_roomMemberLeftNotifySpec, 6,
		decodeRoomMemberLeftNotifyElement, &target);
}

int npMatching2EncodeGrantRoomOwnerRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId newOwner,
	const SceNpMatching2PresenceOptionData *optData)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	value = sceNetHtons(newOwner);
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_MEMBER_ID, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	length = p - (SceUChar8 *)buf;
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA,
			optData->len, optData->data);
		if (ret < 0)
			return ret;
		length = p + ret - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GRANT_ROOM_OWNER, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2DecodeGrantRoomOwnerReply(void)
{
	return 0;
}

int npMatching2EncodeKickoutRoomMemberRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUShort16 notifyType, SceUShort16 requestType,
	const NpMatching2ServerData *sessionKey, SceNpMatching2RoomMemberId target,
	SceNpMatching2BlockKickFlag blockKickFlag, int withBlockKickFlag,
	const SceNpMatching2PresenceOptionData *optData)
{
	union NpMatching2MessageUser user;
	SceUShort16 value;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	value = sceNetHtons(target);
	ret = npMatching2EncodeElement((SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE,
		size - NP_MATCHING2_REQUEST_HEADER_SIZE, NP_MATCHING2_ELEMENT_MEMBER_ID, sizeof(value),
		&value);
	if (ret < 0)
		return ret;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE + ret;
	length = ret + NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (withBlockKickFlag == 1) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_BLOCK_KICK_FLAG,
			sizeof(blockKickFlag), &blockKickFlag);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA,
			optData->len, optData->data);
		if (ret < 0)
			return ret;
		length = p + ret - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.half[0] = notifyType;
	user.half[1] = requestType;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_KICKOUT_ROOM_MEMBER, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2DecodeKickoutRoomMemberReply(void)
{
	return 0;
}

static const struct NpMatching2ElementSpec s_roomOwnerChangedNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_ID, 1 },
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_EVENT_CAUSE, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_ROOM_PASSWORD, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
};

/* where an owner changed notification goes: the new owner, and the room's password for it */
struct RoomOwnerChangedTarget {
	SceNpMatching2RoomMemberId *memberId;
	SceNpId *npId;
	SceNpMatching2EventCause *cause;
	NpMatching2ServerData *ticket;
	SceNpMatching2SessionPassword *password;
	int *withPassword;
	SceNpMatching2PresenceOptionData *optData;
};

int npMatching2DecodeRoomOwnerChangedNotify(const void *data, SceSize size,
	SceNpMatching2RoomMemberId *memberId, SceNpId *npId, SceNpMatching2EventCause *cause,
	NpMatching2ServerData *ticket, SceNpMatching2SessionPassword *password, int *withPassword,
	SceNpMatching2PresenceOptionData *optData)
{
	struct RoomOwnerChangedTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberId = memberId;
	target.npId = npId;
	target.cause = cause;
	target.ticket = ticket;
	ticket->size = 0;
	target.password = password;
	target.withPassword = withPassword;
	*withPassword = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	ret = npMatching2DecodeElements(data, size, s_roomOwnerChangedNotifySpec, 6,
		decodeRoomOwnerChangedNotifyElement, &target);
	if (ret >= 0)
		ret = 0;
	return ret;
}

static const struct NpMatching2ElementSpec s_roomDestroyedNotifySpec[] = {
	{ NP_MATCHING2_ELEMENT_EVENT_CAUSE, 1 },
	{ NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, 0 },
	{ NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA, 0 },
};

/* where a room destroyed notification goes */
struct RoomDestroyedTarget {
	SceNpMatching2EventCause *cause;
	NpMatching2ServerData *ticket;
	SceNpMatching2PresenceOptionData *optData;
};

int npMatching2DecodeRoomDestroyedNotify(const void *data, SceSize size,
	SceNpMatching2EventCause *cause, NpMatching2ServerData *ticket,
	SceNpMatching2PresenceOptionData *optData)
{
	struct RoomDestroyedTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.cause = cause;
	target.ticket = ticket;
	ticket->size = 0;
	target.optData = optData;
	sceClibMemset(optData, 0, sizeof(*optData));
	return npMatching2DecodeElements(data, size, s_roomDestroyedNotifySpec, 3,
		decodeRoomDestroyedNotifyElement, &target);
}

/*
 * an attribute into the slot of its id, or the first free one: the member who set it, its date
 * and its data; with updated, a pointer to the slot into the first free one of updated
 */
static int decodeRoomBinAttrInternal(SceUShort16 id, const void *data, SceUShort16 size,
	SceUShort16 attrNum, SceNpMatching2RoomBinAttrInternal *attr, SceUShort16 *binAttrNum,
	SceNpMatching2RoomBinAttrInternal **updated, SceUShort16 *updatedNum)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceNpMatching2RoomBinAttrInternal *slot;
	SceUInt32 i;
	SceUInt32 j;
	int ret = 0;

	for (i = 0; i < attrNum; i++) {
		if (attr[i].data.id == id)
			break;
		if (attr[i].data.id == 0)
			break;
	}
	if (i == attrNum)
		return ret;
	slot = &attr[i];
	sceClibMemcpy_safe(&slot->updateMemberId, p, sizeof(slot->updateMemberId));
	slot->updateMemberId = sceNetNtohs(slot->updateMemberId);
	p += sizeof(slot->updateMemberId);
	ret = npMatching2DecodeDate(p, size - sizeof(slot->updateMemberId), &slot->updateDate);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2DecodeBlob(p, size - (p - (const SceUChar8 *)data), (void **)&slot->data.ptr,
		&slot->data.size);
	if (ret < 0)
		return ret;
	p += ret;
	if (slot->data.id == 0) {
		slot->data.id = id;
		(*binAttrNum)++;
	}
	if (updated != NULL) {
		for (j = 0; j < attrNum; j++) {
			if (updated[j] == NULL)
				break;
		}
		if (j == attrNum)
			return NP_MATCHING2_ERROR_NULL_OUTPUT;
		updated[j] = &attr[i];
		if (updatedNum != NULL)
			(*updatedNum)++;
	}
	return p - (const SceUChar8 *)data;
}

static int decodeRoomGroupConfig(SceUShort16 type, const void *data, SceUShort16 size,
	void *item, void *arg)
{
	struct NpMatching2GroupConfigElement *config = (struct NpMatching2GroupConfigElement *)item;
	const SceUChar8 *p = (const SceUChar8 *)data;

	sceClibMemcpy_safe(&config->slotNum, p, sizeof(config->slotNum));
	sceClibMemcpy_safe(&config->withPassword, p + 1, sizeof(config->withPassword));
	sceClibMemcpy_safe(&config->label, p + 2, sizeof(config->label));
	return sizeof(*config);
}

static int decodeRoomDataInternalElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct NpMatching2RoomDataInternalElement *room =
		(struct NpMatching2RoomDataInternalElement *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	struct NpMatching2GroupConfigElement *groupConfig = NULL;
	SceUShort16 type;
	SceUShort16 num;
	int ret;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_LIST:
		sceClibMemcpy_safe(&type, p, sizeof(type));
		type = sceNetNtohs(type) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&num, p + sizeof(type), sizeof(num));
		num = sceNetNtohs(num);
		ret = 0;
		if (type == NP_MATCHING2_ELEMENT_GROUP_CONFIG) {
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_GROUP_CONFIG, p + 4,
				size - 4, num, (void **)&groupConfig,
				num * sizeof(struct NpMatching2GroupConfigElement), decodeRoomGroupConfig, NULL);
			room->groupConfig = groupConfig;
			if (ret >= 0)
				room->groupConfigNum = ret;
		}
		break;
	case NP_MATCHING2_ELEMENT_ROOM_GROUP:
		sceClibMemcpy_safe(room->group, data, size);
		ret = 0;
		break;
	case SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID:
	case SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID:
		ret = decodeRoomBinAttrInternal(spec->type, data, size,
			SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM, room->binAttr, &room->binAttrNum, NULL,
			NULL);
		break;
	case NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA:
		sceClibMemcpy_safe(room->optData.data, data, size);
		room->optData.size = size;
		ret = 0;
		break;
	default:
		ret = 0;
		break;
	}
	return ret;
}

/* a room's data as it is on the wire, before its elements */
#define ROOM_DATA_INTERNAL_SIZE	32

static int decodeRoomDataInternal(const void *data, SceUShort16 size,
	struct NpMatching2RoomDataInternalElement *room, int required)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	const struct NpMatching2ElementSpec *spec;
	int ret;

	sceClibMemcpy_safe(&room->notifyType, p, sizeof(room->notifyType));
	sceClibMemcpy_safe(&room->flagAttr, p + 2, sizeof(room->flagAttr));
	room->flagAttr = sceNetNtohl(room->flagAttr);
	sceClibMemcpy_safe(&room->maxSlot, p + 6, sizeof(room->maxSlot));
	room->maxSlot = sceNetNtohs(room->maxSlot);
	sceClibMemcpy_safe(room->slot, p + 8, sizeof(room->slot));
	sceClibMemcpy_safe(&room->passwordSlotMask, p + 24, sizeof(room->passwordSlotMask));
	room->passwordSlotMask = sceNetNtohll(room->passwordSlotMask);
	spec = s_roomDataInternalSpec;
	if (required == 1)
		spec = s_roomDataInternalRequiredSpec;
	ret = npMatching2DecodeElements(p + ROOM_DATA_INTERNAL_SIZE, size - ROOM_DATA_INTERNAL_SIZE,
		spec, 5, decodeRoomDataInternalElement, room);
	if (ret >= 0)
		ret += ROOM_DATA_INTERNAL_SIZE;
	return ret;
}

static int decodeRoomMemberBinAttrInternal(const void *data, SceUShort16 size,
	const SceUChar8 *p, SceUShort16 id, SceNpMatching2RoomMemberBinAttrInternal *attr,
	SceUShort16 *binAttrNum)
{
	int ret = 0;

	if (attr->data.ptr != NULL)
		return ret;
	attr->data.id = id;
	ret = npMatching2DecodeDate(p, size - (p - (const SceUChar8 *)data), &attr->updateDate);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2DecodeBlob(p, size - (p - (const SceUChar8 *)data), (void **)&attr->data.ptr,
		&attr->data.size);
	if (ret >= 0 && binAttrNum != NULL)
		(*binAttrNum)++;
	return ret;
}

static int decodeRoomMemberDataInternalElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct NpMatching2RoomMemberDataInternalElement *member =
		(struct NpMatching2RoomMemberDataInternalElement *)arg;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_MAPPED_ADDR:
		sceClibMemcpy_safe(member->mappedAddr.data, data, size);
		member->mappedAddr.size = size;
		break;
	case SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID:
		return decodeRoomMemberBinAttrInternal(data, size, (const SceUChar8 *)data,
			SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID, &member->binAttr, NULL);
	case NP_MATCHING2_ELEMENT_NP_ID:
		return npMatching2DecodeNpId(data, size, &member->npId);
	}
	return 0;
}

static int decodeRoomMemberDataInternal(const void *data, SceUShort16 size,
	struct NpMatching2RoomMemberDataInternalElement *member, int required)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	const struct NpMatching2ElementSpec *spec;
	int ret;

	sceClibMemcpy_safe(&member->memberId, p, sizeof(member->memberId));
	member->memberId = sceNetNtohs(member->memberId);
	p += sizeof(member->memberId);
	ret = npMatching2DecodeDate(p, size - sizeof(member->memberId), &member->joinDate);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemcpy_safe(&member->flagAttr, p, sizeof(member->flagAttr));
	member->flagAttr = sceNetNtohl(member->flagAttr);
	sceClibMemcpy_safe(&member->teamId, p + 4, sizeof(member->teamId));
	sceClibMemcpy_safe(&member->natType, p + 5, sizeof(member->natType));
	p += 6;
	spec = s_roomMemberDataInternalSpec;
	if (required == 1)
		spec = s_roomMemberDataInternalRequiredSpec;
	ret = npMatching2DecodeElements(p, size - (p - (const SceUChar8 *)data), spec, 5,
		decodeRoomMemberDataInternalElement, member);
	if (ret >= 0)
		ret = p + ret - (const SceUChar8 *)data;
	return ret;
}

static int decodeCreateJoinRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct CreateJoinRoomTarget *target = (struct CreateJoinRoomTarget *)arg;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_DATA_INTERNAL:
		return decodeRoomDataInternal(data, size, target->room, 1);
	case NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL:
		return decodeRoomMemberDataInternal(data, size, target->member, 1);
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY:
		sceClibMemcpy_safe(target->targetSessionKey->data, data, size);
		target->targetSessionKey->size = size;
		break;
	case NP_MATCHING2_ELEMENT_TARGET_DATA:
		sceClibMemcpy_safe(target->targetData->data, data, size);
		target->targetData->size = size;
		break;
	}
	return 0;
}

static int decodeRoomMemberDataInternalItem(SceUShort16 type, const void *data,
	SceUShort16 size, void *item, void *arg)
{
	int ret;

	ret = decodeRoomMemberDataInternal(data, size,
		(struct NpMatching2RoomMemberDataInternalElement *)item, *(int *)arg);
	if (ret >= 0)
		return sizeof(struct NpMatching2RoomMemberDataInternalElement);
	return ret;
}

static int decodeEnterRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct EnterRoomTarget *target = (struct EnterRoomTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	int required = 1;
	SceUShort16 type;
	SceUShort16 num;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_DATA_INTERNAL:
		ret = decodeRoomDataInternal(data, size, target->room, 1);
		break;
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_TARGET_SESSION_KEY:
		sceClibMemcpy_safe(target->targetSessionKey->data, data, size);
		target->targetSessionKey->size = size;
		break;
	case NP_MATCHING2_ELEMENT_TARGET_DATA:
		sceClibMemcpy_safe(target->targetData->data, data, size);
		target->targetData->size = size;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	case NP_MATCHING2_ELEMENT_LIST:
		sceClibMemcpy_safe(&type, p, sizeof(type));
		type = sceNetNtohs(type) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&num, p + sizeof(type), sizeof(num));
		num = sceNetNtohs(num);
		if (type == NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL) {
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL,
				p + 4, size - 4, num, (void **)target->member,
				num * sizeof(struct NpMatching2RoomMemberDataInternalElement),
				decodeRoomMemberDataInternalItem, &required);
			if (ret >= 0)
				*target->memberNum = ret;
		}
		break;
	}
	return ret;
}

static int decodeLeaveRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct LeaveRoomTarget *target = (struct LeaveRoomTarget *)arg;

	if (spec->type == NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET) {
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
	}
	return 0;
}

static int decodeGetRoomDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct GetRoomDataInternalTarget *target = (struct GetRoomDataInternalTarget *)arg;
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_ROOM_DATA_INTERNAL)
		return decodeRoomDataInternal(data, size, target->room, 0);
	return ret;
}

static int decodeSetRoomDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct SetRoomDataInternalTarget *target = (struct SetRoomDataInternalTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_UPDATE_DATE:
		ret = npMatching2DecodeDate(data, size, target->updateDate);
		break;
	}
	return ret;
}

static int decodeSetRoomMemberDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct SetRoomMemberDataInternalTarget *target =
		(struct SetRoomMemberDataInternalTarget *)arg;
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_UPDATE_DATE)
		return npMatching2DecodeDate(data, size, target->updateDate);
	return ret;
}

static int decodeGetRoomMemberDataInternalReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct GetRoomMemberDataInternalTarget *target =
		(struct GetRoomMemberDataInternalTarget *)arg;
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL) {
		sceClibMemset(target->member, 0, sizeof(*target->member));
		return decodeRoomMemberDataInternal(data, size, target->member, 0);
	}
	return ret;
}

static int decodeSendRoomChatMessageReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct SendRoomChatMessageTarget *target = (struct SendRoomChatMessageTarget *)arg;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION:
		sceClibMemcpy_safe(target->destination, data, size);
		break;
	case NP_MATCHING2_ELEMENT_MESSAGE_FILTERED:
		sceClibMemcpy_safe(target->filtered, data, size);
		break;
	}
	return 0;
}

static int decodeRoomChatMessageNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomChatMessageTarget *target = (struct RoomChatMessageTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_MESSAGE_FILTERED:
		sceClibMemcpy_safe(target->filtered, data, size);
		break;
	case NP_MATCHING2_ELEMENT_OPTION:
		return npMatching2DecodeOption(data, size, target->option);
	case NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION:
		sceClibMemcpy_safe(target->destination, data, size);
		*target->withDestination = 1;
		break;
	case NP_MATCHING2_ELEMENT_MESSAGE:
		if (size == 0) {
			*target->msg = NULL;
			*target->msgLen = 0;
			break;
		}
		*target->msg = npMatching2Malloc(size);
		if (*target->msg == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		sceClibMemcpy_safe(*target->msg, data, size);
		*target->msgLen = size;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	}
	return ret;
}

static int decodeSendRoomMessageReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct SendRoomMessageTarget *target = (struct SendRoomMessageTarget *)arg;

	if (spec->type == NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION)
		sceClibMemcpy_safe(target->destination, data, size);
	return 0;
}

static int decodeRoomMessageNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomMessageTarget *target = (struct RoomMessageTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_OPTION:
		return npMatching2DecodeOption(data, size, target->option);
	case NP_MATCHING2_ELEMENT_ROOM_MESSAGE_DESTINATION:
		sceClibMemcpy_safe(target->destination, data, size);
		*target->withDestination = 1;
		break;
	case NP_MATCHING2_ELEMENT_ROOM_MESSAGE:
		if (size == 0) {
			*target->msg = NULL;
			*target->msgLen = 0;
			break;
		}
		*target->msg = npMatching2Malloc(size);
		if (*target->msg == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		sceClibMemcpy_safe(*target->msg, data, size);
		*target->msgLen = size;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	}
	return ret;
}

static int decodeRoomMemberJoinedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomMemberJoinedTarget *target = (struct RoomMemberJoinedTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_INTERNAL:
		sceClibMemset(target->member, 0, sizeof(*target->member));
		ret = decodeRoomMemberDataInternal(data, size, target->member, 1);
		break;
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_GROUP_CONFIG:
		ret = npMatching2DecodeGroupConfig(data, size, target->groupConfig);
		if (ret >= 0)
			*target->withGroupConfig = 1;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	}
	return ret;
}

static int decodeRoomMemberDataInternalUpdatedNotifyElement(
	const struct NpMatching2ElementSpec *spec, const void *data, SceUShort16 size, void *arg)
{
	struct RoomMemberDataInternalUpdatedTarget *target =
		(struct RoomMemberDataInternalUpdatedTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	case NP_MATCHING2_ELEMENT_FLAG_FILTER:
		ret = npMatching2DecodeFlagFilter(data, size, NP_MATCHING2_ELEMENT_MEMBER_FLAG_ATTR,
			target->flagFilter, target->flagAttr);
		break;
	case NP_MATCHING2_ELEMENT_TEAM_ID:
		sceClibMemcpy_safe(target->teamId, data, size);
		break;
	case NP_MATCHING2_ELEMENT_NAT_TYPE:
		sceClibMemcpy_safe(target->natType, data, size);
		break;
	case SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID:
		ret = decodeRoomMemberBinAttrInternal(data, size, (const SceUChar8 *)data, spec->type,
			target->binAttr, target->binAttrNum);
		break;
	case NP_MATCHING2_ELEMENT_MAPPED_ADDR:
		sceClibMemcpy_safe(target->mappedAddr->data, data, size);
		target->mappedAddr->size = size;
		break;
	}
	return ret;
}

static int decodeRoomDataInternalUpdatedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomDataInternalUpdatedTarget *target = (struct RoomDataInternalUpdatedTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_FLAG_FILTER:
		ret = npMatching2DecodeFlagFilter(data, size, NP_MATCHING2_ELEMENT_ROOM_FLAG_ATTR,
			target->flagFilter, target->flagAttr);
		break;
	case SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID:
	case SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID:
		ret = decodeRoomBinAttrInternal(spec->type, data, size, target->attrNum, target->attr,
			target->binAttrNum, target->updated, target->updatedNum);
		break;
	case NP_MATCHING2_ELEMENT_ROOM_INTERNAL_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->size = size;
		if (target->withOptData != NULL)
			*target->withOptData = 1;
		break;
	case NP_MATCHING2_ELEMENT_PASSWORD_SLOT_MASK:
		sceClibMemcpy_safe(target->passwordSlotMask, data, size);
		*target->passwordSlotMask = sceNetNtohll(*target->passwordSlotMask);
		if (target->withPasswordSlotMask != NULL)
			*target->withPasswordSlotMask = 1;
		break;
	}
	return ret;
}

static int decodeRoomMemberLeftNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomMemberLeftTarget *target = (struct RoomMemberLeftTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_EVENT_CAUSE:
		sceClibMemcpy_safe(target->cause, data, size);
		break;
	case NP_MATCHING2_ELEMENT_GROUP_CONFIG:
		ret = npMatching2DecodeGroupConfig(data, size, target->groupConfig);
		if (ret >= 0)
			*target->withGroupConfig = 1;
		break;
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	case NP_MATCHING2_ELEMENT_NP_ID:
		return npMatching2DecodeNpId(data, size, target->npId);
	}
	return ret;
}

static int decodeRoomOwnerChangedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomOwnerChangedTarget *target = (struct RoomOwnerChangedTarget *)arg;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_EVENT_CAUSE:
		sceClibMemcpy_safe(target->cause, data, size);
		break;
	case NP_MATCHING2_ELEMENT_ROOM_PASSWORD:
		if (size != 0) {
			sceClibMemcpy_safe(target->password, data, size);
			*target->withPassword = 1;
		}
		break;
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_ID:
		sceClibMemcpy_safe(target->memberId, data, size);
		*target->memberId = sceNetNtohs(*target->memberId);
		break;
	case NP_MATCHING2_ELEMENT_NP_ID:
		return npMatching2DecodeNpId(data, size, target->npId);
	}
	return ret;
}

static int decodeRoomDestroyedNotifyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomDestroyedTarget *target = (struct RoomDestroyedTarget *)arg;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_EVENT_CAUSE:
		sceClibMemcpy_safe(target->cause, data, size);
		break;
	case NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET:
		sceClibMemcpy_safe(target->ticket->data, data, size);
		target->ticket->size = size;
		break;
	case NP_MATCHING2_ELEMENT_PRESENCE_OPT_DATA:
		sceClibMemcpy_safe(target->optData->data, data, size);
		target->optData->len = size;
		break;
	}
	return 0;
}
