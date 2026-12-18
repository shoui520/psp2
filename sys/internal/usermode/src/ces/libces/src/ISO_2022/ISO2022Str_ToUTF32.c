#include <stddef.h>
#include <stdint.h>
#include "../MBCS/ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"
#include "ces_iso2022_profile.h"

#define CES_UCS_BOM 0xfeffU

static int cesIso2022StrToUtf32Codes(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
				   uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf32buf,
				   uint32_t utf32max, uint32_t *utf32Len)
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
	const SceCesMbcsToUtf32ErrorCallbacks *callbacks = NULL;
	const SceCesMbcsToUcsErrorCallbacks *subCallbacks = NULL;
	SceCesMbcsToUtf32ErrorCallbacks localCallbacks;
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
		_sceCesSetupMbcsToUtf32ErrorCallbacks(ces->errOperation, &localCallbacks,
						     &localSubCallbacks);
		callbacks = &localCallbacks;
		subCallbacks = &localSubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->MbcsToUtf32;
		subCallbacks = &ces->Callbacks->MbcsToUcs;
	}

	if (utf32buf == NULL)
		utf32max = 0;

	int dstEndianSwap = (ces->UcsSetting.utf32 & 0xf) != CES_ENDIAN_LE;
	uint32_t escOctet = dstEndianSwap ? 5 : 4;

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t utf32N;
		uint32_t mbcsC;

		if (dstStrC == 0 && outputBom == SCE_CES_OUTPUT_TOP_SET) {
			mbcsN = 0;
			mbcsC = 0;
			if (utf32max != 0)
				*utf32buf = dstEndianSwap ? 0xfffe0000U : CES_UCS_BOM;
			utf32N = 1;
		} else {
			uint32_t utf32;
			if (*mbcsAddr == 0)
				break;
			if (ctxUpdate || utf32buf == NULL) {
				_sceCesIso2022ContextStoreWork(iso2022, &work);
				workSaved = 1;
			}
			ret = _sceCesIso2022ToUcs4(ces, mbcsAddr, mbcsMax, &mbcsN, &utf32, utf32buf,
						   utf32max, escOctet, &utf32N);
			mbcsC = utf32N > 1 ? mbcsN : 1;
			if (ret == SCE_CES_OK && utf32N <= 1) {
				if (utf32 == 0)
					break;
				if (utf32N != 0 && utf32max != 0)
					*utf32buf = dstEndianSwap ?
						((utf32 & 0xff) << 24) | ((utf32 & 0xff00) << 8) |
						((utf32 >> 8) & 0xff00) | (utf32 >> 24) : utf32;
			}
		}

		int skipStore = 0;
		if (ret != SCE_CES_OK) {
			SceCesMbcsToUtf32ErrorCallback *callback = NULL;
			if (callbacks != NULL) {
				utf32N = 0;
				if (ret == SCE_CES_ERROR_UNASSIGNED_CODE) {
					utf32N = 1;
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
				utf32N = 0;
				ret = callback(mbcsAddr, mbcsMax, &mbcsN, utf32buf, utf32max, &utf32N,
					       &ces->State);
				if (ret != SCE_CES_OK)
					break;
				if (mbcsN == 0 || (mbcsMax != 0 && mbcsN > mbcsMax)) {
					ret = CES_ERROR_CALLBACK_SRC_LEN;
					break;
				}
				if (dstEndianSwap) {
					for (uint32_t n = 0; n < utf32N; ++n) {
						uint32_t code = utf32buf[n];
						utf32buf[n] = ((code & 0xff) << 24) | ((code & 0xff00) << 8) |
							      ((code >> 8) & 0xff00) | (code >> 24);
					}
				}
			} else if (ret == SCE_CES_ERROR_INVALID_DST_BUFFER ||
				   ret == SCE_CES_ERROR_DST_BUFFER_END) {
				utf32max = 0;
				ctxUpdate = 0;
				dstOverLen += utf32N;
				dstStrC += utf32N;
				skipStore = 1;
			} else {
				break;
			}
		}

		if (!skipStore && utf32N == 0) {
			if (dstOverLen == 0) {
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
		} else if (!skipStore) {
			if (utf32N > utf32max) {
				utf32max = 0;
				ctxUpdate = 0;
				dstOverLen += utf32N;
			} else {
				utf32buf += utf32N;
				utf32max -= utf32N;
				dstLen += utf32N;
				srcLen += mbcsN;
				srcCount += mbcsC;
			}
			dstStrC += utf32N;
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

	if (utf32buf == NULL) {
		srcLen = (uint32_t)(mbcsAddr - mbcsStr);
		dstLen += dstOverLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else if (dstOverLen != 0) {
		ret = SCE_CES_ERROR_DST_BUFFER_END;
	}

	/* A BOM can exhaust the output before any source state was saved. */
	if (workSaved && (ret == SCE_CES_ERROR_SRC_BUFFER_END ||
			  (utf32buf != NULL && dstOverLen != 0)))
		_sceCesIso2022ContextLoadWork(iso2022, &work);

	if (mbcsLen != NULL)
		*mbcsLen = srcLen;
	if (utf32Len != NULL)
		*utf32Len = dstLen;
	return ret;
}

int sceCesIso2022StrGetUtf32Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf32Len)
{
	int ret;
	if (ces != NULL) {
		if (mbcsStr != NULL) {
			if (utf32Len != NULL) {
				ret = cesIso2022StrToUtf32Codes(ces, mbcsStr, mbcsMax, mbcsLen,
							      NULL, 0, utf32Len);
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

int sceCesIso2022StrToUtf32Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf32buf,
			      uint32_t utf32max, uint32_t *utf32Len)
{
	int ret;
	if (ces != NULL && mbcsStr != NULL) {
		uint32_t utf32N;
		uint32_t bufMax = utf32max == 0 ? 0 : utf32max - 1;

		ret = cesIso2022StrToUtf32Codes(ces, mbcsStr, mbcsMax, mbcsLen, utf32buf, bufMax, &utf32N);
		if (utf32buf != NULL) {
			if (utf32Len != NULL)
				*utf32Len = utf32N;
			if (utf32max != 0)
				utf32buf[utf32N] = 0;
			return ret;
		}
		ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	} else {
		ret = ces == NULL ? SCE_CES_ERROR_INVALID_PARAMETER : SCE_CES_ERROR_INVALID_SRC_BUFFER;
		if (utf32buf != NULL && utf32max != 0)
			*utf32buf = 0;
		ret = _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint8_t), sizeof(uint32_t), ret);
	}

	if (mbcsLen != NULL)
		*mbcsLen = 0;
	if (utf32Len != NULL)
		*utf32Len = 0;
	return ret;
}
