/*
 * SceAuthResetPlugin: factory reset sequence and registry error notification.
 */
#include <fw.h>
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <dir/dir.h>
#include <thread/thread.h>
#include <vshbridge/vshbridge.h>
#include "format_partition.h"
#include "auth_reset_plugin.h"

extern "C" {
int sceRegMgrSetKeyInt(const char *category, const char *name, int value);
int sceRegMgrIsBlueScreen(int error);
int sceErrorHistoryClearError(int mode);
int SceNetCtl_2FB386D9(void);
int sceNpDrmRemoveActData(SceUInt64 *accountId);
#if FW_DEVKIT
int vshRtcSetCurrentDebugNetworkTick(const struct SceRtcTick *tick);
#endif
}

#define AUTH_RESET_MOUNT_UR0		0x600
#define AUTH_RESET_MOUNT_UD0		0x700
#define AUTH_RESET_PARTITION_USER	7
#define AUTH_RESET_PARTITION_UPDATER	11

struct RegMgrErrorParam {
	int errorCode;
	int showRebootError;
};

int authResetDoFactoryReset(void)
{
	int firstError = 0;
	int ret;

	ret = sceRegMgrSetKeyInt("/CONFIG/SYSTEM", "init_settings", 16);
	if (ret != 0) {
		authResetNotifyRegMgrError(ret, 1);
		firstError = ret;
	}

	if (vshIoUmount(AUTH_RESET_MOUNT_UR0, 0, 0, 0) != 0)
		vshIoUmount(AUTH_RESET_MOUNT_UR0, 1, 0, 0);
	ret = vshFormatPartition(AUTH_RESET_PARTITION_USER, 0);
	if (ret != 0 && firstError == 0)
		firstError = ret;

	if (vshIoUmount(AUTH_RESET_MOUNT_UD0, 0, 0, 0) != 0)
		vshIoUmount(AUTH_RESET_MOUNT_UD0, 1, 0, 0);
	ret = vshFormatPartition(AUTH_RESET_PARTITION_UPDATER, 0);
	if (ret != 0 && firstError == 0)
		firstError = ret;

	ret = sceErrorHistoryClearError(0);
	if (ret != 0 && firstError == 0)
		firstError = ret;

	ret = SceNetCtl_2FB386D9();
	if (ret != 0 && firstError == 0)
		firstError = ret;

	ret = paf::Dir::RemoveRecursive("tm0:drm/magicgate/");
	if (ret != 0 && firstError == 0)
		firstError = ret;

	SceUInt64 accountId = 0;
	sceNpDrmRemoveActData(&accountId);

#if FW_DEVKIT
	vshRtcSetCurrentDebugNetworkTick(NULL);
#endif

	return firstError;
}

void authResetPrepareFactoryReset(int powerLockResult)
{
	(void)powerLockResult;
}

static int regMgrErrorSyncCallback(void *arg)
{
	RegMgrErrorParam *param = static_cast<RegMgrErrorParam *>(arg);
	int mode;

	if (sceRegMgrIsBlueScreen(param->errorCode) == 1) {
		mode = 4;
	} else {
		if (param->showRebootError != 1)
			return 0;
		mode = 5;
	}
	SceShellUtil_BB54D049(mode, (uint32_t)param->errorCode, 0);
	return 0;
}

__attribute__((noinline))
int authResetNotifyRegMgrError(int error, int showRebootError)
{
	RegMgrErrorParam *param = new RegMgrErrorParam;

	if (param != NULL) {
		param->errorCode = error;
		param->showRebootError = showRebootError;
	}

	if (!paf::thread::ThreadIDCache::Check(paf::thread::ThreadIDCache::Type_Main))
		return paf::thread::SyncCall::main_thread_synccall.Call(regMgrErrorSyncCallback, param);

	int mode;
	if (sceRegMgrIsBlueScreen(param->errorCode) == 1) {
		mode = 4;
	} else {
		if (param->showRebootError != 1)
			return param->showRebootError;
		mode = 5;
	}
	return SceShellUtil_BB54D049(mode, (uint32_t)param->errorCode, 0);
}
