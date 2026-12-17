#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_jis_profile.h"

int sceCesUcs4ToEucJp(uint32_t ucs4, const SceCesEucJpUcsProfile *prof, uint8_t *eucBuf,
		      uint32_t eucMax, uint32_t *eucSize)
{
	uint32_t jis = 0;
	int ret;

	if (prof == NULL) {
		if (eucSize != NULL)
			*eucSize = 0;
		ret = _SCE_CES_UCS4_CHECK_CODE(ucs4);
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_PROFILE;
		return ret;
	}

	ret = _sceCesUcs4ToJis(ucs4, prof, &jis);
	if (ret != SCE_CES_OK) {
		if (eucSize != NULL)
			*eucSize = 0;
		return ret;
	}

	uint8_t men = (uint8_t)((jis >> 14) & 0x7f);
	uint8_t ku = (uint8_t)((jis >> 7) & 0x7f);
	uint8_t ten = (uint8_t)(jis & 0x7f);

	if (men == 0 && ku <= 1) {
		if (ten > 0x1f) {
			if (ku != 0) {
				if (eucSize != NULL)
					*eucSize = 2;
				if (eucBuf == NULL)
					return SCE_CES_ERROR_INVALID_DST_BUFFER;
				if (eucMax < 2)
					return SCE_CES_ERROR_DST_BUFFER_END;
				eucBuf[0] = 0x8e;
				eucBuf[1] = (uint8_t)(ten | 0x80);
				return SCE_CES_OK;
			}
		} else if (ten == 0x0e || jis == 0x8f) {
			if (eucSize != NULL)
				*eucSize = 0;
			return SCE_CES_ERROR_UNASSIGNED_CODE;
		}
		if (eucSize != NULL)
			*eucSize = 1;
		if (eucBuf == NULL)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		if (eucMax == 0)
			return SCE_CES_ERROR_DST_BUFFER_END;
		eucBuf[0] = (uint8_t)jis;
		return SCE_CES_OK;
	}

	if (men == 1) {
		if (ku > 0x5e) {
			if (eucSize != NULL)
				*eucSize = 0;
			return SCE_CES_ERROR_UNASSIGNED_CODE;
		}
		if (eucSize != NULL)
			*eucSize = 2;
		if (eucBuf == NULL)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		if (eucMax < 2)
			return SCE_CES_ERROR_DST_BUFFER_END;
		eucBuf[0] = (uint8_t)(ku + 0xa0);
		eucBuf[1] = (uint8_t)(ten + 0xa0);
		return SCE_CES_OK;
	}

	if (eucSize != NULL)
		*eucSize = 3;
	if (eucBuf == NULL)
		return SCE_CES_ERROR_INVALID_DST_BUFFER;
	if (eucMax < 3)
		return SCE_CES_ERROR_DST_BUFFER_END;
	eucBuf[0] = 0x8f;
	eucBuf[1] = (uint8_t)(ku + 0xa0);
	eucBuf[2] = (uint8_t)(ten + 0xa0);
	return SCE_CES_OK;
}
