/*
 * libSceCes's MbcsStr_FromUTF8.c (Sony's internal/usermode/src/ces/libces/src/MBCS/MbcsStr_FromUTF8.c,
 * the SDK's static library, built with SNC): UTF-8 strings to a multi-byte character set, by
 * the context's profile.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"

#define CES_UCS_BOM		0xfeff

static int cesUtf8StrToMbcsCodes(SceCesMbcsUcsContext *ces, const uint8_t *utf8str,
				 uint32_t utf8max, uint32_t *utf8Len, uint8_t *mbcsBuf,
				 uint32_t mbcsMax, uint32_t *mbcsLen)
{
	const SceCesMbcsUcsProfile *prof = ces->Profile;
	const uint8_t *utf8addr = utf8str;
	uint32_t utf8size;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t dstLen = 0;
	uint32_t dstCount = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax;
	uint32_t dstStrMax;
	int ret = SCE_CES_OK;
	uint32_t utf8N = 0;
	uint32_t ucs4 = 0;
	const SceCesUtf8ToMbcsErrorCallbacks *callbacks = NULL;
	const SceCesUcsToMbcsErrorCallbacks *subCallbacks = NULL;
	SceCesUtf8ToMbcsErrorCallbacks Callbacks;
	SceCesUcsToMbcsErrorCallbacks SubCallbacks;

	srcStrMax = ces->srcCharMax;
	dstStrMax = ces->dstCharMax;
	ces->strContinue = ces->strFrame;
	ces->State.codeBuffer = NULL;
	if (ces->errOperation != 0) {
		_sceCesSetupUtf8ToMbcsErrorCallbacks(ces->errOperation, &Callbacks, &SubCallbacks);
		callbacks = &Callbacks;
		subCallbacks = &SubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->Utf8ToMbcs;
		subCallbacks = &ces->Callbacks->UcsToMbcs;
	}

	utf8size = 6;
	if (utf8max != 0)
		utf8size = utf8max;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t mbcsN = 0;

		ret = sceCesUtf8ToUcs4(utf8addr, utf8size, &utf8N, &ucs4);
		if (ret == SCE_CES_OK) {
			if (ucs4 == 0)
				goto end;
			if (ucs4 == CES_UCS_BOM)
				goto skip;
			ret = sceCesUcs4ToMbc(ucs4, prof, mbcsBuf, mbcsMax, &mbcsN);
		}
		if (ret == SCE_CES_OK) {
			mbcsMax -= mbcsN;
			mbcsBuf += mbcsN;
			srcCount++;
			dstLen += mbcsN;
			dstCount++;
			dstStrC++;
			srcLen += utf8N;
		} else {
			SceCesUtf8ToMbcsErrorCallback *callback = NULL;

			if (callbacks != NULL) {
				if (ret == SCE_CES_ERROR_UNASSIGNED_CODE) {
					callback = callbacks->UnassignedCode;
					ces->State.callback = subCallbacks->UnassignedCode;
				} else if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
					callback = callbacks->IllegalCode;
					ces->State.callback = subCallbacks->IllegalCode;
				} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
					callback = callbacks->InvalidEncode;
					ces->State.callback = subCallbacks->InvalidEncode;
				}
			}
			if (callback == NULL) {
				if (ret != SCE_CES_ERROR_DST_BUFFER_END &&
				    ret != SCE_CES_ERROR_INVALID_DST_BUFFER)
					break;
				mbcsMax = 0;
				dstOverLen += mbcsN;
				dstStrC++;
			} else {
				ces->State.returnValue = ret;
				ces->State.codeLen = 0;
				ces->State.setCharCount = 0;
				mbcsN = 0;
				ret = callback(utf8addr, utf8max, &utf8N, mbcsBuf, mbcsMax, &mbcsN,
					       &ces->State);
				if (ret == SCE_CES_OK) {
					mbcsMax -= mbcsN;
					mbcsBuf += mbcsN;
					dstLen += mbcsN;
					dstCount += ces->State.setCharCount;
					dstStrC += ces->State.setCharCount;
					if (mbcsN != 0)
						srcCount++;
					srcLen += utf8N;
				} else {
					if (ret != SCE_CES_ERROR_DST_BUFFER_END &&
					    ret != SCE_CES_ERROR_INVALID_DST_BUFFER)
						break;
					mbcsMax = 0;
					dstOverLen += mbcsN;
					dstStrC += ces->State.setCharCount;
				}
			}
		}
		utf8addr += utf8N;
		srcStrC++;
		goto next;
skip:
		utf8addr += utf8N;
		if (dstOverLen == 0) {
			srcLen += utf8N;
			srcCount++;
		}
		srcStrC++;
next:
		if (utf8max == 0)
			goto loop;
		if (utf8N >= utf8max)
			break;
		utf8max -= utf8N;
		utf8size = utf8max;
	}
end:
	{
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint8_t);
			report->dstCodeSize = sizeof(uint8_t);
			report->lastCodeLen = utf8N;
			report->lastCharCode = ucs4;
			report->returnValue = ret;
			report->strSrcLen = (uint32_t)(utf8addr - utf8str);
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcCount;
			report->cnvDstCount = dstCount;
		}
	}
	if (mbcsBuf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = (uint32_t)(utf8addr - utf8str);
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (utf8Len != NULL)
		*utf8Len = srcLen;
	if (mbcsLen != NULL)
		*mbcsLen = dstLen;
	return ret;
}

int sceCesUtf8StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			    uint32_t *utf8Len, uint32_t *mbcsLen)
{
	int ret;

	if (ces != NULL) {
		if (utf8str != NULL) {
			if (mbcsLen != NULL) {
				ret = cesUtf8StrToMbcsCodes(ces, utf8str, utf8max, utf8Len, NULL, 0,
							    mbcsLen);
				if (ret == SCE_CES_ERROR_INVALID_DST_BUFFER)
					ret = SCE_CES_OK;
				return ret;
			}
			ret = SCE_CES_ERROR_INVALID_PARAMETER;
		} else {
			ret = SCE_CES_ERROR_INVALID_SRC_BUFFER;
		}
	} else {
		ret = SCE_CES_ERROR_INVALID_PARAMETER;
	}
	if (utf8Len != NULL)
		*utf8Len = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint8_t), ret);
}

int sceCesUtf8StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			   uint32_t *utf8Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen)
{
	int ret;

	if (ces != NULL) {
		if (utf8str != NULL) {
			uint32_t bufMax = 0;
			uint32_t mbcsN;

			if (mbcsMax != 0)
				bufMax = mbcsMax - 1;
			ret = cesUtf8StrToMbcsCodes(ces, utf8str, utf8max, utf8Len, mbcsBuf, bufMax,
						    &mbcsN);
			if (mbcsBuf != NULL) {
				if (mbcsLen != NULL)
					*mbcsLen = mbcsN;
				if (mbcsMax != 0)
					mbcsBuf[mbcsN] = 0;
				return ret;
			}
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
		} else {
			ret = SCE_CES_ERROR_INVALID_SRC_BUFFER;
			goto length0;
		}
	} else {
		ret = SCE_CES_ERROR_INVALID_PARAMETER;
length0:
		if (mbcsBuf != NULL && mbcsMax != 0)
			mbcsBuf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint8_t),
					    ret);
	}
	if (utf8Len != NULL)
		*utf8Len = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return ret;
}
