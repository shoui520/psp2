#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SCE_PNG_ERROR_INVALID_FORMAT  ((int)0x80690001u)
#define SCE_PNG_ERROR_INVALID_SIZE    ((int)0x80690002u)
#define SCE_PNG_ERROR_NOT_SUPPORTED   ((int)0x80690003u)
#define SCE_PNG_ERROR_INVALID_POINTER ((int)0x80690004u)

#define PNG_SIG_LO   0x474E5089u
#define PNG_SIG_HI   0x0A1A0A0Du
#define PNG_TAG_IHDR 0x52444849u
#define PNG_TAG_PLTE 0x45544C50u
#define PNG_TAG_TRNS 0x534E5274u
#define PNG_TAG_IDAT 0x54414449u
#define PNG_TAG_IEND 0x444E4549u

extern int sceZlibIsValid(const void *source);
extern int sceDeflateDecompress(void *dest, unsigned int size, const void *source,
				const void **end);
extern int sceDeflateDecompressStream(void *dest, int destSize, const void *src,
				      const void **end, void *streamCtx);

static const uint32_t kPngCrc32Table[256] = {
	0x00000000, 0x77073096, 0xee0e612c, 0x990951ba,
	0x076dc419, 0x706af48f, 0xe963a535, 0x9e6495a3,
	0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988,
	0x09b64c2b, 0x7eb17cbd, 0xe7b82d07, 0x90bf1d91,
	0x1db71064, 0x6ab020f2, 0xf3b97148, 0x84be41de,
	0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7,
	0x136c9856, 0x646ba8c0, 0xfd62f97a, 0x8a65c9ec,
	0x14015c4f, 0x63066cd9, 0xfa0f3d63, 0x8d080df5,
	0x3b6e20c8, 0x4c69105e, 0xd56041e4, 0xa2677172,
	0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b,
	0x35b5a8fa, 0x42b2986c, 0xdbbbc9d6, 0xacbcf940,
	0x32d86ce3, 0x45df5c75, 0xdcd60dcf, 0xabd13d59,
	0x26d930ac, 0x51de003a, 0xc8d75180, 0xbfd06116,
	0x21b4f4b5, 0x56b3c423, 0xcfba9599, 0xb8bda50f,
	0x2802b89e, 0x5f058808, 0xc60cd9b2, 0xb10be924,
	0x2f6f7c87, 0x58684c11, 0xc1611dab, 0xb6662d3d,
	0x76dc4190, 0x01db7106, 0x98d220bc, 0xefd5102a,
	0x71b18589, 0x06b6b51f, 0x9fbfe4a5, 0xe8b8d433,
	0x7807c9a2, 0x0f00f934, 0x9609a88e, 0xe10e9818,
	0x7f6a0dbb, 0x086d3d2d, 0x91646c97, 0xe6635c01,
	0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e,
	0x6c0695ed, 0x1b01a57b, 0x8208f4c1, 0xf50fc457,
	0x65b0d9c6, 0x12b7e950, 0x8bbeb8ea, 0xfcb9887c,
	0x62dd1ddf, 0x15da2d49, 0x8cd37cf3, 0xfbd44c65,
	0x4db26158, 0x3ab551ce, 0xa3bc0074, 0xd4bb30e2,
	0x4adfa541, 0x3dd895d7, 0xa4d1c46d, 0xd3d6f4fb,
	0x4369e96a, 0x346ed9fc, 0xad678846, 0xda60b8d0,
	0x44042d73, 0x33031de5, 0xaa0a4c5f, 0xdd0d7cc9,
	0x5005713c, 0x270241aa, 0xbe0b1010, 0xc90c2086,
	0x5768b525, 0x206f85b3, 0xb966d409, 0xce61e49f,
	0x5edef90e, 0x29d9c998, 0xb0d09822, 0xc7d7a8b4,
	0x59b33d17, 0x2eb40d81, 0xb7bd5c3b, 0xc0ba6cad,
	0xedb88320, 0x9abfb3b6, 0x03b6e20c, 0x74b1d29a,
	0xead54739, 0x9dd277af, 0x04db2615, 0x73dc1683,
	0xe3630b12, 0x94643b84, 0x0d6d6a3e, 0x7a6a5aa8,
	0xe40ecf0b, 0x9309ff9d, 0x0a00ae27, 0x7d079eb1,
	0xf00f9344, 0x8708a3d2, 0x1e01f268, 0x6906c2fe,
	0xf762575d, 0x806567cb, 0x196c3671, 0x6e6b06e7,
	0xfed41b76, 0x89d32be0, 0x10da7a5a, 0x67dd4acc,
	0xf9b9df6f, 0x8ebeeff9, 0x17b7be43, 0x60b08ed5,
	0xd6d6a3e8, 0xa1d1937e, 0x38d8c2c4, 0x4fdff252,
	0xd1bb67f1, 0xa6bc5767, 0x3fb506dd, 0x48b2364b,
	0xd80d2bda, 0xaf0a1b4c, 0x36034af6, 0x41047a60,
	0xdf60efc3, 0xa867df55, 0x316e8eef, 0x4669be79,
	0xcb61b38c, 0xbc66831a, 0x256fd2a0, 0x5268e236,
	0xcc0c7795, 0xbb0b4703, 0x220216b9, 0x5505262f,
	0xc5ba3bbe, 0xb2bd0b28, 0x2bb45a92, 0x5cb36a04,
	0xc2d7ffa7, 0xb5d0cf31, 0x2cd99e8b, 0x5bdeae1d,
	0x9b64c2b0, 0xec63f226, 0x756aa39c, 0x026d930a,
	0x9c0906a9, 0xeb0e363f, 0x72076785, 0x05005713,
	0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38,
	0x92d28e9b, 0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21,
	0x86d3d2d4, 0xf1d4e242, 0x68ddb3f8, 0x1fda836e,
	0x81be16cd, 0xf6b9265b, 0x6fb077e1, 0x18b74777,
	0x88085ae6, 0xff0f6a70, 0x66063bca, 0x11010b5c,
	0x8f659eff, 0xf862ae69, 0x616bffd3, 0x166ccf45,
	0xa00ae278, 0xd70dd2ee, 0x4e048354, 0x3903b3c2,
	0xa7672661, 0xd06016f7, 0x4969474d, 0x3e6e77db,
	0xaed16a4a, 0xd9d65adc, 0x40df0b66, 0x37d83bf0,
	0xa9bcae53, 0xdebb9ec5, 0x47b2cf7f, 0x30b5ffe9,
	0xbdbdf21c, 0xcabac28a, 0x53b39330, 0x24b4a3a6,
	0xbad03605, 0xcdd70693, 0x54de5729, 0x23d967bf,
	0xb3667a2e, 0xc4614ab8, 0x5d681b02, 0x2a6f2b94,
	0xb40bbe37, 0xc30c8ea1, 0x5a05df1b, 0x2d02ef8d,
};

/* 0x8113c790 */
__attribute__((noinline))
unsigned int scePngCrc32(unsigned int crc, const void *data, unsigned int len)
{
	const uint8_t *p = (const uint8_t *)data;
	const uint8_t *end = p + len;
	crc = ~crc;
	while (p != end) {
		uint8_t b = *p++;
		crc = kPngCrc32Table[(crc ^ b) & 0xFFu] ^ (crc >> 8);
	}
	return ~crc;
}

/* 0x8113c8e0 */
__attribute__((noinline))
unsigned int scePngAdler32(unsigned int adler, const void *data, unsigned int len)
{
	const uint8_t *p = (const uint8_t *)data;
	unsigned int sumLow = adler & 0xFFFFu;
	unsigned int sumHigh = adler >> 16;
	while (len != 0u) {
		unsigned int chunk = (len < 5552u) ? len : 5552u;
		const uint8_t *end = p + chunk;
		len -= chunk;
		do {
			sumLow += *p++;
			sumHigh += sumLow;
		} while (p != end);
		sumLow %= 65521u;
		sumHigh %= 65521u;
	}
	return (sumHigh << 16) + sumLow;
}

static const uint8_t kPngAdam7Shift[8] = { 3, 3, 3, 2, 2, 1, 1, 0 };
static const uint8_t kPngAdam7Mask[8]  = { 0, 7, 7, 3, 3, 1, 1, 0 };
static const uint8_t kPngAdam7Step[8]  = { 8, 8, 8, 4, 4, 2, 2, 1 };
static const uint8_t kPngAdam7Orig[8]  = { 0, 0, 4, 0, 2, 0, 1, 0 };

static const uint8_t kPngHeaderIhdr[16] = {
	0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A,
	0x00, 0x00, 0x00, 0x0D, 'I', 'H', 'D', 'R',
};

static const uint8_t kPngIdatZlibHdr[10] = {
	0x00, 0x00, 0x00, 0x00, 'I', 'D', 'A', 'T',
	0x18, 0x57,
};

static const uint8_t kPngIendChunk[12] = {
	0x00, 0x00, 0x00, 0x00, 'I', 'E', 'N', 'D',
	0xAE, 0x42, 0x60, 0x82,
};

typedef struct ScePngIdatState {
	uint8_t *m_buf;
	unsigned int m_bufSize;
	const uint8_t *m_src;
	unsigned int m_chunkRemain;
	unsigned int m_srcRemain;
	int m_error;
} ScePngIdatState;

typedef struct ScePngStreamCtx {
	int m_error;
	uint8_t *m_endPos;
	ScePngIdatState *m_state;
	uint8_t *(*m_refill)(struct ScePngStreamCtx *ctx);
	unsigned int m_windowSize;
	const void *m_outEnd;
} ScePngStreamCtx;

/* 0x810852f0 */
__attribute__((noinline))
static unsigned int pngReadU32LE(const uint8_t *p)
{
	return ((unsigned int)p[3] << 24) + ((unsigned int)p[2] << 16) +
	       (unsigned int)p[0] + ((unsigned int)p[1] << 8);
}

/* 0x8108530c */
__attribute__((noinline))
static unsigned int pngReadU32BE(const uint8_t *p)
{
	return (unsigned int)p[3] + ((unsigned int)p[0] << 24) +
	       ((unsigned int)p[1] << 16) + ((unsigned int)p[2] << 8);
}

/* 0x81085324 */
static int pngParseIhdr(const uint8_t *data, int *outWidth, int *outHeight,
			unsigned int *outFormat, unsigned int *outColorType,
			unsigned int *outBitsPerPixel)
{
	unsigned int bitDepth;
	unsigned int colorType;
	unsigned int interlace = data[12];
	int ret;

	if (data[10] != 0 || data[11] != 0)
		return SCE_PNG_ERROR_NOT_SUPPORTED;
	if (interlace > 1u)
		return SCE_PNG_ERROR_INVALID_FORMAT;

	*outWidth = (int)pngReadU32BE(data);
	*outHeight = (int)pngReadU32BE(data + 4);
	if (*outWidth == 0 || *outHeight == 0)
		return SCE_PNG_ERROR_INVALID_FORMAT;
	if (*outWidth > 65534 || *outHeight > 65534 ||
	    *outWidth * *outHeight >= 0x10000000)
		return SCE_PNG_ERROR_NOT_SUPPORTED;

	bitDepth = data[8];
	colorType = data[9];
	if (((bitDepth - 1u) & bitDepth) != 0u || (bitDepth - 1u) > 15u)
		return SCE_PNG_ERROR_INVALID_FORMAT;

	if ((colorType & 1u) != 0u) {
		if (bitDepth > 8u || colorType != 3u)
			return SCE_PNG_ERROR_INVALID_FORMAT;
		ret = 1;
	} else {
		if (colorType > 6u || (bitDepth <= 7u && colorType != 0u))
			return SCE_PNG_ERROR_INVALID_FORMAT;
		ret = 3;
		bitDepth *= (colorType & 2u) + 1u + ((colorType & 4u) != 0u);
	}

	*outFormat = bitDepth + (((colorType ^ 2u) + (interlace << 4)) << 8);
	*outColorType = colorType;
	*outBitsPerPixel = bitDepth;
	return ret;
}

/* 0x810853e0 */
static uint8_t *pngIdatRefill(ScePngStreamCtx *ctx)
{
	ScePngIdatState *st = ctx->m_state;
	unsigned int remain = st->m_chunkRemain;
	unsigned int bufSize = st->m_bufSize;
	uint8_t *dst = st->m_buf;
	const uint8_t *src = st->m_src;

	while (bufSize != 0u) {
		if (remain == 0u) {
			int len = (int)pngReadU32BE(src + 4);
			if (len < 0 || st->m_srcRemain < (unsigned int)(len + 12)) {
				st->m_error = SCE_PNG_ERROR_INVALID_FORMAT;
				return NULL;
			}
			if (pngReadU32LE(src + 8) != PNG_TAG_IDAT)
				break;
			src += 12;
			if (scePngCrc32(0u, src - 4, (unsigned int)(len + 4)) !=
			    pngReadU32BE(src + len)) {
				st->m_error = SCE_PNG_ERROR_INVALID_FORMAT;
				return NULL;
			}
			st->m_srcRemain = st->m_srcRemain - 12u - (unsigned int)len;
			remain = (unsigned int)len;
		}
		{
			unsigned int copyLen = (bufSize >= remain) ? remain : bufSize;
			unsigned int i;
			remain -= copyLen;
			bufSize -= copyLen;
			st->m_chunkRemain = remain;
			for (i = 0; i < copyLen; ++i)
				*dst++ = *src++;
			st->m_src = src;
		}
	}

	ctx->m_endPos = (uint8_t *)(((uintptr_t)dst + 3u) & ~(uintptr_t)3u);
	return st->m_buf;
}

/* 0x810854c8 */
int wpHelloFaceImageQuerySize(const void *srcBuf, unsigned int srcSize,
			      int *outWidth, int *outHeight,
			      unsigned int *outFormat, unsigned int *outRawFormat)
{
	const uint8_t *p = (const uint8_t *)srcBuf;
	int rem;
	int state = 0;
	int64_t totalSize = 0;
	unsigned int colorType = 0;
	unsigned int bitsPerPixel = 0;

	if (p == NULL || outWidth == NULL || outHeight == NULL ||
	    outFormat == NULL || outRawFormat == NULL)
		return SCE_PNG_ERROR_INVALID_POINTER;
	if (srcSize <= 7u)
		return SCE_PNG_ERROR_INVALID_FORMAT;
	rem = (int)(srcSize - 8u);
	if (rem < 0)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (pngReadU32LE(p) != PNG_SIG_LO || pngReadU32LE(p + 4) != PNG_SIG_HI)
		return SCE_PNG_ERROR_INVALID_FORMAT;

	p += 8;
	for (;;) {
		int chunkLen = (int)pngReadU32BE(p);
		unsigned int tag;
		const uint8_t *data;
		if (chunkLen < 0 || rem < chunkLen + 12)
			break;
		tag = pngReadU32LE(p + 4);
		data = p + 8;

		if (tag == PNG_TAG_IHDR) {
			unsigned int rowBytes;
			int extra;
			if (state != 0)
				return SCE_PNG_ERROR_INVALID_FORMAT;
			state = pngParseIhdr(data, outWidth, outHeight, outRawFormat,
					     &colorType, &bitsPerPixel);
			if (state < 0)
				return state;
			rowBytes = (bitsPerPixel * (unsigned int)*outWidth + 7u) >> 3;
			if ((*outRawFormat & 0x1000u) != 0u) {
				int h = *outHeight;
				int mult = (bitsPerPixel <= 7u) ? 3 : 2;
				extra = ((h + 7) & ~7) * mult;
			} else {
				extra = *outHeight;
			}
			if (bitsPerPixel == 24u && colorType == 2u) {
				*outFormat = *outRawFormat + 1032u;
				totalSize = (int64_t)(rowBytes + (unsigned int)*outWidth) *
						    (uint64_t)(unsigned int)*outHeight +
					    extra;
			} else {
				*outFormat = *outRawFormat;
				totalSize = (int64_t)rowBytes * (uint64_t)(unsigned int)*outHeight +
					    extra;
			}
		} else if (tag == PNG_TAG_PLTE) {
			if (state != 1 || 3 * (chunkLen / 3) != chunkLen ||
			    chunkLen / 3 > (1 << bitsPerPixel))
				return SCE_PNG_ERROR_INVALID_FORMAT;
			state = 3;
			totalSize += (int64_t)(4u << bitsPerPixel);
		} else if (tag == PNG_TAG_IDAT) {
			if (state != 3)
				return SCE_PNG_ERROR_INVALID_FORMAT;
			if ((totalSize >> 31) == 0)
				return (int)totalSize;
			return SCE_PNG_ERROR_INVALID_FORMAT;
		}

		if (scePngCrc32(0u, data - 4, (unsigned int)(chunkLen + 4)) !=
		    pngReadU32BE(data + chunkLen))
			return SCE_PNG_ERROR_INVALID_FORMAT;
		p = data + chunkLen + 4;
		rem -= chunkLen + 12;
	}
	return SCE_PNG_ERROR_INVALID_FORMAT;
}

/* 0x810856f8 */
int wpHelloFaceImageDecode(uint8_t *dstBuf, int dstSize,
			   const uint8_t *srcBuf, unsigned int srcSize,
			   int *outWidth, int *outHeight, unsigned int *outFormat)
{
	const uint8_t *p;
	const uint8_t *trnsData = NULL;
	uint8_t *outStart = dstBuf;
	uint8_t *outPtr = dstBuf;
	int rem;
	int state = 0;
	int avail = dstSize;
	unsigned int colorType = 0;
	unsigned int bitsPerPixel = 0;
	unsigned int lastRowBytes = 0;
	uint8_t streamBuf[2048];
	ScePngIdatState idatState;
	ScePngStreamCtx streamCtx;
	const void *endPtr = NULL;

	if (dstBuf == NULL || srcBuf == NULL || outWidth == NULL ||
	    outHeight == NULL || outFormat == NULL)
		return SCE_PNG_ERROR_INVALID_POINTER;
	if (srcSize <= 7u)
		return SCE_PNG_ERROR_INVALID_FORMAT;
	rem = (int)(srcSize - 8u);
	if (rem < 0 || dstSize < 0)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (pngReadU32LE(srcBuf) != PNG_SIG_LO || pngReadU32LE(srcBuf + 4) != PNG_SIG_HI)
		return SCE_PNG_ERROR_INVALID_FORMAT;

	p = srcBuf + 8;
	for (;;) {
		int chunkLen = (int)pngReadU32BE(p);
		unsigned int tag;
		const uint8_t *data;
		if (chunkLen < 0 || rem < chunkLen + 12)
			return SCE_PNG_ERROR_INVALID_FORMAT;
		rem -= chunkLen + 12;
		data = p + 8;
		tag = pngReadU32LE(p + 4);

		switch (tag) {
		case PNG_TAG_IHDR:
			if (state != 0)
				return SCE_PNG_ERROR_INVALID_FORMAT;
			state = pngParseIhdr(data, outWidth, outHeight, outFormat,
					     &colorType, &bitsPerPixel);
			if (state < 0)
				return state;
			break;

		case PNG_TAG_PLTE: {
			int count;
			int pad;
			uint32_t *pal = (uint32_t *)outPtr;
			int i;
			if (state != 1)
				return SCE_PNG_ERROR_INVALID_FORMAT;
			count = chunkLen / 3;
			if (3 * count != chunkLen || count > (1 << bitsPerPixel))
				return SCE_PNG_ERROR_INVALID_FORMAT;
			if (avail < 4 * count)
				return SCE_PNG_ERROR_INVALID_SIZE;
			pad = (1 << bitsPerPixel) - count;
			for (i = 0; i < count; ++i) {
				uint32_t r = p[8];
				uint32_t g = p[9];
				uint32_t b = p[10];
				p += 3;
				*pal++ = (b << 16) + (g << 8) + r - 0x01000000u;
			}
			memset(pal, 0, (unsigned int)pad * 4u);
			outStart = (uint8_t *)(pal + pad);
			outPtr = outStart;
			avail -= 4 << bitsPerPixel;
			state = 3;
			break;
		}

		case PNG_TAG_TRNS:
			if ((*outFormat & 0x100u) != 0u) {
				int i;
				if (chunkLen > (1 << bitsPerPixel))
					return SCE_PNG_ERROR_INVALID_FORMAT;
				for (i = 0; i < chunkLen; ++i)
					outPtr[i] = p[8 + i];
			} else {
				if ((*outFormat & 0x400u) != 0u)
					return SCE_PNG_ERROR_INVALID_FORMAT;
				if (colorType == 2u) {
					if (chunkLen != 6)
						return SCE_PNG_ERROR_INVALID_FORMAT;
					trnsData = p + 8;
				} else if (colorType == 0u && chunkLen != 2) {
					return SCE_PNG_ERROR_INVALID_FORMAT;
				}
			}
			break;

		case PNG_TAG_IDAT: {
			int nextState;
			int decompRem;
			const uint8_t *filtPtr;
			unsigned int adler = 1u;
			int pass;
			const uint8_t *nextP;

			if (state != 3 || sceZlibIsValid(data) == 0)
				return SCE_PNG_ERROR_INVALID_FORMAT;

			if (pngReadU32LE(data + chunkLen + 8) == PNG_TAG_IDAT) {
				uint8_t *first;
				int ret;
				if (scePngCrc32(0u, p + 4, (unsigned int)(chunkLen + 4)) !=
				    pngReadU32BE(data + chunkLen))
					return SCE_PNG_ERROR_INVALID_FORMAT;
				idatState.m_buf = streamBuf;
				idatState.m_bufSize = sizeof(streamBuf);
				idatState.m_src = data + 2;
				idatState.m_chunkRemain = (unsigned int)(chunkLen - 2);
				idatState.m_srcRemain = (unsigned int)rem;
				idatState.m_error = 0;
				streamCtx.m_windowSize = 16u;
				streamCtx.m_state = (ScePngIdatState *)&idatState;
				streamCtx.m_refill = pngIdatRefill;
				streamCtx.m_error = 0;
				first = pngIdatRefill(&streamCtx);
				ret = sceDeflateDecompressStream(outStart, avail, first,
								 &endPtr, &streamCtx);
				if (streamCtx.m_error < 0)
					return streamCtx.m_error;
				if (ret < 0)
					return ret;
				if (idatState.m_chunkRemain != 0u) {
					uint32_t *curWords = (uint32_t *)idatState.m_buf;
					curWords[0] = curWords[511];
					idatState.m_buf = (uint8_t *)(curWords + 1);
					idatState.m_bufSize--;
					endPtr = (const uint8_t *)curWords + idatState.m_chunkRemain;
					pngIdatRefill(&streamCtx);
				} else if (idatState.m_buf > (const uint8_t *)endPtr) {
					uint32_t *curWords = (uint32_t *)idatState.m_buf;
					uint32_t *endWords = (uint32_t *)endPtr;
					uint32_t saved = curWords[511];
					curWords[1] = curWords[0];
					curWords[0] = saved;
					endPtr = endWords + 1;
				}
				decompRem = ret;
				rem = (int)idatState.m_srcRemain;
				nextP = idatState.m_src + 4;
				nextState = 8;
			} else {
				decompRem = sceDeflateDecompress(outStart, (unsigned int)avail,
								 p + 10, &endPtr);
				if (decompRem < 0)
					return decompRem;
				if ((const uint8_t *)endPtr > data + chunkLen)
					return SCE_PNG_ERROR_INVALID_FORMAT;
				nextP = data;
				nextState = 4;
			}

			filtPtr = outStart;
			pass = ((*outFormat & 0x1000u) != 0u) ? 0 : 7;
			do {
				unsigned int shiftY = kPngAdam7Shift[pass];
				unsigned int shiftX = kPngAdam7Shift[pass + 1];
				unsigned int pw = (unsigned int)(*outWidth + kPngAdam7Mask[pass + 2]) >> shiftX;
				unsigned int ph = (unsigned int)(*outHeight + kPngAdam7Mask[pass + 1]) >> shiftY;
				++pass;
				if (ph != 0u && pw != 0u) {
					unsigned int rowBytes = (bitsPerPixel * pw + 7u) >> 3;
					unsigned int bpp = (bitsPerPixel + 7u) >> 3;
					const uint8_t *prevRow = &kPngAdam7Shift[0];
					int hasPrev = 0;
					unsigned int y;

					lastRowBytes = rowBytes;
					decompRem -= (int)(ph * (rowBytes + 1u));
					if (decompRem < 0)
						return SCE_PNG_ERROR_INVALID_FORMAT;

					for (y = 0; y < ph; ++y) {
						uint8_t filter;
						unsigned int x;
						adler = scePngAdler32(adler, filtPtr, rowBytes + 1u);
						filter = *filtPtr++;
						if (filter > 4u)
							return SCE_PNG_ERROR_INVALID_FORMAT;
						if (filter == 0u) {
							for (x = 0; x < rowBytes; ++x)
								outPtr[x] = filtPtr[x];
						} else if (filter == 1u) {
							for (x = 0; x < bpp; ++x)
								outPtr[x] = filtPtr[x];
							for (; x < rowBytes; ++x)
								outPtr[x] = (uint8_t)(filtPtr[x] + outPtr[x - bpp]);
						} else if (filter == 2u) {
							for (x = 0; x < rowBytes; ++x) {
								uint8_t up = hasPrev ? prevRow[x] : 0u;
								outPtr[x] = (uint8_t)(filtPtr[x] + up);
							}
						} else if (filter == 3u) {
							for (x = 0; x < bpp; ++x) {
								uint8_t up = hasPrev ? prevRow[x] : 0u;
								outPtr[x] = (uint8_t)(filtPtr[x] + (up >> 1));
							}
							for (; x < rowBytes; ++x) {
								unsigned int up = hasPrev ? prevRow[x] : 0u;
								unsigned int left = outPtr[x - bpp];
								outPtr[x] = (uint8_t)(filtPtr[x] + ((up + left) >> 1));
							}
						} else {
							for (x = 0; x < bpp; ++x) {
								uint8_t up = hasPrev ? prevRow[x] : 0u;
								outPtr[x] = (uint8_t)(filtPtr[x] + up);
							}
							for (; x < rowBytes; ++x) {
								int a = outPtr[x - bpp];
								int b = hasPrev ? prevRow[x] : 0;
								int c = hasPrev ? prevRow[x - bpp] : 0;
								int pa = b - c;
								int pb = a - c;
								int pc = a + b - c - c;
								int pred;
								if (pa < 0) pa = -pa;
								if (pb < 0) pb = -pb;
								if (pc < 0) pc = -pc;
								if (pa <= pb && pa <= pc)
									pred = a;
								else if (pb <= pc)
									pred = b;
								else
									pred = c;
								outPtr[x] = (uint8_t)(filtPtr[x] + pred);
							}
						}
						prevRow = outPtr;
						hasPrev = 1;
						outPtr += rowBytes;
						filtPtr += rowBytes;
					}
				}
			} while (pass <= 6);

			if (decompRem != 0 || pngReadU32BE((const uint8_t *)endPtr) != adler)
				return SCE_PNG_ERROR_INVALID_FORMAT;
			state = nextState;
			if (nextState == 8) {
				p = nextP;
				continue;
			}
			data = nextP;
			break;
		}

		default:
			break;
		}

		if (scePngCrc32(0u, data - 4, (unsigned int)(chunkLen + 4)) !=
		    pngReadU32BE(data + chunkLen))
			return SCE_PNG_ERROR_INVALID_FORMAT;

		if (tag == PNG_TAG_IEND) {
			if ((unsigned int)state <= 3u)
				return SCE_PNG_ERROR_INVALID_FORMAT;
			if (bitsPerPixel == 24u && colorType == 2u) {
				unsigned int pixels = (unsigned int)(*outWidth * *outHeight);
				uint32_t transKey = 0u;
				uint8_t *src3;
				uint32_t *dst4;
				int y;
				if ((uint64_t)avail <
				    (uint64_t)(lastRowBytes + (unsigned int)*outWidth + 1u) *
					    (uint64_t)(unsigned int)*outHeight)
					return SCE_PNG_ERROR_INVALID_SIZE;
				if (trnsData != NULL &&
				    (trnsData[0] | trnsData[2] | trnsData[4]) == 0) {
					transKey = (((unsigned int)trnsData[1] << 16) +
						    ((unsigned int)trnsData[3] << 8) +
						    (unsigned int)trnsData[5]) - 0x01000000u;
				}
				*outFormat += 1032u;
				src3 = outStart + pixels * 3u;
				dst4 = (uint32_t *)(outStart + pixels * 4u);
				for (y = 0; y < *outHeight; ++y) {
					int x;
					for (x = 0; x < *outWidth; ++x) {
						uint32_t rgb = ((uint32_t)src3[-1] << 16) |
							       ((uint32_t)src3[-2] << 8) |
							       (uint32_t)src3[-3];
						uint32_t argb = rgb - 0x01000000u;
						src3 -= 3;
						*(--dst4) = (argb == transKey) ? rgb : argb;
					}
				}
				return (int)(pixels * 4u);
			}
			return (int)(outPtr - outStart);
		}
		p = data + chunkLen + 4;
	}
}

/* 0x81085e30 */
int wpHelloFaceImageConvert(uint32_t *dst, const uint8_t *src,
			    int width, int height, unsigned int format)
{
	uint32_t grayLut[256];
	const uint32_t *palette = NULL;
	unsigned int bpp;
	unsigned int bitMask;

	if (format == 1056u)
		return SCE_PNG_ERROR_INVALID_FORMAT;
	if (dst == NULL || src == NULL)
		return SCE_PNG_ERROR_INVALID_POINTER;

	bpp = format & 0xFFu;
	bitMask = bpp - 1u;

	if ((format & 0x100u) != 0u) {
		if ((bitMask & bpp) != 0u || bitMask > 7u)
			return SCE_PNG_ERROR_INVALID_FORMAT;
		palette = (const uint32_t *)src;
		src += (4u << bpp);
	} else if ((format & 0x200u) != 0u) {
		unsigned int lutBits;
		unsigned int count;
		unsigned int shift;
		unsigned int i;
		if ((format & 0x400u) != 0u)
			return SCE_PNG_ERROR_NOT_SUPPORTED;
		if ((bitMask & bpp) != 0u || bitMask > 15u)
			return SCE_PNG_ERROR_INVALID_FORMAT;
		lutBits = (bpp >= 8u) ? 8u : bpp;
		count = 1u << lutBits;
		shift = 8u - lutBits;
		for (i = 0; i < count; ++i) {
			unsigned int v = i << shift;
			unsigned int g = (v >> lutBits) | v;
			grayLut[i] = 65793u * g - 0x01000000u;
		}
		palette = grayLut;
	} else if (format == 5152u) {
		palette = grayLut;
	} else {
		return SCE_PNG_ERROR_NOT_SUPPORTED;
	}

	if ((format & 0x1000u) == 0u) {
		int y;
		if ((format & 0x300u) == 0u)
			return SCE_PNG_ERROR_NOT_SUPPORTED;
		switch (bitMask) {
		case 0u: {
			int rowBytes = (width + 7) >> 3;
			for (y = 0; y < height; ++y) {
				int x;
				for (x = 0; x < width; ++x) {
					unsigned int idx = (src[x >> 3] >> (7 - (x & 7))) & 1u;
					dst[x] = palette[idx];
				}
				src += rowBytes;
				dst += width;
			}
			return 0;
		}
		case 1u: {
			int rowBytes = (width + 3) >> 2;
			for (y = 0; y < height; ++y) {
				int x;
				for (x = 0; x < width; ++x) {
					unsigned int idx = (src[x >> 2] >> ((3 - (x & 3)) << 1)) & 3u;
					dst[x] = palette[idx];
				}
				src += rowBytes;
				dst += width;
			}
			return 0;
		}
		case 3u: {
			int rowBytes = (width + 1) >> 1;
			for (y = 0; y < height; ++y) {
				int x;
				for (x = 0; x < width; ++x) {
					unsigned int idx = (src[x >> 1] >> ((1 - (x & 1)) << 2)) & 15u;
					dst[x] = palette[idx];
				}
				src += rowBytes;
				dst += width;
			}
			return 0;
		}
		case 7u:
		case 15u: {
			unsigned int bytesPerPx = bpp >> 3;
			for (y = 0; y < height; ++y) {
				int x;
				for (x = 0; x < width; ++x)
					dst[x] = palette[src[x * bytesPerPx]];
				src += (unsigned int)width * bytesPerPx;
				dst += width;
			}
			return 0;
		}
		default:
			return SCE_PNG_ERROR_INVALID_FORMAT;
		}
	}

	{
		int pass;
		const uint8_t *sp = src;
		for (pass = 0; pass < 7; ++pass) {
			unsigned int shiftY = kPngAdam7Shift[pass];
			unsigned int shiftX = kPngAdam7Shift[pass + 1];
			int ph = (height + (int)kPngAdam7Mask[pass + 1]) >> shiftY;
			int pw = (width + (int)kPngAdam7Mask[pass + 2]) >> shiftX;
			if (ph > 0 && pw > 0) {
				int rowStep = (int)kPngAdam7Step[pass] * width;
				int colStep = (int)kPngAdam7Step[pass + 1];
				uint32_t *base = dst + (int)kPngAdam7Orig[pass] * width +
						 (int)kPngAdam7Orig[pass + 1];
				int y;
				if (bpp == 32u) {
					const uint32_t *src32 = (const uint32_t *)sp;
					for (y = 0; y < ph; ++y) {
						uint32_t *dp = base + y * rowStep;
						int x;
						for (x = 0; x < pw; ++x)
							dp[x * colStep] = *src32++;
					}
					sp = (const uint8_t *)src32;
				} else if (bpp >= 8u) {
					unsigned int bytesPerPx = bpp >> 3;
					for (y = 0; y < ph; ++y) {
						uint32_t *dp = base + y * rowStep;
						int x;
						for (x = 0; x < pw; ++x) {
							dp[x * colStep] = palette[*sp];
							sp += bytesPerPx;
						}
					}
				} else {
					unsigned int bitShift = bpp >> 1;
					unsigned int pxPerByteShift = 3u - bitShift;
					unsigned int pxMask = (1u << bpp) - 1u;
					unsigned int idxMask = (1u << pxPerByteShift) - 1u;
					int rowBytes = ((pw << bitShift) + 7) >> 3;
					for (y = 0; y < ph; ++y) {
						uint32_t *dp = base + y * rowStep;
						int x;
						for (x = 0; x < pw; ++x) {
							unsigned int byteIdx = (unsigned int)x >> pxPerByteShift;
							unsigned int subShift = (idxMask & ~(unsigned int)x) << bitShift;
							dp[x * colStep] = palette[(sp[byteIdx] >> subShift) & pxMask];
						}
						sp += rowBytes;
					}
				}
			}
		}
	}
	return 0;
}

/* 0x8108679c */
__attribute__((noinline))
static uint8_t *pngWriteCrc32(uint8_t *out, const uint8_t *start)
{
	unsigned int crc = scePngCrc32(0u, start, (unsigned int)(out - start));
	out[0] = (uint8_t)(crc >> 24);
	out[1] = (uint8_t)(crc >> 16);
	out[2] = (uint8_t)(crc >> 8);
	out[3] = (uint8_t)crc;
	return out + 4;
}

/* 0x810867c0 */
int scePngEncEncode(uint8_t *dst, const uint32_t *src, int width, int height,
		    int pitch, int mode)
{
	uint8_t *out;
	uint8_t *idatStart;
	uint8_t *blockHdr = NULL;
	unsigned int blockLen = 0xFFFFFFFFu;
	unsigned int adlerA = 1u;
	unsigned int adlerB = 0u;
	unsigned int adler;
	unsigned int idatLen;
	int y;
	int i;

	if (dst == NULL || src == NULL)
		return SCE_PNG_ERROR_INVALID_POINTER;
	if (width <= 0 || height <= 0 || width >= 0x10000 || height >= 0x10000 ||
	    width * height > 0x10000000)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (mode != 3)
		return SCE_PNG_ERROR_NOT_SUPPORTED;

	for (i = 0; i < 16; ++i)
		dst[i] = kPngHeaderIhdr[i];
	dst[16] = (uint8_t)(width >> 24);
	dst[17] = (uint8_t)(width >> 16);
	dst[18] = (uint8_t)(width >> 8);
	dst[19] = (uint8_t)width;
	dst[20] = (uint8_t)(height >> 24);
	dst[21] = (uint8_t)(height >> 16);
	dst[22] = (uint8_t)(height >> 8);
	dst[23] = (uint8_t)height;
	dst[24] = 8;
	dst[25] = 2;
	dst[26] = 0;
	dst[27] = 0;
	dst[28] = 0;
	idatStart = pngWriteCrc32(dst + 29, dst + 12);
	for (i = 0; i < 10; ++i)
		idatStart[i] = kPngIdatZlibHdr[i];
	out = idatStart + 10;

	for (y = 0; y < height; ++y) {
		const uint32_t *row = src + y * pitch;
		int x;
		for (x = 0; x < width; ++x) {
			uint32_t px;
			uint8_t r;
			uint8_t g;
			uint8_t b;
			if (blockLen > 0xFFFBu) {
				if (blockHdr != NULL) {
					unsigned int nlen = (~blockLen) << 16;
					unsigned int hdrVal = blockLen | nlen;
					blockHdr[0] = 0;
					blockHdr[1] = (uint8_t)hdrVal;
					blockHdr[2] = (uint8_t)(hdrVal >> 8);
					blockHdr[3] = (uint8_t)(hdrVal >> 16);
					blockHdr[4] = (uint8_t)(hdrVal >> 24);
				}
				blockHdr = out;
				blockLen = 0u;
				out += 5;
			}
			if (x == 0) {
				adlerB += adlerA;
				++blockLen;
				*out++ = 0;
			}
			px = row[x];
			r = (uint8_t)px;
			g = (uint8_t)(px >> 8);
			b = (uint8_t)(px >> 16);
			out[0] = r;
			out[1] = g;
			out[2] = b;
			out += 3;
			blockLen += 3u;
			adlerA += r;
			adlerB += adlerA;
			adlerA += g;
			adlerB += adlerA;
			adlerA += b;
			adlerB += adlerA;
			if (adlerA > 0xFFF0u)
				adlerA -= 65521u;
			adlerB %= 65521u;
		}
	}

	if (blockHdr != NULL) {
		unsigned int hdrVal = blockLen | ((~blockLen) << 16);
		blockHdr[0] = 1;
		blockHdr[1] = (uint8_t)hdrVal;
		blockHdr[2] = (uint8_t)(hdrVal >> 8);
		blockHdr[3] = (uint8_t)(hdrVal >> 16);
		blockHdr[4] = (uint8_t)(hdrVal >> 24);
	}

	adler = adlerA + (adlerB << 16);
	out[0] = (uint8_t)(adler >> 24);
	out[1] = (uint8_t)(adler >> 16);
	out[2] = (uint8_t)(adler >> 8);
	out[3] = (uint8_t)adler;
	idatLen = (unsigned int)(out - (idatStart + 4));
	idatStart[0] = (uint8_t)(idatLen >> 24);
	idatStart[1] = (uint8_t)(idatLen >> 16);
	idatStart[2] = (uint8_t)(idatLen >> 8);
	idatStart[3] = (uint8_t)idatLen;
	out = pngWriteCrc32(out + 4, idatStart + 4);
	for (i = 0; i < 12; ++i)
		out[i] = kPngIendChunk[i];
	return (int)((out + 12) - dst);
}

/* 0x81086a4c */
int scePngEncQuerySize(int width, int height)
{
	unsigned int raw;
	if (width <= 0 || height <= 0)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (width >= 0x10000 || height >= 0x10000)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (width * height > 0x10000000)
		return SCE_PNG_ERROR_INVALID_SIZE;
	raw = (unsigned int)(height + 3 * width * height);
	return (int)(raw + 63u + 5u * ((raw + 65530u) / 0xFFFBu));
}
