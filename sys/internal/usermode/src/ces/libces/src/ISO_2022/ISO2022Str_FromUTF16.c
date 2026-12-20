/*
 * libSceCes's ISO2022Str_FromUTF16.c
 */
#include <stdint.h>
#include <stddef.h>
#include "../MBCS/ces_mbcs_context.h"
#include "../UCS/ces_ucs.h"
#include "ces_iso2022.h"

#define CES_UCS_BOM		0xfeff
#define CES_UCS_BOM_SWAPPED	0xfffe

static int cesUtf16StrToIso2022Codes(SceCesMbcsUcsContext *ces, const uint16_t *utf16str,
				     uint32_t utf16max, uint32_t *utf16Len, uint8_t *dstBuf,
				     uint32_t dstMax, uint32_t *dstLen)
{
	const SceCesMbcsUcsProfile *prof = ces->Profile;
	SceCesIso2022Context *iso = (SceCesIso2022Context *)ces->Reserve;
	const uint16_t *src = utf16str;
	uint32_t srcSize = utf16max ? utf16max : 2;
	uint32_t srcLen = 0;
	uint32_t srcCount = 0;
	uint32_t outLen = 0;
	uint32_t outCount = 0;
	uint32_t overLen = 0;
	uint32_t srcStrC = 0;
	uint32_t dstStrC = 0;
	uint32_t srcStrMax = ces->srcCharMax;
	uint32_t dstStrMax = ces->dstCharMax;
	int ret = SCE_CES_OK;
	uint32_t utf16N = 0;
	uint32_t ucs4 = 0;
	const SceCesUtf16ToMbcsErrorCallbacks *callbacks = NULL;
	const SceCesUcsToMbcsErrorCallbacks *subCallbacks = NULL;
	SceCesUtf16ToMbcsErrorCallbacks Callbacks;
	SceCesUcsToMbcsErrorCallbacks SubCallbacks;
	CesUtf16ToUcs4Func *func[2];
	int srcEndianSwap;
	CesUtf16ToUcs4Func *funcToUcs4;
	SceCesIso2022Context0 work;

	if (ces->strContinue == 0)
		ces->State.ctx.src.endian = ces->UcsSetting.utf16 >> 4;
	ces->strContinue = ces->strFrame;
	func[0] = sceCesUtf16ToUcs4;
	func[1] = sceCesUtf16beToUcs4;
	srcEndianSwap = (ces->State.ctx.src.endian == CES_ENDIAN_BE);
	funcToUcs4 = func[srcEndianSwap];
	ces->State.codeBuffer = NULL;
	if (ces->errOperation != 0) {
		_sceCesSetupUtf16ToMbcsErrorCallbacks(ces->errOperation, &Callbacks, &SubCallbacks);
		callbacks = &Callbacks;
		subCallbacks = &SubCallbacks;
	} else if (ces->Callbacks != NULL) {
		callbacks = &ces->Callbacks->Utf16ToMbcs;
		subCallbacks = &ces->Callbacks->UcsToMbcs;
	}

	while (srcStrC < srcStrMax && dstStrC < dstStrMax) {
		uint32_t mbcsN = 0;

		ret = funcToUcs4(src, srcSize, &utf16N, &ucs4);
		if (ret == SCE_CES_OK) {
			if (ucs4 == 0)
				break;
			if (ucs4 == CES_UCS_BOM_SWAPPED &&
			    ces->UcsSetting.detectBom != SCE_CES_DETECT_DISABLE) {
				srcEndianSwap ^= 1;
				ces->State.ctx.src.endian = !ces->State.ctx.src.endian;
				funcToUcs4 = func[srcEndianSwap];
				goto skip;
			}
			if (ucs4 == CES_UCS_BOM)
				goto skip;
			_sceCesIso2022ContextStoreWork(iso, &work);
			if (ucs4 == 0x1b) {
				ret = _sceCesIso2022GetEnableEscapeCodes(ces, src, srcSize,
									 sizeof(uint16_t), &utf16N,
									 dstBuf, dstMax, &mbcsN);
			} else {
				ret = prof->ucs4_to_mbcs(ucs4, (const SceCesMbcsUcsProfile *)ces,
							 dstBuf, dstMax, &mbcsN);
			}
		}
		if (ret == SCE_CES_OK) {
			dstMax -= mbcsN;
			if (dstBuf != NULL)
				dstBuf += mbcsN;
			srcCount++;
			outLen += mbcsN;
			outCount += mbcsN;
			dstStrC++;
			srcLen += utf16N;
		} else {
			SceCesUtf16ToMbcsErrorCallback *callback = NULL;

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
			ret = callback(src, utf16max, &utf16N, dstBuf, dstMax, &mbcsN, &ces->State);
			if (ret != SCE_CES_OK) {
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
			srcLen += utf16N;
		}
		src += utf16N;
		srcStrC++;
		if (utf16max != 0) {
			if (utf16N >= utf16max)
				break;
			utf16max -= utf16N;
			srcSize = utf16max;
		}
		continue;
skip:
		src += utf16N;
		srcLen += utf16N;
		srcCount++;
		srcStrC++;
		if (utf16max != 0) {
			if (utf16N >= utf16max)
				break;
			utf16max -= utf16N;
			srcSize = utf16max;
		}
	}

	{
		CesStrReport *report = ces->strReport;

		if (report != NULL) {
			report->srcCodeSize = sizeof(uint16_t);
			report->dstCodeSize = sizeof(uint8_t);
			report->lastCodeLen = utf16N;
			report->lastCharCode = ucs4;
			report->returnValue = ret;
			report->strSrcLen = (uint32_t)(src - utf16str);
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
		srcLen = (uint32_t)(src - utf16str);
		outLen = outLen + overLen;
		if (ret == SCE_CES_OK)
			ret = SCE_CES_ERROR_INVALID_DST_BUFFER;
	}
	if (utf16Len != NULL)
		*utf16Len = srcLen;
	if (dstLen != NULL)
		*dstLen = outLen;
	return ret;
}

int sceCesUtf16StrGetIso2022Len(SceCesMbcsUcsContext *ces, const uint16_t *utf16str,
				uint32_t utf16max, uint32_t *utf16Len, uint32_t *dstLen)
{
	uint32_t srcN;
	int ret;

	if (ces != NULL) {
		if (utf16str != NULL) {
			if (dstLen != NULL) {
				if (utf16Len == NULL)
					utf16Len = &srcN;
				ret = cesUtf16StrToIso2022Codes(ces, utf16str, utf16max, utf16Len,
								NULL, 0, dstLen);
				if (ret == SCE_CES_ERROR_INVALID_DST_BUFFER) {
					if (utf16max == 0 || utf16max != *utf16Len ||
					    !ces->strFrame) {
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
	if (utf16Len != NULL)
		*utf16Len = 0;
	if (dstLen != NULL)
		*dstLen = 0;
	return _sceCesStrResetReport((CesStrContext *)ces, sizeof(uint16_t), sizeof(uint8_t), ret);
}

int sceCesUtf16StrToIso2022Str(SceCesMbcsUcsContext *ces, const uint16_t *utf16str,
			       uint32_t utf16max, uint32_t *utf16Len, uint8_t *dstBuf,
			       uint32_t dstMax, uint32_t *dstLen)
{
	int ret;

	if (ces != NULL) {
		if (utf16str != NULL) {
			uint32_t bufMax = 0;
			uint32_t srcN;
			uint32_t outN;

			if (dstMax != 0)
				bufMax = dstMax - 1;
			if (utf16Len == NULL)
				utf16Len = &srcN;
			ret = cesUtf16StrToIso2022Codes(ces, utf16str, utf16max, utf16Len,
							dstBuf, bufMax, &outN);
			if ((ret == SCE_CES_OK || ret == SCE_CES_ERROR_INVALID_DST_BUFFER) &&
			    (utf16max == 0 || utf16max != *utf16Len || !ces->strFrame)) {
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
	if (utf16Len != NULL)
		*utf16Len = 0;
	if (dstLen != NULL)
		*dstLen = 0;
	return ret;
}
