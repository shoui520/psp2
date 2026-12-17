/*
 * plus_vshbridge.c: CloudData / LocalBackup SceVshBridge user-side syscall wrappers
 * (0x8103D16C..0x8103D1C4).
 */
#include <scetypes.h>

extern int _vshAppMgrCloudDataSetupKey(void *key);
extern int _vshSblAuthMgrVerifySpsfo(const char *path, void *sfo, SceSize size, void *args);
extern int _vshAppMgrCloudDataCreateHeader(const void *keySpec, SceUInt64 size,
					   const void *hash, void *outHeader);
extern int _vshAppMgrCloudDataSrcMount(int mountType, const char *titleId, char *outMountPoint);
extern int _vshAppMgrCloudDataDstCreateMount(const char *titleId, char *outMountPoint);
extern int _vshAppMgrCloudDataVerifyHeader(const void *header);
extern int _vshAppMgrCloudDataGetMcId(int flag, void *outMcId);
extern int _vshAppMgrIsExclusiveProcessRunning(const char *titleId);
extern int _vshAppMgrSaveDataLocalBackupTargetRemoveItem(const char *titleId, int flags);
extern int _vshAppMgrLocalBackupGetOfflineId(void *outOfflineId);
extern int _vshAppMgrLocalBackupVerifyOfflineHeader(const void *header);
extern int _vshAppMgrSaveDataNotifyBackupFinished(const char *titleId, int result);

int vshAppMgrCloudDataCreateHeader(const void *keySpec, SceUInt64 size,
				   const void *hash, void *outHeader)
{
	return _vshAppMgrCloudDataCreateHeader(keySpec, size, hash, outHeader);
}

int vshAppMgrCloudDataSrcMount(int mountType, const char *titleId, char *outMountPoint)
{
	return _vshAppMgrCloudDataSrcMount(mountType, titleId, outMountPoint);
}

int vshAppMgrCloudDataDstCreateMount(const char *titleId, char *outMountPoint)
{
	return _vshAppMgrCloudDataDstCreateMount(titleId, outMountPoint);
}

int vshAppMgrCloudDataVerifyHeader(const void *header)
{
	return _vshAppMgrCloudDataVerifyHeader(header);
}

int vshAppMgrCloudDataGetMcId(int flag, void *outMcId)
{
	return _vshAppMgrCloudDataGetMcId(flag, outMcId);
}

int vshAppMgrIsExclusiveProcessRunning(const char *titleId)
{
	return _vshAppMgrIsExclusiveProcessRunning(titleId);
}

int vshAppMgrSaveDataLocalBackupTargetRemoveItem(const char *titleId, int flags)
{
	return _vshAppMgrSaveDataLocalBackupTargetRemoveItem(titleId, flags);
}

int vshAppMgrLocalBackupGetOfflineId(void *outOfflineId)
{
	return _vshAppMgrLocalBackupGetOfflineId(outOfflineId);
}

int vshAppMgrLocalBackupVerifyOfflineHeader(const void *header)
{
	return _vshAppMgrLocalBackupVerifyOfflineHeader(header);
}

int vshAppMgrCloudDataSetupKey(void *key)
{
	return _vshAppMgrCloudDataSetupKey(key);
}

int vshSblAuthMgrVerifySpsfo(const char *path, void *sfo, SceSize size)
{
	return _vshSblAuthMgrVerifySpsfo(path, sfo, size, 0);
}

int vshAppMgrSaveDataNotifyBackupFinished(const char *titleId, int result)
{
	return _vshAppMgrSaveDataNotifyBackupFinished(titleId, result);
}

#ifdef PLUS_GAMEDATA_EXTRA
extern int _vshRtcGetCurrentSecureTick(void *tick);

int vshRtcGetCurrentSecureTick(void *tick)
{
	return _vshRtcGetCurrentSecureTick(tick);
}
#endif
