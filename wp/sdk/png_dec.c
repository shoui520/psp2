/*
 * Self-contained PNG decoder for Welcome Park (HelloFace shape templates & demo faces).
 */
#include "wp_png.h"
#include "wp_deflt.h"

#include <stddef.h>
#include <stdint.h>

extern void *malloc(size_t size);
extern void free(void *ptr);
extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);

static uint32_t readBE32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
	       ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint8_t paethPredictor(int a, int b, int c)
{
	int p = a + b - c;
	int pa = p >= a ? p - a : a - p;
	int pb = p >= b ? p - b : b - p;
	int pc = p >= c ? p - c : c - p;
	if (pa <= pb && pa <= pc)
		return (uint8_t)a;
	if (pb <= pc)
		return (uint8_t)b;
	return (uint8_t)c;
}

int32_t wpPngDecodeMemory(const uint8_t *pngData, size_t pngSize, WpPngImage *outImage)
{
	static const uint8_t kSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	if (!pngData || !outImage || pngSize < 33U)
		return -1;
	for (int i = 0; i < 8; ++i) {
		if (pngData[i] != kSig[i])
			return -1;
	}
	memset(outImage, 0, sizeof(*outImage));

	uint32_t width = 0U;
	uint32_t height = 0U;
	uint8_t bitDepth = 0U;
	uint8_t colorType = 0U;
	uint8_t palette[256 * 3];
	uint8_t transAlpha[256];
	memset(palette, 0, sizeof(palette));
	memset(transAlpha, 0xFF, sizeof(transAlpha));

	size_t totalIdat = 0U;
	size_t pos = 8U;
	while (pos + 12U <= pngSize) {
		uint32_t chunkLen = readBE32(pngData + pos);
		const uint8_t *type = pngData + pos + 4U;
		if (pos + 12U + chunkLen > pngSize)
			break;
		const uint8_t *payload = pngData + pos + 8U;

		if (type[0] == 'I' && type[1] == 'H' && type[2] == 'D' && type[3] == 'R' && chunkLen >= 13U) {
			width = readBE32(payload);
			height = readBE32(payload + 4U);
			bitDepth = payload[8];
			colorType = payload[9];
		} else if (type[0] == 'P' && type[1] == 'L' && type[2] == 'T' && type[3] == 'E') {
			size_t copyLen = chunkLen < sizeof(palette) ? chunkLen : sizeof(palette);
			memcpy(palette, payload, copyLen);
		} else if (type[0] == 't' && type[1] == 'R' && type[2] == 'N' && type[3] == 'S' && colorType == 3U) {
			size_t copyLen = chunkLen < sizeof(transAlpha) ? chunkLen : sizeof(transAlpha);
			memcpy(transAlpha, payload, copyLen);
		} else if (type[0] == 'I' && type[1] == 'D' && type[2] == 'A' && type[3] == 'T') {
			totalIdat += chunkLen;
		} else if (type[0] == 'I' && type[1] == 'E' && type[2] == 'N' && type[3] == 'D') {
			break;
		}
		pos += 12U + chunkLen;
	}

	if (width == 0U || height == 0U || bitDepth != 8U || totalIdat == 0U)
		return -1;

	uint8_t srcChannels = 0U;
	if (colorType == 0U) srcChannels = 1U;
	else if (colorType == 2U) srcChannels = 3U;
	else if (colorType == 3U) srcChannels = 1U;
	else if (colorType == 4U) srcChannels = 2U;
	else if (colorType == 6U) srcChannels = 4U;
	else return -1;

	uint8_t *idatBuf = (uint8_t *)malloc(totalIdat);
	if (!idatBuf)
		return -1;
	size_t idatPos = 0U;
	pos = 8U;
	while (pos + 12U <= pngSize) {
		uint32_t chunkLen = readBE32(pngData + pos);
		const uint8_t *type = pngData + pos + 4U;
		if (pos + 12U + chunkLen > pngSize)
			break;
		if (type[0] == 'I' && type[1] == 'D' && type[2] == 'A' && type[3] == 'T') {
			memcpy(idatBuf + idatPos, pngData + pos + 8U, chunkLen);
			idatPos += chunkLen;
		} else if (type[0] == 'I' && type[1] == 'E' && type[2] == 'N' && type[3] == 'D') {
			break;
		}
		pos += 12U + chunkLen;
	}

	size_t stride = (size_t)width * srcChannels;
	size_t rawSize = (stride + 1U) * (size_t)height;
	uint8_t *rawBuf = (uint8_t *)malloc(rawSize);
	if (!rawBuf) {
		free(idatBuf);
		return -1;
	}

	int32_t decLen = wpZlibDecompress(rawBuf, rawSize, idatBuf, totalIdat);
	free(idatBuf);
	if (decLen < (int32_t)rawSize) {
		free(rawBuf);
		return -1;
	}

	uint8_t *rgba = (uint8_t *)malloc((size_t)width * (size_t)height * 4U);
	if (!rgba) {
		free(rawBuf);
		return -1;
	}

	uint8_t *prevRow = (uint8_t *)malloc(stride);
	uint8_t *curRow = (uint8_t *)malloc(stride);
	if (!prevRow || !curRow) {
		free(prevRow);
		free(curRow);
		free(rawBuf);
		free(rgba);
		return -1;
	}
	memset(prevRow, 0, stride);

	for (uint32_t y = 0U; y < height; ++y) {
		const uint8_t *scanline = rawBuf + (size_t)y * (stride + 1U);
		uint8_t filterType = scanline[0];
		const uint8_t *srcRow = scanline + 1U;

		for (size_t x = 0U; x < stride; ++x) {
			int left = x >= srcChannels ? curRow[x - srcChannels] : 0;
			int up = prevRow[x];
			int upLeft = x >= srcChannels ? prevRow[x - srcChannels] : 0;
			int val = srcRow[x];
			if (filterType == 1U)
				val = (val + left) & 0xFF;
			else if (filterType == 2U)
				val = (val + up) & 0xFF;
			else if (filterType == 3U)
				val = (val + ((left + up) >> 1)) & 0xFF;
			else if (filterType == 4U)
				val = (val + paethPredictor(left, up, upLeft)) & 0xFF;
			curRow[x] = (uint8_t)val;
		}

		uint8_t *dstRow = rgba + (size_t)y * (size_t)width * 4U;
		for (uint32_t x = 0U; x < width; ++x) {
			uint8_t *px = dstRow + (size_t)x * 4U;
			if (colorType == 0U) {
				uint8_t g = curRow[x];
				px[0] = g; px[1] = g; px[2] = g; px[3] = 0xFF;
			} else if (colorType == 2U) {
				px[0] = curRow[x * 3U];
				px[1] = curRow[x * 3U + 1U];
				px[2] = curRow[x * 3U + 2U];
				px[3] = 0xFF;
			} else if (colorType == 3U) {
				uint8_t idx = curRow[x];
				px[0] = palette[idx * 3U];
				px[1] = palette[idx * 3U + 1U];
				px[2] = palette[idx * 3U + 2U];
				px[3] = transAlpha[idx];
			} else if (colorType == 4U) {
				uint8_t g = curRow[x * 2U];
				px[0] = g; px[1] = g; px[2] = g;
				px[3] = curRow[x * 2U + 1U];
			} else {
				px[0] = curRow[x * 4U];
				px[1] = curRow[x * 4U + 1U];
				px[2] = curRow[x * 4U + 2U];
				px[3] = curRow[x * 4U + 3U];
			}
		}
		memcpy(prevRow, curRow, stride);
	}

	free(prevRow);
	free(curRow);
	free(rawBuf);

	outImage->width = width;
	outImage->height = height;
	outImage->bitDepth = bitDepth;
	outImage->colorType = colorType;
	outImage->channels = srcChannels;
	outImage->rgba = rgba;
	return 0;
}

void wpPngFreeImage(WpPngImage *image)
{
	if (!image)
		return;
	if (image->rgba) {
		free(image->rgba);
		image->rgba = NULL;
	}
	image->width = 0U;
	image->height = 0U;
}
