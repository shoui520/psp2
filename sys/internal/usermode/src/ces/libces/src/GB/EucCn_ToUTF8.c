#include <stddef.h>
#include <stdint.h>
#include "ces_gb_profile.h"

int sceCesEucCnToUtf8(const SceCesEucCnUcsProfile *prof, const uint8_t *eucCnBuf,
		      uint32_t eucCnMax, uint32_t *eucCnSize, uint8_t *utf8Buf,
		      uint32_t utf8Max, uint32_t *utf8Size)
{
	if (prof == NULL || prof->cef_type != CES_GB_TYPE_EUC_CN)
		prof = NULL;
	return sceCesGbToUtf8(prof, eucCnBuf, eucCnMax, eucCnSize, utf8Buf, utf8Max, utf8Size);
}
