/*
 * libSceCes's UCS context (Sony's internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.h):
 * the string conversion context between the Unicode forms, which the other character sets'
 * contexts extend. Laid out and named from the library's debug information (SDK 3.570.011
 * libSceCes.a); the SDK's public header (ces/libces_ucs.h) shows the same context as an opaque
 * sheet.
 */
#ifndef _CES_UCS_CONTEXT_H
#define _CES_UCS_CONTEXT_H

#include <stdint.h>
#include "../ces_context.h"
#include "../ces_callback.h"
#include "ces_ucs_setting.h"
#include "ces_ucs_callback.h"

typedef enum SceCesEndianParam {
	CES_ENDIAN_BE = 0,
	CES_ENDIAN_LE = 1,
	CES_ENDIAN_SYS = 2,
	CES_ENDIAN_STAY = 3
} SceCesEndianParam;

/* the conversions another character set adds to UCS's */
typedef struct SceCesUcsExtraFuncs {
	void *srcUcs4;
	void *srcUcs2;
	void *srcUtf32;
	void *srcUtf16;
	void *srcUtf8;
	void *dstUcs4;
	void *dstUcs2;
	void *dstUtf32;
	void *dstUtf16;
	void *dstUtf8;
} SceCesUcsExtraFuncs;

struct SceCesUcsContext;

typedef int SceCesSetReplacementCharUCodeFunc(struct SceCesUcsContext *ces, uint32_t ucode);
typedef int SceCesOtherStrGetUcsEncodingSizeFunc(struct SceCesUcsContext *ces, const void *src,
						  uint32_t srcMax, uint32_t *srcLen, int ucsType,
						  uint32_t *dstLen);
typedef int SceCesUcsStrGetOtherEncodingSizeFunc(struct SceCesUcsContext *ces, int ucsType,
						  const void *src, uint32_t srcMax,
						  uint32_t *srcLen, uint32_t *dstLen);
typedef int SceCesOtherStrToUcsStrFunc(struct SceCesUcsContext *ces, const void *src,
					uint32_t srcMax, uint32_t *srcLen, int ucsType, void *dst,
					uint32_t dstMax, uint32_t *dstLen);
typedef int SceCesUcsStrToOtherStrFunc(struct SceCesUcsContext *ces, int ucsType, const void *src,
					uint32_t srcMax, uint32_t *srcLen, void *dst, uint32_t dstMax,
					uint32_t *dstLen);

/* what a character set's context adds to the UCS conversions */
typedef struct SceCesOtherCesFuncs {
	int cesType;
	const SceCesUcsExtraFuncs *UcsExtra;
	SceCesSetReplacementCharUCodeFunc *SetReplacementCharUCode;
	SceCesSetReplacementCharUCodeFunc *SetReplacementCharUCode2;
	SceCesOtherStrGetUcsEncodingSizeFunc *OtherStrGetUcsEncodingSize;
	SceCesUcsStrGetOtherEncodingSizeFunc *UcsStrGetOtherEncodingSize;
	SceCesOtherStrToUcsStrFunc *OtherStrToUcsStr;
	SceCesUcsStrToOtherStrFunc *UcsStrToOtherStr;
} SceCesOtherCesFuncs;

typedef struct SceCesUcsContext {
	CesStrReport *strReport;
	uint32_t srcCharMax;
	uint32_t dstCharMax;
	uint32_t strContinue:1;
	uint32_t strFrame:1;
	uint32_t reserved:6;
	uint32_t escFilter:8;
	uint32_t errOperation:16;
	SceCesUcsSetting UcsSetting;
	SceCesState State;
	void *ConvertProfile;
	void *ConvertCallbacks;
	const SceCesOtherCesFuncs *OtherCesFuncs;
	const CesUcsCallbacks *UcsCallbacks;
	uint32_t Reserve[9];
} SceCesUcsContext;

int sceCesUcsContextInit(SceCesUcsContext *context);
int sceCesUcsContextInitCopy(SceCesUcsContext *context, const SceCesUcsContext *src);
int sceCesUcsSetUtf16StrEndian(SceCesUcsContext *context, SceCesEndianParam srcEndian,
			       SceCesEndianParam dstEndian);
int sceCesUcsGetUtf16StrEndian(const SceCesUcsContext *context, SceCesEndianParam *srcEndian,
			       SceCesEndianParam *dstEndian);
int sceCesUcsSetEndianUtf16(SceCesUcsContext *context, SceCesEndianParam endian);
int sceCesUcsSetUtf32StrEndian(SceCesUcsContext *context, SceCesEndianParam srcEndian,
			       SceCesEndianParam dstEndian);
int sceCesUcsGetUtf32StrEndian(const SceCesUcsContext *context, SceCesEndianParam *srcEndian,
			       SceCesEndianParam *dstEndian);
int sceCesUcsSetEndianUtf32(SceCesUcsContext *context, SceCesEndianParam endian);
int sceCesUcsSetPolicyDetectBom(SceCesUcsContext *context, int policy);
int sceCesUcsSetPolicyOutputBom(SceCesUcsContext *context, int policy);
int sceCesUcsBindCallbacks(SceCesUcsContext *context, const CesUcsCallbacks *callbacks);
int sceCesUcsSetReplacementCharCode(SceCesUcsContext *context, uint32_t ucode);
int sceCesUcsGetReplacementCharCode(const SceCesUcsContext *context, uint32_t *ucode);
int sceCesSetReplacementCharUCode(SceCesUcsContext *context, uint32_t ucode);
int sceCesSetUtf7EncodingForm(SceCesUcsContext *context, uint32_t form);

/* UTF-16 strings to UTF-8 */
int sceCesUtf16StrGetUtf8Len(SceCesUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			     uint32_t *utf16Len, uint32_t *utf8Len);
int sceCesUtf16StrToUtf8Str(SceCesUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			    uint32_t *utf16Len, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Len);

/* UTF-8 strings to UCS-2 */
int sceCesUtf8StrGetUcs2Len(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			    uint32_t *utf8Len, uint32_t *ucs2Len);

/* UTF-8 strings to UTF-16 */
int sceCesUtf8StrGetUtf16Len(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			     uint32_t *utf8Size, uint32_t *utf16Len);
int sceCesUtf8StrToUtf16Str(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			    uint32_t *utf8Size, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Len);

/* the string conversions between the UCS forms sceCesUcsStrConvertEncoding picks from */
int sceCesUcs2StrToCopyStr(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			uint32_t *ucs2Len, uint16_t *copyBuf, uint32_t copyMax, uint32_t *copyLen);
int sceCesUcs2StrToUcs4Str(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			uint32_t *ucs2Len, uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Len);
int sceCesUcs2StrToUtf16Str(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			uint32_t *ucs2Len, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Len);
int sceCesUcs2StrToUtf32Str(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			uint32_t *ucs2Len, uint32_t *utf32buf, uint32_t utf32max, uint32_t *utf32Len);
int sceCesUcs2StrToUtf8Str(SceCesUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			uint32_t *ucs2Len, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Len);
int sceCesUcs4StrToCopyStr(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			uint32_t *ucs4Len, uint32_t *copyBuf, uint32_t copyMax, uint32_t *copyLen);
int sceCesUcs4StrToUcs2Str(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			uint32_t *ucs4Len, uint16_t *ucs2buf, uint32_t ucs2max, uint32_t *ucs2Len);
int sceCesUcs4StrToUtf16Str(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			uint32_t *ucs4Len, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Len);
int sceCesUcs4StrToUtf32Str(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			uint32_t *ucs4Len, uint32_t *utf32buf, uint32_t utf32max, uint32_t *utf32Len);
int sceCesUcs4StrToUtf8Str(SceCesUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			uint32_t *ucs4Len, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Len);
int sceCesUtf16StrToCopyStr(SceCesUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			uint32_t *utf16Len, uint16_t *copyBuf, uint32_t copyMax, uint32_t *copyLen);
int sceCesUtf16StrToUcs2Str(SceCesUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			uint32_t *utf16Len, uint16_t *ucs2buf, uint32_t ucs2max, uint32_t *ucs2Len);
int sceCesUtf16StrToUcs4Str(SceCesUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			uint32_t *utf16Len, uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Len);
int sceCesUtf16StrToUtf32Str(SceCesUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			uint32_t *utf16Len, uint32_t *utf32buf, uint32_t utf32max, uint32_t *utf32Len);
int sceCesUtf32StrToCopyStr(SceCesUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			uint32_t *utf32Len, uint32_t *copybuf, uint32_t copymax, uint32_t *copyLen);
int sceCesUtf32StrToUcs2Str(SceCesUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			uint32_t *utf32Len, uint16_t *ucs2buf, uint32_t ucs2max, uint32_t *ucs2Len);
int sceCesUtf32StrToUcs4Str(SceCesUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			uint32_t *utf32Len, uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Len);
int sceCesUtf32StrToUtf16Str(SceCesUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			uint32_t *utf32Len, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Len);
int sceCesUtf32StrToUtf8Str(SceCesUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			uint32_t *utf32Len, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Len);
int sceCesUtf8StrToCopyStr(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max, uint32_t
			*utf8Len, uint8_t *copyStr, uint32_t copyMax, uint32_t *copyLen);
int sceCesUtf8StrToUcs2Str(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max, uint32_t
			*utf8Size, uint16_t *ucs2buf, uint32_t ucs2max, uint32_t *ucs2Len);
int sceCesUtf8StrToUcs4Str(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max, uint32_t
			*utf8Len, uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Len);
int sceCesUtf8StrToUtf32Str(SceCesUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			uint32_t *utf8Size, uint32_t *utf32buf, uint32_t utf32max, uint32_t *utf32Len);

typedef int SceCesUcsStrConvertEncodingFunc(SceCesUcsContext *ctx, const void *srcStr,
					     uint32_t srcMax, uint32_t *srcLen, void *dstBuf,
					     uint32_t dstMax, uint32_t *dstLen);
int sceCesUcsStrConvertEncoding(SceCesUcsContext *ctx, int srcCesType, const void *srcStr,
				uint32_t srcMax, uint32_t *srcLenSize, int dstCesType, void *dstBuf,
				uint32_t dstMax, uint32_t *dstLenSize);

#endif /* _CES_UCS_CONTEXT_H */
