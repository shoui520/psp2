#include "bbmc_update.h"
#include <kernel/update_mgr.h>
#include "spkg_peripherals.h"

int BbmcUtilGetStatus(uint32_t *status)
{
	uint32_t resultStatus = 0;
	uint32_t version;
	int result;

	result = BbmcUtilGetFirmwareVersion(&version);
	if (result == SCE_SBL_US_ERROR_NOT_FOUND) {
		*status = 1;
		return 0;
	}
	if (!result) {
		result = sceBbmcDLUpdaterCheckComVersionForDriver(
			updateBbmcContext.subscriber.subscriberId, &resultStatus);
		if (!result)
			*status = resultStatus;
	}
	return result;
}
