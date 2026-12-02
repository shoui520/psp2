#include "update_internal.h"
#include "spkg_peripherals.h"

int MotionUtilCheckFirmwareType(uint64_t hardwareInfo)
{
	if (updateSysconDownloader || !updateMotionConnected)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if ((((unsigned int)(hardwareInfo >> 32) ^
	      updateMotionHardwareType) & 0xffu) == 0)
		return 0;
	return SCE_SBL_US_ERROR_NOT_FOUND;
}
