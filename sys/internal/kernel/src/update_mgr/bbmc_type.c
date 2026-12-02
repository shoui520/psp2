#include "bbmc_update.h"
#include <update_mgr/update_mgr.h>

int BbmcUtilCheckFirmwareType(uint64_t hardwareInfo)
{
	uint32_t actualHardware;
	int (*getHardware)(int, uint32_t *) = sceBbmcDLUpdaterGetPkgIdForDriver;
	int result;

	UpdateUtilLockCom();
	if (!updateBbmcInitialized) {
		result = BbmcUtilInitialize();
		if (result) {
			UpdateUtilUnlockCom();
			return result;
		}
	}
	UpdateUtilUnlockCom();
	if (!BbmcUtilIsAvailable())
		return SCE_SBL_US_ERROR_NOT_FOUND;
	result = getHardware(updateBbmcContext.subscriber.subscriberId,
		&actualHardware);
	if (!result && (uint64_t)actualHardware != hardwareInfo)
		result = SCE_SBL_US_ERROR_NOT_FOUND;
	return result;
}
