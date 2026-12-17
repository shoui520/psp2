#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../UCS/ces_ucs.h"
#include "ces_ks_profile.h"

int sceCesKsToUtf8(const SceCesKsUcsProfile *prof, const uint8_t *ksBuf, uint32_t ksMax,
		   uint32_t *ksSize, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesKsToUcs4(prof, ksBuf, ksMax, ksSize, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToUtf8(ucs4, utf8Buf, utf8Max, utf8Size);
	if (utf8Size != NULL)
		*utf8Size = 0;
	return ret;
}
