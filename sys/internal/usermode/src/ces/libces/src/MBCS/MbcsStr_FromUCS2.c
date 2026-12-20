/*
 * libSceCes's MbcsStr_FromUCS2.c (Sony's internal/usermode/src/ces/libces/src/MBCS/MbcsStr_FromUCS2.c,
 * the SDK's static library, built with SNC): UCS-2 strings to a multi-byte character set, by
 * the context's profile.
 */
#include <stdint.h>
#include <stddef.h>
#include "ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"

static int cesUcs2StrToMbcsCodes(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str,
				 uint32_t ucs2max, uint32_t *ucs2Len, uint8_t *mbcsBuf,
				 uint32_t mbcsMax, uint32_t *mbcsLen)
{
	const SceCesMbcsUcsProfile *prof = ces->Profile;
	const uint16_t *ucs2addr = ucs2str;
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
	uint16_t ucs2 = 0;
	const SceCesUcs2ToMbcsErrorCallbacks *callbacks = NULL;
	const SceCesUcsToMbcsErrorCallbacks *subCallbacks = NULL;
	SceCesUcs2ToMbcsErrorCallbacks Callbacks;
	SceCesUcsToMbcsErrorCallbacks SubCallbacks;

	srcStrMax = ces->srcCharMax;
	dstStrMax = ces->dstCharMax;
	ces->strContinue = ces->strFrame;
	ces->State.codeBuffer = NULL;
	if (ces->errOperation != 0) {
		_sceCesSetupUcs2ToMbcsErrorCallbacks(ces->errOperation, &Callbacks, &SubCallbacks);
		callbacks = &Callbacks;
		subCallbacks = &SubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->Ucs2ToMbcs;
		subCallbacks = &ces->Callbacks->UcsToMbcs;
	}

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t mbcsN = 0;

		if (ucs2max != 0 && srcLen >= ucs2max)
			break;
		ucs2 = *ucs2addr;
		if (ucs2 == 0)
			break;
		ret = sceCesUcs2ToMbc(ucs2, prof, mbcsBuf, mbcsMax, &mbcsN);
		if (ret == SCE_CES_OK) {
			mbcsMax -= mbcsN;
			mbcsBuf += mbcsN;
			srcCount++;
			dstLen += mbcsN;
			dstCount++;
			dstStrC++;
			srcLen++;
		} else {
			SceCesUcs2ToMbcsErrorCallback *callback = NULL;

			if (callbacks != NULL) {
				if (ret == SCE_CES_ERROR_UNASSIGNED_CODE) {
					callback = callbacks->UnassignedCode;
					ces->State.callback = subCallbacks->UnassignedCode;
				} else if (ret == SCE_CES_ERROR_ILLEGAL_CODE) {
					callback = callbacks->IllegalCode;
					ces->State.callback = subCallbacks->IllegalCode;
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
				uint32_t ucs2N = 1;

				ces->State.returnValue = ret;
				ces->State.codeLen = 0;
				ces->State.setCharCount = 0;
				mbcsN = 0;
				ret = callback(ucs2addr, 1, &ucs2N, mbcsBuf, mbcsMax, &mbcsN,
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
		ucs2addr++;
		srcStrC++;
	}

	{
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
			report->cnvSrcCount = srcCount;
			report->cnvDstCount = dstCount;
		}
	}
	if (mbcsBuf != NULL) {
		if (dstOverLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = (uint32_t)(ucs2addr - ucs2str);
		dstLen = dstLen + dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (ucs2Len != NULL)
		*ucs2Len = srcLen;
	if (mbcsLen != NULL)
		*mbcsLen = dstLen;
	return ret;
}

int sceCesUcs2StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			    uint32_t *ucs2Len, uint32_t *mbcsLen)
{
	int ret;

	if (ces != NULL) {
		if (ucs2str != NULL) {
			if (mbcsLen != NULL) {
				ret = cesUcs2StrToMbcsCodes(ces, ucs2str, ucs2max, ucs2Len, NULL, 0,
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
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint8_t), ret);
}

int sceCesUcs2StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			   uint32_t *ucs2Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen)
{
	int ret;

	if (ces != NULL) {
		if (ucs2str != NULL) {
			uint32_t bufMax = 0;
			uint32_t mbcsN;

			if (mbcsMax != 0)
				bufMax = mbcsMax - 1;
			ret = cesUcs2StrToMbcsCodes(ces, ucs2str, ucs2max, ucs2Len, mbcsBuf, bufMax,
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
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint8_t),
					    ret);
	}
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return ret;
}
