#ifndef _CES_ISO2022_H
#define _CES_ISO2022_H

#include <stdint.h>

typedef struct SceCesIso2022Designation {
	uint32_t csType;
	uint8_t flags;
	uint8_t gRegister;
	uint8_t byteLen;
	uint8_t seqLen;
	const uint8_t *escSeq;
} SceCesIso2022Designation;

typedef struct SceCesIso2022Context0 {
	uint16_t type;
	uint8_t activeCes;
	uint8_t escapeState;
	const SceCesIso2022Designation *C[2];
	const SceCesIso2022Designation *G[4];
	int8_t gl;
	int8_t gr;
	int8_t cl;
	int8_t cr;
} SceCesIso2022Context0;

typedef struct SceCesIso2022Context {
	uint16_t type;
	uint8_t activeCes;
	uint8_t escapeState;
	const SceCesIso2022Designation *C[2];
	const SceCesIso2022Designation *G[4];
	int8_t gl;
	int8_t gr;
	int8_t cl;
	int8_t cr;
	const struct SceCesJisIso2022Profile *profile;
} SceCesIso2022Context;

typedef struct SceCesJisIso2022Profile {
	uint16_t initType;
	uint8_t initActiveCes;
	uint8_t initEscapeState;
	const SceCesIso2022Designation *initC[2];
	const SceCesIso2022Designation *initG[4];
	int8_t initGl;
	int8_t initGr;
	int8_t initCl;
	int8_t initCr;
	uint32_t Policy;
	const SceCesIso2022Designation *const *Designation;
	const SceCesIso2022Designation *jisC1;
	const SceCesIso2022Designation *jisRoman;
	const SceCesIso2022Designation *jisKatakana;
	const SceCesIso2022Designation *jisPlane1;
	const SceCesIso2022Designation *jisPlane2;
	const SceCesIso2022Designation *jisX0212;
} SceCesJisIso2022Profile;

struct SceCesMbcsUcsContext;
struct SceCesUcsContext;
int sceCesIso2022StrGetUcsEncodingSize(struct SceCesUcsContext *ctx, const void *iso2022Str,
				      uint32_t iso2022Max, uint32_t *iso2022Len,
				      int ucsEncode, uint32_t *ucsSize);
int sceCesIso2022StrToUcsStr(struct SceCesUcsContext *ctx, const void *iso2022Str, uint32_t iso2022Max,
			    uint32_t *iso2022Len, int ucsEncode, void *ucsBuf,
			    uint32_t ucsMax, uint32_t *ucsLen);

int _sceCesIso2022StrGetCode(struct SceCesMbcsUcsContext *ces, const void *cesBuf, uint32_t cesMax,
			     uint32_t cesOctet, uint32_t *cesLen, uint32_t *csType,
			     uint32_t *iso2022code, uint32_t *iso2022Len);
int _sceCesIso2022GetEnableEscapeCodes(struct SceCesMbcsUcsContext *ces, const void *cesStr,
				       uint32_t cesMax, uint32_t cesOctet, uint32_t *cesLen,
				       uint8_t *escBuf, uint32_t escMax, uint32_t *escLen);

int _sceCesIso2022ToUcs4(struct SceCesMbcsUcsContext *ctx, const uint8_t *cesStr, uint32_t cesMax,
			 uint32_t *cesLen, uint32_t *ucs4, void *escBuf, uint32_t escMax,
			 uint32_t escOctet, uint32_t *ucs4Len);

int sceCesIso2022StrGetUtf8Len(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf8Len);
int sceCesIso2022StrToUtf8Str(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint8_t *utf8buf,
			      uint32_t utf8max, uint32_t *utf8Len);

int sceCesIso2022StrGetUtf16Len(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
				uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf16Len);
int sceCesIso2022StrToUtf16Str(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint16_t *utf16buf,
			       uint32_t utf16max, uint32_t *utf16Len);

int sceCesIso2022StrGetUcs4Len(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *ucs4Len);
int sceCesIso2022StrToUcs4Str(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *ucs4buf,
			      uint32_t ucs4max, uint32_t *ucs4Len);

int sceCesIso2022StrGetUcs2Len(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *ucs2Len);
int sceCesIso2022StrToUcs2Str(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint16_t *ucs2buf,
			      uint32_t ucs2max, uint32_t *ucs2Len);

int sceCesIso2022StrGetUtf32Len(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			       uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf32Len);
int sceCesIso2022StrToUtf32Str(struct SceCesMbcsUcsContext *ces, const uint8_t *mbcsStr,
			      uint32_t mbcsMax, uint32_t *mbcsLen, uint32_t *utf32buf,
			      uint32_t utf32max, uint32_t *utf32Len);

void _sceCesIso2022ContextStoreWork(const SceCesIso2022Context *iso2022, SceCesIso2022Context0 *work);
void _sceCesIso2022ContextLoadWork(SceCesIso2022Context *iso2022, const SceCesIso2022Context0 *work);

int sceCesUcsStrGetIso2022EncodingSize(struct SceCesUcsContext *ctx, int ucsEncode,
				       const void *ucsStr, uint32_t ucsMax,
				       uint32_t *ucsLen, uint32_t *dstSize);
int sceCesUcsStrToIso2022Str(struct SceCesUcsContext *ctx, int ucsEncode, const void *ucsStr,
			     uint32_t ucsMax, uint32_t *ucsLen, void *dstBuf,
			     uint32_t dstMax, uint32_t *dstLen);
int sceCesUcs2StrGetIso2022Len(struct SceCesMbcsUcsContext *ces, const uint16_t *ucs2str,
			       uint32_t ucs2max, uint32_t *ucs2Len, uint32_t *dstLen);
int sceCesUcs2StrToIso2022Str(struct SceCesMbcsUcsContext *ces, const uint16_t *ucs2str,
			      uint32_t ucs2max, uint32_t *ucs2Len, uint8_t *dstBuf,
			      uint32_t dstMax, uint32_t *dstLen);
int sceCesUcs4StrGetIso2022Len(struct SceCesMbcsUcsContext *ces, const uint32_t *ucs4str,
			       uint32_t ucs4max, uint32_t *ucs4Len, uint32_t *dstLen);
int sceCesUcs4StrToIso2022Str(struct SceCesMbcsUcsContext *ces, const uint32_t *ucs4str,
			      uint32_t ucs4max, uint32_t *ucs4Len, uint8_t *dstBuf,
			      uint32_t dstMax, uint32_t *dstLen);
int sceCesUtf16StrGetIso2022Len(struct SceCesMbcsUcsContext *ces, const uint16_t *utf16str,
				uint32_t utf16max, uint32_t *utf16Len, uint32_t *dstLen);
int sceCesUtf16StrToIso2022Str(struct SceCesMbcsUcsContext *ces, const uint16_t *utf16str,
			       uint32_t utf16max, uint32_t *utf16Len, uint8_t *dstBuf,
			       uint32_t dstMax, uint32_t *dstLen);
int sceCesUtf32StrGetIso2022Len(struct SceCesMbcsUcsContext *ces, const uint32_t *utf32str,
				uint32_t utf32max, uint32_t *utf32Len, uint32_t *dstLen);
int sceCesUtf32StrToIso2022Str(struct SceCesMbcsUcsContext *ces, const uint32_t *utf32str,
			       uint32_t utf32max, uint32_t *utf32Len, uint8_t *dstBuf,
			       uint32_t dstMax, uint32_t *dstLen);
int sceCesUtf8StrGetIso2022Len(struct SceCesMbcsUcsContext *ces, const uint8_t *utf8str,
			       uint32_t utf8max, uint32_t *utf8Len, uint32_t *dstLen);
int sceCesUtf8StrToIso2022Str(struct SceCesMbcsUcsContext *ces, const uint8_t *utf8str,
			      uint32_t utf8max, uint32_t *utf8Len, uint8_t *dstBuf,
			      uint32_t dstMax, uint32_t *dstLen);

#endif /* _CES_ISO2022_H */
