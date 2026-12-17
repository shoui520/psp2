#include <stddef.h>
#include <stdint.h>
#include "ces_gb_profile.h"

int sceCesEucCnToUcs4(const SceCesEucCnUcsProfile *prof, const uint8_t *eucCnBuf,
		      uint32_t eucCnMax, uint32_t *eucCnSize, uint32_t *ucs4)
{
	if (prof == NULL || prof->cef_type != CES_GB_TYPE_EUC_CN)
		prof = NULL;
	return sceCesGbToUcs4(prof, eucCnBuf, eucCnMax, eucCnSize, ucs4);
}
