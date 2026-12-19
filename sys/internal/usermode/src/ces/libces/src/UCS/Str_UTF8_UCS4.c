/*
 * libSceCes's Str_UTF8_UCS4.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UTF8_UCS4.c,
 * the SDK's static library, built with SNC): UTF-8 strings to UCS-4. Names of the routines,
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

static int cesUtf8StrToUcs4Array(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
				 uint32_t *utf8Len, uint32_t *ucs4buf, uint32_t ucs4max,
				 uint32_t *ucs4Count)
{
	const uint8_t *utf8addr = utf8str;
	uint32_t utf8size;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t dstLen = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax;
	uint32_t dstStrMax;
	int ret = SCE_CES_OK;
	int outputBom;
	uint32_t utf8N = 0;
	uint32_t ucs4 = 0;
	const SceCesUtf8ToUcs4ErrorCallbacks *callbacks = NULL;
	SceCesUtf8ToUcs4ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = &ucs4;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf8ToUcs4ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf8ToUcs4;
	} else {
		srcStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
		dstStrMax = 0xffffffff;
	}

	utf8size = CES_UTF8_CODE_MAX;
	if (utf8max != 0)
		utf8size = utf8max;
	if (ucs4buf == NULL)
		ucs4max = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf8C;
		uint32_t ucs4N;

		ret = sceCesUtf8ToUcs4(utf8addr, utf8size, &utf8N, &ucs4);
		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			utf8C = 1;
			if (ucs4 != CES_UCS_BOM) {
				utf8N = 0;
				ucs4 = CES_UCS_BOM;
				utf8C = 0;
			}
		} else if (ret == SCE_CES_OK) {
			if (ucs4 == 0)
				break;
			utf8C = 1;
			if (ucs4 == CES_UCS_BOM) {
				if (outputBom == SCE_CES_OUTPUT_DISABLE)
					goto skip;
				if (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)
					goto skip;
			}
		} else {
			SceCesUtf8ToUcs4ErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			ucs4N = 0;
			if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
				callback = callbacks->IllegalCode;
				ucs4N = 1;
			} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
				callback = callbacks->InvalidEncode;
			}
			if (callback == NULL)
				break;
			if (utf8N == 0)
				utf8N = 1;
			ces->State.returnValue = ret;
			ces->State.codeLen = ucs4N;
			ucs4N = 0;
			ret = callback(utf8addr, utf8max, &utf8N, ucs4buf, ucs4max, &ucs4N,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (utf8N == 0 || (utf8max != 0 && utf8N > utf8max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			utf8C = 1;
			if (ucs4N != 0)
				goto next;
			if (ces->State.codeLen == 0)
				goto skip;
			ucs4N = ces->State.codeLen;
			goto write;
		}
		ucs4N = 1;
write:
		if (ucs4max != 0)
			*ucs4buf = ucs4;
next:
		if (ucs4N <= ucs4max) {
			ucs4buf += ucs4N;
			dstLen += ucs4N;
			ucs4max -= ucs4N;
			srcLen += utf8N;
			srcCount += utf8C;
		} else {
			ucs4max = 0;
			dstOverLen += ucs4N;
		}
		dstStrC += ucs4N;
		goto advance;
skip:
		if (dstOverLen == 0) {
			srcLen += utf8N;
			srcCount += utf8C;
		}
advance:
		utf8addr += utf8N;
		srcStrC += utf8C;
		if (utf8max == 0)
			goto loop;
		if (utf8N >= utf8max)
			break;
		utf8max -= utf8N;
		utf8size = utf8max;
	}
end:
	if (ces != NULL) {
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint8_t);
			report->dstCodeSize = sizeof(uint32_t);
			report->lastCodeLen = utf8N;
			report->lastCharCode = ucs4;
			report->returnValue = ret;
			report->strSrcLen = utf8addr - utf8str;
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcCount;
			report->cnvDstCount = dstLen;
		}
	}
	if (ucs4buf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = utf8addr - utf8str;
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (utf8Len != NULL)
		*utf8Len = srcLen;
	if (ucs4Count != NULL)
		*ucs4Count = dstLen;
	return ret;
}

int sceCesUtf8StrToUcs4Str(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			   uint32_t *utf8Len, uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Len)
{
	int ret;
	uint32_t ucs4Count;
	uint32_t bufMax;

	if (utf8str != NULL) {
		bufMax = 0;
		if (ucs4max != 0)
			bufMax = ucs4max - 1;
		ret = cesUtf8StrToUcs4Array(ces, utf8str, utf8max, utf8Len, ucs4buf, bufMax,
					    &ucs4Count);
		if (ucs4buf != NULL) {
			if (ucs4Len != NULL)
				*ucs4Len = ucs4Count;
			if (ucs4max != 0)
				ucs4buf[ucs4Count] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (ucs4buf != NULL && ucs4max != 0)
			ucs4buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint32_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (utf8Len != NULL)
		*utf8Len = 0;
	if (ucs4Len != NULL)
		*ucs4Len = 0;
	return ret;
}
