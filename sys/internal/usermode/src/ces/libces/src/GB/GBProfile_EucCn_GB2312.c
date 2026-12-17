#include <stddef.h>
#include <stdint.h>
#include "ces_gb_profile.h"

SceCesEucCnUcsProfile *sceCesUcsProfileInitEucCnGb2312(SceCesEucCnUcsProfile *prof)
{
	prof->cef_type = CES_GB_TYPE_EUC_CN;
	prof->types = CES_GB_TYPES_EDITION_GB2312;
	prof->mbcs_to_ucs4 = (_sceCesMbcsToUcs4Func *)sceCesEucCnToUcs4;
	prof->ucs4_to_mbcs = (_sceCesUcs4ToMbcsFunc *)sceCesUcs4ToEucCn;
	prof->Roma = sceCesRefersUcsProfileAscii();
	prof->gb2byte_1_to_ucs4 = _sceCesGB2byte1_ToUcs4;
	prof->gb2byte_2_to_ucs4 = _sceCesGB2byte2_ToUcs4;
	prof->gb2byte_3_to_ucs4 = NULL;
	prof->gb2byte_4_to_ucs4 = NULL;
	prof->gb2byte_5_to_ucs4 = NULL;
	prof->gb4byte_to_ucs4 = NULL;
	prof->gbCode_from_ucs4 = _sceCesGB2312GetCodeFromUcs4;
	return prof;
}
