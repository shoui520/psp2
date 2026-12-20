/*
 * libSceCes's MbcsStr_FromUTF32.c (Sony's internal/usermode/src/ces/libces/src/MBCS/MbcsStr_FromUTF32.c,
 * the SDK's static library, built with SNC): UTF-32 strings to a multi-byte character set, by
 * the context's profile.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"

#define CES_UCS_BOM		0xfeff
#define CES_UCS_BOM_SWAPPED	0xfffe

static int cesUtf32StrToMbcsCodes(SceCesMbcsUcsContext *ces, const uint32_t *utf32str,
				  uint32_t utf32max, uint32_t *utf32Len, uint8_t *mbcsBuf,
				  uint32_t mbcsMax, uint32_t *mbcsLen)
{
	const SceCesMbcsUcsProfile *prof = ces->Profile;
	const uint32_t *utf32addr = utf32str;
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
	int srcEndianSwap;
	uint32_t ucs4 = 0;
	const SceCesUtf32ToMbcsErrorCallbacks *callbacks = NULL;
	const SceCesUcsToMbcsErrorCallbacks *subCallbacks = NULL;
	SceCesUtf32ToMbcsErrorCallbacks Callbacks;
	SceCesUcsToMbcsErrorCallbacks SubCallbacks;
	uint32_t srcEndian0;

	srcStrMax = ces->srcCharMax;
	dstStrMax = ces->dstCharMax;
	if (ces->strContinue == 0)
		ces->State.ctx.src.endian = ces->UcsSetting.utf32 >> 4;
	ces->strContinue = ces->strFrame;
	srcEndian0 = ces->State.ctx.src.endian;
	srcEndianSwap = (ces->State.ctx.src.endian == CES_ENDIAN_BE);
	ces->State.codeBuffer = NULL;
	if (ces->errOperation != 0) {
		_sceCesSetupUtf32ToMbcsErrorCallbacks(ces->errOperation, &Callbacks, &SubCallbacks);
		callbacks = &Callbacks;
		subCallbacks = &SubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->Utf32ToMbcs;
		subCallbacks = &ces->Callbacks->UcsToMbcs;
	}

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t mbcsN = 0;
		const uint8_t *p = (const uint8_t *)utf32addr;

		if (utf32max != 0 && srcLen >= utf32max)
			break;
		if (srcEndianSwap)
			ucs4 = ((uint32_t)p[3]) | ((uint32_t)p[2] << 8) |
			       ((uint32_t)p[1] << 16) | ((uint32_t)p[0] << 24);
		else
			ucs4 = *utf32addr;
		if (ucs4 == 0)
			break;
		if (ucs4 == CES_UCS_BOM_SWAPPED) {
			if (ces->UcsSetting.detectBom != SCE_CES_DETECT_DISABLE) {
				srcEndianSwap ^= 1;
				ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
				if (dstOverLen == 0)
					srcEndian0 = ces->State.ctx.src.endian;
				goto skip;
			}
		} else if (ucs4 == CES_UCS_BOM) {
			goto skip;
		}
		ret = sceCesUtf32ToMbc(ucs4, prof, mbcsBuf, mbcsMax, &mbcsN);
		if (ret == SCE_CES_OK) {
			mbcsMax -= mbcsN;
			mbcsBuf += mbcsN;
			srcCount++;
			dstLen += mbcsN;
			dstCount++;
			dstStrC++;
			srcLen++;
		} else {
			SceCesUtf32ToMbcsErrorCallback *callback = NULL;

			if (callbacks != NULL) {
				if (ret == SCE_CES_ERROR_UNASSIGNED_CODE) {
					callback = callbacks->UnassignedCode;
					ces->State.callback = subCallbacks->UnassignedCode;
				} else if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
					callback = callbacks->IllegalCode;
					ces->State.callback = subCallbacks->IllegalCode;
				} else if (ret == SCE_CES_ERROR_OUT_OF_CODE_RANGE) {
					callback = callbacks->OutOfCodeRange;
					ces->State.callback = subCallbacks->OutOfCodeRange;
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
				uint32_t utf32N = 1;

				ces->State.returnValue = ret;
				ces->State.codeLen = 0;
				ces->State.setCharCount = 0;
				mbcsN = 0;
				ret = callback(utf32addr, 1, &utf32N, mbcsBuf, mbcsMax, &mbcsN,
					       &ces->State);
				if (ret == SCE_CES_OK) {
					mbcsMax -= mbcsN;
					mbcsBuf += mbcsN;
					dstLen += mbcsN;
					dstCount += ces->State.setCharCount;
					dstStrC += ces->State.setCharCount;
					if (mbcsN != 0)
						srcCount++;
					srcLen++;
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
		utf32addr++;
		srcStrC++;
		continue;
skip:
		utf32addr++;
		if (dstOverLen == 0) {
			srcLen++;
			srcCount++;
		}
		srcStrC++;
	}

	{
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint32_t);
			report->dstCodeSize = sizeof(uint8_t);
			report->lastCodeLen = 1;
			report->lastCharCode = ucs4;
			report->returnValue = ret;
			report->strSrcLen = (uint32_t)(utf32addr - utf32str);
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
		srcLen = (uint32_t)(utf32addr - utf32str);
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (utf32Len != NULL)
		*utf32Len = srcLen;
	if (mbcsLen != NULL)
		*mbcsLen = dstLen;
	(void)srcEndian0;
	return ret;
}

int sceCesUtf32StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			     uint32_t *utf32Len, uint32_t *mbcsLen)
{
	int ret;

	if (ces != NULL) {
		if (utf32str != NULL) {
			if (mbcsLen != NULL) {
				ret = cesUtf32StrToMbcsCodes(ces, utf32str, utf32max, utf32Len,
							     NULL, 0, mbcsLen);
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
	if (utf32Len != NULL)
		*utf32Len = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint8_t), ret);
}

int sceCesUtf32StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			    uint32_t *utf32Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen)
{
	int ret;

	if (ces != NULL) {
		if (utf32str != NULL) {
			uint32_t bufMax = 0;
			uint32_t mbcsN;

			if (mbcsMax != 0)
				bufMax = mbcsMax - 1;
			ret = cesUtf32StrToMbcsCodes(ces, utf32str, utf32max, utf32Len, mbcsBuf,
						     bufMax, &mbcsN);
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
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint32_t), sizeof(uint8_t),
					    ret);
	}
	if (utf32Len != NULL)
		*utf32Len = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return ret;
}
