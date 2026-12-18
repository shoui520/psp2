#include <stddef.h>
#include <stdint.h>
#include "../ISO_2022/ces_iso2022.h"
#include "ces_jis_profile.h"

static const uint8_t cesEscAscii[4] = { 0x1b, 0x28, 0x42, 0 };
static const uint8_t cesEscJisRoman[4] = { 0x1b, 0x28, 0x4a, 0 };
static const uint8_t cesEscJisKana[4] = { 0x1b, 0x28, 0x49, 0 };
static const uint8_t cesEscJis1978[4] = { 0x1b, 0x24, 0x40, 0 };
static const uint8_t cesEscJis1983[4] = { 0x1b, 0x24, 0x42, 0 };

static const SceCesIso2022Designation cesDesigAscii = {
	0x04420000, 0, 0, 1, 3, cesEscAscii
};
static const SceCesIso2022Designation cesDesigJisRoman = {
	0x044a0000, 0, 0, 1, 3, cesEscJisRoman
};
static const SceCesIso2022Designation cesDesigJisKana = {
	0x04490000, 0, 0, 1, 3, cesEscJisKana
};
static const SceCesIso2022Designation cesDesigJis1978 = {
	0x08400000, 0, 0, 2, 3, cesEscJis1978
};
static const SceCesIso2022Designation cesDesigJis1983 = {
	0x08420000, 0, 0, 2, 3, cesEscJis1983
};

static const SceCesIso2022Designation *const cesIso2022JpDesignations[] = {
	&cesDesigAscii,
	&cesDesigJisRoman,
	&cesDesigJisKana,
	&cesDesigJis1978,
	&cesDesigJis1983,
	NULL,
};

static const SceCesJisIso2022Profile cesIso2022JpCp50221Profile = {
	0, 0, 0,
	{ &cesDesigAscii, NULL },
	{ &cesDesigAscii, NULL, NULL, NULL },
	0, -1, 0, -1,
	0,
	cesIso2022JpDesignations,
	NULL,
	&cesDesigAscii,
	&cesDesigJisKana,
	&cesDesigJis1983,
	NULL,
	NULL,
};

SceCesIso2022JpUcsProfile *sceCesUcsProfileInitIso2022JpCp50221(SceCesJisUcsProfile *prof)
{
	prof->types = 0x20107;
	prof->cef_type = 0x2000;
	prof->mbcs_to_ucs4 = (_sceCesMbcsToUcs4Func *)sceCesIso2022JpToUcs4;
	prof->ucs4_to_mbcs = (_sceCesUcs4ToMbcsFunc *)sceCesUcs4ToIso2022Jp;
	prof->iso2022Profile = &cesIso2022JpCp50221Profile;
	prof->Roma = sceCesRefersUcsProfileAscii();
	prof->row_1_8_to_ucs4 = _sceCesSJisRow_1_8_ToUcs4;
	prof->row_13_to_ucs4 = _sceCesSJisNECRow_13_ToUcs4;
	prof->row_16_84_to_ucs4 = _sceCesSJisRow_16_84_ToUcs4;
	prof->row_9_12_to_ucs4 = NULL;
	prof->row_14_15_to_ucs4 = NULL;
	prof->row_85_94_to_ucs4 = _sceCesSJisRow_85_94_ToUcs4;
	prof->jisExBits_from_ucsCJKExB = NULL;
	prof->row_95_120_to_ucs4 = _sceCesSJisRow_95_120_ToUcs4;
	prof->jisExBits_from_ucs4 = _sceCesJisMenKuTenNECExFromUcs;
	prof->Kana = sceCesRefersUcsProfileJisX0201Katakana();
	prof->jisX0212_to_ucs4 = NULL;
	prof->jisX0212_from_ucs4 = NULL;
	return prof;
}
