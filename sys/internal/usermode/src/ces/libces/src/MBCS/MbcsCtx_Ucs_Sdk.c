#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_mbcs_context.h"

static const SceCesOtherCesFuncs cesMbcsOtherFuncs = {
	0x80, 0,
	(SceCesSetReplacementCharUCodeFunc *)sceCesMbcsUcsSetMbcsReplacementCharUCode,
	NULL,
	sceCesMbcsStrGetUcsEncodingSize,
	sceCesUcsStrGetMbcsEncodingSize,
	sceCesMbcsStrToUcsStr,
	sceCesUcsStrToMbcsStr
};

int sceCesMbcsUcsContextInit(SceCesMbcsUcsContext *context, const SceCesMbcsUcsProfile *prof)
{
	int ret = _sceCesMbcsUcsContextInit(context, prof);
	if (ret == SCE_CES_OK)
		context->OtherCesFuncs = &cesMbcsOtherFuncs;
	return ret;
}
