/*
 * libSceCes's Str_UCS4_UTF16.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UCS4_UTF16.c,
 * the SDK's static library, built with SNC): UCS-4 strings to UTF-16. Names of the routines,
 * their parameters, locals and labels are Sony's (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff

/* the longest UTF-16 sequence */
#define CES_UTF16_CODE_MAX	2

static int cesUcs4StrToUtf16Array(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
				  uint32_t *ucs4Len, uint16_t *utf16buf, uint32_t utf16max,
				  uint32_t *utf16Count)
{
	const uint32_t *ucs4addr = ucs4str;
	uint32_t srcLen = 0;
	uint32_t dstLen = 0;
	uint32_t dstCount = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax;
	uint32_t dstStrMax;
	int ret = SCE_CES_OK;
	int outputBom;
	int dstEndianSwap = 0;
	uint32_t ucs4 = 0;
	uint16_t utf16[CES_UTF16_CODE_MAX];
	const SceCesUcs4ToUtf16ErrorCallbacks *callbacks = NULL;
	SceCesUcs4ToUtf16ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUcs4ToUtf16ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs4ToUtf16;
		if ((ces->UcsSetting.utf16 & 0xf) != CES_ENDIAN_LE)
			dstEndianSwap = 1;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
	}

	if (utf16buf == NULL)
		utf16max = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs4N;
		uint32_t utf16N;
		uint32_t utf16C;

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
		ret = sceCesUcs4ToUtf16(ucs4, utf16, CES_UTF16_CODE_MAX, &utf16N);
		if (ret == SCE_CES_OK) {
			utf16C = 1;
			goto write;
		} else {
			SceCesUcs4ToUtf16ErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			utf16C = 0;
			switch (ret) {
			case SCE_CES_ERROR_ILLEGAL_CODE:
				callback = callbacks->IllegalCode;
				utf16N = 1;
				utf16C = 1;
				break;
			case SCE_CES_ERROR_INVALID_ENCODE:
				callback = callbacks->InvalidEncode;
				break;
			case SCE_CES_ERROR_OUT_OF_CODE_RANGE:
				callback = callbacks->OutOfCodeRange;
				break;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = utf16N;
			ces->State.setCharCount = utf16C;
			utf16N = 0;
			ret = callback(ucs4addr, ucs4max, &ucs4N, utf16buf, utf16max, &utf16N,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (ucs4N == 0 || (ucs4max != 0 && ucs4N > ucs4max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			if (utf16N != 0) {
				utf16C = ces->State.setCharCount;
				if (dstEndianSwap && utf16N <= utf16max) {
					uint16_t *utf16_ = utf16buf;
					uint16_t code_;
					uint32_t count_;

					for (count_ = utf16N; count_ != 0; count_--) {
						code_ = *utf16_;
						*utf16_++ = code_ >> 8 | (code_ & 0xff) << 8;
					}
				}
				goto next;
			}
			if (ces->State.codeLen == 0)
				goto skip;
			utf16N = ces->State.codeLen;
		}
write:
		if (utf16N <= utf16max) {
			if (dstEndianSwap) {
				uint16_t *utf16_ = utf16buf;
				uint16_t *utf16rv_ = utf16;
				uint16_t code_;
				uint32_t count_;

				for (count_ = utf16N; count_ != 0; count_--) {
					code_ = *utf16rv_++;
					*utf16_++ = code_ >> 8 | (code_ & 0xff) << 8;
				}
			} else {
				uint32_t _ces_copy_code_count = utf16N;

				for (; _ces_copy_code_count != 0; _ces_copy_code_count--)
					utf16buf[_ces_copy_code_count - 1] = utf16[_ces_copy_code_count - 1];
			}
		}
next:
		if (utf16N <= utf16max) {
			utf16buf += utf16N;
			utf16max -= utf16N;
			dstLen += utf16N;
			dstCount += utf16C;
			srcLen += ucs4N;
		} else {
			utf16max = 0;
			dstOverLen += utf16N;
		}
		dstStrC += utf16C;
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
			report->dstCodeSize = sizeof(uint16_t);
			report->lastCodeLen = 1;
			report->lastCharCode = ucs4;
			report->returnValue = ret;
			report->strSrcLen = ucs4addr - ucs4str;
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcLen;
			report->cnvDstCount = dstCount;
		}
	}
	if (utf16buf != NULL) {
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
	if (utf16Count != NULL)
		*utf16Count = dstLen;
	return ret;
}

int sceCesUcs4StrToUtf16Str(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			    uint32_t *ucs4Len, uint16_t *utf16buf, uint32_t utf16max,
			    uint32_t *utf16Len)
{
	int ret;
	uint32_t utf16N;
	uint32_t bufMax;

	if (ucs4str != NULL) {
		bufMax = utf16max != 0 ? utf16max - 1 : 0;
		ret = cesUcs4StrToUtf16Array(ces, ucs4str, ucs4max, ucs4Len, utf16buf, bufMax,
					     &utf16N);
		if (utf16buf != NULL) {
			if (utf16Len != NULL)
				*utf16Len = utf16N;
			if (utf16max != 0)
				utf16buf[utf16N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (utf16buf != NULL && utf16max != 0)
			utf16buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint16_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs4Len != NULL)
		*ucs4Len = 0;
	if (utf16Len != NULL)
		*utf16Len = 0;
	return ret;
}
