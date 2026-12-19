/*
 * libSceCes's Str_UTF16_Copy.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UTF16_Copy.c,
 * the SDK's static library, built with SNC): UTF-16 strings copied as UTF-16, each character
 * checked on the way and the byte order taken from the setting or a BOM. Names of the routines,
 * their parameters, locals and labels are Sony's (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff
#define CES_UCS_BOM_SWAPPED	0xfffe

/* the longest UTF-16 sequence */
#define CES_UTF16_CODE_MAX	2

static int cesUtf16StrToCopyCodes(SceCesUcsContext *ces, const uint16_t *utf16str,
				  uint32_t utf16max, uint32_t *utf16Len, uint16_t *copyBuf,
				  uint32_t copyMax, uint32_t *copyLen)
{
	const uint16_t *utf16addr = utf16str;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t dstLen = 0;
	uint32_t dstCount = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax;
	uint32_t dstStrMax;
	uint32_t utf16size;
	int ret = SCE_CES_OK;
	CesUtf16ToCopyAndUcsFunc *funcUtf16ToCopyAndUcs;
	CesUtf16ToCopyAndUcsFunc *func[2];
	int outputBom;
	int srcEndianSwap = 0;
	int dstEndianSwap = 0;
	uint32_t utf16N = 0;
	uint16_t copy[CES_UTF16_CODE_MAX];
	uint32_t ucs4 = 0;
	const SceCesUtf16ToCopyErrorCallbacks *callbacks = NULL;
	SceCesUtf16ToCopyErrorCallbacks Callbacks;
	uint32_t srcEndian0;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue == 0) {
			ces->State.ctx.src.endian = ces->UcsSetting.utf16 >> 4;
		} else {
			if (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT)
				outputBom = SCE_CES_OUTPUT_ENABLE;
		}
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = copy;
		if (ces->State.ctx.src.endian != CES_ENDIAN_LE)
			srcEndianSwap = 1;
		if ((ces->UcsSetting.utf16 & 0xf) != CES_ENDIAN_LE)
			dstEndianSwap = 1;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf16ToCopyErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf16ToCopy;
		srcEndian0 = ces->State.ctx.src.endian;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
		srcEndian0 = 0;
	}

	func[0] = sceCesUtf16ToCopyAndUcs;
	func[1] = sceCesUtf16beToCopyAndUcs;
	funcUtf16ToCopyAndUcs = func[srcEndianSwap];

	utf16size = sizeof(uint16_t);
	if (utf16max != 0)
		utf16size = utf16max;
	if (copyBuf == NULL)
		copyMax = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf16C;
		uint32_t copyN;
		uint32_t copyC;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			utf16C = 0;
			utf16N = 0;
			ucs4 = CES_UCS_BOM;
			ret = sceCesUcs4ToUtf16(CES_UCS_BOM, copy, CES_UTF16_CODE_MAX, &copyN);
			outputBom = SCE_CES_OUTPUT_TOP_CUT;
		} else {
			if (*utf16addr == 0)
				break;
			ret = funcUtf16ToCopyAndUcs(utf16addr, utf16size, &utf16N, copy,
						    CES_UTF16_CODE_MAX, &copyN, &ucs4);
			utf16C = 1;
			if (ucs4 == CES_UCS_BOM_SWAPPED) {
				if (ces != NULL) {
					if (ces->UcsSetting.detectBom == SCE_CES_DETECT_DISABLE)
						goto convert;
					ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
					if (dstOverLen == 0 && copyMax >= 1)
						srcEndian0 = ces->State.ctx.src.endian;
				}
				srcEndianSwap ^= 1;
				copy[0] = CES_UCS_BOM;
				funcUtf16ToCopyAndUcs = func[srcEndianSwap];
				goto output_bom_check;
			}
			if (ucs4 == CES_UCS_BOM) {
output_bom_check:
				if (outputBom == SCE_CES_OUTPUT_DISABLE)
					goto skip;
				if (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)
					goto skip;
			}
		}
convert:
		if (ret == SCE_CES_OK) {
			copyC = 1;
			goto write;
		} else {
			SceCesUtf16ToCopyErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			copyC = 0;
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				callback = callbacks->IllegalCode;
				copyC = 1;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = copyN;
			ces->State.setCharCount = copyC;
			copyN = 0;
			ret = callback(utf16addr, utf16max, &utf16N, copyBuf, copyMax, &copyN,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (utf16N == 0 || (utf16max != 0 && utf16N > utf16max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			if (copyN != 0) {
				copyC = ces->State.setCharCount;
				if (dstEndianSwap && copyN <= copyMax) {
					uint16_t *utf16_ = copyBuf;
					uint16_t code_;
					uint32_t count_;

					for (count_ = copyN; count_ != 0; count_--) {
						code_ = *utf16_;
						*utf16_++ = code_ >> 8 | (code_ & 0xff) << 8;
					}
				}
				goto next;
			}
			if (ces->State.codeLen == 0)
				goto skip;
			copyN = ces->State.codeLen;
		}
write:
		if (copyN <= copyMax) {
			if (dstEndianSwap) {
				uint16_t *utf16_ = copyBuf;
				uint16_t *utf16rv_ = copy;
				uint16_t code_;
				uint32_t count_;

				for (count_ = copyN; count_ != 0; count_--) {
					code_ = *utf16rv_++;
					*utf16_++ = code_ >> 8 | (code_ & 0xff) << 8;
				}
			} else {
				uint32_t _ces_copy_code_count = copyN;

				for (; _ces_copy_code_count != 0; _ces_copy_code_count--)
					copyBuf[_ces_copy_code_count - 1] = copy[_ces_copy_code_count - 1];
			}
		}
next:
		if (copyN <= copyMax) {
			copyBuf += copyN;
			srcLen += utf16N;
			copyMax -= copyN;
			dstCount += copyC;
			dstLen += copyN;
			srcCount += utf16C;
		} else {
			copyMax = 0;
			dstOverLen += copyN;
		}
		dstStrC += copyN;
		goto advance;
skip:
		if (dstOverLen == 0) {
			srcCount += utf16C;
			srcLen += utf16N;
		}
advance:
		utf16addr += utf16N;
		srcStrC += utf16C;
		if (utf16max == 0)
			goto loop;
		if (utf16N >= utf16max)
			break;
		utf16max -= utf16N;
		utf16size = utf16max;
	}
end:
	if (ces != NULL) {
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint16_t);
			report->dstCodeSize = sizeof(uint16_t);
			report->lastCodeLen = utf16N;
			report->lastCharCode = ucs4;
			report->returnValue = ret;
			report->strSrcLen = utf16addr - utf16str;
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcCount;
			report->cnvDstCount = dstCount;
		}
	}
	if (copyBuf == NULL) {
		srcLen = utf16addr - utf16str;
		dstLen = dstLen + dstOverLen;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
		if (ces != NULL)
			ces->State.ctx.src.endian = srcEndian0;
	}
	if (utf16Len != NULL)
		*utf16Len = srcLen;
	if (copyLen != NULL)
		*copyLen = dstLen;
	return ret;
}

int sceCesUtf16StrToCopyStr(SceCesUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			    uint32_t *utf16Len, uint16_t *copyBuf, uint32_t copyMax,
			    uint32_t *copyLen)
{
	int ret;
	uint32_t copyN;
	uint32_t bufMax;

	if (utf16str != NULL) {
		bufMax = copyMax != 0 ? copyMax - 1 : 0;
		ret = cesUtf16StrToCopyCodes(ces, utf16str, utf16max, utf16Len, copyBuf, bufMax,
					     &copyN);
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
	if (utf16Len != NULL)
		*utf16Len = 0;
	if (copyLen != NULL)
		*copyLen = 0;
	return ret;
}
