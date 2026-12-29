/*
 * Extended DebugFlags helpers shared by SceNearAutoCheckin (NPXS10025) and
 * SceNear (NPXS10000). Kept separate from near_common_util.cpp so
 * near_profile's object code stays unchanged.
 */
#ifndef NEAR_DEBUG_FLAGS_H
#define NEAR_DEBUG_FLAGS_H

#include "near_common.h"

namespace near_common {

int debugFlagsInit(DebugFlags *flags);
int debugFlagsCopy(const DebugFlags *src, DebugFlags *dst);
int debugFlagsWriteDummyMode(DebugFlags *flags, bool enabled);
int debugFlagsReadDummyMode(DebugFlags *flags, bool *outEnabled);

inline bool debugFlagsGetDebugMode()
{
	return DebugFlags::GetInstance()->debugMode;
}
bool debugFlagsGetDummyServer();
bool debugFlagsGetDummyLocation();
bool debugFlagsGetDummyGift();
bool debugFlagsGetDummyTitle();
bool debugFlagsGetAllowNearTest();

} /* namespace near_common */

#endif /* NEAR_DEBUG_FLAGS_H */
