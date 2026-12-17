#include "System.h"
#include <rtc.h>
#include <kernel/processmgr.h>

SceUInt64 IbisSystem::CurrentTimeMillis()
{
	SceRtcTick tick;
	if (sceRtcGetCurrentTick(&tick) != 0)
		return 0;
	return tick.tick / 1000;
}

SceUInt64 IbisSystem::GetProcessTimeMillis()
{
	return sceKernelGetProcessTimeWide() / 1000;
}
