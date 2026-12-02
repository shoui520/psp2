/*
 * AutoLocationTrigger implementation.
 */
#include "trigger_util.h"

#include <libkernel/libkernel.h>

struct TriggerUtilPeriodicParam {
	SceUInt32 version;
	SceInt32 flag;
	SceInt32 interval;
	SceUInt8 unknown0c;
	SceUInt8 unknown0d;
	SceUInt8 reserved[0x42];
};

extern "C" {
int sceTriggerUtilRegisterPeriodicTimer(const char *titleId, const TriggerUtilPeriodicParam *param,
					int arg2, int arg3, int arg4);
int sceTriggerUtilGetPeriodicTimerRemainingTime(int arg0, SceUInt32 *outRemaining,
						int arg2, int arg3);
}

int AutoLocationTrigger::GetInterval()
{
	return 30;
}

int AutoLocationTrigger::GetFlag()
{
	return 15;
}

int AutoLocationTrigger::Register(int flag, int interval)
{
	TriggerUtilPeriodicParam param;

	sceClibMemset(&param, 0, sizeof(param));
	param.version = 0x03100000;
	param.flag = flag;
	param.interval = interval;
	param.unknown0c = 1;
	param.unknown0d = 1;
	return sceTriggerUtilRegisterPeriodicTimer("NPXS10024", &param, 0, 0, 0);
}

bool AutoLocationTrigger::IsEnabled()
{
	SceUInt32 remaining;
	return sceTriggerUtilGetPeriodicTimerRemainingTime(0, &remaining, 0, 0) == 0;
}
