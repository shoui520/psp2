#pragma once

#include <scetypes.h>

class IbisSystem {
public:
	static SceUInt64 CurrentTimeMillis();
	static SceUInt64 GetProcessTimeMillis();
};
