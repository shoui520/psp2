/*
 * libSceCes's MbcsStr_ToUCS2.c (Sony's internal/usermode/src/ces/libces/src/MBCS/MbcsStr_ToUCS2.c,
 * the SDK's static library, built with SNC): strings of a multi-byte character set to UCS-2,
 * by the context's profile.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_mbcs_context.h"

#define CES_MBC_CODE_MAX	4

static int cesMbcsStrToUcs2Codes(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
				 uint32_t mbcsMax, uint32_t *mbcsLen, uint16_t *ucs2buf,
				 uint32_t ucs2max, uint32_t *ucs2Len)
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
	const SceCesMbcsToUcs2ErrorCallbacks *callbacks = NULL;
	const SceCesMbcsToUcsErrorCallbacks *subCallbacks = NULL;
	SceCesMbcsToUcs2ErrorCallbacks Callbacks;
	SceCesMbcsToUcsErrorCallbacks SubCallbacks;

	ces->strContinue = ces->strFrame;
	srcStrMax = ces->srcCharMax;
	dstStrMax = ces->dstCharMax;
	ces->State.codeBuffer = NULL;
	if (ces->errOperation != 0) {
		_sceCesSetupMbcsToUcs2ErrorCallbacks(ces->errOperation, &Callbacks, &SubCallbacks);
		callbacks = &Callbacks;
		subCallbacks = &SubCallbacks;
	} else if (ces->Callbacks != NULL) {
		subCallbacks = &ces->Callbacks->MbcsToUcs;
		callbacks = &ces->Callbacks->MbcsToUcs2;
	}

	mbcsSize = CES_MBC_CODE_MAX;
	if (mbcsMax != 0)
		mbcsSize = mbcsMax;

loop:
	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t mbcsC;
		uint16_t *ucs2addr;
		uint32_t ucs2N;
		uint32_t ucs2C;
		uint16_t ucs2;
		uint32_t ucs2size;

		if (*mbcsAddr == 0)
			break;
		ucs2size = 1;
		ucs2addr = &ucs2;
		if (ucs2max != 0) {
			ucs2addr = ucs2buf;
			ucs2size = ucs2max;
		}
		ret = sceCesMbcToUcs2(prof, mbcsAddr, mbcsSize, &mbcsN, ucs2addr);
		if (ret != SCE_CES_OK) {
			SceCesMbcsToUcs2ErrorCallback *callback = NULL;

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
			ucs2N = 0;
			ret = callback(mbcsAddr, mbcsMax, &mbcsN, ucs2buf, ucs2max, &ucs2N,
				       &ces->State);
			ucs2C = ces->State.setCharCount;
			if (ret != SCE_CES_OK)
				break;
			if (mbcsN == 0 || (mbcsMax != 0 && mbcsN > mbcsMax)) {
				ret = CES_ERROR_CALLBACK_SRC_LEN;
				goto end;
			}
			mbcsC = 1;
			if (ucs2N == 0)
				goto skip;
		} else {
			ucs2N = 1;
			ucs2C = 1;
			mbcsC = 1;
		}
		if (ucs2N <= ucs2size && ucs2max != 0) {
			ucs2max -= ucs2N;
			ucs2buf += ucs2N;
			dstCount += ucs2C;
			dstLen += ucs2N;
			srcLen += mbcsN;
			srcCount += mbcsC;
		} else {
			ucs2max = 0;
			dstOverLen += ucs2N;
		}
		dstStrC += ucs2C;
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
			report->dstCodeSize = sizeof(uint16_t);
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
	if (ucs2buf != NULL) {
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
	if (ucs2Len != NULL)
		*ucs2Len = dstLen;
	return ret;
}

int sceCesMbcsStrGetUcs2Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			    uint32_t *mbcsLen, uint32_t *ucs2Len)
{
	int ret;

	if (ces != NULL) {
		if (mbcsStr != NULL) {
			if (ucs2Len != NULL) {
				ret = cesMbcsStrToUcs2Codes(ces, mbcsStr, mbcsMax, mbcsLen, NULL, 0,
							    ucs2Len);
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
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint16_t), ret);
}

int sceCesMbcsStrToUcs2Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			   uint32_t *mbcsLen, uint16_t *ucs2buf, uint32_t ucs2max, uint32_t *ucs2Len)
{
	int ret;

	if (ces != NULL) {
		if (mbcsStr != NULL) {
			uint32_t bufMax = 0;
			uint32_t ucs2N;

			if (ucs2max != 0)
				bufMax = ucs2max - 1;
			ret = cesMbcsStrToUcs2Codes(ces, mbcsStr, mbcsMax, mbcsLen, ucs2buf, bufMax,
						    &ucs2N);
			if (ucs2buf != NULL) {
				if (ucs2Len != NULL)
					*ucs2Len = ucs2N;
				if (ucs2max != 0)
					ucs2buf[ucs2N] = 0;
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
		if (ucs2buf != NULL && ucs2max != 0)
			ucs2buf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint16_t),
					    ret);
	}
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	return ret;
}
