#include "update_internal.h"

int CpUtilGetBoardVersion(uint32_t *version)
{
	if (!updateCpupConnected)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	*version = updateCpupBoardVersion;
	return 0;
}
