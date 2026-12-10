/*
 * SceNpMatching2: the codec of the room requests to the server and their replies: searching and
 * joining rooms, their external data and members, a room's connection and what the client
 * reports back about it (file name ours).
 */

#include <libkernel/libkernel.h>
#include <net/inet.h>
#include "np_matching2_internal.h"

static int decodeRoomDataExternal(SceUShort16 type, const void *data, SceUShort16 size,
	void *item, void *arg);
static int decodeSearchRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeConnectRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomMemberDataExternalList(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeRoomDataExternalList(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);
static int decodeJoinRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);

int npMatching2EncodeSearchRoomRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey, SceUShort16 command,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	const struct NpMatching2ListRange *range, SceNpMatching2FlagAttr flagFilter,
	SceNpMatching2FlagAttr flagAttr, const SceNpMatching2IntSearchFilter *intFilter,
	SceUInt32 intFilterNum, const SceNpMatching2BinSearchFilter *binFilter,
	SceUInt32 binFilterNum, const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 lobby;
	SceUChar8 *p;
	int length;
	int ret;

	world = worldNumber;
	lobby = lobbyNumber;
	if (range->startIndex > NP_MATCHING2_LIST_RANGE_MAX || range->max > NP_MATCHING2_LIST_RANGE_MAX)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	world = sceNetHtons(worldNumber);
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
	if (ret < 0)
		return ret;
	p += ret;
	if (lobby != 0) {
		lobby = sceNetHtons(lobby);
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_LOBBY_NUMBER, sizeof(lobby), &lobby);
		if (ret < 0)
			return ret;
		p += ret;
	}
	ret = npMatching2EncodeRangeFilter(p, size - (p - (SceUChar8 *)buf), range);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeFlagFilter(p, size - (p - (SceUChar8 *)buf), flagFilter,
		NP_MATCHING2_ELEMENT_ROOM_FLAG_ATTR, flagAttr);
	if (ret < 0)
		return ret;
	p += ret;
	if (intFilter != NULL && intFilterNum != 0) {
		ret = npMatching2EncodeIntSearchFilters(p, size - (p - (SceUChar8 *)buf), intFilter,
			intFilterNum);
		if (ret < 0)
			return ret;
		p += ret;
	}
	if (binFilter != NULL && binFilterNum != 0) {
		ret = npMatching2EncodeBinSearchFilters(p, size - (p - (SceUChar8 *)buf), binFilter,
			binFilterNum);
		if (ret < 0)
			return ret;
		p += ret;
	}
	ret = npMatching2EncodeAttributeIds(p, size - (p - (SceUChar8 *)buf), attrId, attrIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	if (command != NP_MATCHING2_COMMAND_SEARCH_ROOM &&
		command != NP_MATCHING2_COMMAND_SEARCH_ROOM_RANDOM)
		return NP_MATCHING2_ERROR_BAD_COMMAND;
	length = p - (SceUChar8 *)buf;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE, command, 0, 0,
		requestId, &user, length, sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_searchRoomReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_RANGE_LIST, 1 },
};

static const struct NpMatching2ElementSpec s_roomDataExternalSpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_GROUP, 1 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 1, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 2, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 3, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 4, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 5, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 6, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID, 0 },
	{ SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID, 0 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID, 0 },
	{ SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID, 0 },
	{ NP_MATCHING2_ELEMENT_NP_ID, 0 },
	{ NP_MATCHING2_ELEMENT_ONLINE_NAME, 0 },
	{ NP_MATCHING2_ELEMENT_AVATAR_URL, 0 },
	{ NP_MATCHING2_ELEMENT_ROOM_OPT_DATA, 0 },
};

/* where a SearchRoom reply goes */
struct SearchRoomTarget {
	SceUInt32 *roomNum;
	SceUInt32 *startIndex;
	SceUInt32 *total;
	struct NpMatching2RoomDataExternalElement **room;
};

int npMatching2DecodeSearchRoomReply(const void *data, SceSize size, SceUInt32 *startIndex,
	SceUInt32 *total, SceUInt32 *roomNum, struct NpMatching2RoomDataExternalElement **room)
{
	struct SearchRoomTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.startIndex = startIndex;
	target.total = total;
	target.roomNum = roomNum;
	*roomNum = 0;
	target.room = room;
	*room = NULL;
	ret = npMatching2DecodeElements(data, size, s_searchRoomReplySpec, 1,
		decodeSearchRoomReplyElement, &target);
	if (ret >= 0)
		return 0;
	if (*room != NULL)
		npMatching2FreeRoomDataExternalArray(*room, *roomNum);
	*room = NULL;
	*roomNum = 0;
	return ret;
}

void npMatching2FreeRoomDataExternalArray(struct NpMatching2RoomDataExternalElement *room,
	SceUShort16 roomNum)
{
	SceUInt32 i;
	SceUInt32 j;

	if (room == NULL)
		return;
	for (i = 0; i < roomNum; i++) {
		if (room[i].searchableBinAttr.ptr != NULL)
			npMatching2Free(room[i].searchableBinAttr.ptr);
		room[i].searchableBinAttr.ptr = NULL;
		for (j = 0; j < SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_NUM; j++) {
			if (room[i].binAttr[j].ptr != NULL)
				npMatching2Free(room[i].binAttr[j].ptr);
			room[i].binAttr[j].ptr = NULL;
		}
		if (room[i].owner != NULL)
			npMatching2Free(room[i].owner);
		room[i].owner = NULL;
	}
	npMatching2Free(room);
}

int npMatching2EncodeConnectRoomRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket, const SceNpMatching2IntAttr *intAttr,
	SceUInt32 intAttrNum, const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
	const struct NpMatching2RoomOptData *optData)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, ticket->size, ticket->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeIntAttrs(p, size - (p - (SceUChar8 *)buf), intAttr, intAttrNum);
	if (ret < 0)
		return ret;
	p += ret;
	if (binAttr != NULL && binAttrNum != 0) {
		ret = npMatching2EncodeBinAttrs(p, size - (p - (SceUChar8 *)buf), binAttr, binAttrNum);
		if (ret < 0)
			return ret;
		p += ret;
	}
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_ROOM_OPT_DATA, optData->size, optData->data);
		if (ret < 0)
			return ret;
		p += ret;
	}
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_CONNECT_ROOM, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_connectRoomReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ADDRESS, 0 },
};

/* where a ConnectRoom reply goes */
struct ConnectRoomTarget {
	struct NpMatching2AddressElement *address;
	int *withAddress;
};

int npMatching2DecodeConnectRoomReply(const void *data, SceSize size,
	struct NpMatching2AddressElement *address, int *withAddress)
{
	struct ConnectRoomTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.address = address;
	target.withAddress = withAddress;
	*withAddress = 0;
	return npMatching2DecodeElements(data, size, s_connectRoomReplySpec, 1,
		decodeConnectRoomReplyElement, &target);
}

/* a request of nothing but the ticket the room server handed out */
static inline int encodeTicketRequest(void *buf, SceSize size, SceUShort16 command,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	union NpMatching2MessageUser user;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_ROOM_SESSION_TICKET, ticket->size, ticket->data);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE, command, 0, 0,
		requestId, &user, length, sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2EncodeRoomJoinedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_ROOM_JOINED, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeRoomJoinedReply(void)
{
	return 0;
}

int npMatching2EncodeRoomLeftRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_ROOM_LEFT, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeRoomLeftReply(void)
{
	return 0;
}

int npMatching2EncodeRoomClosedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_ROOM_CLOSED, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeRoomClosedReply(void)
{
	return 0;
}

int npMatching2EncodeGetRoomMemberDataExternalListRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2RoomNumber roomNumber,
	const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 room;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	room = roomNumber;
	world = sceNetHtons(worldNumber);
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
	if (ret < 0)
		return ret;
	p += ret;
	room = sceNetHtons(room);
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_ROOM_NUMBER, sizeof(room), &room);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeAttributeIds(p, size - (p - (SceUChar8 *)buf), attrId, attrIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_ROOM_MEMBER_DATA_EXTERNAL_LIST, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_roomMemberDataExternalListReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_LIST, 1 },
};

static const struct NpMatching2ElementSpec s_roomMemberDataExternalSpec[] = {
	{ NP_MATCHING2_ELEMENT_NP_ID, 1 },
	{ NP_MATCHING2_ELEMENT_ONLINE_NAME, 0 },
	{ NP_MATCHING2_ELEMENT_AVATAR_URL, 0 },
};

/* where a GetRoomMemberDataExternalList reply goes, and the member decoded last */
struct RoomMemberDataExternalListTarget {
	SceUShort16 *memberNum;
	SceNpMatching2RoomMemberDataExternal **member;
	SceNpMatching2RoomMemberDataExternal *last;
};

int npMatching2DecodeGetRoomMemberDataExternalListReply(const void *data, SceSize size,
	SceUShort16 *memberNum, SceNpMatching2RoomMemberDataExternal **member)
{
	struct RoomMemberDataExternalListTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.memberNum = memberNum;
	*memberNum = 0;
	target.member = member;
	*member = NULL;
	ret = npMatching2DecodeElements(data, size, s_roomMemberDataExternalListReplySpec, 1,
		decodeRoomMemberDataExternalList, &target);
	if (ret >= 0)
		return 0;
	if (*member != NULL)
		npMatching2FreeRoomMemberDataExternalArray(*member, *memberNum);
	*member = NULL;
	*memberNum = 0;
	return ret;
}

void npMatching2FreeRoomMemberDataExternalArray(SceNpMatching2RoomMemberDataExternal *member,
	SceUShort16 memberNum)
{
	if (member != NULL)
		npMatching2Free(member);
}

int npMatching2EncodeSetRoomDataExternalRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2RoomNumber roomNumber,
	const SceNpMatching2IntAttr *intAttr, SceUInt32 intAttrNum,
	const SceNpMatching2BinAttr *binAttr, SceUInt32 binAttrNum,
	const struct NpMatching2RoomOptData *optData)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 room;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	room = roomNumber;
	world = sceNetHtons(worldNumber);
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
	if (ret < 0)
		return ret;
	p += ret;
	room = sceNetHtons(room);
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_ROOM_NUMBER, sizeof(room), &room);
	if (ret < 0)
		return ret;
	p += ret;
	if (intAttr != NULL && intAttrNum != 0) {
		ret = npMatching2EncodeIntAttrs(p, size - (p - (SceUChar8 *)buf), intAttr, intAttrNum);
		if (ret < 0)
			return ret;
		p += ret;
	}
	if (binAttr != NULL && binAttrNum != 0) {
		ret = npMatching2EncodeBinAttrs(p, size - (p - (SceUChar8 *)buf), binAttr, binAttrNum);
		if (ret < 0)
			return ret;
		p += ret;
	}
	if (optData != NULL) {
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_ROOM_OPT_DATA, optData->size, optData->data);
		if (ret < 0)
			return ret;
		p += ret;
	}
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_SET_ROOM_DATA_EXTERNAL, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2DecodeSetRoomDataExternalReply(void)
{
	return 0;
}

int npMatching2EncodeGetRoomDataExternalListRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, const SceNpMatching2RoomNumber *roomNumber,
	SceUInt32 roomNumberNum, const SceNpMatching2AttributeId *attrId, SceUInt32 attrIdNum)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 room;
	SceUChar8 flags;
	SceUChar8 *p;
	SceUInt32 i;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	world = sceNetHtons(worldNumber);
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
	if (ret < 0)
		return ret;
	p += ret;
	flags = 0;
	for (i = 0; i < roomNumberNum; i++) {
		room = roomNumber[i];
		room = sceNetHtons(room);
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_ROOM_NUMBER, sizeof(room), &room);
		if (ret < 0)
			return ret;
		p += ret;
	}
	ret = npMatching2EncodeAttributeIds(p, size - (p - (SceUChar8 *)buf), attrId, attrIdNum);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_ROOM_DATA_EXTERNAL_LIST, 0, flags, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_roomDataExternalListReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_LIST, 1 },
};

/* where a GetRoomDataExternalList reply goes */
struct RoomDataExternalListTarget {
	SceUShort16 *roomNum;
	struct NpMatching2RoomDataExternalElement **room;
};

int npMatching2DecodeGetRoomDataExternalListReply(const void *data, SceSize size,
	SceUShort16 *roomNum, struct NpMatching2RoomDataExternalElement **room)
{
	struct RoomDataExternalListTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.roomNum = roomNum;
	*roomNum = 0;
	target.room = room;
	*room = NULL;
	ret = npMatching2DecodeElements(data, size, s_roomDataExternalListReplySpec, 1,
		decodeRoomDataExternalList, &target);
	if (ret >= 0)
		return 0;
	if (*room != NULL)
		npMatching2FreeRoomDataExternalArray(*room, *roomNum);
	*room = NULL;
	*roomNum = 0;
	return ret;
}

int npMatching2EncodeJoinRoomRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber,
	SceNpMatching2RoomNumber roomNumber)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 lobby;
	SceUShort16 room;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	room = roomNumber;
	lobby = lobbyNumber;
	world = sceNetHtons(worldNumber);
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
	if (ret < 0)
		return ret;
	p += ret;
	if (lobby != 0) {
		lobby = sceNetHtons(lobby);
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_LOBBY_NUMBER, sizeof(lobby), &lobby);
		if (ret < 0)
			return ret;
		p += ret;
	}
	if (room != 0) {
		room = sceNetHtons(room);
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
			NP_MATCHING2_ELEMENT_ROOM_NUMBER, sizeof(room), &room);
		if (ret < 0)
			return ret;
		p += ret;
	}
	sceClibMemset(&user, 0, sizeof(user));
	length = p - (SceUChar8 *)buf;
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_JOIN_ROOM, 0, 0, requestId, &user, length, sessionKey->data,
		sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

static const struct NpMatching2ElementSpec s_joinRoomReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_NUMBER, 0 },
	{ NP_MATCHING2_ELEMENT_ADDRESS, 0 },
	{ NP_MATCHING2_ELEMENT_TARGET_KEY, 1 },
	{ NP_MATCHING2_ELEMENT_LIST, 0 },
	{ NP_MATCHING2_ELEMENT_ENTITLEMENT_ID, 0 },
};

/* where a JoinRoom reply goes */
struct JoinRoomTarget {
	SceNpMatching2RoomNumber *roomNumber;
	struct NpMatching2AddressElement *address;
	NpMatching2ServerData *sessionKey;
	struct NpMatching2NamedIdList *namedId;
	SceNpEntitlementId *entitlementId;
	int *withEntitlementId;
};

int npMatching2DecodeJoinRoomReply(const void *data, SceSize size,
	SceNpMatching2RoomNumber *roomNumber, struct NpMatching2AddressElement *address,
	NpMatching2ServerData *sessionKey, struct NpMatching2NamedIdList *namedId,
	SceNpEntitlementId *entitlementId, int *withEntitlementId)
{
	struct JoinRoomTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.roomNumber = roomNumber;
	if (roomNumber != NULL)
		*roomNumber = 0;
	target.address = address;
	if (sessionKey != NULL) {
		target.sessionKey = sessionKey;
		sessionKey->size = 0;
	}
	target.namedId = namedId;
	if (namedId != NULL)
		sceClibMemset(namedId, 0, sizeof(*namedId));
	target.entitlementId = entitlementId;
	target.withEntitlementId = withEntitlementId;
	*withEntitlementId = 0;
	ret = npMatching2DecodeElements(data, size, s_joinRoomReplySpec, 5,
		decodeJoinRoomReplyElement, &target);
	if (ret >= 0)
		return 0;
	if (target.namedId->array != NULL)
		npMatching2Free(target.namedId->array);
	target.namedId->array = NULL;
	return ret;
}

int npMatching2EncodeRoomUpdatedRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *ticket)
{
	return encodeTicketRequest(buf, size, NP_MATCHING2_COMMAND_ROOM_UPDATED, requestId, userId,
		sessionKey, ticket);
}

int npMatching2DecodeRoomUpdatedReply(void)
{
	return 0;
}

int npMatching2EncodeUpdateRoomSessionRequest(void *buf, SceSize size,
	SceNpMatching2RequestId requestId, SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	SceNpMatching2WorldNumber worldNumber, SceNpMatching2RoomNumber roomNumber)
{
	union NpMatching2MessageUser user;
	SceUShort16 world;
	SceUShort16 room;
	SceUChar8 *p;
	int length;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	length = NP_MATCHING2_REQUEST_HEADER_SIZE;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	if (worldNumber != 0) {
		world = sceNetHtons(worldNumber);
		ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
			NP_MATCHING2_ELEMENT_WORLD_NUMBER, sizeof(world), &world);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	if (roomNumber != 0) {
		room = roomNumber;
		room = sceNetHtons(roomNumber);
		ret = npMatching2EncodeElement(p, size - length, NP_MATCHING2_ELEMENT_ROOM_NUMBER,
			sizeof(room), &room);
		if (ret < 0)
			return ret;
		p += ret;
		length = p - (SceUChar8 *)buf;
	}
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_UPDATE_ROOM_SESSION, 0, 0, requestId, &user, length,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = length;
	return ret;
}

int npMatching2DecodeUpdateRoomSessionReply(void)
{
	return 0;
}

static int decodeRoomDataExternalElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct NpMatching2RoomDataExternalElement *room =
		(struct NpMatching2RoomDataExternalElement *)arg;
	SceUInt32 index;
	struct NpMatching2BinAttrElement *binAttr;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_GROUP:
		sceClibMemcpy_safe(room->group, data, size);
		break;
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID:
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 1:
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 2:
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 3:
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 4:
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 5:
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 6:
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID:
		switch (spec->type) {
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID:
			index = 0;
			break;
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 1:
			index = 1;
			break;
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 2:
			index = 2;
			break;
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 3:
			index = 3;
			break;
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 4:
			index = 4;
			break;
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 5:
			index = 5;
			break;
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID + 6:
			index = 6;
			break;
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID:
			index = 7;
			break;
		default:
			return ret;
		}
		if (room->searchableIntAttr[index].id == 0) {
			room->searchableIntAttr[index].id = spec->type;
			sceClibMemcpy_safe(&room->searchableIntAttr[index].num, data,
				sizeof(room->searchableIntAttr[index].num));
			room->searchableIntAttr[index].num =
				sceNetNtohl(room->searchableIntAttr[index].num);
		}
		break;
	case SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID:
	case SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID:
	case SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID:
		switch (spec->type) {
		case SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID:
			if (room->searchableBinAttr.ptr != NULL)
				return ret;
			binAttr = &room->searchableBinAttr;
			break;
		case SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID:
			if (room->binAttr[0].ptr != NULL)
				return ret;
			binAttr = &room->binAttr[0];
			break;
		case SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID:
			if (room->binAttr[1].ptr != NULL)
				return ret;
			binAttr = &room->binAttr[1];
			break;
		default:
			return ret;
		}
		ret = npMatching2DecodeBinAttr(data, size, spec->type, binAttr);
		break;
	case NP_MATCHING2_ELEMENT_NP_ID:
		room->owner = (SceNpId *)npMatching2Malloc(sizeof(SceNpId));
		if (room->owner == NULL) {
			ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
			break;
		}
		sceClibMemset(room->owner, 0, sizeof(SceNpId));
		ret = npMatching2DecodeNpId(data, size, room->owner);
		break;
	case NP_MATCHING2_ELEMENT_ROOM_OPT_DATA:
		sceClibMemcpy_safe(room->optData.data, data, size);
		room->optData.size = size;
		break;
	}
	return ret;
}

/* a room's numbers as they are on the wire */
#define ROOM_DATA_EXTERNAL_SIZE	36

static int decodeRoomDataExternal(SceUShort16 type, const void *data, SceUShort16 size,
	void *item, void *arg)
{
	struct NpMatching2RoomDataExternalElement *room =
		(struct NpMatching2RoomDataExternalElement *)item;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 worldNumber = 0;
	SceUShort16 lobbyNumber = 0;
	SceUShort16 roomNumber = 0;
	int ret;

	sceClibMemcpy_safe(&worldNumber, p, sizeof(worldNumber));
	worldNumber = sceNetNtohs(worldNumber);
	room->worldNumber = worldNumber;
	sceClibMemcpy_safe(&lobbyNumber, p + 2, sizeof(lobbyNumber));
	lobbyNumber = sceNetNtohs(lobbyNumber);
	room->lobbyNumber = lobbyNumber;
	sceClibMemcpy_safe(&roomNumber, p + 4, sizeof(roomNumber));
	roomNumber = sceNetNtohs(roomNumber);
	room->roomNumber = roomNumber;
	sceClibMemcpy_safe(&room->flagAttr, p + 6, sizeof(room->flagAttr));
	room->flagAttr = sceNetNtohl(room->flagAttr);
	sceClibMemcpy_safe(&room->maxSlot, p + 10, sizeof(room->maxSlot));
	room->maxSlot = sceNetNtohs(room->maxSlot);
	sceClibMemcpy_safe(room->slot, p + 12, sizeof(room->slot));
	sceClibMemcpy_safe(&room->passwordSlotMask, p + 28, sizeof(room->passwordSlotMask));
	room->passwordSlotMask = sceNetNtohll(room->passwordSlotMask);
	ret = npMatching2DecodeElements(p + ROOM_DATA_EXTERNAL_SIZE, size - ROOM_DATA_EXTERNAL_SIZE,
		s_roomDataExternalSpec, 16, decodeRoomDataExternalElement, room);
	if (ret >= 0)
		ret = sizeof(*room);
	return ret;
}

/* the 16-bit start index and total that come after a range list's header */
#define RANGE_LIST_HEADER_SIZE	8

static int decodeSearchRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct SearchRoomTarget *target = (struct SearchRoomTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 type;
	SceUShort16 num;
	SceUShort16 value;
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_RANGE_LIST) {
		sceClibMemcpy_safe(&type, p, sizeof(type));
		type = sceNetNtohs(type) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&num, p + sizeof(type), sizeof(num));
		num = sceNetNtohs(num);
		if (type == NP_MATCHING2_ELEMENT_ROOM_DATA_EXTERNAL) {
			sceClibMemcpy_safe(&value, p + 4, sizeof(value));
			*target->startIndex = sceNetNtohs(value);
			sceClibMemcpy_safe(&value, p + 6, sizeof(value));
			*target->total = sceNetNtohs(value);
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_ROOM_DATA_EXTERNAL,
				p + RANGE_LIST_HEADER_SIZE, size - RANGE_LIST_HEADER_SIZE, num,
				(void **)target->room,
				num * sizeof(struct NpMatching2RoomDataExternalElement),
				decodeRoomDataExternal, NULL);
			if (ret >= 0)
				*target->roomNum = ret;
		}
	}
	return ret;
}

static int decodeConnectRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct ConnectRoomTarget *target = (struct ConnectRoomTarget *)arg;
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_ADDRESS) {
		ret = npMatching2DecodeAddress(data, size, target->address);
		if (ret >= 0)
			*target->withAddress = 1;
	}
	return ret;
}

static int decodeRoomMemberDataExternalElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	SceNpMatching2RoomMemberDataExternal *member = (SceNpMatching2RoomMemberDataExternal *)arg;

	if (spec->type == NP_MATCHING2_ELEMENT_NP_ID)
		return npMatching2DecodeNpId(data, size, &member->npId);
	return 0;
}

static int decodeRoomMemberDataExternal(SceUShort16 type, const void *data, SceUShort16 size,
	void *item, void *arg)
{
	struct RoomMemberDataExternalListTarget *target =
		(struct RoomMemberDataExternalListTarget *)arg;
	SceNpMatching2RoomMemberDataExternal *member = (SceNpMatching2RoomMemberDataExternal *)item;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceSize dataSize = size;
	int ret;

	ret = npMatching2DecodeDate(p, size, &member->joinDate);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemcpy_safe(&member->role, p, sizeof(member->role));
	ret = npMatching2DecodeElements(p + 1, dataSize - ret - 1, s_roomMemberDataExternalSpec, 3,
		decodeRoomMemberDataExternalElement, member);
	if (ret >= 0) {
		if (target->last != NULL)
			target->last->next = member;
		ret = sizeof(*member);
		target->last = member;
	}
	return ret;
}

static int decodeRoomMemberDataExternalList(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomMemberDataExternalListTarget *target =
		(struct RoomMemberDataExternalListTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 header[2];
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_LIST) {
		sceClibMemcpy_safe(&header[0], p, sizeof(header[0]));
		header[0] = sceNetNtohs(header[0]) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&header[1], p + sizeof(header[0]), sizeof(header[1]));
		header[1] = sceNetNtohs(header[1]);
		if (header[0] == NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_EXTERNAL) {
			target->last = NULL;
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_ROOM_MEMBER_DATA_EXTERNAL,
				p + NP_MATCHING2_ELEMENT_HEADER_SIZE, size - NP_MATCHING2_ELEMENT_HEADER_SIZE,
				header[1], (void **)target->member,
				header[1] * sizeof(SceNpMatching2RoomMemberDataExternal),
				decodeRoomMemberDataExternal, target);
			if (ret >= 0)
				*target->memberNum = ret;
		}
	}
	return ret;
}

static int decodeRoomDataExternalList(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct RoomDataExternalListTarget *target = (struct RoomDataExternalListTarget *)arg;
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 header[2];
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_LIST) {
		sceClibMemcpy_safe(&header[0], p, sizeof(header[0]));
		header[0] = sceNetNtohs(header[0]) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&header[1], p + sizeof(header[0]), sizeof(header[1]));
		header[1] = sceNetNtohs(header[1]);
		if (header[0] == NP_MATCHING2_ELEMENT_ROOM_DATA_EXTERNAL) {
			ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_ROOM_DATA_EXTERNAL,
				p + NP_MATCHING2_ELEMENT_HEADER_SIZE, size - NP_MATCHING2_ELEMENT_HEADER_SIZE,
				header[1], (void **)target->room,
				header[1] * sizeof(struct NpMatching2RoomDataExternalElement),
				decodeRoomDataExternal, NULL);
			if (ret >= 0)
				*target->roomNum = ret;
		}
	}
	return ret;
}

static int decodeJoinRoomReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct JoinRoomTarget *target = (struct JoinRoomTarget *)arg;
	SceSize dataSize = size;
	int ret = 0;

	switch (spec->type) {
	case NP_MATCHING2_ELEMENT_ROOM_NUMBER:
		if (target->roomNumber != NULL) {
			sceClibMemcpy_safe(target->roomNumber, data, dataSize);
			*target->roomNumber = sceNetNtohs(*target->roomNumber);
		}
		break;
	case NP_MATCHING2_ELEMENT_TARGET_KEY:
		if (target->sessionKey != NULL) {
			sceClibMemcpy_safe(target->sessionKey->data, data, dataSize);
			target->sessionKey->size = dataSize;
		}
		break;
	case NP_MATCHING2_ELEMENT_ADDRESS:
		if (target->address != NULL)
			return npMatching2DecodeAddress(data, dataSize, target->address);
		break;
	case NP_MATCHING2_ELEMENT_ENTITLEMENT_ID:
		sceClibMemcpy_safe(target->entitlementId, data, dataSize);
		*target->withEntitlementId = 1;
		break;
	case NP_MATCHING2_ELEMENT_LIST:
		if (target->namedId != NULL)
			return npMatching2DecodeNamedIds(data, dataSize, &target->namedId->num,
				&target->namedId->array);
		break;
	}
	return ret;
}
