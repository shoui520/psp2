#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../MBCS/ces_mbcs_context.h"
#include "../ISO_2022/ces_iso2022.h"
#include "ces_jis_profile.h"

static const uint8_t cesIso2022LockShift[4] = { 0x0f, 0x0e, 0x6e, 0x6f };

int _sceCesJisToIso2022Jp(SceCesIso2022Context *isoCtx, uint32_t jisCode, uint8_t *dstBuf,
			  uint32_t dstMax, uint32_t *dstSize)
{
	const SceCesJisIso2022Profile *isoProf = isoCtx->profile;
	uint8_t men = (uint8_t)(jisCode >> 14);
	uint8_t ku = (uint8_t)((jisCode >> 7) & 0x7f);
	uint8_t ten = (uint8_t)(jisCode & 0x7f);
	const SceCesIso2022Designation *desig;
	uint32_t charBytes;
	int err = SCE_CES_OK;

	if (men == 0 && ku <= 1) {
		if (ku == 0) {
			if (ten == 0x0e || ten == 0x0f) {
				if (dstSize != NULL)
					*dstSize = 0;
				return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
			}
			desig = isoProf->jisRoman;
			if (desig == NULL)
				return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
			charBytes = desig->byteLen;
		} else if (ten > 0x1f) {
			desig = isoProf->jisKatakana;
			ku = 0;
			if (desig == NULL)
				return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
			charBytes = desig->byteLen;
		} else {
			if (isoProf->jisC1 == NULL) {
				if (dstSize != NULL)
					*dstSize = 0;
				return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
			}
			desig = isoProf->jisRoman;
			ten = (uint8_t)(ten + 0x40);
			ku = 0x1b;
			charBytes = 2;
		}
	} else {
		if (men == 1)
			desig = isoProf->jisPlane1;
		else if (men == 2)
			desig = isoProf->jisPlane2;
		else
			desig = isoProf->jisX0212;
		ku = (uint8_t)(ku + 0x20);
		ten = (uint8_t)(ten + 0x20);
		if (desig == NULL)
			return SCE_CES_ERROR_OUT_OF_CODE_RANGE;
		charBytes = desig->byteLen;
	}

	if (desig == NULL)
		return SCE_CES_ERROR_OUT_OF_CODE_RANGE;

	uint32_t reg = desig->gRegister;
	const SceCesIso2022Designation *roman = isoCtx->profile->jisRoman;
	uint32_t resetReserve = 0;
	if (reg != 0) {
		if (isoCtx->G[0] != roman)
			resetReserve = 3;
		if (isoCtx->gl != 0)
			++resetReserve;
	} else if (desig != roman) {
		resetReserve = (isoCtx->gl != 0) ? 4 : 3;
	}

	uint32_t shiftLen = 0;
	uint32_t escLen = desig->seqLen;
	if ((uint32_t)(uint8_t)isoCtx->gl != reg) {
		isoCtx->gl = (int8_t)reg;
		shiftLen = (reg >> 1) + 1;
	}

	uint32_t written = 0;
	uint32_t totalLen;
	uint8_t *out = dstBuf;
	if (isoCtx->G[reg] == desig && shiftLen == 0) {
		totalLen = charBytes + resetReserve;
	} else {
		totalLen = escLen + shiftLen + charBytes + resetReserve;
		if (out != NULL) {
			if (dstMax >= totalLen) {
				if (shiftLen != 0) {
					if (shiftLen > 1)
						*out++ = 0x1b;
					*out++ = cesIso2022LockShift[reg];
				}
				while (written < escLen) {
					out[written] = desig->escSeq[written];
					++written;
				}
			}
		} else {
			err = SCE_CES_ERROR_INVALID_DST_BUFFER;
		}
		isoCtx->G[reg] = desig;
	}

	if (totalLen != 0) {
		if (dstSize != NULL)
			*dstSize = totalLen - resetReserve;
		if (out == NULL)
			return SCE_CES_ERROR_INVALID_DST_BUFFER;
		if (dstMax < totalLen)
			return SCE_CES_ERROR_DST_BUFFER_END;
		if (ku != 0)
			out[written++] = ku;
		out[written] = ten;
		return SCE_CES_OK;
	}
	return err;
}

int sceCesUcs4ToIso2022Jp(uint32_t ucs4, SceCesMbcsUcsContext *context, uint8_t *dstBuf,
			  uint32_t dstMax, uint32_t *dstSize)
{
	uint32_t jisCode;
	int ret;

	ret = _sceCesUcs4ToJis(ucs4, (const SceCesJisUcsProfile *)context->Profile, &jisCode);
	if (ret != SCE_CES_OK) {
		if (dstSize != NULL)
			*dstSize = 0;
		return ret;
	}
	return _sceCesJisToIso2022Jp((SceCesIso2022Context *)context->Reserve,
				     jisCode, dstBuf, dstMax, dstSize);
}
