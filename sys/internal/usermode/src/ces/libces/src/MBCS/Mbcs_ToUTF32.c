#include "ces_mbcs_profile.h"

int sceCesMbcToUtf32(const SceCesMbcsUcsProfile *prof, const uint8_t *mbcsBuf, uint32_t mbcsMax,
		     uint32_t *mbcsSize, uint32_t *utf32code)
{
	return sceCesMbcToUcs4(prof, mbcsBuf, mbcsMax, mbcsSize, utf32code);
}
