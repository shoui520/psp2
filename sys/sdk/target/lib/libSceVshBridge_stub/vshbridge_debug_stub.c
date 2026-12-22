/*
 * SceVshBridge user-side syscall wrappers used by debug_settings_plugin.
 */
#include <fw.h>
#include <scetypes.h>

struct SceRtcTick;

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

#if FW_TYPE_TOOL
extern int _vshSDfCtlSetBootParameter(const char *path, SceSize len, int val, SceUInt32 *reserved);

int vshSDfCtlSetBootParameter(const char *path, SceSize len, int val)
{
	SceUInt32 reserved[3];

	return _vshSDfCtlSetBootParameter(path, len, val, reserved);
}
#endif
