#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "../MBCS/ces_mbcs_context.h"
#include "ces_iso2022.h"

enum {
	CES_UTF8 = 8,
	CES_UTF16 = 16,
	CES_UTF16BE = 17,
	CES_UTF16LE = 18,
	CES_UCS2 = 19,
	CES_UTF32 = 32,
	CES_UTF32BE = 33,
	CES_UTF32LE = 34,
	CES_UCS4 = 35
};

typedef int SceCesIso2022StrGetUcsLenFunc(SceCesMbcsUcsContext *ctx, const uint8_t *iso2022Str,
					uint32_t iso2022Max, uint32_t *iso2022Len, uint32_t *ucsLen);

typedef int SceCesIso2022StrToUcsStrFunc(SceCesMbcsUcsContext *ctx, const uint8_t *iso2022Str,
				       uint32_t iso2022Max, uint32_t *iso2022Len, void *ucsBuf,
				       uint32_t ucsMax, uint32_t *ucsLen);

static __attribute__((noinline)) int setupIso2022StrGetUcsLenFunc(SceCesMbcsUcsContext *ctx,
							       int ucsEncode,
							       SceCesIso2022StrGetUcsLenFunc **getUcsLen)
{
	switch (ucsEncode) {
	case CES_UTF8:
		*getUcsLen = sceCesIso2022StrGetUtf8Len;
		return 0;
	case CES_UTF16:
		*getUcsLen = sceCesIso2022StrGetUtf16Len;
		return 1;
	case CES_UTF16BE:
		ctx->UcsSetting.utf16 = CES_ENDIAN_BE;
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		*getUcsLen = sceCesIso2022StrGetUtf16Len;
		return 1;
	case CES_UTF16LE:
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		ctx->UcsSetting.utf16 = CES_ENDIAN_LE;
		*getUcsLen = sceCesIso2022StrGetUtf16Len;
		return 1;
	case CES_UTF32:
		*getUcsLen = sceCesIso2022StrGetUtf32Len;
		return 2;
	case CES_UTF32BE:
		ctx->UcsSetting.utf32 = CES_ENDIAN_BE;
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		*getUcsLen = sceCesIso2022StrGetUtf32Len;
		return 2;
	case CES_UTF32LE:
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		ctx->UcsSetting.utf32 = CES_ENDIAN_LE;
		*getUcsLen = sceCesIso2022StrGetUtf32Len;
		return 2;
	case CES_UCS2:
		*getUcsLen = sceCesIso2022StrGetUcs2Len;
		return 1;
	case CES_UCS4:
		*getUcsLen = sceCesIso2022StrGetUcs4Len;
		return 2;
	default:
		*getUcsLen = NULL;
		return 0;
	}
}

static __attribute__((noinline)) uint32_t getOctet(int dstCesType)
{
	uint8_t n = 0;

	switch (dstCesType) {
	case CES_UTF32:
	case CES_UTF32BE:
	case CES_UTF32LE:
	case CES_UCS4:
		++n;
		/* fall through */
	case CES_UTF16:
	case CES_UTF16BE:
	case CES_UTF16LE:
	case CES_UCS2:
		++n;
		break;
	}
	return 1u << n;
}

int sceCesIso2022StrGetUcsEncodingSize(SceCesUcsContext *ctx, const void *iso2022Str,
				      uint32_t iso2022Max, uint32_t *iso2022Len,
				      int ucsEncode, uint32_t *ucsSize)
{
	SceCesMbcsUcsContext *iso2022 = (SceCesMbcsUcsContext *)ctx;

	if (iso2022 != NULL) {
		uint32_t endian;
		__builtin_memcpy(&endian, &iso2022->UcsSetting, sizeof(endian));
		uint8_t detectBom = iso2022->UcsSetting.detectBom;
		SceCesIso2022StrGetUcsLenFunc *getUcsLen;
		int ucsCodeOctetShift = setupIso2022StrGetUcsLenFunc(iso2022, ucsEncode, &getUcsLen);

		if (getUcsLen != NULL) {
			int ret = getUcsLen(iso2022, iso2022Str, iso2022Max, iso2022Len, ucsSize);
			if (ucsSize != NULL)
				*ucsSize = (*ucsSize + 1) << ucsCodeOctetShift;
			__builtin_memcpy(&iso2022->UcsSetting, &endian, sizeof(endian));
			iso2022->UcsSetting.detectBom = detectBom;
			return ret;
		}
	}

	uint32_t ucsOctet = getOctet(ucsEncode);
	if (iso2022Len != NULL)
		*iso2022Len = 0;
	if (ucsSize != NULL)
		*ucsSize = ucsOctet;
	return _sceCesStrResetReport((CesStrContext *)ctx, 1, ucsOctet, SCE_CES_ERROR_INVALID_PARAMETER);
}

int sceCesIso2022StrToUcsStr(SceCesUcsContext *ctx, const void *iso2022Str, uint32_t iso2022Max,
			    uint32_t *iso2022Len, int ucsEncode, void *ucsBuf,
			    uint32_t ucsMax, uint32_t *ucsLen)
{
	SceCesMbcsUcsContext *iso2022 = (SceCesMbcsUcsContext *)ctx;

	if (iso2022 != NULL) {
		uint32_t endian;
		uint8_t detectBom = iso2022->UcsSetting.detectBom;
		__builtin_memcpy(&endian, &iso2022->UcsSetting, sizeof(endian));
		SceCesIso2022StrToUcsStrFunc *iso2022StrToUcsStr = NULL;
		int ucsCodeOctetShift = 0;

		/* The SNC ARM calling convention passes each output pointer identically. */
		switch (ucsEncode) {
		case CES_UTF8:
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUtf8Str;
			break;
		case CES_UTF16:
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUtf16Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16BE:
			iso2022->UcsSetting.utf16 = CES_ENDIAN_BE;
			iso2022->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUtf16Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16LE:
			iso2022->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			iso2022->UcsSetting.utf16 = CES_ENDIAN_LE;
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUtf16Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF32:
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUtf32Str;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32BE:
			iso2022->UcsSetting.utf32 = CES_ENDIAN_BE;
			iso2022->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUtf32Str;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32LE:
			iso2022->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			iso2022->UcsSetting.utf32 = CES_ENDIAN_LE;
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUtf32Str;
			ucsCodeOctetShift = 2;
			break;
		case CES_UCS2:
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUcs2Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UCS4:
			iso2022StrToUcsStr = (SceCesIso2022StrToUcsStrFunc *)sceCesIso2022StrToUcs4Str;
			ucsCodeOctetShift = 2;
			break;
		}

		if (iso2022StrToUcsStr != NULL) {
			int ret = iso2022StrToUcsStr(iso2022, iso2022Str, iso2022Max, iso2022Len,
						    ucsBuf, ucsMax >> ucsCodeOctetShift, ucsLen);
			if (ucsLen != NULL)
				*ucsLen <<= ucsCodeOctetShift;
			__builtin_memcpy(&iso2022->UcsSetting, &endian, sizeof(endian));
			iso2022->UcsSetting.detectBom = detectBom;
			return ret;
		}
	}

	uint32_t ucsOctet = getOctet(ucsEncode);
	if (iso2022Len != NULL)
		*iso2022Len = 0;
	if (ucsLen != NULL)
		*ucsLen = 0;
	int ret = _sceCesStrResetReport((CesStrContext *)ctx, 1, ucsOctet, SCE_CES_ERROR_INVALID_PARAMETER);
	if (ucsBuf != NULL) {
		uint32_t n = ucsMax < ucsOctet ? ucsMax : ucsOctet;
		uint8_t *buf = ucsBuf;
		while (n != 0)
			buf[--n] = 0;
	}
	return ret;
}
