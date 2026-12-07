/*
 * SceVshBridge user-side syscall wrappers used by VSH storage format and reset plugins.
 */
#include <fw.h>
#include <scetypes.h>
#include <intrmgr/syscall_copy.h>
#include <vshbridge/vshbridge.h>

extern int _vshSblSsGetNvsData(int area, void *buf, SceSize size, const SyscallSizeArgs *args);
extern int _vshAppMgrCloudDataGetMcId(int type, void *mcId);
extern int _vshAppMgrCloudDataSetMcId(int type, const void *mcId);
#if FW_DEVKIT && !defined(VSHBRIDGE_STUB_NO_DEBUG_TICK)
extern int _vshRtcSetCurrentDebugNetworkTick(const struct SceRtcTick *tick);

int vshRtcSetCurrentDebugNetworkTick(const struct SceRtcTick *tick)
{
	return _vshRtcSetCurrentDebugNetworkTick(tick);
}
#endif

SceUInt32 vshSblSsGetNvsData(int area, void *buf, SceSize size)
{
	SyscallSizeArgs args;

	args.size = size;
	return (SceUInt32)_vshSblSsGetNvsData(area, buf, size, &args);
}

int vshAppMgrCloudDataGetMcId(int type, void *mcId)
{
	return _vshAppMgrCloudDataGetMcId(type, mcId);
}

int vshAppMgrCloudDataSetMcId(int type, const void *mcId)
{
	return _vshAppMgrCloudDataSetMcId(type, mcId);
}
