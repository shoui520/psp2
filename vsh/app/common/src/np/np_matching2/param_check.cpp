/*
 * SceNpMatching2: the checks the exports make on a request's parameters before they build it.
 */

#include "np_matching2_internal.h"

static inline bool isValidRoomMemberId(SceNpMatching2RoomMemberId memberId)
{
	return NP_MATCHING2_MEMBER_ID_SLOT(memberId) != 0 &&
		NP_MATCHING2_MEMBER_ID_SLOT(memberId) <= SCE_NP_MATCHING2_ROOM_MAX_SLOT &&
		NP_MATCHING2_MEMBER_ID_TEAM(memberId) != 0;
}

static inline bool isValidLobbyMemberId(SceNpMatching2LobbyMemberId memberId)
{
	return NP_MATCHING2_MEMBER_ID_SLOT(memberId) != 0 &&
		NP_MATCHING2_MEMBER_ID_SLOT(memberId) <= SCE_NP_MATCHING2_LOBBY_MAX_SLOT &&
		NP_MATCHING2_MEMBER_ID_TEAM(memberId) != 0;
}

int npMatching2CheckGetWorldInfoList(const SceNpMatching2GetWorldInfoListRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->serverId == SCE_NP_MATCHING2_INVALID_SERVER_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_SERVER_ID;
	return 0;
}

int npMatching2CheckSetUserInfo(const SceNpMatching2SetUserInfoRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->serverId == SCE_NP_MATCHING2_INVALID_SERVER_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_SERVER_ID;
	return 0;
}

int npMatching2CheckGetUserInfoList(const SceNpMatching2GetUserInfoListRequest *reqParam)
{
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->serverId == SCE_NP_MATCHING2_INVALID_SERVER_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_SERVER_ID;
	if (reqParam->npId == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->npIdNum == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->attrId != NULL) {
		for (i = 0; i < (int)reqParam->attrIdNum; i++) {
			if (reqParam->attrId[i] != SCE_NP_MATCHING2_USER_BIN_ATTR_1_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}
	if (reqParam->npIdNum > SCE_NP_MATCHING2_GET_USER_INFO_LIST_NPID_NUM_MAX)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckCreateJoinRoom(const SceNpMatching2CreateJoinRoomRequest *reqParam)
{
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->maxSlot == 0 || reqParam->maxSlot > SCE_NP_MATCHING2_ROOM_MAX_SLOT)
		return SCE_NP_MATCHING2_ERROR_INVALID_MAX_SLOT;
	if (reqParam->worldId == SCE_NP_MATCHING2_INVALID_WORLD_ID &&
	    reqParam->lobbyId == SCE_NP_MATCHING2_INVALID_LOBBY_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;

	if (reqParam->roomBinAttrInternalNum > SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomBinAttrInternal != NULL) {
		for (i = 0; i < (int)reqParam->roomBinAttrInternalNum; i++) {
			const SceNpMatching2BinAttr *attr = &reqParam->roomBinAttrInternal[i];

			if (attr->id != SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID &&
			    attr->id != SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
			if (attr->size > SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_MAX_SIZE)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_SIZE;
		}
	}

	if (reqParam->roomSearchableIntAttrExternalNum >
	    SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomSearchableIntAttrExternal != NULL &&
	    reqParam->roomSearchableIntAttrExternalNum != 0) {
		for (i = 0; i < (int)reqParam->roomSearchableIntAttrExternalNum; i++) {
			const SceNpMatching2IntAttr *attr = &reqParam->roomSearchableIntAttrExternal[i];

			if (attr->id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID ||
			    attr->id > SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}

	if (reqParam->roomSearchableBinAttrExternalNum >
	    SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomSearchableBinAttrExternal != NULL &&
	    reqParam->roomSearchableBinAttrExternalNum != 0) {
		for (i = 0; i < (int)reqParam->roomSearchableBinAttrExternalNum; i++) {
			const SceNpMatching2BinAttr *attr = &reqParam->roomSearchableBinAttrExternal[i];

			if (attr->id != SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
			if (attr->size > SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_MAX_SIZE)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_SIZE;
		}
	}

	if (reqParam->roomBinAttrExternalNum > SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomBinAttrExternal != NULL && reqParam->roomBinAttrExternalNum != 0) {
		for (i = 0; i < (int)reqParam->roomBinAttrExternalNum; i++) {
			const SceNpMatching2BinAttr *attr = &reqParam->roomBinAttrExternal[i];

			if (attr->id < SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID ||
			    attr->id > SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
			if (attr->size > SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_MAX_SIZE)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_SIZE;
		}
	}

	if (reqParam->roomMemberBinAttrInternalNum >
	    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomMemberBinAttrInternal != NULL) {
		if (reqParam->roomMemberBinAttrInternal->size >
		    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_MAX_SIZE)
			return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_SIZE;
		if (reqParam->roomMemberBinAttrInternal->id !=
		    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID)
			return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
	}

	if (reqParam->allowedUserNum > SCE_NP_MATCHING2_ROOM_ALLOWED_USER_MAX)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->blockedUserNum > SCE_NP_MATCHING2_ROOM_BLOCKED_USER_MAX)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckSearchRoom(const SceNpMatching2SearchRoomRequest *reqParam)
{
	SceUInt32 i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->worldId == SCE_NP_MATCHING2_INVALID_WORLD_ID &&
	    reqParam->lobbyId == SCE_NP_MATCHING2_INVALID_LOBBY_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_MATCHING_SPACE;
	if (reqParam->rangeFilter.max > SCE_NP_MATCHING2_RANGE_FILTER_MAX)
		return SCE_NP_MATCHING2_ERROR_RANGE_FILTER_MAX;
	if ((reqParam->option & SCE_NP_MATCHING2_SEARCH_ROOM_OPTION_RANDOM) == 0 &&
	    reqParam->rangeFilter.startIndex == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_REQUEST_PARAMETER;

	if (reqParam->intFilterNum > SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->intFilter != NULL && reqParam->intFilterNum != 0) {
		for (i = 0; i < reqParam->intFilterNum; i++) {
			const SceNpMatching2IntSearchFilter *filter = &reqParam->intFilter[i];

			if (filter->attr.id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID ||
			    filter->attr.id > SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}

	if (reqParam->binFilterNum > SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->binFilter != NULL && reqParam->binFilterNum != 0) {
		for (i = 0; i < reqParam->binFilterNum; i++) {
			if (reqParam->binFilter[i].attr.id !=
			    SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}
	return 0;
}

int npMatching2CheckJoinRoom(const SceNpMatching2JoinRoomRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (reqParam->roomMemberBinAttrInternalNum >
	    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomMemberBinAttrInternal != NULL) {
		if (reqParam->roomMemberBinAttrInternal->size >
		    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_MAX_SIZE)
			return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_SIZE;
		if (reqParam->roomMemberBinAttrInternal->id !=
		    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID)
			return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
	}
	if (reqParam->blockedUserNum > SCE_NP_MATCHING2_ROOM_BLOCKED_USER_MAX)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckLeaveRoom(const SceNpMatching2LeaveRoomRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (reqParam->optData.len > SCE_NP_MATCHING2_PRESENCE_OPTION_DATA_SIZE)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckGetRoomDataInternal(const SceNpMatching2GetRoomDataInternalRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	return 0;
}

int npMatching2CheckSetRoomDataInternal(const SceNpMatching2SetRoomDataInternalRequest *reqParam)
{
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (reqParam->roomBinAttrInternal != NULL) {
		for (i = 0; i < (int)reqParam->roomBinAttrInternalNum; i++) {
			SceNpMatching2AttributeId id = reqParam->roomBinAttrInternal[i].id;

			if (id != SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_1_ID &&
			    id != SCE_NP_MATCHING2_ROOM_BIN_ATTR_INTERNAL_2_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}
	return 0;
}

int npMatching2CheckSetSignalingOptParam(
	const SceNpMatching2SetSignalingOptParamRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	return 0;
}

int npMatching2CheckGetRoomDataExternalList(
	const SceNpMatching2GetRoomDataExternalListRequest *reqParam)
{
	SceUInt32 worldPart;
	int ret = 0;
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == NULL || reqParam->roomIdNum == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomIdNum > SCE_NP_MATCHING2_GET_ROOM_DATA_EXTERNAL_LIST_ROOM_NUM_MAX)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;

	/* all the rooms must be in one world */
	worldPart = (SceUInt32)(reqParam->roomId[0] >> 32);
	for (i = 0; i < (int)reqParam->roomIdNum; i++) {
		if (reqParam->roomId[i] == SCE_NP_MATCHING2_INVALID_ROOM_ID)
			return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
		if ((SceUInt32)(reqParam->roomId[i] >> 32) != worldPart)
			return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	}

	if (reqParam->attrId != NULL && reqParam->attrIdNum != 0) {
		for (i = 0; i < (int)reqParam->attrIdNum; i++) {
			SceNpMatching2AttributeId id = reqParam->attrId[i];

			if ((id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID ||
			     id > SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID) &&
			    id != SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID &&
			    (id < SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID ||
			     id > SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID))
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}
	return ret;
}

int npMatching2CheckSetRoomDataExternal(const SceNpMatching2SetRoomDataExternalRequest *reqParam)
{
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (reqParam->roomBinAttrExternal != NULL && reqParam->roomBinAttrExternalNum != 0) {
		for (i = 0; i < (int)reqParam->roomBinAttrExternalNum; i++) {
			SceNpMatching2AttributeId id = reqParam->roomBinAttrExternal[i].id;

			if (id < SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_1_ID ||
			    id > SCE_NP_MATCHING2_ROOM_BIN_ATTR_EXTERNAL_2_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}
	if (reqParam->roomSearchableIntAttrExternal != NULL &&
	    reqParam->roomSearchableIntAttrExternalNum != 0) {
		for (i = 0; i < (int)reqParam->roomSearchableIntAttrExternalNum; i++) {
			SceNpMatching2AttributeId id = reqParam->roomSearchableIntAttrExternal[i].id;

			if (id < SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_1_ID ||
			    id > SCE_NP_MATCHING2_ROOM_SEARCHABLE_INT_ATTR_EXTERNAL_8_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}
	if (reqParam->roomSearchableBinAttrExternal != NULL &&
	    reqParam->roomSearchableBinAttrExternalNum != 0) {
		for (i = 0; i < (int)reqParam->roomSearchableBinAttrExternalNum; i++) {
			if (reqParam->roomSearchableBinAttrExternal[i].id !=
			    SCE_NP_MATCHING2_ROOM_SEARCHABLE_BIN_ATTR_EXTERNAL_1_ID)
				return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
		}
	}
	return 0;
}

int npMatching2CheckGetRoomMemberDataInternal(
	const SceNpMatching2GetRoomMemberDataInternalRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (!isValidRoomMemberId(reqParam->memberId))
		return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
	return 0;
}

int npMatching2CheckSetRoomMemberDataInternal(
	const SceNpMatching2SetRoomMemberDataInternalRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	/* nothing to set: no team and no attribute */
	if (reqParam->teamId == SCE_NP_MATCHING2_INVALID_TEAM_ID &&
	    (reqParam->roomMemberBinAttrInternal == NULL ||
	     reqParam->roomMemberBinAttrInternalNum == 0))
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomMemberBinAttrInternal != NULL) {
		if (reqParam->roomMemberBinAttrInternal->size >
		    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_MAX_SIZE)
			return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_SIZE;
		if (reqParam->roomMemberBinAttrInternal->id !=
		    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_1_ID)
			return SCE_NP_MATCHING2_ERROR_INVALID_ATTRIBUTE_ID;
	}
	if (reqParam->roomMemberBinAttrInternalNum >
	    SCE_NP_MATCHING2_ROOMMEMBER_BIN_ATTR_INTERNAL_NUM)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckGetRoomMemberIdListLocal(SceNpMatching2RoomId roomId, int sortMethod)
{
	if (roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (sortMethod < SCE_NP_MATCHING2_SORT_METHOD_JOIN_DATE ||
	    sortMethod > SCE_NP_MATCHING2_SORT_METHOD_SLOT_NUMBER)
		return SCE_NP_MATCHING2_ERROR_INVALID_SORT_METHOD;
	return 0;
}

int npMatching2CheckGetRoomMemberDataExternalList(
	const SceNpMatching2GetRoomMemberDataExternalListRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	return 0;
}

int npMatching2CheckKickoutRoomMember(const SceNpMatching2KickoutRoomMemberRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (!isValidRoomMemberId(reqParam->target))
		return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
	if (reqParam->blockKickFlag != SCE_NP_MATCHING2_BLOCKKICKFLAG_OK &&
	    reqParam->blockKickFlag != SCE_NP_MATCHING2_BLOCKKICKFLAG_NG)
		return SCE_NP_MATCHING2_ERROR_INVALID_BLOCK_KICK_FLAG;
	return 0;
}

int npMatching2CheckGrantRoomOwner(const SceNpMatching2GrantRoomOwnerRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (!isValidRoomMemberId(reqParam->newOwner))
		return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
	return 0;
}

int npMatching2CheckSendRoomChatMessage(
	const SceNpMatching2SendRoomChatMessageRequest *reqParam)
{
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (reqParam->castType == 0 ||
	    reqParam->castType > SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM)
		return SCE_NP_MATCHING2_ERROR_INVALID_CASTTYPE;
	if (reqParam->castType == SCE_NP_MATCHING2_CASTTYPE_UNICAST) {
		if (!isValidRoomMemberId(reqParam->dst.unicastTarget))
			return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
	}
	if (reqParam->castType == SCE_NP_MATCHING2_CASTTYPE_MULTICAST) {
		if (reqParam->dst.multicastTarget.memberId == NULL)
			return SCE_NP_MATCHING2_ERROR_INVALID_MESSAGE_TARGET;
		if (reqParam->dst.multicastTarget.memberIdNum == 0)
			return SCE_NP_MATCHING2_ERROR_INVALID_MESSAGE_TARGET;
		for (i = 0; i < (int)reqParam->dst.multicastTarget.memberIdNum; i++) {
			if (!isValidRoomMemberId(reqParam->dst.multicastTarget.memberId[i]))
				return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
		}
	}
	if (reqParam->msg == NULL || reqParam->msgLen == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckSendRoomMessage(const SceNpMatching2SendRoomMessageRequest *reqParam)
{
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	if (reqParam->castType == 0 ||
	    reqParam->castType > SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM)
		return SCE_NP_MATCHING2_ERROR_INVALID_CASTTYPE;
	if (reqParam->castType == SCE_NP_MATCHING2_CASTTYPE_UNICAST) {
		if (!isValidRoomMemberId(reqParam->dst.unicastTarget))
			return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
	}
	if (reqParam->castType == SCE_NP_MATCHING2_CASTTYPE_MULTICAST) {
		if (reqParam->dst.multicastTarget.memberId == NULL)
			return SCE_NP_MATCHING2_ERROR_INVALID_MESSAGE_TARGET;
		if (reqParam->dst.multicastTarget.memberIdNum == 0)
			return SCE_NP_MATCHING2_ERROR_INVALID_MESSAGE_TARGET;
		for (i = 0; i < (int)reqParam->dst.multicastTarget.memberIdNum; i++) {
			if (!isValidRoomMemberId(reqParam->dst.multicastTarget.memberId[i]))
				return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
		}
	}
	if (reqParam->msg == NULL || reqParam->msgLen == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckGetLobbyInfoList(const SceNpMatching2GetLobbyInfoListRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->worldId == SCE_NP_MATCHING2_INVALID_WORLD_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_MATCHING_SPACE;
	if (reqParam->rangeFilter.max > SCE_NP_MATCHING2_RANGE_FILTER_MAX)
		return SCE_NP_MATCHING2_ERROR_RANGE_FILTER_MAX;
	if (reqParam->rangeFilter.startIndex == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_REQUEST_PARAMETER;
	return 0;
}

int npMatching2CheckJoinLobby(const SceNpMatching2JoinLobbyRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->lobbyId == SCE_NP_MATCHING2_INVALID_LOBBY_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_LOBBY_ID;
	return 0;
}

int npMatching2CheckLeaveLobby(const SceNpMatching2LeaveLobbyRequest *reqParam)
{
	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->lobbyId == SCE_NP_MATCHING2_INVALID_LOBBY_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_LOBBY_ID;
	return 0;
}

int npMatching2CheckSendLobbyChatMessage(
	const SceNpMatching2SendLobbyChatMessageRequest *reqParam)
{
	int i;

	if (reqParam == NULL)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	if (reqParam->lobbyId == SCE_NP_MATCHING2_INVALID_LOBBY_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_LOBBY_ID;
	if (reqParam->castType == 0 ||
	    reqParam->castType > SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM)
		return SCE_NP_MATCHING2_ERROR_INVALID_CASTTYPE;
	/* lobbies have no teams */
	if (reqParam->castType == SCE_NP_MATCHING2_CASTTYPE_MULTICAST_TEAM)
		return SCE_NP_MATCHING2_ERROR_INVALID_CASTTYPE;
	if (reqParam->castType == SCE_NP_MATCHING2_CASTTYPE_UNICAST) {
		if (!isValidLobbyMemberId(reqParam->dst.unicastTarget))
			return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
	}
	if (reqParam->castType == SCE_NP_MATCHING2_CASTTYPE_MULTICAST) {
		if (reqParam->dst.multicastTarget.memberId == NULL ||
		    reqParam->dst.multicastTarget.memberIdNum == 0)
			return SCE_NP_MATCHING2_ERROR_INVALID_MESSAGE_TARGET;
		for (i = 0; i < (int)reqParam->dst.multicastTarget.memberIdNum; i++) {
			if (!isValidLobbyMemberId(reqParam->dst.multicastTarget.memberId[i]))
				return SCE_NP_MATCHING2_ERROR_INVALID_MEMBER_ID;
		}
	}
	if (reqParam->msg == NULL || reqParam->msgLen == 0)
		return SCE_NP_MATCHING2_ERROR_INVALID_ARGUMENT;
	return 0;
}

int npMatching2CheckSignalingGetPingInfo(
	const SceNpMatching2SignalingGetPingInfoRequest *reqParam)
{
	if (reqParam->roomId == SCE_NP_MATCHING2_INVALID_ROOM_ID)
		return SCE_NP_MATCHING2_ERROR_INVALID_ROOM_ID;
	return 0;
}
