/*
 * libSceCes's UTF16BE_UTF8.c SDK extension: sceCesUtf16beToUtf8.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_ucs.h"

int sceCesUtf16beToUtf8(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
			uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesUtf16beToUcs4(utf16buf, utf16max, utf16Size, &ucs4);
	if (ret == SCE_CES_ERROR_INVALID_SRC_BUFFER) {
		if (utf8Size != NULL)
			*utf8Size = 0;
		return ret;
	}
	if (ret == SCE_CES_ERROR_SRC_BUFFER_END) {
		if (utf8Size != NULL)
			*utf8Size = 4;
		return ret;
	}
	return sceCesUcs4ToUtf8(ucs4, utf8buf, utf8max, utf8Size);
}
