/*
 * SceVshBridge user-side syscall wrappers statically linked into os0:ue/safemode.self.
 */
#include <scetypes.h>
#include <intrmgr/syscall_copy.h>
#include <vshbridge/vshbridge.h>

extern int _vshSblSsGetNvsData(int area, void *buf, SceSize size, const SyscallSizeArgs *args);
extern int _vshAppMgrCloudDataGetMcId(int type, void *mcId);
extern int _vshAppMgrCloudDataSetMcId(int type, const void *mcId);
extern int _vshKernelShutdownSystem(const void *param);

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

int vshKernelShutdownSystem(const void *param)
{
	return _vshKernelShutdownSystem(param);
}
