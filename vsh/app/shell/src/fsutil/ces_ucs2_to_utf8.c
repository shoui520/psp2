/*
 * libSceCes's UCS-2 string to UTF-8 string conversion (Sony's Str_UCS2_UTF8.c in libSceCes.a,
 * linked by SceShell at 0x81388b8c / 0x81388eb6). Uses the shared CES headers and routines from
 * sys/internal/usermode/src/ces/libces/src/UCS/.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_context.h"
#include "UCS/ces_ucs.h"
#include "UCS/ces_ucs_callback.h"
#include "UCS/ces_ucs_context.h"

#define CES_UCS_BOM		0xfeff
#define CES_UTF8_CODE_MAX	6

extern const SceCesUcs2ToUtf8ErrorCallbacks *_sceCesSetupUcs2ToUtf8ErrorCallbacks(
	uint32_t operation, SceCesUcs2ToUtf8ErrorCallbacks *callbacks);

static int cesUcs2StrToUtf8Codes(SceCesUcsContext *ces, const uint16_t *ucs2str,
				 uint32_t ucs2max, uint32_t *ucs2Len, uint8_t *utf8buf,
				 uint32_t utf8max, uint32_t *utf8Len)
{
	const uint16_t *ucs2addr = ucs2str;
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
	uint16_t ucs2 = 0;
	uint8_t utf8code[CES_UTF8_CODE_MAX];
	const SceCesUcs2ToUtf8ErrorCallbacks *callbacks = NULL;
	SceCesUcs2ToUtf8ErrorCallbacks localCallbacks;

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
			callbacks = _sceCesSetupUcs2ToUtf8ErrorCallbacks(ces->errOperation,
									 &localCallbacks);
		else if (ces->UcsCallbacks != NULL)
			callbacks = &ces->UcsCallbacks->Ucs2ToUtf8;
	} else {
		srcStrMax = 0xffffffff;
		outputBom = SCE_CES_OUTPUT_ENABLE;
		dstStrMax = 0xffffffff;
	}

	if (utf8buf == NULL)
		utf8max = 0;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs2N = 1;
		uint32_t utf8N = 0;
		uint32_t utf8C = 0;
		int skipChar = 0;
		int copyNeeded = 1;

		ucs2 = *ucs2addr;
		if (ucs2 == CES_UCS_BOM) {
			if (outputBom == SCE_CES_OUTPUT_DISABLE ||
			    (outputBom == SCE_CES_OUTPUT_TOP_CUT && srcStrC == 0))
				skipChar = 1;
		} else if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			ucs2 = CES_UCS_BOM;
			ucs2N = 0;
		} else if (ucs2 == 0) {
			break;
		}

		if (!skipChar) {
			ret = sceCesUcs2ToUtf8(ucs2, utf8code, CES_UTF8_CODE_MAX, &utf8N);
			if (ret == SCE_CES_OK) {
				utf8C = 1;
			} else {
				SceCesUcs2ToUtf8ErrorCallback *callback = NULL;

				if (callbacks == NULL)
					break;
				if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
					callback = callbacks->IllegalCode;
					utf8C = 1;
				}
				if (callback == NULL)
					break;
				ces->State.returnValue = ret;
				ces->State.codeLen = utf8N;
				ces->State.setCharCount = utf8C;
				utf8N = 0;
				ret = callback(ucs2addr, ucs2max, &ucs2N, utf8buf, utf8max, &utf8N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (ucs2N == 0 || (ucs2max != 0 && ucs2N > ucs2max)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
				if (utf8N == 0) {
					if (ces->State.codeLen == 0)
						skipChar = 1;
					else
						utf8N = ces->State.codeLen;
				} else {
					utf8C = ces->State.setCharCount;
					copyNeeded = 0;
				}
			}
		}

		if (skipChar) {
			if (dstOverLen == 0)
				srcLen += ucs2N;
		} else {
			if (copyNeeded && utf8N <= utf8max) {
				uint32_t copyCount;

				for (copyCount = utf8N; copyCount != 0; copyCount--)
					utf8buf[copyCount - 1] = utf8code[copyCount - 1];
			}
			if (utf8N <= utf8max) {
				utf8buf += utf8N;
				utf8max -= utf8N;
				dstLen += utf8N;
				dstCount += utf8C;
				srcLen += ucs2N;
			} else {
				utf8max = 0;
				dstOverLen += utf8N;
			}
			dstStrC += utf8C;
		}

		ucs2addr += ucs2N;
		srcStrC += ucs2N;
		if (ucs2max != 0) {
			ucs2max -= ucs2N;
			if (ucs2max == 0)
				break;
		}
	}

	if (ces != NULL) {
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint16_t);
			report->dstCodeSize = sizeof(uint8_t);
			report->lastCodeLen = 1;
			report->lastCharCode = ucs2;
			report->returnValue = ret;
			report->strSrcLen = (uint32_t)(ucs2addr - ucs2str);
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
		srcLen = (uint32_t)(ucs2addr - ucs2str);
		dstLen = dstLen + dstOverLen;
	}

	if (ucs2Len != NULL)
		*ucs2Len = srcLen;
	if (utf8Len != NULL)
		*utf8Len = dstLen;
	return ret;
}

int sceCesUcs2StrToUtf8Str(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			   uint32_t *ucs2Len, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Len)
{
	int ret;
	uint32_t len;

	if (ucs2str != NULL) {
		ret = cesUcs2StrToUtf8Codes(ces, ucs2str, ucs2max, ucs2Len, utf8buf,
					    utf8max != 0 ? utf8max - 1 : 0, &len);
		if (utf8buf != NULL) {
			if (utf8Len != NULL)
				*utf8Len = len;
			if (utf8max != 0)
				utf8buf[len] = '\0';
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		if (utf8buf != NULL && utf8max != 0)
			utf8buf[0] = '\0';
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint8_t),
					    SCE_CES_ERROR_INVALID_SRC_BUFFER);
	}
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	if (utf8Len != NULL)
		*utf8Len = 0;
	return ret;
}
