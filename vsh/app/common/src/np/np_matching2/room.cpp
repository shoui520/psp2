/*
 * SceNpMatching2: a room the title joined.
 */

#include <skeleton.h>
#include "np_matching2_internal.h"

/* the title's room callbacks, one for all contexts */
SceNpMatching2RoomEventCallback Room::s_eventCallback = NULL;
void *Room::s_eventCallbackArg = NULL;
SceNpMatching2RoomMessageCallback Room::s_messageCallback = NULL;
void *Room::s_messageCallbackArg = NULL;

STUB_FUNC(int, Room::getMemberIdNum, (void))
STUB_FUNC(void, Room::getMemberIdList, (SceNpMatching2RoomMemberId *memberId,
	SceUInt32 memberIdNum, int sortMethod))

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

int npMatching2MakeRoomGroupList(const SceUChar8 *memberSlotMask, const SceUChar8 *groupSlotMask,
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

int npMatching2FindRoomGroup(SceNpMatching2RoomGroup *group, SceUInt32 groupNum,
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

int npMatching2CountSlotMembers(const SceUChar8 *memberSlotMask, SceUShort16 *memberNum)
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

int npMatching2MakeRoomMemberDataExternalList(const SceNpMatching2RoomMemberDataExternal *member,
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

int npMatching2MakeRoomDataExternalList(struct NpMatching2RoomDataExternalElement *room,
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
		ret = npMatching2CountSlotMembers(room[i].slot, &array[i].curMemberNum);
		if (ret < 0)
			break;
		ret = npMatching2MakeRoomGroupList(room[i].slot, room[i].group, NULL, 0, room[i].passwordSlotMask,
			&array[i].roomGroup, &array[i].roomGroupNum);
		if (ret < 0)
			break;
		if (array[i].roomGroup == NULL) {
			array[i].passwordSlotMask = room[i].passwordSlotMask;
			ret = npMatching2CountRoomSlots(room[i].slot, room[i].passwordSlotMask, room[i].maxSlot,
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

int npMatching2CountRoomSlots(const SceUChar8 *memberSlotMask,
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

int npMatching2SetRoomMemberDataInternal(const struct NpMatching2RoomMemberDataInternalElement *element,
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
int npMatching2InsertRoomMember(SceNpMatching2RoomMemberDataInternal *member,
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

int npMatching2AddRoomMember(const struct NpMatching2RoomMemberDataInternalElement *element,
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
		ret = npMatching2SetRoomMemberDataInternal(element, group, member);
		if (ret >= 0) {
			ret = npMatching2InsertRoomMember(member, list);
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

int npMatching2MakeRoomMemberDataInternalList(List<RoomMemberElementPtr> *member,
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
		ret = npMatching2FindRoomGroup(group, groupNum, element->memberId, &found);
		if (ret < 0)
			break;
		ret = npMatching2AddRoomMember(element, myMemberId, found, list);
		if (ret < 0)
			break;
	}
	if (node != NULL) {
		npMatching2FreeRoomMemberDataInternalList(list->members, 0);
		return ret;
	}
	return 0;
}

int npMatching2MakeRoomDataInternal(SceNpMatching2RoomId roomId,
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
	ret = npMatching2MakeRoomGroupList(room->slot, room->group, room->groupLabel,
		room->groupLabelNum, room->passwordSlotMask, &data->roomGroup, &data->roomGroupNum);
	if (ret < 0)
		return ret;
	if (data->roomGroup == NULL) {
		data->passwordSlotMask = room->passwordSlotMask;
		ret = npMatching2CountRoomSlots(room->slot, room->passwordSlotMask, room->maxSlot,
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
	ret = npMatching2MakeRoomDataInternal(roomId, room, internal);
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

int npMatching2MakeRoomMessageSlotMask(List<RoomMemberElementPtr> *member, SceUChar8 castType,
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
