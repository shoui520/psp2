#include "update_internal.h"
#include "snvs.h"
#include "spkg.h"

int SpkgInfoUtilGetVersion(int packageType, int flags, unsigned int *version,
		int loadSm, int existingSmId)
{
	unsigned int value = 0;
	uint32_t purpose, bank;
	int result;

	if (!version)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	result = SpkgInfoUtilTranslateParams(packageType, flags, &purpose, &bank);
	if (result == SCE_SBL_US_ERROR_NOT_FOUND)
		return result;
	if (result)
		return result;
	result = SpkgInfoUtilGetSNVSValue(purpose, 0, bank, &value, sizeof(value),
			loadSm, existingSmId);
	if (result)
		return result;
	if (value != 0xdeadbeef) {
		*version = value;
		return result;
	}
	if ((unsigned int)packageType - 1 <= 20) {
		if (((1u << ((unsigned int)packageType - 1)) & 0x100101) != 0)
			result = FW_VERSION & 0xffff0000u;
		else
			result = 0;
	}
	*version = result;
	return 0;
}
