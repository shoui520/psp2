#include <stddef.h>
#include <stdint.h>
#include "../MBCS/ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"
#include "ces_iso2022_profile.h"

#define CES_UCS_BOM 0xfeffU

extern void _sceCesSetupMbcsToUtf16ErrorCallbacks(uint32_t operation,
						 SceCesMbcsToUtf16ErrorCallbacks *callbacks,
						 SceCesMbcsToUcsErrorCallbacks *subCallbacks);

static int cesIso2022StrToUtf16Codes(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
				   uint32_t mbcsMax, uint32_t *mbcsLen, uint16_t *utf16buf,
				   uint32_t utf16max, uint32_t *utf16Len)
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
	const SceCesMbcsToUtf16ErrorCallbacks *callbacks = NULL;
	const SceCesMbcsToUcsErrorCallbacks *subCallbacks = NULL;
	SceCesMbcsToUtf16ErrorCallbacks localCallbacks;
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
		_sceCesSetupMbcsToUtf16ErrorCallbacks(ces->errOperation, &localCallbacks,
						     &localSubCallbacks);
		callbacks = &localCallbacks;
		subCallbacks = &localSubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->MbcsToUtf16;
		subCallbacks = &ces->Callbacks->MbcsToUcs;
	}

	int dstEndianSwap = (ces->UcsSetting.utf16 & 0xf) != CES_ENDIAN_LE;
	uint32_t escOctet = dstEndianSwap ? 3 : 2;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint16_t utf16[2];
		uint16_t *utf16addr = utf16max == 0 ? utf16 : utf16buf;
		uint32_t utf16size = utf16max == 0 ? 2 : utf16max;
		int escapeWritten = 0;
		uint32_t utf16N;
		uint32_t utf16C;
		uint32_t mbcsC;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			mbcsN = 0;
			mbcsC = 0;
			utf16C = 1;
			utf16addr[0] = CES_UCS_BOM;
			utf16N = 1;
		} else {
			uint32_t ucs4;
			if (*mbcsAddr == 0)
				break;
			if (ctxUpdate || utf16buf == NULL) {
				_sceCesIso2022ContextStoreWork(iso2022, &work);
				workSaved = 1;
			}
			ret = _sceCesIso2022ToUcs4(ces, mbcsAddr, mbcsMax, &mbcsN, &ucs4, utf16buf,
						   utf16max, escOctet, &utf16C);
			mbcsC = utf16C > 1 ? mbcsN : 1;
			utf16N = utf16C;
			escapeWritten = utf16C > 1;
			if (ret == SCE_CES_OK && !escapeWritten) {
				if (ucs4 == 0)
					break;
				if (utf16C != 0)
					ret = sceCesUcs4ToUtf16(ucs4, utf16addr, utf16size, &utf16N);
			}
		}

		int skipStore = 0;
		if (ret != SCE_CES_OK) {
			SceCesMbcsToUtf16ErrorCallback *callback = NULL;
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
				utf16N = 0;
				ret = callback(mbcsAddr, mbcsMax, &mbcsN, utf16buf, utf16max, &utf16N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				utf16C = ces->State.setCharCount;
				escapeWritten = 0;
				if (mbcsN == 0 || (mbcsMax != 0 && mbcsN > mbcsMax)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
			} else if (ret == SCE_CES_ERROR_INVALID_DST_BUFFER ||
				   ret == SCE_CES_ERROR_DST_BUFFER_END) {
				utf16max = 0;
				ctxUpdate = 0;
				dstOverLen += utf16N;
				dstStrC += utf16C;
				skipStore = 1;
			} else {
				break;
			}
		}

		if (!skipStore && utf16N == 0) {
			if (dstOverLen == 0) {
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
		} else if (!skipStore) {
			if (utf16N > utf16max) {
				utf16max = 0;
				ctxUpdate = 0;
				dstOverLen += utf16N;
			} else {
				if (dstEndianSwap && !escapeWritten) {
					for (uint32_t n = 0; n < utf16N; ++n) {
						uint16_t code = utf16addr[n];
						utf16addr[n] = (uint16_t)(code << 8 | code >> 8);
					}
				}
				utf16buf += utf16N;
				utf16max -= utf16N;
				dstCount += utf16C;
				dstLen += utf16N;
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
			dstStrC += utf16C;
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
		report->cnvDstCount = dstCount;
	}

	if (utf16buf == NULL) {
		srcLen = (uint32_t)(mbcsAddr - mbcsStr);
		dstLen += dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
	}

	/* A BOM can exhaust the output before any source state was saved. */
	if (workSaved && (ret == SCE_CES_ERROR_SRC_BUFFER_END ||
			  (utf16buf != NULL && dstOverLen != 0)))
		_sceCesIso2022ContextLoadWork(iso2022, &work);

	if (mbcsLen != NULL)
		*mbcsLen = srcLen;
	if (utf16Len != NULL)
		*utf16Len = dstLen;
	return ret;
}

int sceCesIso2022StrGetUtf16Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf16Len)
{
	int ret;
	if (ces != NULL) {
		if (mbcsStr != NULL) {
			if (utf16Len != NULL) {
				ret = cesIso2022StrToUtf16Codes(ces, mbcsStr, mbcsMax, mbcsLen,
							      NULL, 0, utf16Len);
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
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint16_t), ret);
}

int sceCesIso2022StrToUtf16Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint16_t *utf16buf,
			      uint32_t utf16max, uint32_t *utf16Len)
{
	int ret;
	if (ces != NULL && mbcsStr != NULL) {
		uint32_t utf16N;
		uint32_t bufMax = utf16max == 0 ? 0 : utf16max - 1;

		ret = cesIso2022StrToUtf16Codes(ces, mbcsStr, mbcsMax, mbcsLen, utf16buf, bufMax, &utf16N);
		if (utf16buf != NULL) {
			if (utf16Len != NULL)
				*utf16Len = utf16N;
			if (utf16max != 0)
				utf16buf[utf16N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		ret = ces == NULL ? SCE_CES_ERROR_INVALID_PARAMETER : SCE_CES_ERROR_INVALID_SRC_BUFFER;
		if (utf16buf != NULL && utf16max != 0)
			*utf16buf = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint16_t), ret);
	}

	if (mbcsLen != NULL)
		*mbcsLen = 0;
	if (utf16Len != NULL)
		*utf16Len = 0;
	return ret;
}
