#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../UCS/ces_ucs.h"
#include "ces_sbcs_profile.h"

int sceCesSbcToUtf8(const SceCesSbcsUcsProfile *prof, uint8_t sbc, uint8_t *utf8Buf,
		    uint32_t utf8Max, uint32_t *utf8Size)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesSbcToUcs4(prof, sbc, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToUtf8(ucs4, utf8Buf, utf8Max, utf8Size);
	if (utf8Size != NULL)
		*utf8Size = 0;
	return ret;
}

int sceCesUtf8ToSbc(const uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size,
		    const SceCesSbcsUcsProfile *prof, uint8_t *sbc)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesUtf8ToUcs4(utf8Buf, utf8Max, utf8Size, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToSbc(ucs4, prof, sbc);
	if (sbc != NULL)
		*sbc = 0;
	return ret;
}
