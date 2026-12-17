/*
 * libSceCes's UTF32_UTF8.c SDK extension: sceCesUtf32ToUtf8.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_ucs.h"

int sceCesUtf32ToUtf8(uint32_t utf32, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size)
{
	if (utf32 > 0x10ffff) {
		if (utf8Size != NULL)
			*utf8Size = 0;
		return SCE_CES_ERROR_INVALID_ENCODE;
	}
	return sceCesUcs4ToUtf8(utf32, utf8buf, utf8max, utf8Size);
}
