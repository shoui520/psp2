/*
 * libSceCes's UCS routines (Sony's internal/usermode/src/ces/libces/src/UCS/ces_ucs.h): the one
 * character conversions between the Unicode forms the string conversions call, and the types of
 * the ones they pick by byte order. Named from the library's debug information (SDK 3.570.011
 * libSceCes.a); the SDK's public header (ces/libces_ucs.h) declares a part of them.
 */
#ifndef _CES_UCS_H
#define _CES_UCS_H

#include <stdint.h>
#include <ces/error.h>

typedef int CesUtf16ToUcs4Func(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16size,
			       uint32_t *ucs4);
typedef int CesUtf16ToUcsUtf8Func(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
				  uint32_t *ucsCode, uint8_t *utf8buf, uint32_t utf8max,
				  uint32_t *utf8Size);
typedef int CesUtf16ToUcs2Func(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16size,
			       uint16_t *ucs2);
typedef int CesUtf16ToUtf32Func(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16size,
				uint32_t *utf32);
typedef int CesUtf16ToCopyAndUcsFunc(const uint16_t *utf16buf, uint32_t utf16max,
				     uint32_t *utf16size, uint16_t *copyBuf, uint32_t copyMax,
				     uint32_t *copyLen, uint32_t *ucs4);

/* a UTF-32 code in the other byte order: both halves of the swap built apart, then joined */
#define CES_UCS_SWAP32(dst, code) \
	do { \
		uint32_t outer_ = (code) << 24 | (code) >> 24; \
		uint32_t inner_ = (uint8_t)((code) >> 8) << 16 | (uint8_t)((code) >> 16) << 8; \
		(dst) = outer_ | inner_; \
	} while (0)

/* UTF-8 */
int sceCesUtf8CheckCode(const uint8_t *utf8buf, uint32_t bufsize, uint32_t *codeSize);
int sceCesUtf8CheckFirstByte(const uint8_t *utf8buf);
int sceCesUtf8ToUcs4(const uint8_t *utf8buf, uint32_t utf8max, uint32_t *convSize, uint32_t *ucs4);
int sceCesUtf8ToUtf32(const uint8_t *utf8buf, uint32_t utf8max, uint32_t *convSize, uint32_t *utf32);
int sceCesUtf8ToUcs2(const uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Len, uint16_t *ucs2);
int sceCesUcs4GetUtf8CodeLen(uint32_t ucs4, uint32_t *utf8Size);
int sceCesUcs4ToUtf8(uint32_t ucs4, uint8_t *utf8buf, uint32_t bufSize, uint32_t *utf8Size);
int sceCesUtf8ToCopyAndUcs(const uint8_t *utf8, uint32_t utf8max, uint32_t *utf8Len,
			   uint8_t *copyBuf, uint32_t copyMax, uint32_t *copyLen, uint32_t *ucs);
int sceCesUtf8ToCopy(const uint8_t *utf8, uint32_t utf8max, uint32_t *utf8Len,
		     uint8_t *copyBuf, uint32_t copyMax, uint32_t *copyLen);
int sceCesUcs2GetUtf8CodeLen(uint16_t ucs2, uint32_t *utf8Size);
int sceCesUcs2ToUtf8(uint16_t ucs2, uint8_t *utf8buf, uint32_t bufSize, uint32_t *utf8Size);

/* UCS-2 / UCS-4 */
int sceCesUcs4ToUcs2(uint32_t ucs4, uint16_t *ucs2);
int sceCesUcs2ToUcs4(uint16_t ucs2, uint32_t *ucs4);

/* UTF-16 */
int sceCesUcs4GetUtf16CodeLen(uint32_t ucs4, uint32_t *utf16Count);
int sceCesUtf16ToUcs4(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16size,
		      uint32_t *ucs4);
int sceCesUtf16ToUcs2(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16size,
		      uint16_t *ucs2);
int sceCesUtf16ToCopyAndUcs(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16size,
			    uint16_t *copyBuf, uint32_t copyMax, uint32_t *copyLen, uint32_t *ucs4);
int sceCesUcs4ToUtf16(uint32_t ucs4, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Count);
int sceCesUcs2ToUtf16(uint16_t ucs2, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Count);
int sceCesUtf32ToUtf16(uint32_t utf32, uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Count);
int sceCesUtf16beToUcs4(const uint16_t *utf16be, uint32_t utf16max, uint32_t *utf16size,
			uint32_t *ucs4);
int sceCesUtf16beToUcs2(const uint16_t *utf16be, uint32_t utf16max, uint32_t *utf16size,
			uint16_t *ucs2);
int sceCesUtf16ToUtf32(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16size,
			uint32_t *utf32);
int sceCesUtf16beToUtf32(const uint16_t *utf16be, uint32_t utf16max, uint32_t *utf16size,
			 uint32_t *utf32);
int sceCesUtf16beToCopyAndUcs(const uint16_t *utf16be, uint32_t utf16max, uint32_t *utf16size,
			      uint16_t *copyBuf, uint32_t copyMax, uint32_t *copyLen, uint32_t *ucs4);
int sceCesUtf16leToUcs4(const uint16_t *utf16le, uint32_t utf16max, uint32_t *utf16size,
			uint32_t *ucs4);

/* UTF-32 */
int sceCesUcs4ToUtf32(uint32_t ucs4, uint32_t *utf32);
int sceCesUtf32ToUcs4(uint32_t utf32, uint32_t *ucs4);
int sceCesUcs2ToUtf32(uint16_t ucs2, uint32_t *utf32);
int sceCesUtf32ToUcs2(uint32_t utf32, uint16_t *ucs2);
int sceCesUtf32ToUtf8(uint32_t utf32, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size);

/* UTF-16 and UTF-8 together */
int sceCesUtf16ToUcsUtf8(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
			 uint32_t *ucsCode, uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size);
int sceCesUtf16beToUtf8(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
			uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size);
int sceCesUtf16beToUcsUtf8(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
			   uint32_t *ucsCode, uint8_t *utf8buf, uint32_t utf8max,
			   uint32_t *utf8Size);
int sceCesUtf16leToUtf8(const uint16_t *utf16buf, uint32_t utf16max, uint32_t *utf16Size,
			uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size);
int sceCesUtf8ToUcsUtf16(const uint8_t *utf8buf, uint32_t utf8max, uint32_t *utf8Size,
			 uint32_t *ucsCode, uint16_t *utf16buf, uint32_t utf16max,
			 uint32_t *utf16Count);

#endif /* _CES_UCS_H */
