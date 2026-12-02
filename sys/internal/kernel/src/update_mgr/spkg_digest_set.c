#include "update_internal.h"
#include "snvs.h"
#include "spkg.h"

int SpkgInfoUtilSetDigest(int packageType, int flags, const void *digest,
		SceSize size, int loadSm, int existingSmId)
{
	uint32_t purpose, bank;
	int result;

	result = SpkgInfoUtilTranslateParams(packageType, flags, &purpose, &bank);
	if (result == SCE_SBL_US_ERROR_NOT_FOUND)
		return result;
	if (result)
		return result;
	return SpkgInfoUtilSetSNVSValue(purpose, 1, bank, digest, size,
			loadSm, existingSmId);
}
