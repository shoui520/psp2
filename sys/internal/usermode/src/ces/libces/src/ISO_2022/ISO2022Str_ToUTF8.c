#include <stddef.h>
#include <stdint.h>
#include "../MBCS/ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"
#include "ces_iso2022_profile.h"

#define CES_UCS_BOM 0xfeffU

extern void _sceCesSetupMbcsToUtf8ErrorCallbacks(uint32_t operation,
						 SceCesMbcsToUtf8ErrorCallbacks *callbacks,
						 SceCesMbcsToUcsErrorCallbacks *subCallbacks);

static int cesIso2022StrToUtf8Codes(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
				   uint32_t mbcsMax, uint32_t *mbcsLen, uint8_t *utf8buf,
				   uint32_t utf8max, uint32_t *utf8Len)
{
	SceCesIso2022Context *iso2022 = (SceCesIso2022Context *)ces->Reserve;
	const uint8_t *mbcsAddr = mbcsStr;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t dstLen = 0;
	uint32_t dstCount = 0;
	uint32_t dstOverLen = 0;
	uint32_t mbcsN = 0;
	int outputBom = ces->UcsSetting.outputBom;
	int ctxUpdate = 1;
	int workSaved = 0;
	int ret = SCE_CES_OK;
	SceCesIso2022Context0 work;
	const SceCesMbcsToUtf8ErrorCallbacks *callbacks = NULL;
	const SceCesMbcsToUcsErrorCallbacks *subCallbacks = NULL;
	SceCesMbcsToUtf8ErrorCallbacks localCallbacks;
	SceCesMbcsToUcsErrorCallbacks localSubCallbacks;

	if (ces->strContinue) {
		if (outputBom == SCE_CES_OUTPUT_TOP_SET || outputBom == SCE_CES_OUTPUT_TOP_CUT)
			outputBom = SCE_CES_OUTPUT_ENABLE;
	} else {
		const SceCesIso2022UcsProfile *prof = (const SceCesIso2022UcsProfile *)ces->Profile;
		const uint32_t *src = (const uint32_t *)prof->iso2022Profile;
		uint32_t *dst = (uint32_t *)iso2022;
		for (uint32_t words = sizeof(work) / sizeof(uint32_t); words != 0; --words)
			dst[words - 1] = src[words - 1];
	}

	ces->strContinue = ces->strFrame;
	ces->State.codeBuffer = NULL;
	uint32_t srcStrMax = ces->srcCharMax;
	uint32_t dstStrMax = ces->dstCharMax;
	if (ces->errOperation != 0) {
		_sceCesSetupMbcsToUtf8ErrorCallbacks(ces->errOperation, &localCallbacks,
						     &localSubCallbacks);
		callbacks = &localCallbacks;
		subCallbacks = &localSubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->MbcsToUtf8;
		subCallbacks = &ces->Callbacks->MbcsToUcs;
	}

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf8N;
		uint32_t utf8C;
		uint32_t mbcsC;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			mbcsN = 0;
			mbcsC = 0;
			utf8C = 1;
			ret = sceCesUcs4ToUtf8(CES_UCS_BOM, utf8buf, utf8max, &utf8N);
		} else {
			uint32_t ucs4;
			if (*mbcsAddr == 0)
				break;
			if (ctxUpdate || utf8buf == NULL) {
				_sceCesIso2022ContextStoreWork(iso2022, &work);
				workSaved = 1;
			}
			ret = _sceCesIso2022ToUcs4(ces, mbcsAddr, mbcsMax, &mbcsN, &ucs4, utf8buf,
						   utf8max, sizeof(uint8_t), &utf8C);
			mbcsC = utf8C > 1 ? mbcsN : 1;
			utf8N = utf8C;
			if (ret == SCE_CES_OK && utf8C <= 1) {
				if (ucs4 == 0)
					break;
				if (utf8C != 0)
					ret = sceCesUcs4ToUtf8(ucs4, utf8buf, utf8max, &utf8N);
			}
		}

		int skipStore = 0;
		if (ret != SCE_CES_OK) {
			SceCesMbcsToUtf8ErrorCallback *callback = NULL;
			if (callbacks != NULL) {
				if (ret == SCE_CES_ERROR_UNASSIGNED_CODE) {
					callback = callbacks->UnassignedCode;
					ces->State.callback = subCallbacks->UnassignedCode;
				} else if (ret == SCE_CES_ERROR_INVALID_ENCODE) {
					callback = callbacks->InvalidEncode;
					ces->State.callback = subCallbacks->InvalidEncode;
				}
			}

			if (callback != NULL) {
				ces->State.returnValue = ret;
				ces->State.codeLen = 0;
				ces->State.setCharCount = 0;
				utf8N = 0;
				ret = callback(mbcsAddr, mbcsMax, &mbcsN, utf8buf, utf8max, &utf8N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (mbcsN == 0 || (mbcsMax != 0 && mbcsN > mbcsMax)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
			} else if (ret == SCE_CES_ERROR_INVALID_DST_BUFFER ||
				   ret == SCE_CES_ERROR_DST_BUFFER_END) {
				utf8max = 0;
				ctxUpdate = 0;
				dstOverLen += utf8N;
				dstStrC += utf8C;
				skipStore = 1;
			} else {
				break;
			}
		}

		if (!skipStore && utf8N == 0) {
			if (dstOverLen == 0) {
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
		} else if (!skipStore) {
			if (utf8N > utf8max) {
				utf8max = 0;
				ctxUpdate = 0;
				dstOverLen += utf8N;
			} else {
				utf8buf += utf8N;
				utf8max -= utf8N;
				dstCount += utf8C;
				dstLen += utf8N;
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
			dstStrC += utf8C;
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
		report->dstCodeSize = sizeof(uint8_t);
		report->lastCodeLen = (uint8_t)mbcsN;
		report->lastCharCode = 0;
		report->returnValue = ret;
		report->strSrcLen = (uint32_t)(mbcsAddr - mbcsStr);
		report->strDstLen = dstLen + dstOverLen;
		report->strSrcCount = srcStrC;
		report->strDstCount = dstStrC;
		report->cnvSrcCount = srcCount;
		report->cnvDstCount = dstCount;
	}

	if (utf8buf == NULL) {
		srcLen = (uint32_t)(mbcsAddr - mbcsStr);
		dstLen += dstOverLen;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
	}

	/* A BOM can exhaust the output before any source state was saved. */
	if (workSaved && (ret == SCE_CES_ERROR_SRC_BUFFER_END ||
			  (utf8buf != NULL && dstOverLen != 0)))
		_sceCesIso2022ContextLoadWork(iso2022, &work);

	if (mbcsLen != NULL)
		*mbcsLen = srcLen;
	if (utf8Len != NULL)
		*utf8Len = dstLen;
	return ret;
}

int sceCesIso2022StrGetUtf8Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf8Len)
{
	int ret;
	if (ces != NULL) {
		if (mbcsStr != NULL) {
			if (utf8Len != NULL) {
				ret = cesIso2022StrToUtf8Codes(ces, mbcsStr, mbcsMax, mbcsLen,
							      NULL, 0, utf8Len);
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
	if (utf8Len != NULL)
		*utf8Len = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint8_t), ret);
}

int sceCesIso2022StrToUtf8Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint8_t *utf8buf,
			      uint32_t utf8max, uint32_t *utf8Len)
{
	int ret;
	if (ces != NULL && mbcsStr != NULL) {
		uint32_t utf8N;
		uint32_t bufMax = utf8max == 0 ? 0 : utf8max - 1;

		ret = cesIso2022StrToUtf8Codes(ces, mbcsStr, mbcsMax, mbcsLen, utf8buf, bufMax, &utf8N);
		if (utf8buf != NULL) {
			if (utf8Len != NULL)
				*utf8Len = utf8N;
			if (utf8max != 0)
				utf8buf[utf8N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		ret = ces == NULL ? SCE_CES_ERROR_INVALID_PARAMETER : SCE_CES_ERROR_INVALID_SRC_BUFFER;
		if (utf8buf != NULL && utf8max != 0)
			*utf8buf = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint8_t), ret);
	}

	if (mbcsLen != NULL)
		*mbcsLen = 0;
	if (utf8Len != NULL)
		*utf8Len = 0;
	return ret;
}
