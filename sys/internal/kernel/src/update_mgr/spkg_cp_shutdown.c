#include "update_internal.h"
#include <driver/dfmgr/cpup.h>
#include "spkg.h"

extern int updateCpupContext, updateCpupUpdateTriggered;

int SpkgUtilCpShutdown(int mode)
{
	if (mode) {
		if (mode == 1)
			return SpkgUtilCpReboot();
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	}
	if (updateCpupConnected && updateCpupUpdateTriggered) {
		if (updateUseCpupExtendedService)
			sceDeci4pCpupExecCommand(6);
		SceDeci4pCpupForDriver_2BAD7B39(updateCpupContext);
		return 0;
	}
	if (updateUseCpupService) {
		if (updateUseCpupExtendedService)
			sceDeci4pCpupExecCommand(6);
		sceDeci4pCpupExecCommand(2);
		return 0;
	}
	return updateUseCpupService;
}
