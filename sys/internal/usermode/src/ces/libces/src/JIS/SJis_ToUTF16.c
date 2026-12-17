#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../UCS/ces_ucs.h"
#include "ces_jis_profile.h"

int sceCesSJisToUtf16(const SceCesSJisUcsProfile *prof, const uint8_t *sjisBuf, uint32_t sjisMax,
		      uint32_t *sjisSize, uint16_t *utf16Buf, uint32_t utf16Max, uint32_t *utf16Len)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesSJisToUcs4(prof, sjisBuf, sjisMax, sjisSize, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToUtf16(ucs4, utf16Buf, utf16Max, utf16Len);
	if (utf16Len != NULL)
		*utf16Len = 0;
	return ret;
}
