/*
 * libSceCes UCS-2/UCS-4 conversion helpers (UCS.c SDK subset).
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_ucs.h"

#define UTF16_IS_SURROGATE(c) ((c) >= 0xd800 && (c) <= 0xdfff)

int sceCesUcs4ToUcs2(uint32_t ucs4, uint16_t *ucs2)
{
	if (ucs4 > 0xffff) {
		if (ucs2 != NULL)
			*ucs2 = 0;
		if (ucs4 > 0x7fffffff)
			return SCE_CES_ERROR_INVALID_ENCODE;
		return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
	}
	{
		int ret = UTF16_IS_SURROGATE(ucs4) ? SCE_CES_ERROR_ILLEGAL_CODE : SCE_CES_OK;

		if (ucs2 != NULL)
			*ucs2 = (uint16_t)ucs4;
		else if (ret == SCE_CES_OK)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		return ret;
	}
}

int sceCesUcs2ToUcs4(uint16_t ucs2, uint32_t *ucs4)
{
	int ret = UTF16_IS_SURROGATE(ucs2) ? SCE_CES_ERROR_ILLEGAL_CODE : SCE_CES_OK;

	if (ucs4 != NULL)
		*ucs4 = ucs2;
	else if (ret == SCE_CES_OK)
		return SCE_CES_ERROR_INVALID_DST_BUFFER;
	return ret;
}
