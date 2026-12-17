#include <stddef.h>
#include <stdint.h>
#include "ces_ks_profile.h"

int sceCesEucKrToUcs4(const SceCesEucKrUcsProfile *prof, const uint8_t *eucBuf, uint32_t eucMax,
		      uint32_t *eucSize, uint32_t *ucs4)
{
	if (prof == NULL || prof->cef_type != CES_KS_TYPE_EUC_KR)
		prof = NULL;
	return sceCesKsToUcs4(prof, eucBuf, eucMax, eucSize, ucs4);
}
