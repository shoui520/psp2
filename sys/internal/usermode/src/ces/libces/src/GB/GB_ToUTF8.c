#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../UCS/ces_ucs.h"
#include "ces_gb_profile.h"

int sceCesGbToUtf8(const SceCesGbUcsProfile *prof, const uint8_t *gbBuf, uint32_t gbMax,
		   uint32_t *gbSize, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size)
{
	uint32_t ucs4;
	int ret;

	ret = sceCesGbToUcs4(prof, gbBuf, gbMax, gbSize, &ucs4);
	if (ret == SCE_CES_OK)
		return sceCesUcs4ToUtf8(ucs4, utf8Buf, utf8Max, utf8Size);
	if (utf8Size != NULL)
		*utf8Size = 0;
	return ret;
}
