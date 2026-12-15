/*
 * Sony scePng lightweight uncompressed PNG encoder (linked from libScePng).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

extern void *sceClibMemcpy_safe(void *dst, const void *src, SceSize len);
extern unsigned int sceGzipCrc32(unsigned int uiCrc, const unsigned char *pSrc, unsigned int uiSize);

#define SCE_PNG_ERROR_INVALID_SIZE     ((int32_t)0x80690002)
#define SCE_PNG_ERROR_NOT_SUPPORTED    ((int32_t)0x80690003)
#define SCE_PNG_ERROR_INVALID_POINTER  ((int32_t)0x80690004)

static const uint8_t s_pngHeader[16] = {
	0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
	0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52
};

static const uint8_t s_idatHeader[10] = {
	0x00, 0x00, 0x00, 0x00, 0x49, 0x44, 0x41, 0x54,
	0x18, 0x57
};

static const uint8_t s_iendChunk[12] = {
	0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44,
	0xAE, 0x42, 0x60, 0x82
};

static inline void WriteBe32(uint8_t *dst, uint32_t val)
{
	uint32_t be = ((val & 0x000000FFU) << 24) | ((val & 0x0000FF00U) << 8) |
		      ((val & 0x00FF0000U) >> 8) | ((val & 0xFF000000U) >> 24);
	__builtin_memcpy(dst, &be, sizeof(be));
}

static inline void WriteLe32(uint8_t *dst, uint32_t val)
{
	__builtin_memcpy(dst, &val, sizeof(val));
}

int32_t scePngEnc(void *pOut, const void *pIn, uint32_t width, uint32_t height,
		  uint32_t stride, int32_t pixelFormat)
{
	if (pIn == NULL || pOut == NULL)
		return SCE_PNG_ERROR_INVALID_POINTER;
	if (width == 0 || height == 0)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (height >= 0x10000U || width >= 0x10000U || width * height > 0x10000000U)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (pixelFormat != 3)
		return SCE_PNG_ERROR_NOT_SUPPORTED;

	uint8_t *out = (uint8_t *)pOut;
	uint8_t *idatStart = out + 33;

	sceClibMemcpy_safe(out, s_pngHeader, sizeof(s_pngHeader));
	WriteBe32(out + 16, width);
	WriteBe32(out + 20, height);
	WriteLe32(out + 24, 0x00000208U); /* bitDepth=8, colorType=2 (RGB), compression=0, filter=0 */
	out[28] = 0; /* interlace=0 */
	WriteBe32(out + 29, sceGzipCrc32(0, out + 12, 17));
	sceClibMemcpy_safe(idatStart, s_idatHeader, sizeof(s_idatHeader));

	uint8_t *blockHdr = NULL;
	uint8_t *dst = out + 43;
	uint32_t adlerLow = 1;
	uint32_t adlerHigh = 0;
	uint32_t blockLen = 0xFFFFFFFFU;
	const uint32_t *row = (const uint32_t *)pIn;

	for (uint32_t y = 0; y < height; y++) {
		const uint32_t *px = row;
		for (uint32_t x = 0; x < width; x++) {
			if (blockLen > 0xFFFBU) {
				if (blockHdr != NULL) {
					blockHdr[0] = 0;
					WriteLe32(blockHdr + 1, blockLen | (~blockLen << 16));
				}
				blockHdr = dst;
				blockLen = 0;
				dst += 5;
			}
			if (x == 0) {
				*dst++ = 0;
				adlerHigh += adlerLow;
				blockLen++;
			}
			uint32_t c = *px++;
			WriteLe32(dst, c);
			blockLen += 3;
			adlerLow += (c & 0xFFU);
			adlerHigh += adlerLow;
			adlerLow += ((c >> 8) & 0xFFU);
			adlerHigh += adlerLow;
			adlerLow += ((c >> 16) & 0xFFU);
			adlerHigh += adlerLow;
			if (adlerLow > 0xFFF0U)
				adlerLow -= 65521U;
			adlerHigh %= 65521U;
			dst += 3;
		}
		row += stride;
	}

	if (blockHdr != NULL) {
		blockHdr[0] = 1;
		WriteLe32(blockHdr + 1, blockLen | (~blockLen << 16));
	}

	WriteBe32(dst, (adlerHigh << 16) + adlerLow);
	WriteBe32(idatStart, (uint32_t)((dst + 4) - idatStart - 8));
	WriteBe32(dst + 4, sceGzipCrc32(0, out + 37, (uint32_t)((dst + 4) - (out + 37))));
	sceClibMemcpy_safe(dst + 8, s_iendChunk, sizeof(s_iendChunk));
	return (int32_t)((dst + 20) - out);
}

int32_t scePngEncGetOutputSize(uint32_t width, uint32_t height)
{
	if (width == 0 || height == 0)
		return SCE_PNG_ERROR_INVALID_SIZE;
	if (height >= 0x10000U || width >= 0x10000U || width * height > 0x10000000U)
		return SCE_PNG_ERROR_INVALID_SIZE;

	uint32_t rawBytes = height + 3U * width * height;
	return (int32_t)(rawBytes + 63U + 5U * ((rawBytes + 65530U) / 0xFFFBU));
}
