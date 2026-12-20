/*
 * libSceCes's MbcsStr_ToUcs.c (Sony's internal/usermode/src/ces/libces/src/MBCS/MbcsStr_ToUcs.c):
 * dispatch MBCS -> UCS encoding size and conversion.
 */
#include <stddef.h>
#include <stdint.h>
#include <ces/error.h>
#include "ces_mbcs_context.h"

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

typedef int SceCesMbcsStrGetUcsLenFunc(SceCesMbcsUcsContext *ctx, const uint8_t *mbcsStr,
				       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *ucsLen);
typedef int SceCesMbcsStrToUcsStrFunc(SceCesMbcsUcsContext *ctx, const uint8_t *mbcsStr,
				      uint32_t mbcsMax, uint32_t *mbcsLen, void *ucsBuf,
				      uint32_t ucsMax, uint32_t *ucsLen);

static __attribute__((noinline)) int setupMbcsStrGetUcsLenFunc(SceCesMbcsUcsContext *ctx,
							       int ucsEncode,
							       SceCesMbcsStrGetUcsLenFunc **getUcsLen)
{
	switch (ucsEncode) {
	case CES_UTF8:
		*getUcsLen = sceCesMbcsStrGetUtf8Len;
		return 0;
	case CES_UTF16:
		*getUcsLen = sceCesMbcsStrGetUtf16Len;
		return 1;
	case CES_UTF16BE:
		ctx->UcsSetting.utf16 = CES_ENDIAN_BE;
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		*getUcsLen = sceCesMbcsStrGetUtf16Len;
		return 1;
	case CES_UTF16LE:
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		ctx->UcsSetting.utf16 = CES_ENDIAN_LE;
		*getUcsLen = sceCesMbcsStrGetUtf16Len;
		return 1;
	case CES_UTF32:
		*getUcsLen = sceCesMbcsStrGetUtf32Len;
		return 2;
	case CES_UTF32BE:
		ctx->UcsSetting.utf32 = CES_ENDIAN_BE;
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		*getUcsLen = sceCesMbcsStrGetUtf32Len;
		return 2;
	case CES_UTF32LE:
		ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
		ctx->UcsSetting.utf32 = CES_ENDIAN_LE;
		*getUcsLen = sceCesMbcsStrGetUtf32Len;
		return 2;
	case CES_UCS2:
		*getUcsLen = sceCesMbcsStrGetUcs2Len;
		return 1;
	case CES_UCS4:
		*getUcsLen = sceCesMbcsStrGetUcs4Len;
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

int sceCesMbcsStrGetUcsEncodingSize(SceCesUcsContext *ctx, const void *mbcsStr,
				    uint32_t mbcsMax, uint32_t *mbcsLen,
				    int ucsEncode, uint32_t *ucsSize)
{
	SceCesMbcsUcsContext *mbcs = (SceCesMbcsUcsContext *)ctx;

	if (mbcs != NULL) {
		uint32_t endian;
		uint8_t detectBom = mbcs->UcsSetting.detectBom;
		SceCesMbcsStrGetUcsLenFunc *getUcsLen;
		int ucsCodeOctetShift;

		__builtin_memcpy(&endian, &mbcs->UcsSetting, sizeof(endian));
		ucsCodeOctetShift = setupMbcsStrGetUcsLenFunc(mbcs, ucsEncode, &getUcsLen);
		if (getUcsLen != NULL) {
			int ret = getUcsLen(mbcs, mbcsStr, mbcsMax, mbcsLen, ucsSize);

			if (ucsSize != NULL)
				*ucsSize = (*ucsSize + 1) << ucsCodeOctetShift;
			__builtin_memcpy(&mbcs->UcsSetting, &endian, sizeof(endian));
			mbcs->UcsSetting.detectBom = detectBom;
			return ret;
		}
	}

	{
		uint32_t ucsOctet = getOctet(ucsEncode);

		if (mbcsLen != NULL)
			*mbcsLen = 0;
		if (ucsSize != NULL)
			*ucsSize = ucsOctet;
		return _sceCesStrResetReport((CesStrContext *)ctx, 1, ucsOctet,
					     SCE_CES_ERROR_INVALID_PARAMETER);
	}
}

int sceCesMbcsStrToUcsStr(SceCesUcsContext *ctx, const void *mbcsStr, uint32_t mbcsMax,
			  uint32_t *mbcsLen, int ucsEncode, void *ucsBuf,
			  uint32_t ucsMax, uint32_t *ucsLen)
{
	SceCesMbcsUcsContext *mbcs = (SceCesMbcsUcsContext *)ctx;

	if (mbcs != NULL) {
		uint32_t endian;
		uint8_t detectBom = mbcs->UcsSetting.detectBom;
		SceCesMbcsStrToUcsStrFunc *mbcsStrToUcsStr = NULL;
		int ucsCodeOctetShift = 0;

		__builtin_memcpy(&endian, &mbcs->UcsSetting, sizeof(endian));
		switch (ucsEncode) {
		case CES_UTF8:
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUtf8Str;
			break;
		case CES_UTF16:
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUtf16Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16BE:
			mbcs->UcsSetting.utf16 = CES_ENDIAN_BE;
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUtf16Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16LE:
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			mbcs->UcsSetting.utf16 = CES_ENDIAN_LE;
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUtf16Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF32:
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUtf32Str;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32BE:
			mbcs->UcsSetting.utf32 = CES_ENDIAN_BE;
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUtf32Str;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32LE:
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			mbcs->UcsSetting.utf32 = CES_ENDIAN_LE;
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUtf32Str;
			ucsCodeOctetShift = 2;
			break;
		case CES_UCS2:
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUcs2Str;
			ucsCodeOctetShift = 1;
			break;
		case CES_UCS4:
			mbcsStrToUcsStr = (SceCesMbcsStrToUcsStrFunc *)sceCesMbcsStrToUcs4Str;
			ucsCodeOctetShift = 2;
			break;
		}

		if (mbcsStrToUcsStr != NULL) {
			int ret = mbcsStrToUcsStr(mbcs, mbcsStr, mbcsMax, mbcsLen,
						  ucsBuf, ucsMax >> ucsCodeOctetShift, ucsLen);

			if (ucsLen != NULL)
				*ucsLen <<= ucsCodeOctetShift;
			__builtin_memcpy(&mbcs->UcsSetting, &endian, sizeof(endian));
			mbcs->UcsSetting.detectBom = detectBom;
			return ret;
		}
	}

	{
		uint32_t ucsOctet = getOctet(ucsEncode);

		if (mbcsLen != NULL)
			*mbcsLen = 0;
		if (ucsLen != NULL)
			*ucsLen = 0;
		int ret = _sceCesStrResetReport((CesStrContext *)ctx, 1, ucsOctet,
						SCE_CES_ERROR_INVALID_PARAMETER);
		if (ucsBuf != NULL) {
			uint32_t n = ucsMax < ucsOctet ? ucsMax : ucsOctet;
			uint8_t *buf = ucsBuf;

			while (n != 0)
				buf[--n] = 0;
		}
		return ret;
	}
}
