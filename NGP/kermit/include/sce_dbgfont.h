#ifndef NGP_KERMIT_SCE_DBGFONT_H
#define NGP_KERMIT_SCE_DBGFONT_H

#include "kermit_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCE_DBGFONT_FONTSIZE_DEFAULT          0
#define SCE_DBGFONT_FONTSIZE_LARGE            1

#define SCE_DBGFONT_PIXELFORMAT_A8B8G8R8      0

#define SCE_DBGFONT_ERROR_NOT_INITIALIZED     ((int)0x80570000u)
#define SCE_DBGFONT_ERROR_ALREADY_INITIALIZED ((int)0x80570001u)
#define SCE_DBGFONT_ERROR_INVALID_FONTSIZE    ((int)0x80570002u)
#define SCE_DBGFONT_ERROR_INVALID_PIXELFORMAT ((int)0x80570003u)
#define SCE_DBGFONT_ERROR_INVALID_BASE        ((int)0x80570004u)
#define SCE_DBGFONT_ERROR_BUFFER_FULL         ((int)0x80570005u)
#define SCE_DBGFONT_ERROR_INVALID_POINTER     ((int)0x80570006u)
#define SCE_DBGFONT_ERROR_INVALID_DIMENSION   ((int)0x80570007u)

typedef struct SceDbgFontConfig {
	SceInt32 fontSize;
} SceDbgFontConfig;

typedef struct SceDbgFontFrameBufInfo {
	void     *base;
	SceInt32  pitch;
	SceInt32  pixelFormat;
	SceInt32  width;
	SceInt32  height;
} SceDbgFontFrameBufInfo;

int sceDbgFontInit(const void *config);
int sceDbgFontExit(void);
int sceDbgFontPrint(int x, int y, SceUInt32 color, const char *str);
int sceDbgFontFlush(const void *fbInfo);

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_SCE_DBGFONT_H */
