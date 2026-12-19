#include <stddef.h>
#include <stdint.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0x0000feffu
#define CES_UTF32_BOM_SWAPPED	0xfffe0000u

static int cesUtf32StrToUcs2Array(SceCesUcsContext *ces, const uint32_t *utf32str,
	uint32_t utf32max, uint32_t *utf32Len, uint16_t *ucs2buf, uint32_t ucs2max,
	uint32_t *ucs2Count)
{
	const uint32_t *utf32addr = utf32str;
	uint32_t srcLen = 0;
	uint32_t dstLen = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax = UINT32_MAX;
	uint32_t dstStrMax = UINT32_MAX;
	uint32_t utf32 = 0;
	uint32_t srcEndian0 = 0;
	int srcEndianSwap = 0;
	int outputBom = SCE_CES_OUTPUT_ENABLE;
	int ret = SCE_CES_OK;
	uint16_t code;
	const SceCesUtf32ToUcs2ErrorCallbacks *callbacks = NULL;
	SceCesUtf32ToUcs2ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue == 0)
			ces->State.ctx.src.endian = ces->UcsSetting.utf32 >> 4;
		else if (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT)
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = &code;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf32ToUcs2ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf32ToUcs2;
		srcEndian0 = ces->State.ctx.src.endian;
		srcEndianSwap = srcEndian0 != CES_ENDIAN_LE;
	}
	if (ucs2buf == NULL)
		ucs2max = 0;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf32N = 1;
		uint32_t dstUnits = 1;
		int writeCode = 1;
		int skipCode = 0;

		utf32 = *utf32addr;
		if (srcEndianSwap)
			CES_UCS_SWAP32(utf32, utf32);
		if (utf32 == 0)
			break;
		if (utf32 == CES_UTF32_BOM_SWAPPED) {
			if (ces == NULL || ces->UcsSetting.detectBom != SCE_CES_DETECT_DISABLE) {
				if (ces != NULL) {
					ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
					if (dstOverLen == 0 && ucs2max >= 1)
						srcEndian0 = ces->State.ctx.src.endian;
				}
				srcEndianSwap ^= 1;
				utf32 = CES_UCS_BOM;
			}
		} else if (utf32 != CES_UCS_BOM && dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			utf32 = CES_UCS_BOM;
			utf32N = 0;
		}
		if (utf32 == 0)
			break;
		if (utf32 == CES_UCS_BOM &&
		    (outputBom == SCE_CES_OUTPUT_DISABLE ||
		     (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)))
			skipCode = 1;

		if (!skipCode) {
			ret = sceCesUtf32ToUcs2(utf32, &code);
			if (ret != SCE_CES_OK) {
				SceCesUtf32ToUcs2ErrorCallback *errorCallback = NULL;
				uint32_t codeLen = 0;

				if (callbacks == NULL)
					break;
				if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
					errorCallback = callbacks->InvalidEncode;
				} else if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
					errorCallback = callbacks->IllegalCode;
					codeLen = 1;
				} else if (ret == SCE_CES_ERROR_OUT_OF_CODE_RANGE) {
				errorCallback = callbacks->OutOfCodeRange;
			}
				if (errorCallback == NULL)
					break;
				ces->State.returnValue = ret;
				ces->State.codeLen = codeLen;
				dstUnits = 0;
				ret = errorCallback(utf32addr, utf32max, &utf32N, ucs2buf, ucs2max,
						    &dstUnits, &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (utf32N == 0 || (utf32max != 0 && utf32N > utf32max)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
				writeCode = dstUnits == 0;
				if (writeCode)
					dstUnits = ces->State.codeLen;
				skipCode = dstUnits == 0;
			}
		}

		if (skipCode) {
			if (dstOverLen == 0)
				srcLen += utf32N;
		} else {
			if (writeCode && ucs2max != 0)
				*ucs2buf = code;
			if (dstUnits <= ucs2max) {
				if (dstUnits != 0)
					ucs2buf += dstUnits;
				ucs2max -= dstUnits;
				dstLen += dstUnits;
				srcLen += utf32N;
			} else {
				ucs2max = 0;
				dstOverLen += dstUnits;
			}
			dstStrC += dstUnits;
		}

		utf32addr += utf32N;
		srcStrC += utf32N;
		if (utf32max != 0) {
			utf32max -= utf32N;
			if (utf32max == 0)
				break;
		}
	}

	if (ces != NULL && ces->strReport != NULL) {
		CesStrReport *report = ces->strReport;

		report->srcCodeSize = sizeof(uint32_t);
		report->dstCodeSize = sizeof(uint16_t);
		report->lastCodeLen = 1;
		report->lastCharCode = utf32;
		report->returnValue = ret;
		report->strSrcLen = utf32addr - utf32str;
		report->strDstLen = dstLen + dstOverLen;
		report->strSrcCount = srcStrC;
		report->strDstCount = dstStrC;
		report->cnvSrcCount = srcLen;
		report->cnvDstCount = dstLen;
	}
	if (ucs2buf == NULL) {
		srcLen = utf32addr - utf32str;
		dstLen += dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
		if (ces != NULL)
			ces->State.ctx.src.endian = srcEndian0;
	}
	if (utf32Len != NULL)
		*utf32Len = srcLen;
	if (ucs2Count != NULL)
		*ucs2Count = dstLen;
	return ret;
}

int sceCesUtf32StrToUcs2Str(SceCesUcsContext *ces, const uint32_t *utf32str,
	uint32_t utf32max, uint32_t *utf32Len, uint16_t *ucs2buf, uint32_t ucs2max,
	uint32_t *ucs2Len)
{
	int ret;
	uint32_t written;
	uint32_t capacity;

	if (utf32str != NULL) {
		capacity = ucs2max != 0 ? ucs2max - 1 : 0;
		ret = cesUtf32StrToUcs2Array(ces, utf32str, utf32max, utf32Len, ucs2buf,
					    capacity, &written);
		if (ucs2buf != NULL) {
			if (ucs2Len != NULL)
				*ucs2Len = written;
			if (ucs2max != 0)
				ucs2buf[written] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (ucs2buf != NULL && ucs2max != 0)
			ucs2buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint16_t),
					   SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (utf32Len != NULL)
		*utf32Len = 0;
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	return ret;
}
