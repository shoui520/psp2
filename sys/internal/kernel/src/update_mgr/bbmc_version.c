#include "bbmc_update.h"
#include <update_mgr/update_mgr.h>

int BbmcUtilGetFirmwareVersion(uint32_t *version)
{
	int result;

	if (!version)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	UpdateUtilLockCom();
	if (updateBbmcInitialized) {
		result = SCE_SBL_US_ERROR_NOT_FOUND;
	} else {
		result = BbmcUtilInitialize();
		if (result) {
			UpdateUtilUnlockCom();
			return result;
		}
	}
	UpdateUtilUnlockCom();
	if (!BbmcUtilIsAvailable())
		return result;
	if (updateBbmcContext.firmwareVersion) {
		*version = updateBbmcContext.firmwareVersion;
		return 0;
	}
	result = sceBbmcDLUpdaterGetArchiveVersionForDriver(
		updateBbmcContext.subscriber.subscriberId, version);
	if (!result)
		updateBbmcContext.firmwareVersion = *version;
	return result;
}
