#include <stddef.h>
#include "ces_mbcs_profile.h"

int sceCesMbcToUcs2(const SceCesMbcsUcsProfile *prof, const uint8_t *mbcsBuf, uint32_t mbcsMax,
		    uint32_t *mbcsSize, uint16_t *ucs2)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesMbcToUcs4(prof, mbcsBuf, mbcsMax, mbcsSize, &ucs4);
	if (ret == SCE_CES_OK && ucs4 > UINT16_MAX) {
		if (ucs2 != NULL)
			*ucs2 = 0;
		return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
	}
	if (ucs2 != NULL)
		*ucs2 = (uint16_t)ucs4;
	else if (ret == SCE_CES_OK)
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	return ret;
}
