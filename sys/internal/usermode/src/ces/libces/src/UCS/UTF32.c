/*
 * libSceCes's UTF32.c: single-character UCS-2/UCS-4 <-> UTF-32 conversions.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_ucs.h"

#define UTF16_IS_SURROGATE(c) ((c) >= 0xd800 && (c) <= 0xdfff)

int sceCesUcs4ToUtf32(uint32_t ucs4, uint32_t *utf32)
{
	if (ucs4 > 0x10ffff) {
		if (utf32 != NULL)
			*utf32 = 0;
		if (ucs4 > 0x7fffffff)
			return SCE_CES_ERROR_INVALID_ENCODE;
		return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
	}
	{
		int ret = UTF16_IS_SURROGATE(ucs4) ? SCE_CES_ERROR_ILLEGAL_CODE : SCE_CES_OK;

		if (utf32 != NULL)
			*utf32 = ucs4;
		else if (ret == SCE_CES_OK)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		return ret;
	}
}

int sceCesUtf32ToUcs4(uint32_t utf32, uint32_t *ucs4)
{
	if (utf32 > 0x10ffff) {
		if (ucs4 != NULL)
			*ucs4 = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}
	{
		int ret = UTF16_IS_SURROGATE(utf32) ? SCE_CES_ERROR_ILLEGAL_CODE : SCE_CES_OK;

		if (ucs4 != NULL)
			*ucs4 = utf32;
		else if (ret == SCE_CES_OK)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		return ret;
	}
}

int sceCesUcs2ToUtf32(uint16_t ucs2, uint32_t *utf32)
{
	return sceCesUcs4ToUtf32(ucs2, utf32);
}

int sceCesUtf32ToUcs2(uint32_t utf32, uint16_t *ucs2)
{
	if (utf32 > 0xffff) {
		if (ucs2 != NULL)
			*ucs2 = 0;
		if (utf32 > 0x10ffff)
			return SCE_CES_ERROR_INVALID_ENCODE;
		return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
	}
	{
		int ret = UTF16_IS_SURROGATE(utf32) ? SCE_CES_ERROR_ILLEGAL_CODE : SCE_CES_OK;

		if (ucs2 != NULL)
			*ucs2 = (uint16_t)utf32;
		else if (ret == SCE_CES_OK)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		return ret;
	}
}
