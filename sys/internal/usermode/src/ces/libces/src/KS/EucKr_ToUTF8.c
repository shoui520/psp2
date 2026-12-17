#include <stddef.h>
#include <stdint.h>
#include "ces_ks_profile.h"

int sceCesEucKrToUtf8(const SceCesEucKrUcsProfile *prof, const uint8_t *eucBuf, uint32_t eucMax,
		      uint32_t *eucSize, uint8_t *utf8Buf, uint32_t utf8Max, uint32_t *utf8Size)
{
	if (prof == NULL || prof->cef_type != CES_KS_TYPE_EUC_KR)
		prof = NULL;
	return sceCesKsToUtf8(prof, eucBuf, eucMax, eucSize, utf8Buf, utf8Max, utf8Size);
}
