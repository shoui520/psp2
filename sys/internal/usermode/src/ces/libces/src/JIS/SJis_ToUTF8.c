#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../UCS/ces_ucs.h"
#include "ces_jis_profile.h"

int sceCesSJisToUtf8(const SceCesSJisUcsProfile *prof, const uint8_t *sjisBuf, uint32_t sjisMax,
		     uint32_t *sjisSize, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesSJisToUcs4(prof, sjisBuf, sjisMax, sjisSize, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToUtf8(ucs4, utf8Buf, utf8Max, utf8Size);
	if (utf8Size != NULL)
		*utf8Size = 0;
	return ret;
}
