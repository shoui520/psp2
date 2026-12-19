#include <stddef.h>
#include <stdint.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff
#define CES_UCS_BOM_SWAPPED	0xfffe
#define CES_UTF16_CODE_MAX	2

static int cesUtf16StrToUcs2Array(SceCesUcsContext *ces, const uint16_t *utf16str,
	uint32_t utf16max, uint32_t *utf16Len, uint16_t *ucs2buf, uint32_t ucs2max,
	uint32_t *ucs2Count)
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
	uint16_t ucs2 = 0;
	int ret = SCE_CES_OK;
	int outputBom = SCE_CES_OUTPUT_ENABLE;
	int srcEndianSwap = 0;
	uint32_t srcEndian0 = 0;
	CesUtf16ToUcs2Func *func[2] = { sceCesUtf16ToUcs2, sceCesUtf16beToUcs2 };
	CesUtf16ToUcs2Func *funcUtf16ToUcs2;
	const SceCesUtf16ToUcs2ErrorCallbacks *callbacks = NULL;
	SceCesUtf16ToUcs2ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue == 0)
			ces->State.ctx.src.endian = ces->UcsSetting.utf16 >> 4;
		else if (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT)
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcEndianSwap = ces->State.ctx.src.endian == CES_ENDIAN_BE;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = &ucs2;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf16ToUcs2ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf16ToUcs2;
		srcEndian0 = ces->State.ctx.src.endian;
	}
	funcUtf16ToUcs2 = func[srcEndianSwap];
	if (ucs2buf == NULL)
		ucs2max = 0;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf16C = 1;
		uint32_t ucs2N = 1;
		int writeCode = 1;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			utf16N = 0;
			utf16C = 0;
			ucs2 = CES_UCS_BOM;
			outputBom = SCE_CES_OUTPUT_TOP_CUT;
		} else {
			ret = funcUtf16ToUcs2(utf16addr, utf16size, &utf16N, &ucs2);
			if (ret == SCE_CES_OK) {
				if (ucs2 == 0)
					break;
				if (ucs2 == CES_UCS_BOM_SWAPPED &&
				    (ces == NULL || ces->UcsSetting.detectBom != SCE_CES_DETECT_DISABLE)) {
					if (ces != NULL) {
						ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
						if (dstOverLen == 0 && ucs2max != 0)
							srcEndian0 = ces->State.ctx.src.endian;
					}
					srcEndianSwap ^= 1;
					funcUtf16ToUcs2 = func[srcEndianSwap];
					ucs2 = CES_UCS_BOM;
				}
				if (ucs2 == CES_UCS_BOM &&
				    (outputBom == SCE_CES_OUTPUT_DISABLE ||
				     (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)))
					ucs2N = 0;
			} else {
				SceCesUtf16ToUcs2ErrorCallback *callback = NULL;
				uint32_t codeLen = 0;

				if (callbacks == NULL)
					break;
				if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
					callback = callbacks->IllegalCode;
					codeLen = 1;
				} else if (ret == SCE_CES_ERROR_OUT_OF_CODE_RANGE) {
					callback = callbacks->OutOfCodeRange;
				}
				if (callback == NULL)
					break;
				ces->State.returnValue = ret;
				ces->State.codeLen = codeLen;
				ucs2N = 0;
				ret = callback(utf16addr, utf16max, &utf16N, ucs2buf, ucs2max, &ucs2N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (utf16N == 0 || (utf16max != 0 && utf16N > utf16max)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
				writeCode = ucs2N == 0;
				if (writeCode)
					ucs2N = ces->State.codeLen;
			}
		}

		if (ucs2N == 0) {
			if (dstOverLen == 0) {
				srcLen += utf16N;
				srcCount += utf16C;
			}
		} else {
			if (writeCode && ucs2max != 0)
				*ucs2buf = ucs2;
			if (ucs2N <= ucs2max) {
				ucs2buf += ucs2N;
				ucs2max -= ucs2N;
				dstLen += ucs2N;
				srcLen += utf16N;
				srcCount += utf16C;
			} else {
				ucs2max = 0;
				dstOverLen += ucs2N;
			}
			dstStrC += ucs2N;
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
		report->dstCodeSize = sizeof(uint16_t);
		report->lastCodeLen = utf16N;
		report->lastCharCode = ucs2;
		report->returnValue = ret;
		report->strSrcLen = utf16addr - utf16str;
		report->strDstLen = dstLen + dstOverLen;
		report->strSrcCount = srcStrC;
		report->strDstCount = dstStrC;
		report->cnvSrcCount = srcCount;
		report->cnvDstCount = dstLen;
	}
	if (ucs2buf == NULL) {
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
	if (ucs2Count != NULL)
		*ucs2Count = dstLen;
	return ret;
}

int sceCesUtf16StrToUcs2Str(SceCesUcsContext *ces, const uint16_t *utf16str,
	uint32_t utf16max, uint32_t *utf16Len, uint16_t *ucs2buf, uint32_t ucs2max,
	uint32_t *ucs2Len)
{
	int ret;
	uint32_t ucs2N;
	uint32_t bufMax;

	if (utf16str != NULL) {
		bufMax = ucs2max != 0 ? ucs2max - 1 : 0;
		ret = cesUtf16StrToUcs2Array(ces, utf16str, utf16max, utf16Len, ucs2buf,
					   bufMax, &ucs2N);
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
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint16_t),
					   SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (utf16Len != NULL)
		*utf16Len = 0;
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	return ret;
}
