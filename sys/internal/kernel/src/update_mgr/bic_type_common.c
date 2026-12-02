#include "spkg_peripherals.h"
#include <update_mgr/update_mgr.h>
#include "snvs.h"

extern int updateSysconDownloader;
extern unsigned int updateSysconHardwareInfo;

int BicUtilCheckFirmwareTypeCommon(uint64_t hardwareInfo, unsigned int kind)
{
	uint32_t firmwareVersion = updateBatteryFirmwareVersion;
	uint32_t batteryHardwareInfo = updateBatteryHardwareInfo;
	uint32_t storedHardwareInfo = 0, storedFirmwareVersion = 0;
	uint32_t batteryType = (uint32_t)(hardwareInfo >> 32);
	uint32_t requestedHardwareInfo;
	int downloader = updateSysconDownloader;

	if (downloader)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if (kind > 1)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	requestedHardwareInfo = batteryType >> 16;
	if (SpkgInfoUtilGetSNVSValue(10, 2, downloader, &storedHardwareInfo,
			sizeof(storedHardwareInfo), 1, -1) ||
	    SpkgInfoUtilGetSNVSValue(10, 0, 0, &storedFirmwareVersion,
			sizeof(storedFirmwareVersion), 1, -1))
		return SCE_SBL_US_ERROR_IO;
	if (batteryHardwareInfo != 0xfffe) {
		if ((batteryHardwareInfo != storedHardwareInfo &&
		     SpkgInfoUtilSetSNVSValue(10, 2, 0, &batteryHardwareInfo,
				sizeof(batteryHardwareInfo), 1, -1)) ||
		    (firmwareVersion != storedFirmwareVersion &&
		     SpkgInfoUtilSetSNVSValue(10, 0, 0, &firmwareVersion,
				sizeof(firmwareVersion), 1, -1)))
			return SCE_SBL_US_ERROR_IO;
	} else {
		batteryHardwareInfo = storedHardwareInfo;
		firmwareVersion = storedFirmwareVersion;
	}
	if (requestedHardwareInfo != batteryHardwareInfo)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if ((updateSysconHardwareInfo & 0xffffff00u) !=
	    ((uint32_t)hardwareInfo & 0xffffff00u))
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if (kind && firmwareVersion != (uint16_t)batteryType)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	return 0;
}
