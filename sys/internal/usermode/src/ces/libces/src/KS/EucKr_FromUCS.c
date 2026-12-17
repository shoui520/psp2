#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_ks_profile.h"

int sceCesUcs4ToEucKr(uint32_t ucs4, const SceCesEucKrUcsProfile *prof, uint8_t *eucBuf,
		      uint32_t eucMax, uint32_t *eucSize)
{
	if (prof == NULL || prof->types >= 0x20000u) {
		int err = _SCE_CES_UCS4_CHECK_CODE(ucs4);
		if (eucSize != NULL)
			*eucSize = 0;
		if (err != SCE_CES_OK)
			return err;
		return SCE_CES_ERROR_INVALID_PROFILE;
	}
	if (ucs4 == 0x0e || ucs4 == 0x8e || ucs4 == 0x8f) {
		if (eucSize != NULL)
			*eucSize = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	}
	if (ucs4 >= 0x80 && ucs4 <= 0x9f) {
		if (eucSize != NULL)
			*eucSize = 1;
		if (eucBuf == NULL)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		if (eucMax == 0)
			return SCE_CES_ERROR_DST_BUFFER_END;
		*eucBuf = (uint8_t)ucs4;
		return SCE_CES_OK;
	}
	return sceCesUcs4ToKs(ucs4, prof, eucBuf, eucMax, eucSize);
}
