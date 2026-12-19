#include <stddef.h>
#include <stdint.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff
#define CES_UCS_BOM_SWAPPED	0xfffe
#define CES_UTF16_CODE_MAX	2

static int cesUtf16StrToUtf32Array(SceCesUcsContext *ces, const uint16_t *utf16str,
	uint32_t utf16max, uint32_t *utf16Len, uint32_t *utf32buf, uint32_t utf32max,
	uint32_t *utf32Count)
{
	const uint16_t *utf16addr = utf16str;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t dstLen = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax = UINT32_MAX;
	uint32_t dstStrMax = UINT32_MAX;
	uint32_t utf16size = utf16max != 0 ? utf16max : CES_UTF16_CODE_MAX;
	uint32_t utf16N = 0;
	uint32_t utf32 = 0;
	int ret = SCE_CES_OK;
	int outputBom = SCE_CES_OUTPUT_ENABLE;
	int srcEndianSwap = 0;
	int dstEndianSwap = 0;
	uint32_t srcEndian0 = 0;
	CesUtf16ToUtf32Func *func[2] = { sceCesUtf16ToUtf32, sceCesUtf16beToUtf32 };
	CesUtf16ToUtf32Func *funcUtf16ToUtf32;
	const SceCesUtf16ToUtf32ErrorCallbacks *callbacks = NULL;
	SceCesUtf16ToUtf32ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue == 0)
			ces->State.ctx.src.endian = ces->UcsSetting.utf16 >> 4;
		else if (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT)
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = &utf32;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf16ToUtf32ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf16ToUtf32;
		srcEndian0 = ces->State.ctx.src.endian;
		srcEndianSwap = srcEndian0 != CES_ENDIAN_LE;
		dstEndianSwap = (ces->UcsSetting.utf32 & 0xf) != CES_ENDIAN_LE;
	}
	funcUtf16ToUtf32 = func[srcEndianSwap];
	if (utf32buf == NULL)
		utf32max = 0;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf16C = 1;
		uint32_t utf32N = 1;
		int writeCode = 1;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			utf16N = 0;
			utf16C = 0;
			utf32 = CES_UCS_BOM;
			outputBom = SCE_CES_OUTPUT_TOP_CUT;
		} else {
			ret = funcUtf16ToUtf32(utf16addr, utf16size, &utf16N, &utf32);
			if (ret == SCE_CES_OK) {
				if (utf32 == 0)
					break;
				if (utf32 == CES_UCS_BOM_SWAPPED &&
				    (ces == NULL || ces->UcsSetting.detectBom != SCE_CES_DETECT_DISABLE)) {
					if (ces != NULL) {
						ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
						if (dstOverLen == 0 && utf32max != 0)
							srcEndian0 = ces->State.ctx.src.endian;
		srcEndianSwap = srcEndian0 != CES_ENDIAN_LE;
		dstEndianSwap = (ces->UcsSetting.utf32 & 0xf) != CES_ENDIAN_LE;
					}
					srcEndianSwap ^= 1;
					funcUtf16ToUtf32 = func[srcEndianSwap];
					utf32 = CES_UCS_BOM;
				}
				if (utf32 == CES_UCS_BOM &&
				    (outputBom == SCE_CES_OUTPUT_DISABLE ||
				     (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)))
					utf32N = 0;
			} else {
				SceCesUtf16ToUtf32ErrorCallback *callback;

				if (callbacks == NULL || ret != SCE_CES_ERROR_ILLEGAL_CODE)
					break;
				callback = callbacks->IllegalCode;
				if (callback == NULL)
					break;
				ces->State.returnValue = ret;
				ces->State.codeLen = 1;
				utf32N = 0;
				ret = callback(utf16addr, utf16max, &utf16N, utf32buf, utf32max, &utf32N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (utf16N == 0 || (utf16max != 0 && utf16N > utf16max)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
				writeCode = utf32N == 0;
				if (writeCode) {
					utf32N = ces->State.codeLen;
				} else if (dstEndianSwap && utf32N <= utf32max) {
					for (uint32_t index = 0; index < utf32N; ++index) {
						uint32_t code = utf32buf[index];
						CES_UCS_SWAP32(utf32buf[index], code);
					}
				}
			}
		}

		if (utf32N == 0) {
			if (dstOverLen == 0) {
				srcLen += utf16N;
				srcCount += utf16C;
			}
		} else {
			if (writeCode && utf32max != 0) {
				if (dstEndianSwap)
					CES_UCS_SWAP32(*utf32buf, utf32);
				else
					*utf32buf = utf32;
			}
			if (utf32N <= utf32max) {
				utf32buf += utf32N;
				utf32max -= utf32N;
				dstLen += utf32N;
				srcLen += utf16N;
				srcCount += utf16C;
			} else {
				utf32max = 0;
				dstOverLen += utf32N;
			}
			dstStrC += utf32N;
		}

		utf16addr += utf16N;
		srcStrC += utf16C;
		if (utf16max != 0) {
			if (utf16N >= utf16max)
				break;
			utf16max -= utf16N;
			utf16size = utf16max;
		}
	}

	if (ces != NULL && ces->strReport != NULL) {
		CesStrReport *report = ces->strReport;

		report->srcCodeSize = sizeof(uint16_t);
		report->dstCodeSize = sizeof(uint32_t);
		report->lastCodeLen = utf16N;
		report->lastCharCode = utf32;
		report->returnValue = ret;
		report->strSrcLen = utf16addr - utf16str;
		report->strDstLen = dstLen + dstOverLen;
		report->strSrcCount = srcStrC;
		report->strDstCount = dstStrC;
		report->cnvSrcCount = srcCount;
		report->cnvDstCount = dstLen;
	}
	if (utf32buf == NULL) {
		srcLen = utf16addr - utf16str;
		dstLen += dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
		if (ces != NULL)
			ces->State.ctx.src.endian = srcEndian0;
	}
	if (utf16Len != NULL)
		*utf16Len = srcLen;
	if (utf32Count != NULL)
		*utf32Count = dstLen;
	return ret;
}

int sceCesUtf16StrToUtf32Str(SceCesUcsContext *ces, const uint16_t *utf16str,
	uint32_t utf16max, uint32_t *utf16Len, uint32_t *utf32buf, uint32_t utf32max,
	uint32_t *utf32Len)
{
	int ret;
	uint32_t utf32N;
	uint32_t bufMax;

	if (utf16str != NULL) {
		bufMax = utf32max != 0 ? utf32max - 1 : 0;
		ret = cesUtf16StrToUtf32Array(ces, utf16str, utf16max, utf16Len, utf32buf,
					   bufMax, &utf32N);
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
	if (utf16Len != NULL)
		*utf16Len = 0;
	if (utf32Len != NULL)
		*utf32Len = 0;
	return ret;
}
