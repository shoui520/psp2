/*
 * libSceCes's Str_UTF8_UTF32.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_UTF8_UTF32.c,
 * the SDK's static library, built with SNC): UTF-8 strings to UTF-32. Names of the routines,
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

static int cesUtf8StrToUtf32Codes(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
				 uint32_t *utf8Size, uint32_t *utf32buf, uint32_t utf32max,
				 uint32_t *utf32Len)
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
	int dstEndianSwap = 0;
	uint32_t utf32 = 0;
	const SceCesUtf8ToUtf32ErrorCallbacks *callbacks = NULL;
	SceCesUtf8ToUtf32ErrorCallbacks Callbacks;

	if (ces != NULL) {
		outputBom = ces->UcsSetting.outputBom;
		if (ces->strContinue &&
		    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
			outputBom = SCE_CES_OUTPUT_ENABLE;
		ces->strContinue = ces->strFrame;
		srcStrMax = ces->srcCharMax;
		dstStrMax = ces->dstCharMax;
		ces->State.codeBuffer = &utf32;
		if ((ces->UcsSetting.utf32 & 0xf) != CES_ENDIAN_LE)
			dstEndianSwap = 1;
		if (ces->errOperation != 0)
			callbacks = _sceCesSetupUtf8ToUtf32ErrorCallbacks(ces->errOperation, &Callbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Utf8ToUtf32;
	} else {
		srcStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
		dstStrMax = 0xffffffff;
	}

	utf8size = CES_UTF8_CODE_MAX;
	if (utf8max != 0)
		utf8size = utf8max;
	if (utf32buf == NULL)
		utf32max = 0;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf8C;
		uint32_t utf32N;

		ret = sceCesUtf8ToUtf32(utf8addr, utf8size, &utf8N, &utf32);
		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			utf8C = 1;
			if (utf32 != CES_UCS_BOM) {
				utf8N = 0;
				utf32 = CES_UCS_BOM;
				utf8C = 0;
			}
		} else if (ret == SCE_CES_OK) {
			if (utf32 == 0)
				break;
			utf8C = 1;
			if (utf32 == CES_UCS_BOM) {
				if (outputBom == SCE_CES_OUTPUT_DISABLE)
					goto skip;
				if (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0)
					goto skip;
			}
		} else {
			SceCesUtf8ToUtf32ErrorCallback *callback;

			if (callbacks == NULL)
				break;
			callback = NULL;
			utf32N = 0;
			switch (ret) {
			case SCE_CES_ERROR_ILLEGAL_CODE:
				callback = callbacks->IllegalCode;
				utf32N = 1;
				break;
			case SCE_CES_ERROR_OUT_OF_CODE_RANGE:
				callback = callbacks->OutOfCodeRange;
				utf32N = 1;
				break;
			case SCE_CES_ERROR_INVALID_ENCODE:
				callback = callbacks->InvalidEncode;
				break;
			}
			if (callback == NULL)
				break;
			if (utf8N == 0)
				utf8N = 1;
			ces->State.returnValue = ret;
			ces->State.codeLen = utf32N;
			utf32N = 0;
			ret = callback(utf8addr, utf8max, &utf8N, utf32buf, utf32max, &utf32N,
				       &ces->State);
			if (ret != SCE_CES_OK)
				break;
			if (utf8N == 0 || (utf8max != 0 && utf8N > utf8max)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			utf8C = 1;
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
			goto write;
		}
		utf32N = 1;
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
			dstLen += utf32N;
			utf32max -= utf32N;
			srcLen += utf8N;
			srcCount += utf8C;
		} else {
			utf32max = 0;
			dstOverLen += utf32N;
		}
		dstStrC += utf32N;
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
			report->lastCharCode = utf32;
			report->returnValue = ret;
			report->strSrcLen = utf8addr - utf8str;
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcCount;
			report->cnvDstCount = dstLen;
		}
	}
	if (utf32buf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = utf8addr - utf8str;
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (utf8Size != NULL)
		*utf8Size = srcLen;
	if (utf32Len != NULL)
		*utf32Len = dstLen;
	return ret;
}

int sceCesUtf8StrToUtf32Str(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			   uint32_t *utf8Size, uint32_t *utf32buf, uint32_t utf32max, uint32_t *utf32Len)
{
	int ret;
	uint32_t utf32Count;
	uint32_t max;

	if (utf8str != NULL) {
		max = 0;
		if (utf32max != 0)
			max = utf32max - 1;
		ret = cesUtf8StrToUtf32Codes(ces, utf8str, utf8max, utf8Size, utf32buf, max,
					    &utf32Count);
		if (utf32buf != NULL) {
			if (utf32Len != NULL)
				*utf32Len = utf32Count;
			if (utf32max != 0)
				utf32buf[utf32Count] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (utf32buf != NULL && utf32max != 0)
			utf32buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint32_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (utf8Size != NULL)
		*utf8Size = 0;
	if (utf32Len != NULL)
		*utf32Len = 0;
	return ret;
}
