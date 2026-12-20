/*
 * libSceCes's MbcsStr_FromUcs.c (Sony's internal/usermode/src/ces/libces/src/MBCS/MbcsStr_FromUcs.c):
 * dispatch UCS -> MBCS encoding size and conversion.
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

typedef int SceCesUcsStrGetMbcsLenFunc(SceCesMbcsUcsContext *ctx, const void *ucsStr,
				       uint32_t ucsMax, uint32_t *ucsLen, uint32_t *mbcsLen);
typedef int SceCesUcsStrToMbcsStrFunc(SceCesMbcsUcsContext *ctx, const void *ucsStr,
				      uint32_t ucsMax, uint32_t *ucsLen, uint8_t *mbcsBuf,
				      uint32_t mbcsMax, uint32_t *mbcsLen);

static __attribute__((noinline)) int cesUcsToMbcsResetReport(CesStrContext *ctx, int ret,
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

static int sceCesUcsStrGetMbcsLen(SceCesMbcsUcsContext *ctx, int ucsEncode, const void *ucsStr,
				  uint32_t ucsMax, uint32_t *ucsLen, uint32_t *mbcsLen)
{
	if (ctx != NULL) {
		uint32_t endian;
		uint8_t detectBom = ctx->UcsSetting.detectBom;
		SceCesUcsStrGetMbcsLenFunc *getMbcsLen = NULL;
		int ucsCodeOctetShift = 0;

		__builtin_memcpy(&endian, &ctx->UcsSetting, sizeof(endian));
		switch (ucsEncode) {
		case CES_UTF8:
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUtf8StrGetMbcsLen;
			break;
		case CES_UTF16:
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUtf16StrGetMbcsLen;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16BE:
			ctx->UcsSetting.utf16 = CES_ENDIAN_BE;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUtf16StrGetMbcsLen;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16LE:
			ctx->UcsSetting.utf16 = CES_ENDIAN_LE;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUtf16StrGetMbcsLen;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF32:
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUtf32StrGetMbcsLen;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32BE:
			ctx->UcsSetting.utf32 = CES_ENDIAN_BE;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUtf32StrGetMbcsLen;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32LE:
			ctx->UcsSetting.utf32 = CES_ENDIAN_LE;
			ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUtf32StrGetMbcsLen;
			ucsCodeOctetShift = 2;
			break;
		case CES_UCS2:
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUcs2StrGetMbcsLen;
			ucsCodeOctetShift = 1;
			break;
		case CES_UCS4:
			getMbcsLen = (SceCesUcsStrGetMbcsLenFunc *)sceCesUcs4StrGetMbcsLen;
			ucsCodeOctetShift = 2;
			break;
		}
		if (getMbcsLen != NULL) {
			uint32_t maxUnits = ucsMax >> ucsCodeOctetShift;
			uint32_t consumed = 0;
			int ret;

			if (ucsMax != 0 && maxUnits == 0) {
				__builtin_memcpy(&ctx->UcsSetting, &endian, sizeof(endian));
				ctx->UcsSetting.detectBom = detectBom;
				ret = SCE_CES_ERROR_INVALID_SRC_BUFFER;
			} else {
				ret = getMbcsLen(ctx, ucsStr, maxUnits, &consumed, mbcsLen);
				if (ucsLen != NULL)
					*ucsLen = consumed << ucsCodeOctetShift;
				__builtin_memcpy(&ctx->UcsSetting, &endian, sizeof(endian));
				ctx->UcsSetting.detectBom = detectBom;
				return ret;
			}
			if (ucsLen != NULL)
				*ucsLen = 0;
			if (mbcsLen != NULL)
				*mbcsLen = 0;
			return cesUcsToMbcsResetReport((CesStrContext *)ctx, ret, ucsEncode);
		}
	}
	if (ucsLen != NULL)
		*ucsLen = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return cesUcsToMbcsResetReport((CesStrContext *)ctx, SCE_CES_ERROR_INVALID_PARAMETER,
				       ucsEncode);
}

int sceCesUcsStrGetMbcsEncodingSize(SceCesUcsContext *ctx, int ucsEncode, const void *ucsStr,
				    uint32_t ucsMax, uint32_t *ucsLen, uint32_t *mbcsSize)
{
	uint32_t len = 0;
	int ret = sceCesUcsStrGetMbcsLen((SceCesMbcsUcsContext *)ctx, ucsEncode, ucsStr, ucsMax,
					 ucsLen, &len);

	if (mbcsSize != NULL)
		*mbcsSize = len + 1;
	return ret;
}

int sceCesUcsStrToMbcsStr(SceCesUcsContext *ctx, int ucsEncode, const void *ucsStr,
			  uint32_t ucsMax, uint32_t *ucsLen, void *mbcsBuf,
			  uint32_t mbcsMax, uint32_t *mbcsLen)
{
	SceCesMbcsUcsContext *mbcs = (SceCesMbcsUcsContext *)ctx;

	if (mbcs != NULL) {
		uint32_t endian;
		uint8_t detectBom = mbcs->UcsSetting.detectBom;
		SceCesUcsStrToMbcsStrFunc *ucsToMbcs = NULL;
		int ucsCodeOctetShift = 0;

		__builtin_memcpy(&endian, &mbcs->UcsSetting, sizeof(endian));
		switch (ucsEncode) {
		case CES_UTF8:
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUtf8StrToMbcsStr;
			break;
		case CES_UTF16:
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUtf16StrToMbcsStr;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16BE:
			mbcs->UcsSetting.utf16 = CES_ENDIAN_BE;
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUtf16StrToMbcsStr;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF16LE:
			mbcs->UcsSetting.utf16 = CES_ENDIAN_LE;
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUtf16StrToMbcsStr;
			ucsCodeOctetShift = 1;
			break;
		case CES_UTF32:
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUtf32StrToMbcsStr;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32BE:
			mbcs->UcsSetting.utf32 = CES_ENDIAN_BE;
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUtf32StrToMbcsStr;
			ucsCodeOctetShift = 2;
			break;
		case CES_UTF32LE:
			mbcs->UcsSetting.utf32 = CES_ENDIAN_LE;
			mbcs->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUtf32StrToMbcsStr;
			ucsCodeOctetShift = 2;
			break;
		case CES_UCS2:
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUcs2StrToMbcsStr;
			ucsCodeOctetShift = 1;
			break;
		case CES_UCS4:
			ucsToMbcs = (SceCesUcsStrToMbcsStrFunc *)sceCesUcs4StrToMbcsStr;
			ucsCodeOctetShift = 2;
			break;
		}
		if (ucsToMbcs != NULL) {
			uint32_t maxUnits = ucsMax >> ucsCodeOctetShift;
			uint32_t consumed = 0;
			int ret;

			if (ucsMax != 0 && maxUnits == 0) {
				__builtin_memcpy(&mbcs->UcsSetting, &endian, sizeof(endian));
				mbcs->UcsSetting.detectBom = detectBom;
				ret = SCE_CES_ERROR_INVALID_SRC_BUFFER;
			} else {
				ret = ucsToMbcs(mbcs, ucsStr, maxUnits, &consumed,
						(uint8_t *)mbcsBuf, mbcsMax, mbcsLen);
				if (ucsLen != NULL)
					*ucsLen = consumed << ucsCodeOctetShift;
				__builtin_memcpy(&mbcs->UcsSetting, &endian, sizeof(endian));
				mbcs->UcsSetting.detectBom = detectBom;
				return ret;
			}
			if (ucsLen != NULL)
				*ucsLen = 0;
			if (mbcsLen != NULL)
				*mbcsLen = 0;
			return cesUcsToMbcsResetReport((CesStrContext *)ctx, ret, ucsEncode);
		}
	}
	if (ucsLen != NULL)
		*ucsLen = 0;
	if (mbcsLen != NULL)
		*mbcsLen = 0;
	return cesUcsToMbcsResetReport((CesStrContext *)ctx, SCE_CES_ERROR_INVALID_PARAMETER,
				       ucsEncode);
}
