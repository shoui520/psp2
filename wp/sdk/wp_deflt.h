#ifndef WP_SDK_WP_DEFLT_H
#define WP_SDK_WP_DEFLT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t wpCrc32(uint32_t crc, const uint8_t *data, size_t len);
uint32_t wpAdler32(uint32_t adler, const uint8_t *data, size_t len);

/* Returns decompressed byte count on success, or negative error code on failure. */
int32_t wpDeflateDecompress(void *dst, size_t dstCap, const void *src, size_t srcLen, size_t *outConsumed);
int32_t wpZlibDecompress(void *dst, size_t dstCap, const void *src, size_t srcLen);
int32_t wpGzipDecompress(void *dst, size_t dstCap, const void *src, size_t srcLen);

/* Sony 0.996 libSceDeflt compatible entry points */
int32_t sceDeflateDecompress(void *dst, uint32_t dstCap, const void *src, const void **nextSrc);
int32_t sceZlibDecompress(void *dst, uint32_t dstCap, const void *src, uint32_t *adlerOut);
int32_t sceGzipDecompress(void *dst, uint32_t dstCap, const void *src, uint32_t *crcOut);

#ifdef __cplusplus
}
#endif

#endif
