#include <stddef.h>
#include <stdint.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff
#define CES_UCS_BOM_SWAPPED	0xfffe
#define CES_UTF16_CODE_MAX	2

static int cesUtf16StrToUcs4Array(SceCesUcsContext *ces, const uint16_t *utf16str,
	uint32_t utf16max, uint32_t *utf16Len, uint32_t *ucs4buf, uint32_t ucs4max,
	uint32_t *ucs4Count)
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
	uint32_t ucs4 = 0;
	int ret = SCE_CES_OK;
	int outputBom = SCE_CES_OUTPUT_ENABLE;
	int srcEndianSwap = 0;
	uint32_t srcEndian0 = 0;
	CesUtf16ToUcs4Func *func[2] = { sceCesUtf16ToUcs4, sceCesUtf16beToUcs4 };
	CesUtf16ToUcs4Func *funcUtf16ToUcs4;
	const SceCesUtf16ToUcs4ErrorCallbacks *callbacks = NULL;
	SceCesUtf16ToUcs4ErrorCallbacks Callbacks;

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
		ces->State.codeBuffer = &ucs4;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf16ToUcs4ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf16ToUcs4;
		srcEndian0 = ces->State.ctx.src.endian;
	}
	funcUtf16ToUcs4 = func[srcEndianSwap];
	if (ucs4buf == NULL)
		ucs4max = 0;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf16C = 1;
		uint32_t ucs4N = 1;
		int writeCode = 1;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			utf16N = 0;
			utf16C = 0;
			ucs4 = CES_UCS_BOM;
			outputBom = SCE_CES_OUTPUT_TOP_CUT;
		} else {
			ret = funcUtf16ToUcs4(utf16addr, utf16size, &utf16N, &ucs4);
			if (ret == SCE_CES_OK) {
				if (ucs4 == 0)
					break;
				if (ucs4 == CES_UCS_BOM_SWAPPED &&
				    (ces == NULL || ces->UcsSetting.detectBom != SCE_CES_DETECT_DISABLE)) {
					if (ces != NULL) {
						ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
						if (dstOverLen == 0 && ucs4max != 0)
							srcEndian0 = ces->State.ctx.src.endian;
					}
					srcEndianSwap ^= 1;
					funcUtf16ToUcs4 = func[srcEndianSwap];
					ucs4 = CES_UCS_BOM;
				}
				if (ucs4 == CES_UCS_BOM &&
				    (outputBom == SCE_CES_OUTPUT_DISABLE ||
				     (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)))
					ucs4N = 0;
			} else {
				SceCesUtf16ToUcs4ErrorCallback *callback;

				if (callbacks == NULL || ret != SCE_CES_ERROR_ILLEGAL_CODE)
					break;
				callback = callbacks->IllegalCode;
				if (callback == NULL)
					break;
				ces->State.returnValue = ret;
				ces->State.codeLen = 1;
				ucs4N = 0;
				ret = callback(utf16addr, utf16max, &utf16N, ucs4buf, ucs4max, &ucs4N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (utf16N == 0 || (utf16max != 0 && utf16N > utf16max)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
				writeCode = ucs4N == 0;
				if (writeCode)
					ucs4N = ces->State.codeLen;
			}
		}

		if (ucs4N == 0) {
			if (dstOverLen == 0) {
				srcLen += utf16N;
				srcCount += utf16C;
			}
		} else {
			if (writeCode && ucs4max != 0)
				*ucs4buf = ucs4;
			if (ucs4N <= ucs4max) {
				ucs4buf += ucs4N;
				ucs4max -= ucs4N;
				dstLen += ucs4N;
				srcLen += utf16N;
				srcCount += utf16C;
			} else {
				ucs4max = 0;
				dstOverLen += ucs4N;
			}
			dstStrC += ucs4N;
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
		report->lastCharCode = ucs4;
		report->returnValue = ret;
		report->strSrcLen = utf16addr - utf16str;
		report->strDstLen = dstLen + dstOverLen;
		report->strSrcCount = srcStrC;
		report->strDstCount = dstStrC;
		report->cnvSrcCount = srcCount;
		report->cnvDstCount = dstLen;
	}
	if (ucs4buf == NULL) {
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
	if (ucs4Count != NULL)
		*ucs4Count = dstLen;
	return ret;
}

int sceCesUtf16StrToUcs4Str(SceCesUcsContext *ces, const uint16_t *utf16str,
	uint32_t utf16max, uint32_t *utf16Len, uint32_t *ucs4buf, uint32_t ucs4max,
	uint32_t *ucs4Len)
{
	int ret;
	uint32_t ucs4N;
	uint32_t bufMax;

	if (utf16str != NULL) {
		bufMax = ucs4max != 0 ? ucs4max - 1 : 0;
		ret = cesUtf16StrToUcs4Array(ces, utf16str, utf16max, utf16Len, ucs4buf,
					   bufMax, &ucs4N);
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
	if (utf16Len != NULL)
		*utf16Len = 0;
	if (ucs4Len != NULL)
		*ucs4Len = 0;
	return ret;
}
