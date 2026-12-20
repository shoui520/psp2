#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../ces_context.h"
#include "../MBCS/ces_mbcs_context.h"
#include "../JIS/ces_jis_profile.h"
#include "ces_iso2022.h"

#define CES_UCS_ENDIAN_LE_LE	0x11

void _sceCesIso2022ContextStoreWork(const SceCesIso2022Context *iso2022, SceCesIso2022Context0 *work)
{
	uint32_t size = sizeof(*work) / sizeof(uint32_t);
	const uint32_t *src = (const uint32_t *)iso2022 + size;
	uint32_t *dst = (uint32_t *)work + size;

	for (; size != 0; --size)
		*--dst = *--src;
}

void _sceCesIso2022ContextLoadWork(SceCesIso2022Context *iso2022, const SceCesIso2022Context0 *work)
{
	uint32_t size = sizeof(*work) / sizeof(uint32_t);
	const uint32_t *src = (const uint32_t *)work + size;
	uint32_t *dst = (uint32_t *)iso2022 + size;

	for (; size != 0; --size)
		*--dst = *--src;
}

int _sceCesIso2022UcsContextInit(SceCesMbcsUcsContext *context, const SceCesJisUcsProfile *prof)
{
	uint32_t *p;
	uint32_t n;
	SceCesIso2022Context *isoCtx;

	if (context == NULL)
		return SCE_CES_ERROR_INVALID_PARAMETER;

	n = sizeof(*context) / sizeof(uint32_t);
	p = (uint32_t *)context + n;
	for (; n != 0; n--)
		*--p = 0;

	if (prof == NULL)
		return SCE_CES_ERROR_INVALID_PARAMETER;
	if (prof->iso2022Profile == NULL)
		return SCE_CES_ERROR_INVALID_PROFILE;

	_sceCesStrContextInit((CesStrContext *)context);
	context->UcsSetting.utf7 = 0;
	context->UcsSetting.detectBom = CES_ENABLE;
	context->UcsSetting.outputBom = CES_ENABLE;
	context->UcsSetting.utf32 = CES_UCS_ENDIAN_LE_LE;
	context->UcsSetting.utf16 = CES_UCS_ENDIAN_LE_LE;
	context->UcsSetting.ucs4 = CES_UCS_ENDIAN_LE_LE;
	context->UcsSetting.ucs2 = CES_UCS_ENDIAN_LE_LE;
	context->UcsSetting.padding = 0;
	context->State.returnValue = SCE_CES_OK;
	context->State.ctx.bitsValue = 1;
	context->State.codeBuffer = NULL;
	context->State.codeLen = 0;
	context->State.maxCharCount = 0;
	context->State.setCharCount = 0;
	context->State.replaceCode = 0xfffd;
	context->State.replaceCode2 = 0;
	context->State.replaceMbc[3] = 0;
	context->State.replaceMbc[2] = 0;
	context->State.replaceMbc[1] = 0;
	context->State.replaceMbc[0] = 0;
	context->State.callbackArg = NULL;
	context->State.callback = NULL;
	context->Profile = (const SceCesMbcsUcsProfile *)prof;
	context->Callbacks = NULL;
	context->OtherCesFuncs = NULL;

	isoCtx = (SceCesIso2022Context *)context->Reserve;
	isoCtx->type = 0;
	isoCtx->activeCes = 0;
	isoCtx->escapeState = 0;
	isoCtx->G[2] = NULL;
	isoCtx->G[3] = NULL;
	isoCtx->G[0] = NULL;
	isoCtx->G[1] = NULL;
	isoCtx->C[0] = NULL;
	isoCtx->C[1] = NULL;
	isoCtx->gl = 0;
	isoCtx->cr = -1;
	isoCtx->gr = -1;
	isoCtx->cl = 0;
	isoCtx->profile = prof->iso2022Profile;
	if ((prof->iso2022Profile->Policy & 1) != 0)
		_sceCesStrSetFilterEscSeq((CesStrContext *)context, 1);
	return SCE_CES_OK;
}

static const SceCesOtherCesFuncs cesIso2022OtherFuncs = {
	.cesType = 0x70,
	.OtherStrGetUcsEncodingSize = sceCesIso2022StrGetUcsEncodingSize,
	.UcsStrGetOtherEncodingSize = sceCesUcsStrGetIso2022EncodingSize,
	.OtherStrToUcsStr = sceCesIso2022StrToUcsStr,
	.UcsStrToOtherStr = sceCesUcsStrToIso2022Str,
};

int sceCesIso2022UcsContextInit(SceCesMbcsUcsContext *context, const SceCesJisUcsProfile *prof)
{
	int ret = _sceCesIso2022UcsContextInit(context, prof);
	if (ret == SCE_CES_OK)
		context->OtherCesFuncs = &cesIso2022OtherFuncs;
	return ret;
}
