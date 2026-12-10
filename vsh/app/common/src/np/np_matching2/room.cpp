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
