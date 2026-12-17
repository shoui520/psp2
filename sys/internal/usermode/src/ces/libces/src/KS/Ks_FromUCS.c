#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_ks_profile.h"

int sceCesUcs4ToKs(uint32_t ucs4, const SceCesKsUcsProfile *prof, uint8_t *ksBuf,
		   uint32_t ksMax, uint32_t *ksSize)
{
	int ret = _SCE_CES_UCS4_CHECK_CODE(ucs4);
	uint8_t sbc;

	if (ksSize != NULL)
		*ksSize = 0;
	if (ret != SCE_CES_OK)
		return ret;
	if (prof == NULL)
		return SCE_CES_ERROR_INVALID_PROFILE;

	ret = sceCesUcs4ToSbc(ucs4, prof->Roma, &sbc);
	if (ret != SCE_CES_ERROR_UNASSIGNED_CODE) {
		if (ksSize != NULL)
			*ksSize = 1;
		if (ret == SCE_CES_OK) {
			if (ksBuf == NULL)
				return SCE_CES_ERROR_INVALID_DST_BUFFER;
			if (ksMax == 0)
				return SCE_CES_ERROR_DST_BUFFER_END;
			*ksBuf = sbc;
		}
		return ret;
	}

	if (prof->ksCode_from_ucs4 == NULL)
		return SCE_CES_ERROR_INVALID_PROFILE;

	uint16_t code = prof->ksCode_from_ucs4(prof, ucs4);
	if (code == 0)
		return SCE_CES_ERROR_UNASSIGNED_CODE;

	if (ksSize != NULL)
		*ksSize = 2;
	if (ksBuf == NULL)
		return SCE_CES_ERROR_INVALID_DST_BUFFER;
	if (ksMax < 2)
		return SCE_CES_ERROR_DST_BUFFER_END;
	ksBuf[0] = (uint8_t)(code >> 8);
	ksBuf[1] = (uint8_t)code;
	return SCE_CES_OK;
}
