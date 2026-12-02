#include "update_internal.h"
#include "spkg.h"

int SpkgUtilUpdateSpackage(int packageType, void *buffer, SceSize size,
		uint32_t flags, uint32_t *requestId)
{
	return SpkgUtilSpackageTopHalf(1, packageType, buffer, size, flags, requestId);
}

int SpkgUtilInspectSpackage(int packageType, void *buffer, SceSize size,
		uint32_t flags, uint32_t *requestId)
{
	if (!updateInitialized)
		return SCE_SBL_US_ERROR_INVALID_STATE;
	return SpkgUtilSpackageTopHalf(2, packageType, buffer, size, flags, requestId);
}

int SpkgUtilExtractSpackage(int packageType, void *buffer, SceSize size,
		uint32_t flags, uint32_t *requestId)
{
	return SpkgUtilSpackageTopHalf(3, packageType, buffer, size, flags, requestId);
}
