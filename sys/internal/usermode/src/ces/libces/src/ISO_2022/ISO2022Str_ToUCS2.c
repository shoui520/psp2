#include <stddef.h>
#include <stdint.h>
#include "../MBCS/ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"
#include "ces_iso2022_profile.h"

#define CES_UCS_BOM 0xfeffU

static int cesIso2022StrToUcs2Array(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
				   uint32_t mbcsMax, uint32_t *mbcsLen, uint16_t *ucs2buf,
				   uint32_t ucs2max, uint32_t *ucs2Len)
{
	SceCesIso2022Context *iso2022 = (SceCesIso2022Context *)ces->Reserve;
	const uint8_t *mbcsAddr = mbcsStr;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t dstLen = 0;
	uint32_t dstOverLen = 0;
	uint32_t mbcsN = 0;
	int outputBom = ces->UcsSetting.outputBom;
	int ctxUpdate = 1;
	int workSaved = 0;
	int ret = SCE_CES_OK;
	SceCesIso2022Context0 work;
	const SceCesMbcsToUcs2ErrorCallbacks *callbacks = NULL;
	const SceCesMbcsToUcsErrorCallbacks *subCallbacks = NULL;
	SceCesMbcsToUcs2ErrorCallbacks localCallbacks;
	SceCesMbcsToUcsErrorCallbacks localSubCallbacks;

	if (ces->strContinue) {
		if (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT)
			outputBom = SCE_CES_OUTPUT_ENABLE;
	} else {
		const SceCesIso2022UcsProfile *prof = (const SceCesIso2022UcsProfile *)ces->Profile;
		const uint32_t *src = (const uint32_t *)prof->iso2022Profile;
		uint32_t *dst = (uint32_t *)iso2022;
		for (uint32_t words = sizeof(work) / sizeof(uint16_t); words != 0; --words)
			dst[words - 1] = src[words - 1];
	}

	ces->strContinue = ces->strFrame;
	ces->State.codeBuffer = NULL;
	uint32_t srcStrMax = ces->srcCharMax;
	uint32_t dstStrMax = ces->dstCharMax;
	if (ces->errOperation != 0) {
		_sceCesSetupMbcsToUcs2ErrorCallbacks(ces->errOperation, &localCallbacks,
						     &localSubCallbacks);
		callbacks = &localCallbacks;
		subCallbacks = &localSubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->MbcsToUcs2;
		subCallbacks = &ces->Callbacks->MbcsToUcs;
	}

	if (ucs2buf == NULL)
		ucs2max = 0;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t ucs2N;
		uint32_t mbcsC;
		int narrowed = 0;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			mbcsN = 0;
			mbcsC = 0;
			if (ucs2max != 0)
				*ucs2buf = CES_UCS_BOM;
			ucs2N = 1;
		} else {
			uint32_t ucs4;
			if (*mbcsAddr == 0)
				break;
			if (ctxUpdate || ucs2buf == NULL) {
				_sceCesIso2022ContextStoreWork(iso2022, &work);
				workSaved = 1;
			}
			ret = _sceCesIso2022ToUcs4(ces, mbcsAddr, mbcsMax, &mbcsN, &ucs4, ucs2buf,
						   ucs2max, sizeof(uint16_t), &ucs2N);
			mbcsC = ucs2N > 1 ? mbcsN : 1;
			if (ret == SCE_CES_OK && ucs2N <= 1) {
				if (ucs4 == 0)
					break;
				if (ucs2N != 0) {
					uint16_t ucs2;
					ret = sceCesUcs4ToUcs2(ucs4, &ucs2);
					narrowed = 1;
					if (ret == SCE_CES_OK && ucs2max != 0)
						*ucs2buf = ucs2;
				}
			}
		}

		int skipStore = 0;
		if (!narrowed && ret != SCE_CES_OK) {
			SceCesMbcsToUcs2ErrorCallback *callback = NULL;
			if (callbacks != NULL) {
				ucs2N = 0;
				if (ret == SCE_CES_ERROR_UNASSIGNED_CODE) {
					callback = callbacks->UnassignedCode;
					ces->State.callback = subCallbacks->UnassignedCode;
				} else if (ret == SCE_CES_ERROR_OUT_OF_CODE_RANGE) {
					callback = callbacks->OutOfCodeRange;
					ces->State.callback = subCallbacks->OutOfCodeRange;
				} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
					callback = callbacks->InvalidEncode;
					ces->State.callback = subCallbacks->InvalidEncode;
				}
			}

			if (callback != NULL) {
				ces->State.returnValue = ret;
				ces->State.codeLen = 0;
				ces->State.setCharCount = 0;
				ucs2N = 0;
				ret = callback(mbcsAddr, mbcsMax, &mbcsN, ucs2buf, ucs2max, &ucs2N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (mbcsN == 0 || (mbcsMax != 0 && mbcsN > mbcsMax)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
			} else if (ret == SCE_CES_ERROR_INVALID_DST_BUFFER ||
				   ret == SCE_CES_ERROR_DST_BUFFER_END) {
				ucs2max = 0;
				ctxUpdate = 0;
				dstOverLen += ucs2N;
				dstStrC += ucs2N;
				skipStore = 1;
			} else {
				break;
			}
		}

		if (!skipStore && ucs2N == 0) {
			if (dstOverLen == 0) {
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
		} else if (!skipStore) {
			if (ucs2N > ucs2max) {
				ucs2max = 0;
				ctxUpdate = 0;
				dstOverLen += ucs2N;
			} else {
				ucs2buf += ucs2N;
				ucs2max -= ucs2N;
				dstLen += ucs2N;
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
			dstStrC += ucs2N;
		}
		mbcsAddr += mbcsN;
		srcStrC += mbcsC;
		if (mbcsMax != 0) {
			if (mbcsMax <= mbcsN)
				break;
			mbcsMax -= mbcsN;
		}
	}

	CesStrReport *report = ces->strReport;
	if (report != NULL) {
		report->srcCodeSize = sizeof(uint8_t);
		report->dstCodeSize = sizeof(uint16_t);
		report->lastCodeLen = (uint8_t)mbcsN;
		report->lastCharCode = 0;
		report->returnValue = ret;
		report->strSrcLen = (uint32_t)(mbcsAddr - mbcsStr);
		report->strDstLen = dstLen + dstOverLen;
		report->strSrcCount = srcStrC;
		report->strDstCount = dstStrC;
		report->cnvSrcCount = srcCount;
		report->cnvDstCount = dstLen;
	}

	if (ucs2buf == NULL) {
		srcLen = (uint32_t)(mbcsAddr - mbcsStr);
		dstLen += dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
	}

	/* A BOM can exhaust the output before any source state was saved. */
	if (workSaved && (ret == SCE_CES_ERROR_SRC_BUFFER_END ||
			  (ucs2buf != NULL && dstOverLen != 0)))
		_sceCesIso2022ContextLoadWork(iso2022, &work);

	if (mbcsLen != NULL)
		*mbcsLen = srcLen;
	if (ucs2Len != NULL)
		*ucs2Len = dstLen;
	return ret;
}

int sceCesIso2022StrGetUcs2Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *ucs2Len)
{
	int ret;
	if (ces != NULL) {
		if (mbcsStr != NULL) {
			if (ucs2Len != NULL) {
				ret = cesIso2022StrToUcs2Array(ces, mbcsStr, mbcsMax, mbcsLen,
							      NULL, 0, ucs2Len);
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

int sceCesIso2022StrToUcs2Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint16_t *ucs2buf,
			      uint32_t ucs2max, uint32_t *ucs2Len)
{
	int ret;
	if (ces != NULL && mbcsStr != NULL) {
		uint32_t ucs2N;
		uint32_t bufMax = ucs2max == 0 ? 0 : ucs2max - 1;

		ret = cesIso2022StrToUcs2Array(ces, mbcsStr, mbcsMax, mbcsLen, ucs2buf, bufMax, &ucs2N);
		if (ucs2buf != NULL) {
			if (ucs2Len != NULL)
				*ucs2Len = ucs2N;
			if (ucs2max != 0)
				ucs2buf[ucs2N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		ret = ces == NULL ? SCE_CES_ERROR_INVALID_PARAMETER : SCE_CES_ERROR_INVALID_SRC_BUFFER;
		if (ucs2buf != NULL && ucs2max != 0)
			*ucs2buf = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint16_t), ret);
	}

	if (mbcsLen != NULL)
		*mbcsLen = 0;
	if (ucs2Len != NULL)
		*ucs2Len = 0;
	return ret;
}
