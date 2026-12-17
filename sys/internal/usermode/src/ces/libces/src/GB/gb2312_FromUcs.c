#include <stdint.h>
#include "ces_gb_profile.h"

uint32_t _sceCesGB2312GetCodeFromUcs4(const SceCesGbUcsProfile *prof, uint32_t ucs4)
{
	if (ucs4 >= 0x4e00 && ucs4 <= 0x9fff)
		return _sceCesGBGet2byteSect2Code_FromUcs4(prof, ucs4);
	return _sceCesGBGet2byteSect1Code_FromUcs4(prof, ucs4);
}
