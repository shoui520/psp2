#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_big5_profile.h"

int sceCesUcs4ToBig5(uint32_t ucs4, const SceCesBig5UcsProfile *prof, uint8_t *big5Buf,
		     uint32_t big5Max, uint32_t *big5Size)
{
	int ret = _SCE_CES_UCS4_CHECK_CODE(ucs4);
	uint8_t sbc;

	if (big5Size != NULL)
		*big5Size = 0;
	if (ret != SCE_CES_OK)
		return ret;
	if (prof == NULL)
		return SCE_CES_ERROR_INVALID_PROFILE;

	ret = sceCesUcs4ToSbc(ucs4, prof->Roma, &sbc);
	if (ret != SCE_CES_ERROR_UNASSIGNED_CODE) {
		if (big5Size != NULL)
			*big5Size = 1;
		if (ret == SCE_CES_OK) {
			if (big5Buf == NULL)
				return SCE_CES_ERROR_INVALID_DST_BUFFER;
			if (big5Max == 0)
				return SCE_CES_ERROR_DST_BUFFER_END;
			*big5Buf = sbc;
		}
		return ret;
	}

	uint32_t code = prof->big5Code_from_ucs4(prof, ucs4);
	if (code == 0)
		return SCE_CES_ERROR_UNASSIGNED_CODE;

	if (big5Size != NULL)
		*big5Size = 2;
	if (big5Buf == NULL)
		return SCE_CES_ERROR_INVALID_DST_BUFFER;
	if (big5Max < 2)
		return SCE_CES_ERROR_DST_BUFFER_END;
	big5Buf[0] = (uint8_t)(code >> 8);
	big5Buf[1] = (uint8_t)code;
	return SCE_CES_OK;
}
