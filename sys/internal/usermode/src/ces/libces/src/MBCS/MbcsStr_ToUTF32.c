/*
 * libSceCes's MbcsStr_ToUTF32.c (Sony's internal/usermode/src/ces/libces/src/MBCS/MbcsStr_ToUTF32.c,
 * the SDK's static library, built with SNC): strings of a multi-byte character set to UTF-32,
 * by the context's profile.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_mbcs_context.h"

#define CES_UCS_BOM		0xfeff
#define CES_MBC_CODE_MAX	4

static int cesMbcsStrToUtf32Codes(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
				  uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf32buf,
				  uint32_t utf32max, uint32_t *utf32Len)
{
	const SceCesMbcsUcsProfile *prof = ces->Profile;
	const uint8_t *mbcsAddr = mbcsStr;
	uint32_t mbcsSize;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t dstLen = 0;
	uint32_t dstCount = 0;
	uint32_t dstOverLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax;
	uint32_t dstStrMax;
	uint32_t mbcsN = 0;
	int ret = SCE_CES_OK;
	int outputBom;
	int dstEndianSwap = 0;
	const SceCesMbcsToUtf32ErrorCallbacks *callbacks = NULL;
	const SceCesMbcsToUcsErrorCallbacks *subCallbacks = NULL;
	SceCesMbcsToUtf32ErrorCallbacks Callbacks;
	SceCesMbcsToUcsErrorCallbacks SubCallbacks;

	outputBom = ces->UcsSetting.outputBom;
	if (ces->strContinue &&
	    (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT))
		outputBom = SCE_CES_OUTPUT_ENABLE;
	ces->strContinue = ces->strFrame;
	srcStrMax = ces->srcCharMax;
	dstStrMax = ces->dstCharMax;
	ces->State.codeBuffer = NULL;
	if (ces->errOperation != 0) {
		_sceCesSetupMbcsToUtf32ErrorCallbacks(ces->errOperation, &Callbacks, &SubCallbacks);
		callbacks = &Callbacks;
		subCallbacks = &SubCallbacks;
	} else if (ces->Callbacks != NULL) {
		subCallbacks = &ces->Callbacks->MbcsToUcs;
		callbacks = &ces->Callbacks->MbcsToUtf32;
	}
	if ((ces->UcsSetting.utf32 & 0xf) != CES_ENDIAN_LE)
		dstEndianSwap = 1;

	mbcsSize = CES_MBC_CODE_MAX;
	if (mbcsMax != 0)
		mbcsSize = mbcsMax;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t mbcsC;
		uint32_t *utf32addr;
		uint32_t utf32N;
		uint32_t utf32C;
		uint32_t utf32;
		uint32_t utf32size;

		utf32size = 1;
		utf32addr = &utf32;
		if (utf32max != 0) {
			utf32addr = utf32buf;
			utf32size = utf32max;
		}
		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			mbcsN = 0;
			mbcsC = 0;
			utf32addr[0] = CES_UCS_BOM;
			utf32N = 1;
			utf32C = 1;
		} else {
			if (*mbcsAddr == 0)
				break;
			ret = sceCesMbcToUtf32(prof, mbcsAddr, mbcsSize, &mbcsN, utf32addr);
			if (ret != SCE_CES_OK) {
				SceCesMbcsToUtf32ErrorCallback *callback = NULL;

				if (callbacks != NULL) {
					if (ret == SCE_CES_ERROR_UNASSIGNED_CODE) {
						callback = callbacks->UnassignedCode;
						ces->State.callback = subCallbacks->UnassignedCode;
					} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
						callback = callbacks->InvalidEncode;
						ces->State.callback = subCallbacks->InvalidEncode;
					}
				}
				if (callback == NULL)
					break;
				ces->State.returnValue = ret;
				ces->State.codeLen = 0;
				ces->State.setCharCount = 0;
				utf32N = 0;
				ret = callback(mbcsAddr, mbcsMax, &mbcsN, utf32buf, utf32max,
					       &utf32N, &ces->State);
				utf32C = ces->State.setCharCount;
				if (ret != SCE_CES_OK)
					break;
				if (mbcsN == 0 || (mbcsMax != 0 && mbcsN > mbcsMax)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					goto end;
				}
				mbcsC = 1;
				if (utf32N == 0)
					goto skip;
			} else {
				utf32N = 1;
				utf32C = 1;
				mbcsC = 1;
			}
		}
		if (utf32N <= utf32size && utf32max != 0) {
			if (dstEndianSwap) {
				uint32_t v = utf32addr[0];

				utf32addr[0] = ((v & 0x000000ffu) << 24) |
					       ((v & 0x0000ff00u) << 8) |
					       ((v & 0x00ff0000u) >> 8) |
					       ((v & 0xff000000u) >> 24);
			}
			utf32max -= utf32N;
			utf32buf += utf32N;
			dstCount += utf32C;
			dstLen += utf32N;
			srcLen += mbcsN;
			srcCount += mbcsC;
		} else {
			utf32max = 0;
			dstOverLen += utf32N;
		}
		dstStrC += utf32C;
		mbcsAddr += mbcsN;
		srcStrC += mbcsC;
		goto next;
skip:
		mbcsAddr += mbcsN;
		if (dstOverLen == 0) {
			srcLen += mbcsN;
			srcCount++;
		}
		srcStrC++;
next:
		if (mbcsMax == 0)
			goto loop;
		if (mbcsN >= mbcsMax)
			break;
		mbcsMax -= mbcsN;
		mbcsSize = mbcsMax;
	}
end:
	{
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint8_t);
			report->dstCodeSize = sizeof(uint32_t);
			report->lastCodeLen = mbcsN;
			report->lastCharCode = 0;
			report->returnValue = ret;
			report->strSrcLen = (uint32_t)(mbcsAddr - mbcsStr);
			report->strDstLen = dstLen + dstOverLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcCount;
			report->cnvDstCount = dstCount;
		}
	}
	if (utf32buf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = (uint32_t)(mbcsAddr - mbcsStr);
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (mbcsLen != NULL)
		*mbcsLen = srcLen;
	if (utf32Len != NULL)
		*utf32Len = dstLen;
	return ret;
}

int sceCesMbcsStrGetUtf32Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			     uint32_t *mbcsLen, uint32_t *utf32Len)
{
	int ret;

	if (ces != NULL) {
		if (mbcsStr != NULL) {
			if (utf32Len != NULL) {
				ret = cesMbcsStrToUtf32Codes(ces, mbcsStr, mbcsMax, mbcsLen, NULL,
							     0, utf32Len);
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
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	if (utf32Len != NULL)
		*utf32Len = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint32_t), ret);
}

int sceCesMbcsStrToUtf32Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			    uint32_t *mbcsLen, uint32_t *utf32buf, uint32_t utf32max, uint32_t *utf32Len)
{
	int ret;

	if (ces != NULL) {
		if (mbcsStr != NULL) {
			uint32_t bufMax = 0;
			uint32_t utf32N;

			if (utf32max != 0)
				bufMax = utf32max - 1;
			ret = cesMbcsStrToUtf32Codes(ces, mbcsStr, mbcsMax, mbcsLen, utf32buf,
						     bufMax, &utf32N);
			if (utf32buf != NULL) {
				if (utf32Len != NULL)
					*utf32Len = utf32N;
				if (utf32max != 0)
					utf32buf[utf32N] = 0;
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
		if (utf32buf != NULL && utf32max != 0)
			utf32buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint32_t),
					    ret);
	}
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	if (utf32Len != NULL)
		*utf32Len = 0;
	return ret;
}
