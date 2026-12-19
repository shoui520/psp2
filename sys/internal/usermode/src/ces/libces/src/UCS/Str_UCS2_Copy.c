/*
 * libSceCes's Str_UCS2_Copy.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UCS2_Copy.c,
 * the SDK's static library, built with SNC): UCS-2 strings copied as UCS-2, each character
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

static int cesUcs2StrToCopyArray(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
				 uint32_t *ucs2Len, uint16_t *copyBuf, uint32_t copyMax,
				 uint32_t *copyCount)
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
	const SceCesUcs2ToCopyErrorCallbacks *callbacks = NULL;
	SceCesUcs2ToCopyErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUcs2ToCopyErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs2ToCopy;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
	}

	if (copyBuf == NULL)
		copyMax = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs2N;
		uint32_t copyN;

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
		ret = (ucs2 >= 0xd800 && ucs2 <= 0xdfff) ? SCE_CES_ERROR_ILLEGAL_CODE : SCE_CES_OK;
		if (ret == SCE_CES_OK) {
			copyN = 1;
			goto write;
		} else {
			SceCesUcs2ToCopyErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			copyN = 0;
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				callback = callbacks->IllegalCode;
				copyN = 1;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = copyN;
			copyN = 0;
			ret = callback(ucs2addr, ucs2max, &ucs2N, copyBuf, copyMax, &copyN,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (ucs2N == 0 || (ucs2max != 0 && ucs2N > ucs2max)) {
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
			*copyBuf = ucs2;
next:
		if (copyN <= copyMax) {
			copyMax -= copyN;
			copyBuf += copyN;
			dstLen += copyN;
			srcLen += ucs2N;
		} else {
			copyMax = 0;
			dstOverLen += copyN;
		}
		dstStrC += copyN;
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
			report->dstCodeSize = sizeof(uint16_t);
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
	if (copyBuf != NULL) {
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
	if (copyCount != NULL)
		*copyCount = dstLen;
	return ret;
}

int sceCesUcs2StrToCopyStr(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			   uint32_t *ucs2Len, uint16_t *copyBuf, uint32_t copyMax, uint32_t *copyLen)
{
	int ret;
	uint32_t copyN;
	uint32_t bufMax;

	if (ucs2str != NULL) {
		bufMax = copyMax != 0 ? copyMax - 1 : 0;
		ret = cesUcs2StrToCopyArray(ces, ucs2str, ucs2max, ucs2Len, copyBuf, bufMax, &copyN);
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
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint16_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	if (copyLen != NULL)
		*copyLen = 0;
	return ret;
}
