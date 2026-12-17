#include <stddef.h>
#include <stdint.h>
#include "ces_ks_profile.h"

static uint16_t _sceCesKsGetCodeFromUcs4(const SceCesKsUcsProfile *prof, uint32_t ucs4)
{
	uint16_t code;

	if (ucs4 >= 0xac00 && ucs4 <= 0xd7ff) {
		code = _sceCesKsHangul_FromUcs4(prof, ucs4);
		if (code == 0 && prof->uhc_from_ucs4 != NULL)
			return prof->uhc_from_ucs4(prof, ucs4);
		return code;
	}
	if (ucs4 >= 0x4e00) {
		code = _sceCesKsHanja_FromUcs4(prof, ucs4);
		if (code == 0)
			return _sceCesKsSymbol_FromUcs4(prof, ucs4);
		return code;
	}
	return _sceCesKsSymbol_FromUcs4(prof, ucs4);
}

SceCesEucKrUcsProfile *sceCesUcsProfileInitEucKr(SceCesEucKrUcsProfile *prof)
{
	prof->cef_type = CES_KS_TYPE_EUC_KR;
	prof->types = 0x10000;
	prof->mbcs_to_ucs4 = (_sceCesMbcsToUcs4Func *)sceCesEucKrToUcs4;
	prof->ucs4_to_mbcs = (_sceCesUcs4ToMbcsFunc *)sceCesUcs4ToEucKr;
	prof->Roma = sceCesRefersUcsProfileAscii();
	prof->symbol_to_ucs4 = _sceCesKsSymbol_ToUcs4;
	prof->uhc1_to_ucs4 = NULL;
	prof->uhc2_to_ucs4 = NULL;
	prof->ksCode_from_ucs4 = _sceCesKsGetCodeFromUcs4;
	prof->uhc_from_ucs4 = NULL;
	return prof;
}
