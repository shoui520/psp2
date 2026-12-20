/*
 * libSceCes's ISO2022Str_FromUCS2.c
 */
#include <stdint.h>
#include <stddef.h>
#include "../MBCS/ces_mbcs_context.h"
#include "ces_iso2022.h"

static int cesUcs2StrToIso2022Codes(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str,
				    uint32_t ucs2max, uint32_t *ucs2Len, uint8_t *dstBuf,
				    uint32_t dstMax, uint32_t *dstLen)
{
	const SceCesMbcsUcsProfile *prof = ces->Profile;
	SceCesIso2022Context *iso = (SceCesIso2022Context *)ces->Reserve;
	const uint16_t *src = ucs2str;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t outLen = 0;
	uint32_t outCount = 0;
	uint32_t overLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax = ces->srcCharMax;
	uint32_t dstStrMax = ces->dstCharMax;
	uint32_t dstOrigMax = dstMax;
	int ret = SCE_CES_OK;
	uint16_t ucs2 = 0;
	const SceCesUcs2ToMbcsErrorCallbacks *callbacks = NULL;
	const SceCesUcsToMbcsErrorCallbacks *subCallbacks = NULL;
	SceCesUcs2ToMbcsErrorCallbacks Callbacks;
	SceCesUcsToMbcsErrorCallbacks SubCallbacks;
	SceCesIso2022Context0 work;
	int workSaved = 0;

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
		uint32_t escN = 1;

		if (ucs2max != 0 && srcLen >= ucs2max)
			break;
		ucs2 = *src;
		if (ucs2 == 0)
			break;
		_sceCesIso2022ContextStoreWork(iso, &work);
		workSaved = 1;
		if (ucs2 == 0x1b) {
			ret = _sceCesIso2022GetEnableEscapeCodes(ces, src,
								 ucs2max ? (ucs2max - srcLen) : 0,
								 sizeof(uint16_t), &escN,
								 dstBuf, dstMax, &mbcsN);
		} else {
			ret = prof->ucs4_to_mbcs(ucs2, (const SceCesMbcsUcsProfile *)ces, dstBuf,
						 dstMax, &mbcsN);
		}
		if (ret == SCE_CES_OK) {
			if (dstBuf != NULL && outLen + mbcsN > dstOrigMax) {
				overLen += mbcsN;
				break;
			}
			dstMax -= mbcsN;
			if (dstBuf != NULL)
				dstBuf += mbcsN;
			srcCount += escN;
			outLen += mbcsN;
			outCount += mbcsN;
			dstStrC++;
			srcLen += escN;
			src += escN;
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
				if (workSaved)
					_sceCesIso2022ContextLoadWork(iso, &work);
				if (ret != SCE_CES_ERROR_DST_BUFFER_END &&
				    ret != SCE_CES_ERROR_INVALID_DST_BUFFER)
					break;
				dstMax = 0;
				overLen += mbcsN;
				break;
			}
			ces->State.returnValue = ret;
			ces->State.codeLen = 0;
			ces->State.setCharCount = 0;
			mbcsN = 0;
			ret = callback(src, 1, &escN, dstBuf, dstMax, &mbcsN, &ces->State);
			if (ret != SCE_CES_OK) {
				if (workSaved)
					_sceCesIso2022ContextLoadWork(iso, &work);
				break;
			}
			dstMax -= mbcsN;
			if (dstBuf != NULL)
				dstBuf += mbcsN;
			outLen += mbcsN;
			outCount += ces->State.setCharCount;
			dstStrC += ces->State.setCharCount;
			if (mbcsN != 0)
				srcCount++;
			srcLen++;
			src++;
		}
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
			report->strSrcLen = (uint32_t)(src - ucs2str);
			report->strDstLen = outLen + overLen;
			report->strSrcCount = srcStrC;
			report->strDstCount = dstStrC;
			report->cnvSrcCount = srcCount;
			report->cnvDstCount = outCount;
		}
	}
	if (dstBuf != NULL) {
		if (overLen != 0)
			ret = SCE_CES_ERROR_DST_BUFFER_END;
	} else {
		srcLen = (uint32_t)(src - ucs2str);
		outLen = outLen + overLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (ucs2Len != NULL)
		*ucs2Len = srcLen;
	if (dstLen != NULL)
		*dstLen = outLen;
	return ret;
}

int sceCesUcs2StrGetIso2022Len(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str,
			       uint32_t ucs2max, uint32_t *ucs2Len, uint32_t *dstLen)
{
	uint32_t srcN;
	int ret;

	if (ces != NULL) {
		if (ucs2str != NULL) {
			if (dstLen != NULL) {
				if (ucs2Len == NULL)
					ucs2Len = &srcN;
				ret = cesUcs2StrToIso2022Codes(ces, ucs2str, ucs2max, ucs2Len,
							       NULL, 0, dstLen);
				if (ret == SCE_CES_ERROR_INVALID_DST_BUFFER) {
					if (ucs2max == 0 || ucs2max != *ucs2Len || !ces->strFrame) {
						uint32_t mbcsN;

						ces->Profile->ucs4_to_mbcs(0,
									   (const SceCesMbcsUcsProfile *)ces,
									   NULL, 0, &mbcsN);
						mbcsN--;
						*dstLen += mbcsN;
						if (ces->strReport != NULL) {
							ces->strReport->strDstLen += mbcsN;
							ces->strReport->strDstCount += mbcsN;
						}
						ret = SCE_CES_OK;
					}
				}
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
	if (dstLen != NULL)
		*dstLen = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint8_t), ret);
}

int sceCesUcs2StrToIso2022Str(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str,
			      uint32_t ucs2max, uint32_t *ucs2Len, uint8_t *dstBuf,
			      uint32_t dstMax, uint32_t *dstLen)
{
	int ret;

	if (ces != NULL) {
		if (ucs2str != NULL) {
			uint32_t bufMax = 0;
			uint32_t srcN;
			uint32_t outN;

			if (dstMax != 0)
				bufMax = dstMax - 1;
			if (ucs2Len == NULL)
				ucs2Len = &srcN;
			ret = cesUcs2StrToIso2022Codes(ces, ucs2str, ucs2max, ucs2Len,
						       dstBuf, bufMax, &outN);
			if ((ret == SCE_CES_OK || ret == SCE_CES_ERROR_INVALID_DST_BUFFER) &&
			    (ucs2max == 0 || ucs2max != *ucs2Len || !ces->strFrame)) {
				uint32_t mbcsN;
				uint8_t *endPtr = (dstBuf != NULL) ? (dstBuf + outN) : NULL;

				ces->Profile->ucs4_to_mbcs(0, (const SceCesMbcsUcsProfile *)ces,
							   endPtr, dstMax - outN, &mbcsN);
				mbcsN--;
				outN += mbcsN;
				if (ces->strReport != NULL) {
					ces->strReport->strDstLen += mbcsN;
					ces->strReport->strDstCount += mbcsN;
					ces->strReport->cnvDstCount += mbcsN;
				}
			} else if (dstBuf != NULL && dstMax != 0) {
				dstBuf[outN] = 0;
			}
			if (dstBuf != NULL) {
				if (dstLen != NULL)
					*dstLen = outN;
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
		if (dstBuf != NULL && dstMax != 0)
			dstBuf[0] = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint8_t),
					    ret);
	}
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	if (dstLen != NULL)
		*dstLen = 0;
	return ret;
}
