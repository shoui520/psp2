#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_ks_profile.h"

int _sceCesKsToUcs4(const SceCesKsUcsProfile *prof, const uint8_t *ksBuf, uint32_t ksMax,
		    uint32_t *ksSize, uint32_t *ucs4)
{
	uint8_t lead = ksBuf[0];
	uint32_t ucs = 0;
	int ret;

	if (lead <= 0x7f) {
		if (ksSize != NULL)
			*ksSize = 1;
		if (lead != 0x0e || prof->cef_type != CES_KS_TYPE_EUC_KR)
			return sceCesSbcToUcs4(prof->Roma, lead, ucs4);
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}

	if (lead <= 0x9f && prof->cef_type == CES_KS_TYPE_EUC_KR) {
		if (ksSize != NULL)
			*ksSize = 1;
		if (lead == 0x8e || lead == 0x8f) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		if (ucs4 != NULL) {
			*ucs4 = lead;
			return SCE_CES_OK;
		}
		return SCE_CES_ERROR_INVALID_DST_BUFFER;
	}

	if (lead == 0x80 || (lead == 0xa0 && prof->cef_type == CES_KS_TYPE_EUC_KR) || lead == 0xff) {
		if (ksSize != NULL)
			*ksSize = 1;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}

	if (ksSize != NULL)
		*ksSize = 2;
	if (ksMax < 2) {
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_SRC_BUFFER_END;
	}

	uint8_t second = ksBuf[1];
	if (second < 0x41 || (second > 0x5a && second < 0x61) || (second > 0x7a && second < 0x81) ||
	    second == 0xff) {
		if (second == 0 && ksSize != NULL)
			*ksSize = 1;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}

	uint32_t ksc = ((uint32_t)lead << 8) | second;
	if (lead < 0xa1) {
		if (prof->uhc1_to_ucs4 == NULL) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		ret = prof->uhc1_to_ucs4(prof, ksc, &ucs);
	} else if (second < 0xa1) {
		if (prof->uhc2_to_ucs4 == NULL) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_INVALID_ENCODE;
		}
		ret = prof->uhc2_to_ucs4(prof, ksc, &ucs);
	} else {
		int row = lead - 0xa0;
		if (row <= 15) {
			if (prof->symbol_to_ucs4 == NULL) {
				if (ucs4 != NULL)
					*ucs4 = 0;
				return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			ret = prof->symbol_to_ucs4(prof, ksc, &ucs);
		} else if (row <= 41) {
			ret = _sceCesKsHangul_ToUcs4(prof, ksc, &ucs);
		} else {
			ret = _sceCesKsHanja_ToUcs4(prof, ksc, &ucs);
		}
	}

	if (ucs4 != NULL)
		*ucs4 = ucs;
	else if (ret == SCE_CES_OK)
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	return ret;
}

int sceCesKsToUcs4(const SceCesKsUcsProfile *prof, const uint8_t *ksBuf, uint32_t ksMax,
		   uint32_t *ksSize, uint32_t *ucs4)
{
	int ret;

	if (prof != NULL) {
		if (ksBuf != NULL && ksMax != 0)
			return _sceCesKsToUcs4(prof, ksBuf, ksMax, ksSize, ucs4);
		ret = SCE_CES_ERROR_INVALID_SRC_BUFFER;
	} else {
		ret = SCE_CES_ERROR_INVALID_PROFILE;
	}
	if (ksSize != NULL)
		*ksSize = 0;
	if (ucs4 != NULL)
		*ucs4 = 0;
	return ret;
}
