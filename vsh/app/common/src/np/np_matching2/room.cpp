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
