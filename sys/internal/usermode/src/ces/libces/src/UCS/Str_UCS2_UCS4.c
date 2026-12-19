/*
 * libSceCes's Str_UCS2_UCS4.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UCS2_UCS4.c,
 * the SDK's static library, built with SNC): UCS-2 strings to UCS-4. Names of the routines, their parameters, locals and labels are Sony's
 * (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff

static int cesUcs2StrToUcs4Array(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
				 uint32_t *ucs2Len, uint32_t *ucs4buf, uint32_t ucs4max,
				 uint32_t *ucs4Count)
{
	const uint16_t *ucs2addr = ucs2str;
	uint32_t srcLen = 0;
	uint32_t dstLen = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax;
	uint32_t dstStrMax;
	int ret = SCE_CES_OK;
	int outputBom;
	uint16_t ucs2 = 0;
	uint32_t ucs4;
	const SceCesUcs2ToUcs4ErrorCallbacks *callbacks = NULL;
	SceCesUcs2ToUcs4ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUcs2ToUcs4ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs2ToUcs4;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
	}

	if (ucs4buf == NULL)
		ucs4max = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs2N;
		uint32_t ucs4N;

		ucs2 = *ucs2addr;
		ucs2N = 1;
		if (ucs2 == CES_UCS_BOM) {
			if (outputBom == SCE_CES_OUTPUT_DISABLE)
				goto skip;
			if (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)
				goto skip;
		} else if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			ucs2 = CES_UCS_BOM;
			ucs2N = 0;
			goto convert;
		}
		if (ucs2 == 0)
			break;
convert:
		ret = sceCesUcs2ToUcs4(ucs2, &ucs4);
		if (ret == SCE_CES_OK) {
			ucs4N = 1;
			goto write;
		} else {
			SceCesUcs2ToUcs4ErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			ucs4N = 0;
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				callback = callbacks->IllegalCode;
				ucs4N = 1;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = ucs4N;
			ucs4N = 0;
			ret = callback(ucs2addr, ucs2max, &ucs2N, ucs4buf, ucs4max, &ucs4N,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (ucs2N == 0 || (ucs2max != 0 && ucs2N > ucs2max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			if (ucs4N != 0)
				goto next;
			if (ces->State.codeLen == 0)
				goto skip;
			ucs4N = ces->State.codeLen;
		}
write:
		if (ucs4max != 0 && ucs4N != 0)
			*ucs4buf = ucs4;
next:
		if (ucs4N <= ucs4max) {
			ucs4max -= ucs4N;
			ucs4buf += ucs4N;
			dstLen += ucs4N;
			srcLen += ucs2N;
		} else {
			ucs4max = 0;
			dstOverLen += ucs4N;
		}
		dstStrC++;
		goto advance;
skip:
		if (dstOverLen == 0)
			srcLen += ucs2N;
advance:
		ucs2addr += ucs2N;
		srcStrC += ucs2N;
		if (ucs2max != 0) {
			ucs2max -= ucs2N;
			if (ucs2max == 0)
				break;
		}
	}
end:
	if (ces != NULL) {
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint16_t);
			report->dstCodeSize = sizeof(uint32_t);
			report->lastCodeLen = 1;
			report->lastCharCode = ucs2;
			report->returnValue = ret;
			report->strSrcLen = ucs2addr - ucs2str;
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcLen;
			report->cnvDstCount = dstLen;
		}
	}
	if (ucs4buf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = ucs2addr - ucs2str;
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (ucs2Len != NULL)
		*ucs2Len = srcLen;
	if (ucs4Count != NULL)
		*ucs4Count = dstLen;
	return ret;
}

int sceCesUcs2StrToUcs4Str(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			   uint32_t *ucs2Len, uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Len)
{
	int ret;
	uint32_t ucs4N;
	uint32_t bufMax;

	if (ucs2str != NULL) {
		bufMax = ucs4max != 0 ? ucs4max - 1 : 0;
		ret = cesUcs2StrToUcs4Array(ces, ucs2str, ucs2max, ucs2Len, ucs4buf, bufMax, &ucs4N);
		if (ucs4buf != NULL) {
			if (ucs4Len != NULL)
				*ucs4Len = ucs4N;
			if (ucs4max != 0)
				ucs4buf[ucs4N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (ucs4buf != NULL && ucs4max != 0)
			ucs4buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint32_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	if (ucs4Len != NULL)
		*ucs4Len = 0;
	return ret;
}
