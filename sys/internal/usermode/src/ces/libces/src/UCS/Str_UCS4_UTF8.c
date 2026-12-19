/*
 * libSceCes's Str_UCS4_UTF8.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UCS4_UTF8.c,
 * the SDK's static library, built with SNC): UCS-4 strings to UTF-8. Names of the routines,
 * their parameters, locals and labels are Sony's (the library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_callback.h"
#include "ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff

/* the longest UTF-8 sequence */
#define CES_UTF8_CODE_MAX	6

static int cesUcs4StrToUtf8Codes(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
				  uint32_t *ucs4Len, uint8_t *utf8buf, uint32_t utf8max,
				  uint32_t *utf8Len)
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
	uint32_t ucs4 = 0;
	uint8_t utf8code[CES_UTF8_CODE_MAX];
	const SceCesUcs4ToUtf8ErrorCallbacks *callbacks = NULL;
	SceCesUcs4ToUtf8ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = utf8code;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUcs4ToUtf8ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs4ToUtf8;
	} else {
		srcStrMax = 0xffffffff;
		dstStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
	}

	if (utf8buf == NULL)
		utf8max = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs4N;
		uint32_t utf8N;
		uint32_t utf8C;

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
		ret = sceCesUcs4ToUtf8(ucs4, utf8code, CES_UTF8_CODE_MAX, &utf8N);
		if (ret == SCE_CES_OK) {
			utf8C = 1;
			goto write;
		} else {
			SceCesUcs4ToUtf8ErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			utf8C = 0;
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				callback = callbacks->IllegalCode;
				utf8C = 1;
			} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
				callback = callbacks->InvalidEncode;
			}
			if (callback == NULL)
				break;
			ces->State.returnValue = ret;
			ces->State.codeLen = utf8N;
			ces->State.setCharCount = utf8C;
			utf8N = 0;
			ret = callback(ucs4addr, ucs4max, &ucs4N, utf8buf, utf8max, &utf8N,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (ucs4N == 0 || (ucs4max != 0 && ucs4N > ucs4max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			if (utf8N != 0) {
				utf8C = ces->State.setCharCount;
				goto next;
			}
			if (ces->State.codeLen == 0)
				goto skip;
			utf8N = ces->State.codeLen;
		}
write:
		if (utf8N <= utf8max) {
			uint32_t _ces_copy_code_count = utf8N;

			for (; _ces_copy_code_count != 0; _ces_copy_code_count--)
				utf8buf[_ces_copy_code_count - 1] = utf8code[_ces_copy_code_count - 1];
		}
next:
		if (utf8N <= utf8max) {
			utf8buf += utf8N;
			utf8max -= utf8N;
			dstLen += utf8N;
			dstCount += utf8C;
			srcLen += ucs4N;
		} else {
			utf8max = 0;
			dstOverLen += utf8N;
		}
		dstStrC += utf8C;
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
			report->dstCodeSize = sizeof(uint8_t);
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
	if (utf8buf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = ucs4addr - ucs4str;
		dstLen = dstLen + dstOverLen;
	}
	if (ucs4Len != NULL)
		*ucs4Len = srcLen;
	if (utf8Len != NULL)
		*utf8Len = dstLen;
	return ret;
}

int sceCesUcs4StrToUtf8Str(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			    uint32_t *ucs4Len, uint8_t *utf8buf, uint32_t utf8max,
			    uint32_t *utf8Len)
{
	int ret;
	uint32_t size;
	uint32_t bufMax;

	if (ucs4str != NULL) {
		bufMax = utf8max != 0 ? utf8max - 1 : 0;
		ret = cesUcs4StrToUtf8Codes(ces, ucs4str, ucs4max, ucs4Len, utf8buf, bufMax,
					     &size);
		if (utf8buf != NULL) {
			if (utf8Len != NULL)
				*utf8Len = size;
			if (utf8max != 0)
				utf8buf[size] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (utf8buf != NULL && utf8max != 0)
			utf8buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint8_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs4Len != NULL)
		*ucs4Len = 0;
	if (utf8Len != NULL)
		*utf8Len = 0;
	return ret;
}
