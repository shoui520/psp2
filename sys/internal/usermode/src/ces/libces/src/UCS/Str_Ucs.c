/*
 * libSceCes's Str_Ucs.c (Sony's internal/usermode/src/ces/libces/src/UCS/Str_Ucs.c, the SDK's
 * static library, built with SNC): a string from any UCS form to any other, the string
 * conversion picked by the two forms, and the forms of another character set reached through
 * the conversions it adds. Names of the routines, their parameters and locals are Sony's (the
 * library's DWARF).
 */
#include <stdint.h>
#include <stddef.h>
#include "../ces_context.h"
#include "ces_ucs.h"
#include "ces_ucs_context.h"

/* the forms the SDK's libces_ucs.h names */
#define SCE_CES_UTF8		(0x0008)
#define SCE_CES_UTF16		(0x0010)
#define SCE_CES_UTF16BE		(0x0011)
#define SCE_CES_UTF16LE		(0x0012)
#define SCE_CES_UCS2		(0x0013)
#define SCE_CES_UTF32		(0x0020)
#define SCE_CES_UTF32BE		(0x0021)
#define SCE_CES_UTF32LE		(0x0022)

/* the forms no SDK header names: UCS-4, UTF-7 and UTF-7's other encoding form */
#define CES_UCS_UCS4		(0x0023)
#define CES_UCS_UTF7		(0x0007)
#define CES_UCS_UTF7_FORM1	(0x0047)

/* the types from here on are another character set's, which converts itself */
#define CES_UCS_OTHER_TYPE	(0x0070)

/* the conversions of the strings another character set adds */
#define CES_UCS_EXTRA_STR	1

static __attribute__((noinline)) uint32_t getOctet(int dstCesType)
{
	uint32_t n = 0;

	switch (dstCesType) {
	case SCE_CES_UTF32:
	case SCE_CES_UTF32BE:
	case SCE_CES_UTF32LE:
	case CES_UCS_UCS4:
		n = 1;
		/* fall through */
	case SCE_CES_UTF16:
	case SCE_CES_UTF16BE:
	case SCE_CES_UTF16LE:
	case SCE_CES_UCS2:
		n++;
		break;
	}
	return 1 << n;
}

int sceCesUcsStrConvertEncoding(SceCesUcsContext *ctx, int srcCesType, const void *srcStr,
				uint32_t srcMax, uint32_t *srcLenSize, int dstCesType, void *dstBuf,
				uint32_t dstMax, uint32_t *dstLenSize)
{
	int ret = SCE_CES_ERROR_INVALID_PARAMETER;
	SceCesUcsStrConvertEncodingFunc *cnvEncodeFunc = NULL;
	uint32_t srcByte;
	uint32_t dstLen;

	if (ctx != NULL) {
		if (srcCesType >= CES_UCS_OTHER_TYPE) {
			if (ctx->OtherCesFuncs != NULL &&
			    ctx->OtherCesFuncs->cesType >= CES_UCS_OTHER_TYPE &&
			    ctx->OtherCesFuncs->OtherStrToUcsStr != NULL)
				return ctx->OtherCesFuncs->OtherStrToUcsStr(ctx, srcStr, srcMax,
									    srcLenSize, dstCesType,
									    dstBuf, dstMax, dstLenSize);
		} else if (dstCesType >= CES_UCS_OTHER_TYPE) {
			if (ctx->OtherCesFuncs != NULL &&
			    ctx->OtherCesFuncs->cesType >= CES_UCS_OTHER_TYPE &&
			    ctx->OtherCesFuncs->UcsStrToOtherStr != NULL)
				return ctx->OtherCesFuncs->UcsStrToOtherStr(ctx, srcCesType, srcStr,
									    srcMax, srcLenSize, dstBuf,
									    dstMax, dstLenSize);
		} else {
			uint32_t endian = *(const uint32_t *)&ctx->UcsSetting;
			uint8_t detectBom = ctx->UcsSetting.detectBom;
			SceCesEndianParam src16Endian = CES_ENDIAN_SYS;
			SceCesEndianParam dst16Endian = CES_ENDIAN_SYS;
			SceCesEndianParam src32Endian = CES_ENDIAN_SYS;
			SceCesEndianParam dst32Endian = CES_ENDIAN_SYS;
			uint32_t srcCodeOctetShift = 0;
			uint32_t dstCodeOctetShift = 0;

			switch (dstCesType) {
			case SCE_CES_UTF16BE:
				dst16Endian = CES_ENDIAN_BE;
				break;
			case SCE_CES_UTF16LE:
				dst16Endian = CES_ENDIAN_LE;
				break;
			case SCE_CES_UTF32BE:
				dst32Endian = CES_ENDIAN_BE;
				break;
			case SCE_CES_UTF32LE:
				dst32Endian = CES_ENDIAN_LE;
				break;
			}

			switch (srcCesType) {
			case SCE_CES_UTF8:
				srcCodeOctetShift = 0;
				switch (dstCesType) {
				case SCE_CES_UTF8:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf8StrToCopyStr;
					dstCodeOctetShift = 0;
					break;
				case SCE_CES_UTF16BE:
				case SCE_CES_UTF16LE:
					sceCesUcsSetUtf16StrEndian(ctx, src16Endian, dst16Endian);
					/* fall through */
				case SCE_CES_UTF16:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf8StrToUtf16Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UCS2:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf8StrToUcs2Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UTF32BE:
				case SCE_CES_UTF32LE:
					sceCesUcsSetUtf32StrEndian(ctx, src32Endian, dst32Endian);
					/* fall through */
				case SCE_CES_UTF32:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf8StrToUtf32Str;
					dstCodeOctetShift = 2;
					break;
				case CES_UCS_UCS4:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf8StrToUcs4Str;
					dstCodeOctetShift = 2;
					break;
				}
				break;
			case SCE_CES_UTF16:
			case SCE_CES_UTF16BE:
			case SCE_CES_UTF16LE:
				if (srcCesType != SCE_CES_UTF16) {
					ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
					src16Endian = srcCesType == SCE_CES_UTF16BE ? CES_ENDIAN_BE :
										      CES_ENDIAN_LE;
				}
				sceCesUcsSetUtf16StrEndian(ctx, src16Endian, dst16Endian);
				srcCodeOctetShift = 1;
				switch (dstCesType) {
				case SCE_CES_UTF8:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf16StrToUtf8Str;
					dstCodeOctetShift = 0;
					break;
				case SCE_CES_UTF16:
				case SCE_CES_UTF16BE:
				case SCE_CES_UTF16LE:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf16StrToCopyStr;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UCS2:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf16StrToUcs2Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UTF32BE:
				case SCE_CES_UTF32LE:
					sceCesUcsSetUtf32StrEndian(ctx, src32Endian, dst32Endian);
					/* fall through */
				case SCE_CES_UTF32:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf16StrToUtf32Str;
					dstCodeOctetShift = 2;
					break;
				case CES_UCS_UCS4:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf16StrToUcs4Str;
					dstCodeOctetShift = 2;
					break;
				}
				break;
			case SCE_CES_UCS2:
				srcCodeOctetShift = 1;
				switch (dstCesType) {
				case SCE_CES_UTF8:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs2StrToUtf8Str;
					dstCodeOctetShift = 0;
					break;
				case SCE_CES_UTF16BE:
				case SCE_CES_UTF16LE:
					sceCesUcsSetUtf16StrEndian(ctx, src16Endian, dst16Endian);
					/* fall through */
				case SCE_CES_UTF16:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs2StrToUtf16Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UCS2:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs2StrToCopyStr;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UTF32BE:
				case SCE_CES_UTF32LE:
					sceCesUcsSetUtf32StrEndian(ctx, src32Endian, dst32Endian);
					/* fall through */
				case SCE_CES_UTF32:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs2StrToUtf32Str;
					dstCodeOctetShift = 2;
					break;
				case CES_UCS_UCS4:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs2StrToUcs4Str;
					dstCodeOctetShift = 2;
					break;
				}
				break;
			case SCE_CES_UTF32:
			case SCE_CES_UTF32BE:
			case SCE_CES_UTF32LE:
				if (srcCesType != SCE_CES_UTF32) {
					ctx->UcsSetting.detectBom = SCE_CES_DETECT_DISABLE;
					src32Endian = srcCesType == SCE_CES_UTF32BE ? CES_ENDIAN_BE :
										      CES_ENDIAN_LE;
				}
				sceCesUcsSetUtf32StrEndian(ctx, src32Endian, dst32Endian);
				srcCodeOctetShift = 2;
				switch (dstCesType) {
				case SCE_CES_UTF8:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf32StrToUtf8Str;
					dstCodeOctetShift = 0;
					break;
				case SCE_CES_UTF16BE:
				case SCE_CES_UTF16LE:
					sceCesUcsSetUtf16StrEndian(ctx, src16Endian, dst16Endian);
					/* fall through */
				case SCE_CES_UTF16:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf32StrToUtf16Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UCS2:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf32StrToUcs2Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UTF32:
				case SCE_CES_UTF32BE:
				case SCE_CES_UTF32LE:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf32StrToCopyStr;
					dstCodeOctetShift = 2;
					break;
				case CES_UCS_UCS4:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUtf32StrToUcs4Str;
					dstCodeOctetShift = 2;
					break;
				}
				break;
			case CES_UCS_UCS4:
				srcCodeOctetShift = 2;
				switch (dstCesType) {
				case SCE_CES_UTF8:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs4StrToUtf8Str;
					dstCodeOctetShift = 0;
					break;
				case SCE_CES_UTF16BE:
				case SCE_CES_UTF16LE:
					sceCesUcsSetUtf16StrEndian(ctx, src16Endian, dst16Endian);
					/* fall through */
				case SCE_CES_UTF16:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs4StrToUtf16Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UCS2:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs4StrToUcs2Str;
					dstCodeOctetShift = 1;
					break;
				case SCE_CES_UTF32BE:
				case SCE_CES_UTF32LE:
					sceCesUcsSetUtf32StrEndian(ctx, src32Endian, dst32Endian);
					/* fall through */
				case SCE_CES_UTF32:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs4StrToUtf32Str;
					dstCodeOctetShift = 2;
					break;
				case CES_UCS_UCS4:
					cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)
						sceCesUcs4StrToCopyStr;
					dstCodeOctetShift = 2;
					break;
				}
				break;
			}

			if (cnvEncodeFunc == NULL && ctx->OtherCesFuncs != NULL) {
				const SceCesUcsExtraFuncs *ex =
					&ctx->OtherCesFuncs->UcsExtra[CES_UCS_EXTRA_STR];

				if (srcCesType == CES_UCS_UTF7 || dstCesType == CES_UCS_UTF7)
					ctx->UcsSetting.utf7 = 0;
				if (srcCesType == CES_UCS_UTF7_FORM1) {
					srcCesType = CES_UCS_UTF7;
					ctx->UcsSetting.utf7 = 1;
				} else if (dstCesType == CES_UCS_UTF7_FORM1) {
					ctx->UcsSetting.utf7 = 1;
					dstCesType = CES_UCS_UTF7;
				}
				if (srcCesType == ctx->OtherCesFuncs->cesType) {
					srcCodeOctetShift = 0;
					switch (dstCesType) {
					case SCE_CES_UTF8:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->dstUtf8;
						dstCodeOctetShift = 0;
						break;
					case SCE_CES_UTF16BE:
					case SCE_CES_UTF16LE:
						sceCesUcsSetUtf16StrEndian(ctx, src16Endian, dst16Endian);
						/* fall through */
					case SCE_CES_UTF16:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->dstUtf16;
						dstCodeOctetShift = 1;
						break;
					case SCE_CES_UCS2:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->dstUcs2;
						dstCodeOctetShift = 1;
						break;
					case SCE_CES_UTF32BE:
					case SCE_CES_UTF32LE:
						sceCesUcsSetUtf32StrEndian(ctx, src32Endian, dst32Endian);
						/* fall through */
					case SCE_CES_UTF32:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->dstUtf32;
						dstCodeOctetShift = 2;
						break;
					case CES_UCS_UCS4:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->dstUcs4;
						dstCodeOctetShift = 2;
						break;
					}
				} else if (dstCesType == ctx->OtherCesFuncs->cesType) {
					dstCodeOctetShift = 0;
					switch (srcCesType) {
					case SCE_CES_UTF8:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->srcUtf8;
						break;
					case SCE_CES_UTF16:
					case SCE_CES_UTF16BE:
					case SCE_CES_UTF16LE:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->srcUtf16;
						break;
					case SCE_CES_UCS2:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->srcUcs2;
						break;
					case SCE_CES_UTF32:
					case SCE_CES_UTF32BE:
					case SCE_CES_UTF32LE:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->srcUtf32;
						break;
					case CES_UCS_UCS4:
						cnvEncodeFunc = (SceCesUcsStrConvertEncodingFunc *)ex->srcUcs4;
						break;
					}
				}
			}

			if (cnvEncodeFunc != NULL) {
				uint32_t srcMaxLen = srcMax >> srcCodeOctetShift;

				if (srcMax != 0 && srcMaxLen == 0) {
					ret = SCE_CES_ERROR_SRC_BUFFER_END;
					cnvEncodeFunc = NULL;
				} else {
					uint32_t srcN;
					uint32_t dstN;
					uint32_t srcLen;

					ret = cnvEncodeFunc(ctx, srcStr, srcMaxLen, &srcN, dstBuf,
							    dstMax >> dstCodeOctetShift, &dstN);
					srcLen = srcN << srcCodeOctetShift;
					if (ret == SCE_CES_OK && srcN == srcMaxLen && srcLen < srcMax)
						ret = SCE_CES_ERROR_SRC_BUFFER_END;
					if (srcLenSize != NULL)
						*srcLenSize = srcLen;
					if (dstLenSize != NULL)
						*dstLenSize = dstN << dstCodeOctetShift;
				}
			}
			*(uint32_t *)&ctx->UcsSetting = endian;
			ctx->UcsSetting.detectBom = detectBom;
			if (cnvEncodeFunc != NULL)
				return ret;
		}
	}

	srcByte = getOctet(srcCesType);
	dstLen = getOctet(dstCesType);
	ret = _sceCesStrResetReport((CesStrContext *)ctx, srcByte, dstLen, ret);
	if (srcLenSize != NULL)
		*srcLenSize = 0;
	if (dstLenSize != NULL)
		*dstLenSize = 0;
	if (dstBuf != NULL) {
		uint8_t *dst = dstBuf;

		if (dstMax < dstLen)
			dstLen = dstMax;
		for (; dstLen != 0; dstLen--)
			dst[dstLen - 1] = 0;
	}
	return ret;
}
