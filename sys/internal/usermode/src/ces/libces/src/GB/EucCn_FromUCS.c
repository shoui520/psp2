#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_gb_profile.h"

int sceCesUcs4ToEucCn(uint32_t ucs4, const SceCesEucCnUcsProfile *prof, uint8_t *eucCnBuf,
		      uint32_t eucCnMax, uint32_t *eucCnSize)
{
	if (prof == NULL || prof->types >= 0x20001u) {
		int err = _SCE_CES_UCS4_CHECK_CODE(ucs4);
		if (eucCnSize != NULL)
			*eucCnSize = 0;
		if (err != SCE_CES_OK)
			return err;
		return SCE_CES_ERROR_INVALID_PROFILE;
	}
	if (ucs4 == 0x0e || ucs4 == 0x8e || ucs4 == 0x8f) {
		if (eucCnSize != NULL)
			*eucCnSize = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	}
	if (ucs4 >= 0x80 && ucs4 <= 0x9f) {
		if (eucCnSize != NULL)
			*eucCnSize = 1;
		if (eucCnBuf == NULL)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		if (eucCnMax == 0)
			return SCE_CES_ERROR_DST_BUFFER_END;
		*eucCnBuf = (uint8_t)ucs4;
		return SCE_CES_OK;
	}
	return sceCesUcs4ToGb(ucs4, prof, eucCnBuf, eucCnMax, eucCnSize);
}
