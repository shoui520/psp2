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
