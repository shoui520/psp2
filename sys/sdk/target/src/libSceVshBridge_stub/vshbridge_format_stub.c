/*
 * SceVshBridge user-side syscall wrappers used by VSH storage format and reset plugins.
 */
#include <fw.h>
#include <scetypes.h>
#include <intrmgr/syscall_copy.h>
#include <kernel/iofilemgr_stat.h>
#include <vshbridge/vshbridge.h>

extern int _vshSblSsGetNvsData(int area, void *buf, SceSize size, const SyscallSizeArgs *args);
extern int _vshAppMgrCloudDataGetMcId(int type, void *mcId);
extern int _vshAppMgrCloudDataSetMcId(int type, const void *mcId);
#ifdef VSHBRIDGE_STUB_PFS_ATTR
extern int _vshIoChstat(const char *path, const SceIoStat *stat, int bits, SceUInt32 *reserved);
extern int _vshAppMgrCheckPfsMounted(const char *path, SceUInt32 *reserved);
#endif
#if FW_DEVKIT && !defined(VSHBRIDGE_STUB_NO_DEBUG_TICK)
extern int _vshRtcSetCurrentDebugNetworkTick(const struct SceRtcTick *tick);

int vshRtcSetCurrentDebugNetworkTick(const struct SceRtcTick *tick)
{
	return _vshRtcSetCurrentDebugNetworkTick(tick);
}
#endif

#ifdef VSHBRIDGE_STUB_PFS_ATTR
/* the system call's last argument is a block the wrapper leaves unset */
int vshIoChstat(const char *path, const SceIoStat *stat, int bits)
{
	SceUInt32 reserved;

	return _vshIoChstat(path, stat, bits, &reserved);
}
#endif

SceUInt32 vshSblSsGetNvsData(int area, void *buf, SceSize size)
{
	SyscallSizeArgs args;

	args.size = size;
	return (SceUInt32)_vshSblSsGetNvsData(area, buf, size, &args);
}

#ifdef VSHBRIDGE_STUB_PFS_ATTR
int vshAppMgrCheckPfsMounted(const char *path)
{
	SceUInt32 reserved;

	return _vshAppMgrCheckPfsMounted(path, &reserved);
}
#endif

int vshAppMgrCloudDataGetMcId(int type, void *mcId)
{
	return _vshAppMgrCloudDataGetMcId(type, mcId);
}

int vshAppMgrCloudDataSetMcId(int type, const void *mcId)
{
	return _vshAppMgrCloudDataSetMcId(type, mcId);
}
