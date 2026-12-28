/*
 * dailychecker_bg_vshbridge.c: CloudData SceVshBridge wrappers not provided by
 * vsh/app/shell/vshbridge_wrappers.c.
 */
#include <scetypes.h>

extern int _vshAppMgrCloudDataCreateHeader(const void *keySpec, SceUInt64 size,
					   const void *hash, void *outHeader);
#if FW_TYPE_CEX
extern int _vshAppMgrCloudDataSrcMount(int mountType, const char *titleId, char *outMountPoint);
#endif
extern int _vshAppMgrCloudDataGetMcId(int flag, void *outMcId);
extern int _vshAppMgrIsExclusiveProcessRunning(const char *titleId);
extern int _vshAppMgrSaveDataLocalBackupTargetGetList(void *outList);
extern int _vshAppMgrCloudDataDstCreateMount(const char *titleId, char *outMountPoint);
extern int _vshAppMgrCloudDataVerifyHeader(const void *header);
extern int _vshAppMgrLocalBackupVerifyOfflineHeader(const void *header);
extern int _vshAppMgrSaveDataNotifyBackupFinished(const char *titleId, int result);

int vshAppMgrCloudDataCreateHeader(const void *keySpec, SceUInt64 size,
				   const void *hash, void *outHeader)
{
	return _vshAppMgrCloudDataCreateHeader(keySpec, size, hash, outHeader);
}

#if FW_TYPE_CEX
int vshAppMgrCloudDataSrcMount(int mountType, const char *titleId, char *outMountPoint)
{
	return _vshAppMgrCloudDataSrcMount(mountType, titleId, outMountPoint);
}
#endif

int vshAppMgrCloudDataGetMcId(int flag, void *outMcId)
{
	return _vshAppMgrCloudDataGetMcId(flag, outMcId);
}

int vshAppMgrIsExclusiveProcessRunning(const char *titleId)
{
	return _vshAppMgrIsExclusiveProcessRunning(titleId);
}

int vshAppMgrSaveDataLocalBackupTargetGetList(void *outList)
{
	return _vshAppMgrSaveDataLocalBackupTargetGetList(outList);
}

int vshAppMgrCloudDataDstCreateMount(const char *titleId, char *outMountPoint)
{
	return _vshAppMgrCloudDataDstCreateMount(titleId, outMountPoint);
}

int vshAppMgrCloudDataVerifyHeader(const void *header)
{
	return _vshAppMgrCloudDataVerifyHeader(header);
}

int vshAppMgrLocalBackupVerifyOfflineHeader(const void *header)
{
	return _vshAppMgrLocalBackupVerifyOfflineHeader(header);
}

int vshAppMgrSaveDataNotifyBackupFinished(const char *titleId, int result)
{
	return _vshAppMgrSaveDataNotifyBackupFinished(titleId, result);
}
