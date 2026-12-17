#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_jis_profile.h"

int sceCesEucJpToUcs4(const SceCesEucJpUcsProfile *prof, const uint8_t *eucBuf, uint32_t eucMax,
		      uint32_t *eucSize, uint32_t *ucs4)
{
	if (prof == NULL) {
		if (eucSize != NULL)
			*eucSize = 0;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_PROFILE;
	}
	if (eucBuf == NULL || eucMax == 0) {
		if (eucSize != NULL)
			*eucSize = 0;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_SRC_BUFFER;
	}

	uint8_t lead = eucBuf[0];
	if (lead <= 0x7f) {
		if (eucSize != NULL)
			*eucSize = 1;
		if (lead == 0x0e) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		return sceCesSbcToUcs4(prof->Roma, lead, ucs4);
	}

	if (lead == 0x8e) {
		if (eucMax < 2) {
			if (eucSize != NULL)
				*eucSize = 2;
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_SRC_BUFFER_END;
		}
		uint8_t second = eucBuf[1];
		if (second < 0xa1 || second > 0xfe || prof->Kana == NULL) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			if (eucSize != NULL)
				*eucSize = (second != 0) ? 2 : 1;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		if (eucSize != NULL)
			*eucSize = 2;
		if (second > 0xdf) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_UNASSIGNED_CODE;
		}
		if (ucs4 == NULL)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		*ucs4 = (uint32_t)second + 0xfec0;
		return SCE_CES_OK;
	}

	if (lead == 0x8f) {
		if (eucSize != NULL)
			*eucSize = 3;
		if (eucMax < 3) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			if (eucMax >= 2 && eucBuf[1] == 0) {
				if (eucSize != NULL)
					*eucSize = 1;
				return SCE_CES_ERROR_INVALID_ENCODE;
			}
			return SCE_CES_ERROR_SRC_BUFFER_END;
		}
		uint8_t second = eucBuf[1];
		uint8_t third = eucBuf[2];
		if (second < 0xa1 || second > 0xfe || third < 0xa1 || third > 0xfe) {
			if (eucSize != NULL) {
				if (second == 0)
					*eucSize = 1;
				else if (third == 0)
					*eucSize = 2;
			}
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		uint8_t ku = (uint8_t)(second - 0xa0);
		uint8_t ten = (uint8_t)(third - 0xa0);
		uint8_t sjisKu = _sceCesJisX0213Plane2RowGetSJisRow(ku);
		if (sjisKu == 0) {
			if (prof->jisX0212_to_ucs4 != NULL) {
				uint32_t code = 0;
				int ret = prof->jisX0212_to_ucs4(prof, ku, ten, &code);
				if (ucs4 != NULL)
					*ucs4 = code;
				else if (ret == SCE_CES_OK)
					ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
				return ret;
			}
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		if (prof->types < CES_JIS_TYPE_X0213_PLANE2) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_UNASSIGNED_CODE;
		}
		return _sceCesSJisKutenToUcs4(prof, sjisKu, ten, ucs4);
	}

	if (lead >= 0xa0) {
		if (lead == 0xa0 || lead == 0xff) {
			if (eucSize != NULL)
				*eucSize = 1;
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		if (eucMax < 2) {
			if (eucSize != NULL)
				*eucSize = 2;
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_SRC_BUFFER_END;
		}
		uint8_t second = eucBuf[1];
		if (eucSize != NULL)
			*eucSize = 2;
		if (second >= 0xa1 && second <= 0xfe)
			return _sceCesSJisKutenToUcs4(prof, (uint8_t)(lead - 0xa0), (uint8_t)(second - 0xa0), ucs4);
		if (eucSize != NULL && second == 0)
			*eucSize = 1;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}

	if (eucSize != NULL)
		*eucSize = 1;
	if (ucs4 == NULL)
		return SCE_CES_ERROR_INVALID_DST_BUFFER;
	*ucs4 = lead;
	return SCE_CES_OK;
}
