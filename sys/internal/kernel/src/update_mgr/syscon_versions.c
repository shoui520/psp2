#include "spkg_peripherals.h"
#include <update_mgr/update_mgr.h>

int SysconUtilGetFirmwareVersion(uint32_t *version)
{
	if (!updateUseMotionService)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	*version = updateSysconFirmwareVersion;
	return 0;
}

int SysconUtilGetDownloaderVersion(uint32_t *version)
{
	if (!updateUseSysconUpdateService)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	*version = updateSysconDownloaderVersion & 0xffff00;
	return 0;
}
