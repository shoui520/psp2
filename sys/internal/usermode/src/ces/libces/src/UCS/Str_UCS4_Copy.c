/*
 * libSceCes's Str_UCS4_Copy.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UCS4_Copy.c,
 * the SDK's static library, built with SNC): UCS-4 strings copied as UCS-4, each character
 * checked on the way. Names of the routines, their parameters, locals and labels are Sony's
 * (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff

static int cesUcs4StrToCopyArray(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
				 uint32_t *ucs4Len, uint32_t *copyBuf, uint32_t copyMax,
				 uint32_t *copyCount)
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
	const SceCesUcs4ToCopyErrorCallbacks *callbacks = NULL;
	SceCesUcs4ToCopyErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUcs4ToCopyErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs4ToCopy;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
	}

	if (copyBuf == NULL)
		copyMax = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs4N;
		uint32_t copyN;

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
		ret = ucs4 > 0x7fffffff ? SCE_CES_ERROR_INVALID_ENCODE :
		      (ucs4 >= 0xd800 && ucs4 <= 0xdfff) ? SCE_CES_ERROR_ILLEGAL_CODE : SCE_CES_OK;
		if (ret == SCE_CES_OK) {
			copyN = 1;
			goto write;
		} else {
			SceCesUcs4ToCopyErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			copyN = 0;
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				callback = callbacks->IllegalCode;
				copyN = 1;
			} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
				callback = callbacks->InvalidEncode;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = copyN;
			copyN = 0;
			ret = callback(ucs4addr, ucs4max, &ucs4N, copyBuf, copyMax, &copyN,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (ucs4N == 0 || (ucs4max != 0 && ucs4N > ucs4max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			if (copyN != 0)
				goto next;
			if (ces->State.codeLen == 0)
				goto skip;
			copyN = ces->State.codeLen;
		}
write:
		if (copyMax != 0 && copyN != 0)
			*copyBuf = ucs4;
next:
		if (copyN <= copyMax) {
			copyMax -= copyN;
			copyBuf += copyN;
			dstLen += copyN;
			srcLen += ucs4N;
		} else {
			copyMax = 0;
			dstOverLen += copyN;
		}
		dstStrC += copyN;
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
			report->dstCodeSize = sizeof(uint32_t);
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
	if (copyBuf != NULL) {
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
	if (copyCount != NULL)
		*copyCount = dstLen;
	return ret;
}

int sceCesUcs4StrToCopyStr(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			   uint32_t *ucs4Len, uint32_t *copyBuf, uint32_t copyMax, uint32_t *copyLen)
{
	int ret;
	uint32_t copyN;
	uint32_t bufMax;

	if (ucs4str != NULL) {
		bufMax = copyMax != 0 ? copyMax - 1 : 0;
		ret = cesUcs4StrToCopyArray(ces, ucs4str, ucs4max, ucs4Len, copyBuf, bufMax, &copyN);
		if (copyBuf != NULL) {
			if (copyLen != NULL)
				*copyLen = copyN;
			if (copyMax != 0)
				copyBuf[copyN] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (copyBuf != NULL && copyMax != 0)
			copyBuf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint32_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs4Len != NULL)
		*ucs4Len = 0;
	if (copyLen != NULL)
		*copyLen = 0;
	return ret;
}
