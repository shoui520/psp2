#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../UCS/ces_ucs.h"
#include "ces_jis_profile.h"

int sceCesUtf8ToSJis(const uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size,
		     const SceCesSJisUcsProfile *prof, uint8_t *sjisBuf, uint32_t sjisMax,
		     uint32_t *sjisSize)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesUtf8ToUcs4(utf8Buf, utf8Max, utf8Size, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToSJis(ucs4, prof, sjisBuf, sjisMax, sjisSize);
	if (sjisSize != NULL)
		*sjisSize = 0;
	return ret;
}
