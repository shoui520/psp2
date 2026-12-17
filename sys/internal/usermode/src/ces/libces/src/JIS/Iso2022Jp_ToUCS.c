#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../MBCS/ces_mbcs_context.h"
#include "ces_jis_profile.h"

int sceCesIso2022JpToUcs4(const SceCesMbcsUcsContext *context, uint32_t csType, uint32_t code,
			  uint32_t *ucs4)
{
	const SceCesJisUcsProfile *prof = (const SceCesJisUcsProfile *)context->Profile;
	int ret = SCE_CES_OK;

	switch (csType) {
	case 0:
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	case 0x04420000:
	case 0x044a0000:
		return sceCesSbcToUcs4(prof->Roma, (uint8_t)code, ucs4);
	case 0x01430000:
		if (ucs4 != NULL)
			*ucs4 = code;
		return SCE_CES_OK;
	case 0x04490000:
		if (code + 0x80 >= 0xa1 && code + 0x80 <= 0xdf) {
			if (ucs4 != NULL)
				*ucs4 = code + 0xff40;
			return SCE_CES_OK;
		}
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	default:
		break;
	}

	uint8_t ku = (uint8_t)((code >> 8) - 0x20);
	uint8_t ten = (uint8_t)(code - 0x20);

	switch (csType) {
	case 0x08400000:
	case 0x08420000:
	case 0x08510000:
		return _sceCesSJisKutenToUcs4(prof, ku, ten, ucs4);
	case 0x08440000:
		if (prof->jisX0212_to_ucs4 != NULL) {
			uint32_t ucs = 0;
			ret = prof->jisX0212_to_ucs4(prof, ku, ten, &ucs);
			if (ucs == '~') {
				uint32_t romaTilde = 0;
				sceCesSbcToUcs4(prof->Roma, 0x7e, &romaTilde);
				if (romaTilde != '~')
					return SCE_CES_ERROR_UNASSIGNED_CODE;
			}
			if (ucs4 != NULL)
				*ucs4 = ucs;
		}
		return ret;
	case 0x08500000: {
		uint8_t sjisKu = _sceCesJisX0213Plane2RowGetSJisRow(ku);
		if (sjisKu == 0) {
			if (ucs4 != NULL)
				*ucs4 = 0;
			return SCE_CES_ERROR_UNASSIGNED_CODE;
		}
		return _sceCesSJisKutenToUcs4(prof, sjisKu, ten, ucs4);
	}
	default:
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_UNASSIGNED_CODE;
	}
}
