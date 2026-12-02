#include "spkg_peripherals.h"
#include <update_mgr/update_mgr.h>

int SysconUtilCheckFirmwareType(uint64_t hardwareInfo, int kind)
{
	int result;
	uint32_t hardwareType = (uint32_t)(hardwareInfo >> 32) & 0xffffff00u;

	result = ((SceSysconForDriver_CBD6D8BC() & 0xffffff00u) ==
		hardwareType) ? 0 : SCE_SBL_US_ERROR_NOT_FOUND;
	if (kind && updateSysconDownloader)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	return result;
}
