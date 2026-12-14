#include "update_internal.h"
#include "motion_update.h"
#include <kernel/threadmgr_driver.h>

int MotionUtilSendCommand(void)
{
	unsigned int resultPattern;
	int retries = 2;
	int result;

	for (;;) {
		resultPattern = 0;
		if (sceMotionDevUpdateSendCommand(MotionUtilCommandComplete,
			    &updateMotionRequest, &updateMotionResponse,
			    &updateMotionEvent) == 0) {
			result = sceKernelWaitEventFlag(updateMotionEvent.eventFlagId,
				3, 5, &resultPattern, NULL);
			if (result == 0 && !(resultPattern & 2) &&
			    updateMotionResponse.payload.control == 6)
				return result;
		}
		if (--retries == 0)
			return SCE_SBL_US_ERROR_IO;
	}
}
