#ifndef NGP_KERMIT_SCE_ZLIB_H
#define NGP_KERMIT_SCE_ZLIB_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCE_ZLIB_ERROR_INVALID_FORMAT  ((int)0x80560100u)
#define SCE_ZLIB_ERROR_INVALID_HEADER  ((int)0x80560102u)

int         sceZlibIsValid(const void *src);
int         sceZlibGetInfo(const void *src, SceUInt8 *outCm, SceUInt8 *outCinfo,
                           SceUInt8 *outFdict, SceUInt32 *outDictId, const void **outData);
int         sceZlibDecompressToBuffer(void *dst, SceSize dstSize, const void *src, SceUInt32 *outAdler);
const void *sceZlibGetCompressedData(const void *src);
int         sceDeflateDecompress(void *dst, SceSize dstSize, const void *src, const void **outNext);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_ZLIB_H */
