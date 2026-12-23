/*
 * SceVshBridge user-side syscall wrappers used by debug_settings_plugin and rtc_util.
 */
#include <stddef.h>
#include <fw.h>
#include <scetypes.h>
#include <kernel/syscall_copy.h>

struct SceRtcTick;

struct PowerBatteryFakeStatus {
	SceSize size;
	SceUInt32 remainCapacity;
	SceUInt32 fullCapacity;
	SceInt32 timeToEmptyUs;
};

#if FW_TYPE_CEX
extern int _vshRtcSetCurrentDebugNetworkTick(const struct SceRtcTick *tick);

int vshRtcSetCurrentDebugNetworkTick(const struct SceRtcTick *tick)
{
	return _vshRtcSetCurrentDebugNetworkTick(tick);
}
#endif

extern int _vshRtcSetCurrentNetworkTick(const struct SceRtcTick *tick);

int vshRtcSetCurrentNetworkTick(const struct SceRtcTick *tick)
{
	return _vshRtcSetCurrentNetworkTick(tick);
}

extern int _vshRtcSetCurrentTick(const struct SceRtcTick *tick);

int vshRtcSetCurrentTick(const struct SceRtcTick *tick)
{
	return _vshRtcSetCurrentTick(tick);
}

extern int _vshAppMgrSystemParamDateTimeSetConf(const void *conf);

int vshAppMgrSystemParamDateTimeSetConf(const void *conf)
{
	return _vshAppMgrSystemParamDateTimeSetConf(conf);
}

extern int _vshPowerSetBatteryFakeStatus(const struct PowerBatteryFakeStatus *status,
					 const SyscallSizeArgs *args);

int vshPowerSetBatteryFakeStatus(const struct PowerBatteryFakeStatus *status)
{
	SyscallSizeArgs args;

	args.size = status != NULL ? status->size : 0;
	return _vshPowerSetBatteryFakeStatus(status, &args);
}

#if FW_TYPE_TOOL
extern int _vshSDfCtlSetBootParameter(const char *path, SceSize len, int val, SceUInt32 *reserved);

int vshSDfCtlSetBootParameter(const char *path, SceSize len, int val)
{
	SceUInt32 reserved[3];

	return _vshSDfCtlSetBootParameter(path, len, val, reserved);
}
#endif
