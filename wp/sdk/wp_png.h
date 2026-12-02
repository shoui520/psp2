#ifndef WP_SDK_WP_PNG_H
#define WP_SDK_WP_PNG_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WpPngImage {
	uint32_t width;
	uint32_t height;
	uint8_t bitDepth;
	uint8_t colorType;
	uint8_t channels;
	uint8_t *rgba; /* malloc'd width * height * 4 bytes (R, G, B, A) */
} WpPngImage;

/* Decodes a PNG buffer into 32-bit RGBA. Returns 0 on success, negative on error. */
int32_t wpPngDecodeMemory(const uint8_t *pngData, size_t pngSize, WpPngImage *outImage);
void wpPngFreeImage(WpPngImage *image);

#ifdef __cplusplus
}
#endif

#endif
