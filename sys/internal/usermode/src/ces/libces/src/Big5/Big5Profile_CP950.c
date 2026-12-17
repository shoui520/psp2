#include <stddef.h>
#include <stdint.h>
#include "ces_big5_profile.h"

static uint32_t _sceCesBig5Cp950GetCodeFromUcs4(const SceCesBig5UcsProfile *prof, uint32_t ucs4)
{
	uint32_t code;

	if (ucs4 >= 0x4e00 && ucs4 <= 0xfaff) {
		code = _sceCesBig5Hanzi_FromUcs4(prof, ucs4);
		if (code == 0)
			return _sceCesBig5EtenHanzi_FromUcs4(prof, ucs4);
		return code;
	}
	if (ucs4 == 0x20ac) {
		if ((prof->types & 0x2000) != 0)
			return 0xa3e1;
		return 0;
	}
	code = _sceCesBig5Symbol_FromUcs4(prof, ucs4);
	if (code == 0)
		return _sceCesBig5EtenSymbol_FromUcs4(prof, ucs4);
	return code;
}

SceCesBig5UcsProfile *sceCesUcsProfileInitBig5Cp950(SceCesBig5UcsProfile *prof)
{
	prof->types = 0x22100;
	prof->cef_type = 0x5280;
	prof->mbcs_to_ucs4 = (_sceCesMbcsToUcs4Func *)sceCesBig5ToUcs4;
	prof->ucs4_to_mbcs = (_sceCesUcs4ToMbcsFunc *)sceCesUcs4ToBig5;
	prof->Roma = sceCesRefersUcsProfileAscii();
	prof->symbol_to_ucs4 = _sceCesBig5Symbol_ToUcs4;
	prof->level1_to_ucs4 = _sceCesBig5Level1_ToUcs4;
	prof->level2_to_ucs4 = _sceCesBig5Level2_ToUcs4;
	prof->eten_to_ucs4 = _sceCesBig5Eten_ToUcs4;
	prof->uda1_to_ucs4 = NULL;
	prof->uda2_to_ucs4 = NULL;
	prof->uda3_to_ucs4 = NULL;
	prof->big5Code_from_ucs4 = _sceCesBig5Cp950GetCodeFromUcs4;
	return prof;
}
