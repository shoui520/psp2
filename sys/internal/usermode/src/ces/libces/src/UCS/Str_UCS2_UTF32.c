/*
 * libSceCes's Str_UCS2_UTF32.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UCS2_UTF32.c,
 * the SDK's static library, built with SNC): UCS-2 strings to UTF-32. Names of the routines,
 * their parameters, locals and labels are Sony's (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff


static int cesUcs2StrToUtf32Array(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
				  uint32_t *ucs2Len, uint32_t *utf32buf, uint32_t utf32max,
				  uint32_t *utf32Count)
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
	int dstEndianSwap = 0;
	uint16_t ucs2 = 0;
	uint32_t utf32;
	const SceCesUcs2ToUtf32ErrorCallbacks *callbacks = NULL;
	SceCesUcs2ToUtf32ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = &utf32;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUcs2ToUtf32ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs2ToUtf32;
		if ((ces->UcsSetting.utf32 & 0xf) != CES_ENDIAN_LE)
			dstEndianSwap = 1;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
	}

	if (utf32buf == NULL)
		utf32max = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs2N;
		uint32_t utf32N;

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
		ret = sceCesUcs2ToUtf32(ucs2, &utf32);
		if (ret == SCE_CES_OK) {
			utf32N = 1;
			goto write;
		} else {
			SceCesUcs2ToUtf32ErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			utf32N = 0;
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				callback = callbacks->IllegalCode;
				utf32N = 1;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = utf32N;
			utf32N = 0;
			ret = callback(ucs2addr, ucs2max, &ucs2N, utf32buf, utf32max, &utf32N,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (ucs2N == 0 || (ucs2max != 0 && ucs2N > ucs2max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			if (utf32N != 0) {
				if (dstEndianSwap && utf32N <= utf32max) {
					uint32_t *utf32_ = utf32buf;
					uint32_t code_;
					uint32_t count_;

					for (count_ = utf32N; count_ != 0; count_--) {
						code_ = *utf32_;
						CES_UCS_SWAP32(*utf32_++, code_);
					}
				}
				goto next;
			}
			if (ces->State.codeLen == 0)
				goto skip;
			utf32N = ces->State.codeLen;
		}
write:
		if (utf32max != 0) {
			uint32_t utf32_ = utf32;

			if (dstEndianSwap)
				CES_UCS_SWAP32(utf32_, utf32);
			*utf32buf = utf32_;
		}
next:
		if (utf32N <= utf32max) {
			utf32buf += utf32N;
			utf32max -= utf32N;
			dstLen += utf32N;
			srcLen += ucs2N;
		} else {
			utf32max = 0;
			dstOverLen += utf32N;
		}
		dstStrC += utf32N;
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
			report->srcCodeSize = sizeof(uint32_t);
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
	if (utf32buf != NULL) {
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
	if (utf32Count != NULL)
		*utf32Count = dstLen;
	return ret;
}

int sceCesUcs2StrToUtf32Str(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			    uint32_t *ucs2Len, uint32_t *utf32buf, uint32_t utf32max,
			    uint32_t *utf32Len)
{
	int ret;
	uint32_t utf32N;
	uint32_t bufMax;

	if (ucs2str != NULL) {
		bufMax = utf32max != 0 ? utf32max - 1 : 0;
		ret = cesUcs2StrToUtf32Array(ces, ucs2str, ucs2max, ucs2Len, utf32buf, bufMax,
					     &utf32N);
		if (utf32buf != NULL) {
			if (utf32Len != NULL)
				*utf32Len = utf32N;
			if (utf32max != 0)
				utf32buf[utf32N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (utf32buf != NULL && utf32max != 0)
			utf32buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint32_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	if (utf32Len != NULL)
		*utf32Len = 0;
	return ret;
}
