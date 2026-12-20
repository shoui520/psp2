/*
 * libSceCes's ISO2022Str_FromUcs.c (Sony's internal/usermode/src/ces/libces/src/ISO_2022/ISO2022Str_FromUcs.c):
 * dispatch UCS -> ISO-2022 encoding size and conversion.
 */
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

typedef int SceCesUcsStrGetIso2022LenFunc(SceCesMbcsUcsContext *ctx, const void *ucsStr,
					  uint32_t ucsMax, uint32_t *ucsLen, uint32_t *dstLen);
typedef int SceCesUcsStrToIso2022StrFunc(SceCesMbcsUcsContext *ctx, const void *ucsStr,
					 uint32_t ucsMax, uint32_t *ucsLen, uint8_t *dstBuf,
					 uint32_t dstMax, uint32_t *dstLen);

static __attribute__((noinline)) int cesUcsToIso2022ResetReport(CesStrContext *ctx, int ret,
								int ucsEncode)
{
	switch (ucsEncode) {
	case CES_UTF16:
	case CES_UTF16BE:
	case CES_UTF16LE:
	case CES_UCS2:
		return _sceCesStrResetReport(ctx, 2, 1, ret);
	case CES_UTF32:
	case CES_UTF32BE:
	case CES_UTF32LE:
	case CES_UCS4:
		return _sceCesStrResetReport(ctx, 4, 1, ret);
	default:
		return _sceCesStrResetReport(ctx, 1, 1, ret);
	}
}

static __attribute__((noinline)) int sceCesUcsStrGetIso2022Len(SceCesMbcsUcsContext *ctx,
							       int ucsEncode, const void *ucsStr,
							       uint32_t ucsMax, uint32_t *ucsLen,
							       uint32_t *dstLen)
{
	int err = SCE_CES_ERROR_INVALID_PARAMETER;

	if (ctx != NULL) {
		uint32_t endian;
		uint8_t detectBom = ctx->UcsSetting.detectBom;
		SceCesUcsStrGetIso2022LenFunc *getLen = NULL;
		int shift = 0;

		__builtin_memcpy(&endian, &ctx->UcsSetting, sizeof(endian));
		switch (ucsEncode) {
		case CES_UTF8:
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUtf8StrGetIso2022Len;
			break;
		case CES_UTF16:
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUtf16StrGetIso2022Len;
			shift = 1;
			break;
		case CES_UTF16BE:
			ctx->UcsSetting.utf16 = 0;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUtf16StrGetIso2022Len;
			shift = 1;
			break;
		case CES_UTF16LE:
			ctx->UcsSetting.utf16 = 0x10;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUtf16StrGetIso2022Len;
			shift = 1;
			break;
		case CES_UTF32:
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUtf32StrGetIso2022Len;
			shift = 2;
			break;
		case CES_UTF32BE:
			ctx->UcsSetting.utf32 = 0;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUtf32StrGetIso2022Len;
			shift = 2;
			break;
		case CES_UTF32LE:
			ctx->UcsSetting.utf32 = 0x10;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUtf32StrGetIso2022Len;
			shift = 2;
			break;
		case CES_UCS2:
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUcs2StrGetIso2022Len;
			shift = 1;
			break;
		case CES_UCS4:
			getLen = (SceCesUcsStrGetIso2022LenFunc *)sceCesUcs4StrGetIso2022Len;
			shift = 2;
			break;
		}
		if (getLen != NULL) {
			uint32_t maxUnits = ucsMax >> shift;
			uint32_t consumed = 0;

			if (ucsMax != 0 && maxUnits == 0) {
				__builtin_memcpy(&ctx->UcsSetting, &endian, sizeof(endian));
				ctx->UcsSetting.detectBom = detectBom;
				err = SCE_CES_ERROR_SRC_BUFFER_END;
			} else {
				int ret = getLen(ctx, ucsStr, maxUnits, &consumed, dstLen);

				if (ret == SCE_CES_OK && consumed == maxUnits &&
				    (consumed << shift) < ucsMax)
					ret = SCE_CES_ERROR_SRC_BUFFER_END;
				if (ucsLen != NULL)
					*ucsLen = consumed << shift;
				__builtin_memcpy(&ctx->UcsSetting, &endian, sizeof(endian));
				ctx->UcsSetting.detectBom = detectBom;
				return ret;
			}
		}
	}
	if (ucsLen != NULL)
		*ucsLen = 0;
	if (dstLen != NULL)
		*dstLen = 0;
	return cesUcsToIso2022ResetReport((CesStrContext *)ctx, err, ucsEncode);
}

int sceCesUcsStrGetIso2022EncodingSize(SceCesUcsContext *ctx, int ucsEncode, const void *ucsStr,
				       uint32_t ucsMax, uint32_t *ucsLen, uint32_t *dstSize)
{
	int ret = sceCesUcsStrGetIso2022Len((SceCesMbcsUcsContext *)ctx, ucsEncode, ucsStr, ucsMax,
					    ucsLen, dstSize);

	if (ret != SCE_CES_ERROR_INVALID_PARAMETER && dstSize != NULL)
		*dstSize += 1;
	return ret;
}

int sceCesUcsStrToIso2022Str(SceCesUcsContext *ctx, int ucsEncode, const void *ucsStr,
			     uint32_t ucsMax, uint32_t *ucsLen, void *dstBuf,
			     uint32_t dstMax, uint32_t *dstLen)
{
	SceCesMbcsUcsContext *iso = (SceCesMbcsUcsContext *)ctx;
	int err = SCE_CES_ERROR_INVALID_PARAMETER;

	if (iso != NULL) {
		uint32_t endian;
		uint8_t detectBom = iso->UcsSetting.detectBom;
		SceCesUcsStrToIso2022StrFunc *toStr = NULL;
		int shift = 0;

		__builtin_memcpy(&endian, &iso->UcsSetting, sizeof(endian));
		switch (ucsEncode) {
		case CES_UTF8:
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUtf8StrToIso2022Str;
			break;
		case CES_UTF16:
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUtf16StrToIso2022Str;
			shift = 1;
			break;
		case CES_UTF16BE:
			iso->UcsSetting.utf16 = 0;
			iso->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUtf16StrToIso2022Str;
			shift = 1;
			break;
		case CES_UTF16LE:
			iso->UcsSetting.utf16 = 0x10;
			iso->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUtf16StrToIso2022Str;
			shift = 1;
			break;
		case CES_UTF32:
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUtf32StrToIso2022Str;
			shift = 2;
			break;
		case CES_UTF32BE:
			iso->UcsSetting.utf32 = 0;
			iso->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUtf32StrToIso2022Str;
			shift = 2;
			break;
		case CES_UTF32LE:
			iso->UcsSetting.utf32 = 0x10;
			iso->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUtf32StrToIso2022Str;
			shift = 2;
			break;
		case CES_UCS2:
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUcs2StrToIso2022Str;
			shift = 1;
			break;
		case CES_UCS4:
			toStr = (SceCesUcsStrToIso2022StrFunc *)sceCesUcs4StrToIso2022Str;
			shift = 2;
			break;
		}
		if (toStr != NULL) {
			uint32_t maxUnits = ucsMax >> shift;
			uint32_t consumed = 0;

			if (ucsMax != 0 && maxUnits == 0) {
				__builtin_memcpy(&iso->UcsSetting, &endian, sizeof(endian));
				iso->UcsSetting.detectBom = detectBom;
				err = SCE_CES_ERROR_SRC_BUFFER_END;
			} else {
				int ret = toStr(iso, ucsStr, maxUnits, &consumed,
						(uint8_t *)dstBuf, dstMax, dstLen);

				if (ret == SCE_CES_OK && consumed == maxUnits &&
				    (consumed << shift) < ucsMax)
					ret = SCE_CES_ERROR_SRC_BUFFER_END;
				if (ucsLen != NULL)
					*ucsLen = consumed << shift;
				__builtin_memcpy(&iso->UcsSetting, &endian, sizeof(endian));
				iso->UcsSetting.detectBom = detectBom;
				return ret;
			}
		}
	}
	if (ucsLen != NULL)
		*ucsLen = 0;
	if (dstLen != NULL)
		*dstLen = 0;
	return cesUcsToIso2022ResetReport((CesStrContext *)ctx, err, ucsEncode);
}
