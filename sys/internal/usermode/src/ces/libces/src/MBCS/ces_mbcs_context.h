/*
 * libSceCes's MBCS context (Sony's internal/usermode/src/ces/libces/src/MBCS/ces_mbcs_context.h):
 * the string conversion context between a multi-byte character set and the Unicode forms. Laid
 * out and named from the library's debug information (SDK 3.570.011 libSceCes.a).
 */
#ifndef _CES_MBCS_CONTEXT_H
#define _CES_MBCS_CONTEXT_H

#include <stdint.h>
#include "../ces_context.h"
#include "../ces_callback.h"
#include "../UCS/ces_ucs_setting.h"
#include "../UCS/ces_ucs_context.h"
#include "../UCS/ces_ucs_callback.h"
#include "ces_mbcs_profile.h"
#include "ces_mbcs_callback.h"

typedef struct SceCesMbcsUcsContext {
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
	const SceCesMbcsUcsProfile *Profile;
	const SceCesMbcsUcsCallbacks *Callbacks;
	const SceCesOtherCesFuncs *OtherCesFuncs;
	CesUcsCallbacks *UcsCallbacks;
	uint32_t Reserve[9];
} SceCesMbcsUcsContext;

int _sceCesMbcsUcsContextInit(SceCesMbcsUcsContext *context, const SceCesMbcsUcsProfile *prof);
int sceCesMbcsUcsContextInit(SceCesMbcsUcsContext *context, const SceCesMbcsUcsProfile *prof);
int sceCesMbcsUcsSetMbcsReplacementCharUCode(SceCesMbcsUcsContext *context, uint32_t ucode);

/* UTF-16 strings to the character set and back */
int sceCesUtf16StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			     uint32_t *utf16Len, uint32_t *mbcsLen);
int sceCesUtf16StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint16_t *utf16str, uint32_t utf16max,
			    uint32_t *utf16Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen);
int sceCesUcs2StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			    uint32_t *ucs2Len, uint32_t *mbcsLen);
int sceCesUcs2StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint16_t *ucs2str, uint32_t ucs2max,
			   uint32_t *ucs2Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen);
int sceCesUcs4StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			    uint32_t *ucs4Len, uint32_t *mbcsLen);
int sceCesUcs4StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint32_t *ucs4str, uint32_t ucs4max,
			   uint32_t *ucs4Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen);
int sceCesUtf32StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			     uint32_t *utf32Len, uint32_t *mbcsLen);
int sceCesUtf32StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint32_t *utf32str, uint32_t utf32max,
			    uint32_t *utf32Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen);
int sceCesUtf8StrGetMbcsLen(SceCesMbcsUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			    uint32_t *utf8Len, uint32_t *mbcsLen);
int sceCesUtf8StrToMbcsStr(SceCesMbcsUcsContext *ces, const uint8_t *utf8str, uint32_t utf8max,
			   uint32_t *utf8Len, uint8_t *mbcsBuf, uint32_t mbcsMax, uint32_t *mbcsLen);
int sceCesMbcsStrGetUcs2Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			    uint32_t *mbcsLen, uint32_t *ucs2Len);
int sceCesMbcsStrToUcs2Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			   uint32_t *mbcsLen, uint16_t *ucs2buf, uint32_t ucs2max, uint32_t *ucs2Len);
int sceCesMbcsStrGetUcs4Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			    uint32_t *mbcsLen, uint32_t *ucs4Len);
int sceCesMbcsStrToUcs4Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			   uint32_t *mbcsLen, uint32_t *ucs4buf, uint32_t ucs4max, uint32_t *ucs4Len);
int sceCesMbcsStrGetUtf16Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			     uint32_t *mbcsLen, uint32_t *utf16Len);
int sceCesMbcsStrToUtf16Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			    uint32_t *mbcsLen, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Len);
int sceCesMbcsStrGetUtf32Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			     uint32_t *mbcsLen, uint32_t *utf32Len);
int sceCesMbcsStrToUtf32Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			    uint32_t *mbcsLen, uint32_t *utf32buf, uint32_t utf32max, uint32_t *utf32Len);
int sceCesMbcsStrGetUtf8Len(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			    uint32_t *mbcsLen, uint32_t *utf8Len);
int sceCesMbcsStrToUtf8Str(SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr, uint32_t mbcsMax,
			   uint32_t *mbcsLen, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Len);
int sceCesMbcsStrGetUcsEncodingSize(SceCesUcsContext *ctx, const void *mbcsStr,
				    uint32_t mbcsMax, uint32_t *mbcsLen,
				    int ucsEncode, uint32_t *ucsSize);
int sceCesMbcsStrToUcsStr(SceCesUcsContext *ctx, const void *mbcsStr, uint32_t mbcsMax,
			  uint32_t *mbcsLen, int ucsEncode, void *ucsBuf,
			  uint32_t ucsMax, uint32_t *ucsLen);
int sceCesUcsStrGetMbcsEncodingSize(SceCesUcsContext *ctx, int ucsEncode, const void *ucsStr,
				    uint32_t ucsMax, uint32_t *ucsLen, uint32_t *mbcsSize);
int sceCesUcsStrToMbcsStr(SceCesUcsContext *ctx, int ucsEncode, const void *ucsStr,
			  uint32_t ucsMax, uint32_t *ucsLen, void *mbcsBuf,
			  uint32_t mbcsMax, uint32_t *mbcsLen);

#endif /* _CES_MBCS_CONTEXT_H */
