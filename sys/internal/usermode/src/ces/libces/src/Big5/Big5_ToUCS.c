#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_big5_profile.h"

int sceCesBig5ToUcs4(const SceCesBig5UcsProfile *prof, const uint8_t *big5Buf, uint32_t big5Max,
		     uint32_t *big5Size, uint32_t *ucs4)
{
	uint32_t ucs = 0;
	int ret;

	if (prof == NULL || big5Buf == NULL || big5Max == 0) {
		if (big5Size != NULL)
			*big5Size = 0;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return (prof == NULL) ? SCE_CES_ERROR_INVALID_PROFILE
				      : SCE_CES_ERROR_INVALID_SRC_BUFFER;
	}

	uint8_t lead = big5Buf[0];
	if (lead <= 0x7f) {
		if (big5Size != NULL)
			*big5Size = 1;
		return sceCesSbcToUcs4(prof->Roma, lead, ucs4);
	}
	if (lead == 0x80 || lead == 0xff) {
		if (big5Size != NULL)
			*big5Size = 1;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}

	if (big5Size != NULL)
		*big5Size = 2;
	if (big5Max < 2) {
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_SRC_BUFFER_END;
	}

	uint8_t second = big5Buf[1];
	if (second < 0x40 || (second >= 0x7f && second <= 0xa0) || second == 0xff) {
		if (second == 0 && big5Size != NULL)
			*big5Size = 1;
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}

	uint16_t code = (uint16_t)(((uint16_t)lead << 8) | second);
	if (lead < 0xa1) {
		if (lead < 0x8e) {
			if (prof->uda3_to_ucs4 == NULL) {
				if (ucs4 != NULL)
					*ucs4 = 0;
				return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			ret = prof->uda3_to_ucs4(prof, lead, second, &ucs);
		} else {
			if (prof->uda2_to_ucs4 == NULL) {
				if (ucs4 != NULL)
					*ucs4 = 0;
				return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			ret = prof->uda2_to_ucs4(prof, lead, second, &ucs);
		}
	} else if (lead <= 0xa3) {
		if (prof->symbol_to_ucs4 == NULL) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_UNASSIGNED_CODE;
		}
		ret = prof->symbol_to_ucs4(prof, lead, second, &ucs);
	} else if (lead <= 0xc8) {
		if (code <= 0xc67e) {
			if (prof->level1_to_ucs4 == NULL) {
				if (ucs4 != NULL)
					*ucs4 = 0;
				return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			ret = prof->level1_to_ucs4(prof, lead, second, &ucs);
		} else {
			if (prof->eten_to_ucs4 == NULL) {
				if (ucs4 != NULL)
					*ucs4 = 0;
				return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			ret = prof->eten_to_ucs4(prof, lead, second, &ucs);
		}
	} else if (lead <= 0xf9) {
		if (code <= 0xf9d5) {
			if (prof->level2_to_ucs4 == NULL) {
				if (ucs4 != NULL)
					*ucs4 = 0;
				return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			ret = prof->level2_to_ucs4(prof, lead, second, &ucs);
		} else {
			if (prof->eten_to_ucs4 == NULL) {
				if (ucs4 != NULL)
					*ucs4 = 0;
				return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			ret = prof->eten_to_ucs4(prof, lead, second, &ucs);
		}
	} else {
		if (prof->uda1_to_ucs4 == NULL) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_UNASSIGNED_CODE;
		}
		ret = prof->uda1_to_ucs4(prof, lead, second, &ucs);
	}

	if (ucs4 != NULL)
		*ucs4 = ucs;
	else if (ret == SCE_CES_OK)
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	return ret;
}
