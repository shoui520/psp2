/*
 * libSceCes's Str_UCS4_UCS2.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UCS4_UCS2.c,
 * the SDK's static library, built with SNC): UCS-4 strings to UCS-2. Names of the routines, their parameters, locals and labels are Sony's
 * (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff

static int cesUcs4StrToUcs2Array(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
				 uint32_t *ucs4Len, uint16_t *ucs2buf, uint32_t ucs2max,
				 uint32_t *ucs2Count)
{
	const uint32_t *ucs4addr = ucs4str;
	uint32_t srcLen = 0;
	uint32_t dstLen = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax;
	uint32_t dstStrMax;
	int ret = SCE_CES_OK;
	int outputBom;
	uint32_t ucs4 = 0;
	uint16_t ucs2;
	const SceCesUcs4ToUcs2ErrorCallbacks *callbacks = NULL;
	SceCesUcs4ToUcs2ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUcs4ToUcs2ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs4ToUcs2;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
	}

	if (ucs2buf == NULL)
		ucs2max = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs4N;
		uint32_t ucs2N;

		ucs4 = *ucs4addr;
		ucs4N = 1;
		if (ucs4 == CES_UCS_BOM) {
			if (outputBom == SCE_CES_OUTPUT_DISABLE)
				goto skip;
			if (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)
				goto skip;
		} else if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			ucs4 = CES_UCS_BOM;
			ucs4N = 0;
			goto convert;
		}
		if (ucs4 == 0)
			break;
convert:
		ret = sceCesUcs4ToUcs2(ucs4, &ucs2);
		if (ret == SCE_CES_OK) {
			ucs2N = 1;
			goto write;
		} else {
			SceCesUcs4ToUcs2ErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			ucs2N = 0;
			switch (ret) {
			case SCE_CES_ERROR_ILLEGAL_CODE:
				callback = callbacks->IllegalCode;
				ucs2N = 1;
				break;
			case SCE_CES_ERROR_INVALID_ENCODE:
				callback = callbacks->InvalidEncode;
				break;
			case SCE_CES_ERROR_OUT_OF_CODE_RANGE:
				callback = callbacks->OutOfCodeRange;
				break;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = ucs2N;
			ucs2N = 0;
			ret = callback(ucs4addr, ucs4max, &ucs4N, ucs2buf, ucs2max, &ucs2N,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (ucs4N == 0 || (ucs4max != 0 && ucs4N > ucs4max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			if (ucs2N != 0)
				goto next;
			if (ces->State.codeLen == 0)
				goto skip;
			ucs2N = ces->State.codeLen;
		}
write:
		if (ucs2max != 0 && ucs2N != 0)
			*ucs2buf = ucs2;
next:
		if (ucs2N <= ucs2max) {
			ucs2max -= ucs2N;
			ucs2buf += ucs2N;
			dstLen += ucs2N;
			srcLen += ucs4N;
		} else {
			ucs2max = 0;
			dstOverLen += ucs2N;
		}
		dstStrC += ucs2N;
		goto advance;
skip:
		if (dstOverLen == 0)
			srcLen += ucs4N;
advance:
		ucs4addr += ucs4N;
		srcStrC += ucs4N;
		if (ucs4max != 0) {
			ucs4max -= ucs4N;
			if (ucs4max == 0)
				break;
		}
	}
end:
	if (ces != NULL) {
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint32_t);
			report->dstCodeSize = sizeof(uint16_t);
			report->lastCodeLen = 1;
			report->lastCharCode = ucs4;
			report->returnValue = ret;
			report->strSrcLen = ucs4addr - ucs4str;
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcLen;
			report->cnvDstCount = dstLen;
		}
	}
	if (ucs2buf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = ucs4addr - ucs4str;
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (ucs4Len != NULL)
		*ucs4Len = srcLen;
	if (ucs2Count != NULL)
		*ucs2Count = dstLen;
	return ret;
}

int sceCesUcs4StrToUcs2Str(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			   uint32_t *ucs4Len, uint16_t *ucs2buf, uint32_t ucs2max, uint32_t *ucs2Len)
{
	int ret;
	uint32_t ucs2N;
	uint32_t bufMax;

	if (ucs4str != NULL) {
		bufMax = ucs2max != 0 ? ucs2max - 1 : 0;
		ret = cesUcs4StrToUcs2Array(ces, ucs4str, ucs4max, ucs4Len, ucs2buf, bufMax, &ucs2N);
		if (ucs2buf != NULL) {
			if (ucs2Len != NULL)
				*ucs2Len = ucs2N;
			if (ucs2max != 0)
				ucs2buf[ucs2N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (ucs2buf != NULL && ucs2max != 0)
			ucs2buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint16_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs4Len != NULL)
		*ucs4Len = 0;
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	return ret;
}
