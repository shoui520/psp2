#include "ces_mbcs_profile.h"

int sceCesUcs2ToMbc(uint16_t ucs2, const SceCesMbcsUcsProfile *prof, uint8_t *mbcsBuf,
		    uint32_t mbcsMax, uint32_t *mbcsSize)
{
	return sceCesUcs4ToMbc(ucs2, prof, mbcsBuf, mbcsMax, mbcsSize);
}
