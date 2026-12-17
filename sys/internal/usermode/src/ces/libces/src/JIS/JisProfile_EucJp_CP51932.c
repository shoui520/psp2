#include <stddef.h>
#include <stdint.h>
#include "ces_jis_profile.h"

SceCesEucJpUcsProfile *sceCesUcsProfileInitEucJpCp51932(SceCesJisUcsProfile *prof)
{
	prof->types = 0x20107;
	prof->cef_type = 0x2080;
	prof->mbcs_to_ucs4 = (_sceCesMbcsToUcs4Func *)sceCesEucJpToUcs4;
	prof->ucs4_to_mbcs = (_sceCesUcs4ToMbcsFunc *)sceCesUcs4ToEucJp;
	prof->Roma = sceCesRefersUcsProfileAscii();
	prof->row_1_8_to_ucs4 = _sceCesSJisRow_1_8_ToUcs4;
	prof->row_13_to_ucs4 = _sceCesSJisNECRow_13_ToUcs4;
	prof->row_16_84_to_ucs4 = _sceCesSJisRow_16_84_ToUcs4;
	prof->row_9_12_to_ucs4 = NULL;
	prof->row_14_15_to_ucs4 = NULL;
	prof->row_85_94_to_ucs4 = _sceCesSJisRow_85_94_ToUcs4;
	prof->row_95_120_to_ucs4 = NULL;
	prof->Kana = sceCesRefersUcsProfileJisX0201Katakana();
	prof->jisExBits_from_ucsCJKExB = NULL;
	prof->jisExBits_from_ucs4 = _sceCesJisMenKuTenNECExFromUcs;
	prof->jisX0212_to_ucs4 = NULL;
	prof->jisX0212_from_ucs4 = NULL;
	return prof;
}
