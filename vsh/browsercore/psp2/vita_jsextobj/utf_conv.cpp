#include <stddef.h>
#include <stdint.h>

namespace SceWebCore {

uint32_t g_utf8ReplacementChar = 0;
uint32_t g_utf16ReplacementChar = 0;

__attribute__((noinline))
void EncodeUtf16CodePoint(uint16_t **outPtr, uint32_t codePoint)
{
	uint16_t *dst = *outPtr;
	if (codePoint > 0x10FFFFU || (codePoint >= 0xD800U && codePoint <= 0xDFFFU))
		codePoint = g_utf16ReplacementChar;

	if (codePoint <= 0xFFFFU) {
		*dst++ = static_cast<uint16_t>(codePoint);
	} else {
		uint32_t adjusted = codePoint - 0x10000U;
		dst[0] = static_cast<uint16_t>((adjusted >> 10) + 0xD800U);
		dst[1] = static_cast<uint16_t>((adjusted & 0x3FFU) + 0xDC00U);
		dst += 2;
	}
	*outPtr = dst;
}

__attribute__((noinline))
void EncodeUtf8CodePoint(uint8_t **outPtr, uint32_t codePoint)
{
	uint8_t *dst = *outPtr;
	if (codePoint > 0x10FFFFU || (codePoint >= 0xD800U && codePoint <= 0xDFFFU))
		codePoint = g_utf8ReplacementChar;

	if (codePoint < 0x80U) {
		*dst++ = static_cast<uint8_t>(codePoint);
	} else {
		uint32_t extraBytes = 1;
		uint32_t limit = 0x800U;
		while (codePoint >= limit) {
			limit <<= 5;
			++extraBytes;
		}
		uint8_t *end = dst + extraBytes + 1;
		uint8_t *cur = end;
		uint32_t mask = (1U << (7 - extraBytes)) - 1;
		while (extraBytes-- != 0) {
			*--cur = static_cast<uint8_t>((codePoint & 0x3FU) | 0x80U);
			codePoint >>= 6;
		}
		*(cur - 1) = static_cast<uint8_t>((codePoint & ((mask & 0xFFU) >> 1)) | ~mask);
		dst = end;
	}
	*outPtr = dst;
}

size_t ConvertUtf8ToUtf16(uint16_t *dst, size_t dstBytes, const char *src)
{
	if (dstBytes < 2)
		return 0;

	const uint8_t *in = reinterpret_cast<const uint8_t *>(src);
	size_t remaining = dstBytes - 2;
	size_t count = 0;
	uint16_t *out = dst;

	for (;;) {
		uint32_t ch = *in++;
		if (ch >= 0x80U) {
			if (ch >= 0xC2U && ch <= 0xF4U) {
				uint32_t limit = 0x800U;
				uint32_t accum = ch & 0x3FU;
				for (;;) {
					uint8_t cont = *in++;
					ch = (accum << 6) | (cont & 0x3FU);
					if (ch < limit)
						break;
					accum = ch & (limit - 1);
					limit <<= 5;
				}
			} else {
				ch = g_utf8ReplacementChar;
			}
		}

		if (ch == 0)
			break;

		uint16_t tmpBuf[2];
		uint16_t *tmpEnd = tmpBuf;
		EncodeUtf16CodePoint(&tmpEnd, ch);
		size_t units = static_cast<size_t>(tmpEnd - tmpBuf);
		size_t encodedBytes = units * sizeof(uint16_t);
		if (remaining < encodedBytes)
			break;
		remaining -= encodedBytes;
		for (size_t i = 0; i < units; ++i)
			*out++ = tmpBuf[i];
		++count;
	}

	*out = 0;
	return count;
}

size_t ConvertUtf16ToUtf8(char *dst, size_t dstBytes, const uint16_t *src)
{
	if (dstBytes == 0)
		return 0;

	size_t remaining = dstBytes - 1;
	size_t count = 0;
	uint8_t *out = reinterpret_cast<uint8_t *>(dst);

	for (;;) {
		uint32_t ch = *src++;
		if (ch >= 0xD800U && ch <= 0xDBFFU) {
			uint32_t low = *src++;
			if (low < 0xDC00U || low > 0xDFFFU)
				ch = g_utf16ReplacementChar;
			else
				ch = (((ch & 0x3FFU) << 10) | (low & 0x3FFU)) + 0x10000U;
		} else if (ch >= 0xDC00U && ch <= 0xDFFFU) {
			ch = g_utf16ReplacementChar;
		}

		if (ch == 0)
			break;

		uint8_t tmpBuf[4];
		uint8_t *tmpEnd = tmpBuf;
		EncodeUtf8CodePoint(&tmpEnd, ch);
		size_t encodedBytes = static_cast<size_t>(tmpEnd - tmpBuf);
		if (remaining < encodedBytes)
			break;
		remaining -= encodedBytes;
		for (size_t i = 0; i < encodedBytes; ++i)
			*out++ = tmpBuf[i];
		++count;
	}

	*out = 0;
	return count;
}

} /* namespace SceWebCore */
