#include "update_internal.h"

int MotionUtilGetFirmwareVersion(uint32_t *version)
{
	if (!updateMotionConnected)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if (updateMotionFirmwareVersion == 0xffff)
		*version = 0;
	else
		*version = updateMotionFirmwareVersion;
	return 0;
}

int MotionMagnUtilGetFirmwareVersion(uint32_t *version)
{
	if (!updateMotionConnected)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	if (updateMotionFirmwareVersion == 0xffff)
		*version = 0;
	else
		*version = updateMotionFirmwareVersion;
	return 0;
}
