/*
 * NGP/kermit/src/lib/dbgfont/dbgfont.c
 *
 * Self-contained debug font renderer (sceDbgFontInit / Term / Print / Flush)
 * matching factTest_3.50_sdk400_base.elf (0x810b9df8..0x810ba27a).
 */

#include "libpd.h"

#define DBGFONT_MAX_GLYPHS       4096
#define DBGFONT_ERR_NOT_INIT     ((int)0x80570000u)
#define DBGFONT_ERR_ALREADY_INIT ((int)0x80570001u)
#define DBGFONT_ERR_INVALID_SIZE ((int)0x80570002u)
#define DBGFONT_ERR_INVALID_FMT  ((int)0x80570003u)
#define DBGFONT_ERR_INVALID_BASE ((int)0x80570004u)
#define DBGFONT_ERR_BUFFER_FULL  ((int)0x80570005u)
#define DBGFONT_ERR_INVALID_PTR  ((int)0x80570006u)
#define DBGFONT_ERR_INVALID_DIM  ((int)0x80570007u)

typedef struct DbgFontGlyphEntry {
	int       x;
	int       y;
	SceUInt32 color;
	SceUInt8  glyphIdx;
	SceUInt8  pad[3];
} DbgFontGlyphEntry;

typedef struct DbgFontFbInfo {
	void      *base;
	SceInt32   pitch;
	SceInt32   pixelFormat;
	SceInt32   width;
	SceInt32   height;
} DbgFontFbInfo;

static DbgFontGlyphEntry s_glyphs[DBGFONT_MAX_GLYPHS];
static int    s_glyphCount   = 0;
static int    s_fontSize     = 8;
static SceUID s_dbgFontMutex = -1;
static int    s_dbgFontInit  = 0;

int sceDbgFontInit(void *opt)
{
	int sizeMode;
	SceUID mtx;

	if (opt == SCE_NULL)
		return DBGFONT_ERR_INVALID_PTR;
	if (s_dbgFontInit != 0)
		return DBGFONT_ERR_ALREADY_INIT;

	sizeMode = *(const int *)opt;
	s_glyphCount = 0;
	if (sizeMode == 0) {
		s_fontSize = 8;
	} else if (sizeMode == 1) {
		s_fontSize = 16;
	} else {
		return DBGFONT_ERR_INVALID_SIZE;
	}

	s_dbgFontMutex = -1;
	mtx = sceKernelCreateMutex("SceDbgFontMutex", 0x2000u, 0, SCE_NULL);
	if (mtx < 0)
		return mtx;

	s_dbgFontMutex = mtx;
	s_dbgFontInit = 1;
	return 0;
}

int sceDbgFontTerm(void)
{
	int ret;

	s_glyphCount = 0;
	s_fontSize = 8;
	if (s_dbgFontInit == 0)
		return DBGFONT_ERR_NOT_INIT;

	ret = sceKernelDeleteMutex(s_dbgFontMutex);
	if (ret >= 0) {
		s_dbgFontInit = 0;
		s_dbgFontMutex = -1;
		return 0;
	}
	return ret;
}

int sceDbgFontPrint(int x, int y, SceUInt32 color, const char *str)
{
	const unsigned char *p;
	SceUInt32 nonNewline = 0;
	int curX, curY, count;
	int ret;

	if (str == SCE_NULL)
		return DBGFONT_ERR_INVALID_PTR;
	if (s_dbgFontInit == 0)
		return DBGFONT_ERR_NOT_INIT;

	for (p = (const unsigned char *)str; *p != '\0'; p++) {
		if (*p != '\n')
			nonNewline++;
	}
	if (nonNewline > DBGFONT_MAX_GLYPHS || (SceUInt32)s_glyphCount >= DBGFONT_MAX_GLYPHS)
		return DBGFONT_ERR_BUFFER_FULL;

	ret = sceKernelLockMutex(s_dbgFontMutex, 1, SCE_NULL);
	if (ret < 0)
		return ret;

	curX = x;
	curY = y;
	count = s_glyphCount;
	for (p = (const unsigned char *)str; *p != '\0'; p++) {
		if (*p == '\n') {
			curY += s_fontSize;
			curX = x;
		} else {
			if (count >= DBGFONT_MAX_GLYPHS)
				break;
			s_glyphs[count].x = curX;
			s_glyphs[count].y = curY;
			s_glyphs[count].color = color;
			s_glyphs[count].glyphIdx = (SceUInt8)(*p - 32);
			count++;
			curX += s_fontSize;
		}
	}
	s_glyphCount = count;

	ret = sceKernelUnlockMutex(s_dbgFontMutex, 1);
	if (ret < 0)
		return ret;
	return count;
}

int sceDbgFontFlush(const void *fbInfo)
{
	const DbgFontFbInfo *fb = (const DbgFontFbInfo *)fbInfo;
	int i, ret;
	char chBuf[2];

	if (fb == SCE_NULL)
		return DBGFONT_ERR_INVALID_PTR;
	if (s_dbgFontInit == 0)
		return DBGFONT_ERR_NOT_INIT;
	if (fb->base == SCE_NULL)
		return DBGFONT_ERR_INVALID_BASE;
	if (fb->width <= 0 || fb->height <= 0 || fb->pitch <= 0)
		return DBGFONT_ERR_INVALID_DIM;
	if (fb->pixelFormat != 0)
		return DBGFONT_ERR_INVALID_FMT;
	if (s_glyphCount == 0)
		return 0;

	ret = sceKernelLockMutex(s_dbgFontMutex, 1, SCE_NULL);
	if (ret < 0)
		return ret;

	chBuf[1] = '\0';
	for (i = 0; i < s_glyphCount; i++) {
		int gx = s_glyphs[i].x;
		int gy = s_glyphs[i].y;
		if (gx >= 0 && gy >= 0 && gx + s_fontSize <= fb->width && gy + s_fontSize <= fb->height) {
			chBuf[0] = (char)(s_glyphs[i].glyphIdx + 32);
			pdLibFontDrawString(fb->base, gx, gy, s_glyphs[i].color, chBuf);
		}
	}
	s_glyphCount = 0;

	ret = sceKernelUnlockMutex(s_dbgFontMutex, 1);
	return (ret < 0) ? ret : 0;
}
