/*
 * Self-contained RFC 1950 (zlib), RFC 1951 (deflate), and RFC 1952 (gzip)
 * decompressor for Welcome Park (wp/).
 */
#include "wp_deflt.h"

#include <stddef.h>
#include <stdint.h>

extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);

#define MAX_BITS    15
#define MAX_LCODES  286
#define MAX_DCODES  30
#define MAX_CODES   (MAX_LCODES + MAX_DCODES)

typedef struct BitReader {
	const uint8_t *src;
	size_t srcLen;
	size_t bytePos;
	uint32_t bitBuf;
	int bitCount;
} BitReader;

typedef struct HuffTable {
	int16_t count[MAX_BITS + 1];
	int16_t symbol[MAX_LCODES];
} HuffTable;

static uint32_t readBits(BitReader *br, int n)
{
	while (br->bitCount < n) {
		if (br->bytePos >= br->srcLen)
			return 0U;
		br->bitBuf |= ((uint32_t)br->src[br->bytePos++]) << br->bitCount;
		br->bitCount += 8;
	}
	uint32_t val = br->bitBuf & ((1U << n) - 1U);
	br->bitBuf >>= n;
	br->bitCount -= n;
	return val;
}

static void alignToByte(BitReader *br)
{
	br->bitBuf = 0U;
	br->bitCount = 0;
}

static int buildHuffTable(HuffTable *tbl, const uint8_t *lengths, int numSyms)
{
	int offs[MAX_BITS + 1];
	for (int i = 0; i <= MAX_BITS; ++i)
		tbl->count[i] = 0;
	for (int i = 0; i < numSyms; ++i) {
		if (lengths[i] > MAX_BITS)
			return -1;
		tbl->count[lengths[i]]++;
	}
	if (tbl->count[0] == numSyms)
		return 0;

	int left = 1;
	for (int len = 1; len <= MAX_BITS; ++len) {
		left <<= 1;
		left -= tbl->count[len];
		if (left < 0)
			return -1;
	}

	offs[1] = 0;
	for (int len = 1; len < MAX_BITS; ++len)
		offs[len + 1] = offs[len] + tbl->count[len];

	for (int sym = 0; sym < numSyms; ++sym) {
		if (lengths[sym] != 0)
			tbl->symbol[offs[lengths[sym]]++] = (int16_t)sym;
	}
	return 0;
}

static int decodeSymbol(BitReader *br, const HuffTable *tbl)
{
	int code = 0;
	int first = 0;
	int index = 0;
	for (int len = 1; len <= MAX_BITS; ++len) {
		code |= (int)readBits(br, 1);
		int cnt = tbl->count[len];
		if (code - cnt < first)
			return tbl->symbol[index + (code - first)];
		index += cnt;
		first += cnt;
		first <<= 1;
		code <<= 1;
	}
	return -1;
}

static int inflateBlockCodes(BitReader *br, const HuffTable *litLenTbl, const HuffTable *distTbl,
	uint8_t *out, size_t outCap, size_t *outPos)
{
	static const uint16_t lenBase[29] = {
		3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
		35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
	};
	static const uint8_t lenExtra[29] = {
		0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
		3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
	};
	static const uint16_t distBase[30] = {
		1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
		257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
	};
	static const uint8_t distExtra[30] = {
		0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
		7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
	};

	for (;;) {
		int sym = decodeSymbol(br, litLenTbl);
		if (sym < 0)
			return -1;
		if (sym < 256) {
			if (*outPos >= outCap)
				return -2;
			out[(*outPos)++] = (uint8_t)sym;
		} else if (sym == 256) {
			return 0;
		} else {
			int lidx = sym - 257;
			if (lidx < 0 || lidx >= 29)
				return -1;
			size_t matchLen = (size_t)lenBase[lidx] + (size_t)readBits(br, lenExtra[lidx]);
			int dsym = decodeSymbol(br, distTbl);
			if (dsym < 0 || dsym >= 30)
				return -1;
			size_t dist = (size_t)distBase[dsym] + (size_t)readBits(br, distExtra[dsym]);
			if (dist == 0U || dist > *outPos)
				return -1;
			if (*outPos + matchLen > outCap)
				return -2;
			for (size_t i = 0; i < matchLen; ++i) {
				out[*outPos] = out[*outPos - dist];
				(*outPos)++;
			}
		}
	}
}

int32_t wpDeflateDecompress(void *dst, size_t dstCap, const void *src, size_t srcLen, size_t *outConsumed)
{
	if (!dst || !src)
		return -1;

	BitReader br;
	br.src = (const uint8_t *)src;
	br.srcLen = srcLen;
	br.bytePos = 0U;
	br.bitBuf = 0U;
	br.bitCount = 0;

	uint8_t *out = (uint8_t *)dst;
	size_t outPos = 0U;
	int finalBlock = 0;

	while (!finalBlock) {
		finalBlock = (int)readBits(&br, 1);
		uint32_t blockType = readBits(&br, 2);

		if (blockType == 0U) {
			alignToByte(&br);
			if (br.bytePos + 4U > br.srcLen)
				return -1;
			uint16_t len = (uint16_t)(br.src[br.bytePos] | ((uint16_t)br.src[br.bytePos + 1U] << 8));
			uint16_t nlen = (uint16_t)(br.src[br.bytePos + 2U] | ((uint16_t)br.src[br.bytePos + 3U] << 8));
			br.bytePos += 4U;
			if ((uint16_t)(len ^ 0xFFFFU) != nlen)
				return -1;
			if (br.bytePos + len > br.srcLen || outPos + len > dstCap)
				return -2;
			memcpy(out + outPos, br.src + br.bytePos, len);
			br.bytePos += len;
			outPos += len;
		} else if (blockType == 1U) {
			uint8_t litLengths[288];
			uint8_t distLengths[30];
			for (int i = 0; i <= 143; ++i) litLengths[i] = 8;
			for (int i = 144; i <= 255; ++i) litLengths[i] = 9;
			for (int i = 256; i <= 279; ++i) litLengths[i] = 7;
			for (int i = 280; i <= 287; ++i) litLengths[i] = 8;
			for (int i = 0; i < 30; ++i) distLengths[i] = 5;

			HuffTable litTbl, distTbl;
			if (buildHuffTable(&litTbl, litLengths, 288) != 0 || buildHuffTable(&distTbl, distLengths, 30) != 0)
				return -1;
			int err = inflateBlockCodes(&br, &litTbl, &distTbl, out, dstCap, &outPos);
			if (err != 0)
				return err;
		} else if (blockType == 2U) {
			static const uint8_t order[19] = {
				16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
			};
			int nlen = (int)readBits(&br, 5) + 257;
			int ndist = (int)readBits(&br, 5) + 1;
			int ncode = (int)readBits(&br, 4) + 4;
			if (nlen > MAX_LCODES || ndist > MAX_DCODES)
				return -1;

			uint8_t codeLens[19];
			memset(codeLens, 0, sizeof(codeLens));
			for (int i = 0; i < ncode; ++i)
				codeLens[order[i]] = (uint8_t)readBits(&br, 3);

			HuffTable codeTbl;
			if (buildHuffTable(&codeTbl, codeLens, 19) != 0)
				return -1;

			uint8_t lengths[MAX_CODES];
			int total = nlen + ndist;
			int idx = 0;
			while (idx < total) {
				int sym = decodeSymbol(&br, &codeTbl);
				if (sym < 0)
					return -1;
				if (sym < 16) {
					lengths[idx++] = (uint8_t)sym;
				} else {
					uint8_t repeatVal = 0;
					int repeatCount = 0;
					if (sym == 16) {
						if (idx == 0)
							return -1;
						repeatVal = lengths[idx - 1];
						repeatCount = 3 + (int)readBits(&br, 2);
					} else if (sym == 17) {
						repeatCount = 3 + (int)readBits(&br, 3);
					} else if (sym == 18) {
						repeatCount = 11 + (int)readBits(&br, 7);
					} else {
						return -1;
					}
					if (idx + repeatCount > total)
						return -1;
					while (repeatCount-- > 0)
						lengths[idx++] = repeatVal;
				}
			}

			HuffTable litTbl, distTbl;
			if (buildHuffTable(&litTbl, lengths, nlen) != 0 ||
			    buildHuffTable(&distTbl, lengths + nlen, ndist) != 0)
				return -1;
			int err = inflateBlockCodes(&br, &litTbl, &distTbl, out, dstCap, &outPos);
			if (err != 0)
				return err;
		} else {
			return -1;
		}
	}

	if (outConsumed) {
		size_t unusedBytes = (size_t)(br.bitCount / 8);
		*outConsumed = br.bytePos - unusedBytes;
	}
	return (int32_t)outPos;
}

uint32_t wpCrc32(uint32_t crc, const uint8_t *data, size_t len)
{
	uint32_t cur = crc ^ 0xFFFFFFFFU;
	for (size_t i = 0; i < len; ++i) {
		cur ^= (uint32_t)data[i];
		for (int bit = 0; bit < 8; ++bit) {
			uint32_t mask = (uint32_t)(-(int32_t)(cur & 1U));
			cur = (cur >> 1) ^ (0xEDB88320U & mask);
		}
	}
	return cur ^ 0xFFFFFFFFU;
}

uint32_t wpAdler32(uint32_t adler, const uint8_t *data, size_t len)
{
	uint32_t s1 = adler & 0xFFFFU;
	uint32_t s2 = (adler >> 16) & 0xFFFFU;
	for (size_t i = 0; i < len; ++i) {
		s1 += data[i];
		if (s1 >= 65521U) s1 -= 65521U;
		s2 += s1;
		if (s2 >= 65521U) s2 -= 65521U;
	}
	return (s2 << 16) | s1;
}

int32_t wpZlibDecompress(void *dst, size_t dstCap, const void *src, size_t srcLen)
{
	if (!dst || !src || srcLen < 6U)
		return -1;
	const uint8_t *in = (const uint8_t *)src;
	uint8_t cmf = in[0];
	uint8_t flg = in[1];
	if ((cmf & 0x0FU) != 8U || ((((uint32_t)cmf << 8) | flg) % 31U) != 0U)
		return -1;
	size_t hdrSize = (flg & 0x20U) ? 6U : 2U;
	if (srcLen <= hdrSize)
		return -1;
	return wpDeflateDecompress(dst, dstCap, in + hdrSize, srcLen - hdrSize, NULL);
}

int32_t wpGzipDecompress(void *dst, size_t dstCap, const void *src, size_t srcLen)
{
	if (!dst || !src || srcLen < 18U)
		return -1;
	const uint8_t *in = (const uint8_t *)src;
	if (in[0] != 0x1FU || in[1] != 0x8BU || in[2] != 8U)
		return -1;
	uint8_t flg = in[3];
	size_t pos = 10U;
	if (flg & 0x04U) {
		if (pos + 2U > srcLen) return -1;
		uint16_t xlen = (uint16_t)(in[pos] | ((uint16_t)in[pos + 1U] << 8));
		pos += 2U + xlen;
	}
	if (flg & 0x08U) {
		while (pos < srcLen && in[pos] != 0U) ++pos;
		++pos;
	}
	if (flg & 0x10U) {
		while (pos < srcLen && in[pos] != 0U) ++pos;
		++pos;
	}
	if (flg & 0x02U)
		pos += 2U;
	if (pos + 8U > srcLen)
		return -1;
	return wpDeflateDecompress(dst, dstCap, in + pos, srcLen - pos - 8U, NULL);
}

int32_t sceDeflateDecompress(void *dst, uint32_t dstCap, const void *src, const void **nextSrc)
{
	size_t consumed = 0U;
	int32_t outLen = wpDeflateDecompress(dst, (size_t)dstCap, src, (size_t)dstCap + 65536U, &consumed);
	if (outLen >= 0 && nextSrc)
		*nextSrc = (const uint8_t *)src + consumed;
	return outLen;
}

int32_t sceZlibDecompress(void *dst, uint32_t dstCap, const void *src, uint32_t *adlerOut)
{
	int32_t outLen = wpZlibDecompress(dst, (size_t)dstCap, src, (size_t)dstCap + 65536U);
	if (outLen >= 0 && adlerOut)
		*adlerOut = wpAdler32(1U, (const uint8_t *)dst, (size_t)outLen);
	return outLen;
}

int32_t sceGzipDecompress(void *dst, uint32_t dstCap, const void *src, uint32_t *crcOut)
{
	int32_t outLen = wpGzipDecompress(dst, (size_t)dstCap, src, (size_t)dstCap + 65536U);
	if (outLen >= 0 && crcOut)
		*crcOut = wpCrc32(0U, (const uint8_t *)dst, (size_t)outLen);
	return outLen;
}
