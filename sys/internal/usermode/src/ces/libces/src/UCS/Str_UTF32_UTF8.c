#include <stddef.h>
#include <stdint.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0x0000feffu
#define CES_UTF32_BOM_SWAPPED	0xfffe0000u

static int cesUtf32StrToUtf8Codes(SceCesUcsContext *ces, const uint32_t *utf32str,
	uint32_t utf32max, uint32_t *utf32Len, uint8_t *utf8buf, uint32_t utf8max,
	uint32_t *utf8Count)
{
	const uint32_t *utf32addr = utf32str;
	uint32_t srcLen = 0;
	uint32_t dstLen = 0;
	uint32_t dstCount = 0;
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
	uint8_t codes[6];
	const SceCesUtf32ToUtf8ErrorCallbacks *callbacks = NULL;
	SceCesUtf32ToUtf8ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue == 0)
			ces->State.ctx.src.endian = ces->UcsSetting.utf32 >> 4;
		else if (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT)
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = codes;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf32ToUtf8ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf32ToUtf8;
		srcEndian0 = ces->State.ctx.src.endian;
		srcEndianSwap = srcEndian0 != CES_ENDIAN_LE;
	}
	if (utf8buf == NULL)
		utf8max = 0;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf32N = 1;
		uint32_t dstUnits = 0;
		uint32_t dstChars = 1;
		int writeCode = 1;
		int skipCode = 0;

		utf32 = *utf32addr;
		if (srcEndianSwap)
			CES_UCS_SWAP32(utf32, utf32);
		if (utf32 == CES_UTF32_BOM_SWAPPED) {
			if (ces == NULL || ces->UcsSetting.detectBom != SCE_CES_DETECT_DISABLE) {
				if (ces != NULL) {
					ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
					if (dstOverLen == 0 && utf8max >= 3)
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
			ret = sceCesUtf32ToUtf8(utf32, codes, 6, &dstUnits);
			if (ret != SCE_CES_OK) {
				SceCesUtf32ToUtf8ErrorCallback *errorCallback = NULL;
				uint32_t codeLen = dstUnits;

				if (callbacks == NULL)
					break;
				if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
					errorCallback = callbacks->InvalidEncode;
				} else if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
					errorCallback = callbacks->IllegalCode;
				}
				if (errorCallback == NULL)
					break;
				ces->State.returnValue = ret;
				ces->State.codeLen = codeLen;
				dstChars = ret == SCE_CES_ERROR_ILLEGAL_CODE;
				ces->State.setCharCount = dstChars;
				dstUnits = 0;
				ret = errorCallback(utf32addr, utf32max, &utf32N, utf8buf, utf8max,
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
				else
					dstChars = ces->State.setCharCount;
				skipCode = dstUnits == 0;
			}
		}

		if (skipCode) {
			if (dstOverLen == 0)
				srcLen += utf32N;
		} else {
			if (writeCode && dstUnits <= utf8max) {
				for (uint32_t count = dstUnits; count != 0; --count)
					utf8buf[count - 1] = codes[count - 1];
			}
			if (dstUnits <= utf8max) {
				if (dstUnits != 0)
					utf8buf += dstUnits;
				utf8max -= dstUnits;
				dstLen += dstUnits;
				dstCount += dstChars;
				srcLen += utf32N;
			} else {
				utf8max = 0;
				dstOverLen += dstUnits;
			}
			dstStrC += dstChars;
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
		report->dstCodeSize = sizeof(uint8_t);
		report->lastCodeLen = 1;
		report->lastCharCode = utf32;
		report->returnValue = ret;
		report->strSrcLen = utf32addr - utf32str;
		report->strDstLen = dstLen + dstOverLen;
		report->strSrcCount = srcStrC;
		report->strDstCount = dstStrC;
		report->cnvSrcCount = srcLen;
		report->cnvDstCount = dstCount;
	}
	if (utf8buf == NULL) {
		srcLen = utf32addr - utf32str;
		dstLen += dstOverLen;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
		if (ces != NULL)
			ces->State.ctx.src.endian = srcEndian0;
	}
	if (utf32Len != NULL)
		*utf32Len = srcLen;
	if (utf8Count != NULL)
		*utf8Count = dstLen;
	return ret;
}

int sceCesUtf32StrToUtf8Str(SceCesUcsContext *ces, const uint32_t *utf32str,
	uint32_t utf32max, uint32_t *utf32Len, uint8_t *utf8buf, uint32_t utf8max,
	uint32_t *utf8Len)
{
	int ret;
	uint32_t written;
	uint32_t capacity;

	if (utf32str != NULL) {
		capacity = utf8max != 0 ? utf8max - 1 : 0;
		ret = cesUtf32StrToUtf8Codes(ces, utf32str, utf32max, utf32Len, utf8buf,
					    capacity, &written);
		if (utf8buf != NULL) {
			if (utf8Len != NULL)
				*utf8Len = written;
			if (utf8max != 0)
				utf8buf[written] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (utf8buf != NULL && utf8max != 0)
			utf8buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint8_t),
					   SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (utf32Len != NULL)
		*utf32Len = 0;
	if (utf8Len != NULL)
		*utf8Len = 0;
	return ret;
}
