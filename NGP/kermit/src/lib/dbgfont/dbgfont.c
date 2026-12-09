/*
 * NGP/kermit/src/lib/dbgfont/dbgfont.c
 *
 * Self-contained Sony PSP2 debug font library (Lib-PSP2libdbgfont):
 *   sceDbgFontInit / sceDbgFontExit / sceDbgFontPrint / sceDbgFontFlush
 * Matching battCheck_3.650.011.elf (0x81000d3c..0x810011be) and
 * factTest_3.50_sdk400_base.elf (0x810b9df8..0x810ba27a).
 */

#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_dbgfont.h"

#define DBGFONT_MAX_GLYPHS 4096

typedef struct DbgFontGlyphEntry {
	SceInt32  x;
	SceInt32  y;
	SceUInt32 color;
	SceInt8   glyphIdx;
	SceUInt8  pad[3];
} DbgFontGlyphEntry;

static const char s_dbgFontLibId[] __attribute__((used)) = "Lib-PSP2libdbgfont  ....";

/* Authentic Sony 8x8 ASCII glyph bitmap table (0x20..0x7F, 96 glyphs x 8 bytes) */
static const SceUInt32 s_fontBitmap[96 * 2] = {
	0x00000000u, 0x00000000u, 0x10101010u, 0x00100000u, /* ' ', '!' */
	0x00282828u, 0x00000000u, 0x287C2828u, 0x0028287Cu, /* '"', '#' */
	0x38147810u, 0x00103C50u, 0x10204C0Cu, 0x00606408u, /* '$', '%' */
	0x08141408u, 0x00582454u, 0x00102040u, 0x00000000u, /* '&', ''' */
	0x10102040u, 0x00402010u, 0x10100804u, 0x00040810u, /* '(', ')' */
	0x10385410u, 0x00105438u, 0x7C101000u, 0x00001010u, /* 'asterisk', '+' */
	0x00000000u, 0x08101000u, 0x7C000000u, 0x00000000u, /* ',', '-' */
	0x00000000u, 0x00181800u, 0x10204000u, 0x00000408u, /* '.', '/' */
	0x54644438u, 0x0038444Cu, 0x10141810u, 0x007C1010u, /* '0', '1' */
	0x20404438u, 0x007C0418u, 0x30404438u, 0x00384440u, /* '2', '3' */
	0x24283020u, 0x0020207Cu, 0x403C047Cu, 0x00384440u, /* '4', '5' */
	0x3C040830u, 0x00384444u, 0x1020447Cu, 0x00101010u, /* '6', '7' */
	0x38444438u, 0x00384444u, 0x78444438u, 0x00182040u, /* '8', '9' */
	0x00100000u, 0x00001000u, 0x00100000u, 0x08101000u, /* ':', ';' */
	0x0C183060u, 0x00603018u, 0x007C0000u, 0x0000007Cu, /* '<', '=' */
	0x6030180Cu, 0x000C1830u, 0x20404438u, 0x00100010u, /* '>', '?' */
	0x54744438u, 0x00380474u, 0x44442810u, 0x0044447Cu, /* '@', 'A' */
	0x3C48483Cu, 0x003C4848u, 0x04044830u, 0x00304804u, /* 'B', 'C' */
	0x4848281Cu, 0x001C2848u, 0x3C04047Cu, 0x007C0404u, /* 'D', 'E' */
	0x3C04047Cu, 0x00040404u, 0x74044438u, 0x00384444u, /* 'F', 'G' */
	0x7C444444u, 0x00444444u, 0x10101038u, 0x00381010u, /* 'H', 'I' */
	0x20202070u, 0x00182420u, 0x0C142444u, 0x00442414u, /* 'J', 'K' */
	0x04040404u, 0x007C0404u, 0x54546C44u, 0x00444444u, /* 'L', 'M' */
	0x544C4C44u, 0x00446464u, 0x44444438u, 0x00384444u, /* 'N', 'O' */
	0x3C44443Cu, 0x00040404u, 0x44444438u, 0x00582454u, /* 'P', 'Q' */
	0x3C44443Cu, 0x00442414u, 0x38044438u, 0x00384440u, /* 'R', 'S' */
	0x1010107Cu, 0x00101010u, 0x44444444u, 0x00384444u, /* 'T', 'U' */
	0x44444444u, 0x00102828u, 0x54444444u, 0x00446C54u, /* 'V', 'W' */
	0x10284444u, 0x00444428u, 0x38444444u, 0x00101010u, /* 'X', 'Y' */
	0x1020407Cu, 0x007C0408u, 0x10101070u, 0x00701010u, /* 'Z', '[' */
	0x10080400u, 0x00004020u, 0x1010101Cu, 0x001C1010u, /* 'backslash', ']' */
	0x00442810u, 0x00000000u, 0x00000000u, 0x007C0000u, /* '^', '_' */
	0x00100804u, 0x00000000u, 0x40380000u, 0x00784478u, /* '`', 'a' */
	0x4C340404u, 0x00344C44u, 0x44380000u, 0x00384404u, /* 'b', 'c' */
	0x64584040u, 0x00586444u, 0x44380000u, 0x0038047Cu, /* 'd', 'e' */
	0x7C105020u, 0x00101010u, 0x64580000u, 0x38405864u, /* 'f', 'g' */
	0x4C340404u, 0x00444444u, 0x10180010u, 0x00381010u, /* 'h', 'i' */
	0x10180010u, 0x0C121010u, 0x14240404u, 0x0024140Cu, /* 'j', 'k' */
	0x10101018u, 0x00381010u, 0x542C0000u, 0x00545454u, /* 'l', 'm' */
	0x4C340000u, 0x00444444u, 0x44380000u, 0x00384444u, /* 'n', 'o' */
	0x4C340000u, 0x0404344Cu, 0x64580000u, 0x40405864u, /* 'p', 'q' */
	0x4C340000u, 0x00040404u, 0x04780000u, 0x003C403Cu, /* 'r', 's' */
	0x083C0808u, 0x00304808u, 0x24240000u, 0x00582424u, /* 't', 'u' */
	0x44440000u, 0x00102844u, 0x54440000u, 0x00285454u, /* 'v', 'w' */
	0x28440000u, 0x00442810u, 0x44440000u, 0x38405864u, /* 'x', 'y' */
	0x207C0000u, 0x007C0810u, 0x04080830u, 0x00300808u, /* 'z', '{' */
	0x10101010u, 0x00101010u, 0x2010100Cu, 0x000C1010u, /* '|', '}' */
	0x0000007Cu, 0x00000000u, 0x00000000u, 0x00000000u, /* '~', 'DEL' */
};

static SceInt32          s_fontSize = 8;
static DbgFontGlyphEntry s_glyphs[DBGFONT_MAX_GLYPHS];
static SceInt32          s_glyphCount = 0;
static SceUID            s_dbgFontMutex = -1;
static SceInt32          s_dbgFontInit = 0;

int sceDbgFontInit(const void *config)
{
	const SceDbgFontConfig *cfg = (const SceDbgFontConfig *)config;
	SceUID mtx;

	if (cfg == SCE_NULL)
		return SCE_DBGFONT_ERROR_INVALID_POINTER;
	if (s_dbgFontInit != 0)
		return SCE_DBGFONT_ERROR_ALREADY_INITIALIZED;

	s_glyphCount = 0;
	if (cfg->fontSize == SCE_DBGFONT_FONTSIZE_DEFAULT) {
		s_fontSize = 8;
	} else if (cfg->fontSize == SCE_DBGFONT_FONTSIZE_LARGE) {
		s_fontSize = 16;
	} else {
		return SCE_DBGFONT_ERROR_INVALID_FONTSIZE;
	}

	s_dbgFontMutex = -1;
	mtx = sceKernelCreateMutex("SceDbgFontMutex", 0x2000u, 0, SCE_NULL);
	if (mtx < 0)
		return mtx;

	s_dbgFontMutex = mtx;
	s_dbgFontInit = 1;
	return SCE_OK;
}

int sceDbgFontExit(void)
{
	int ret;

	s_glyphCount = 0;
	s_fontSize = 8;
	if (s_dbgFontInit == 0)
		return SCE_DBGFONT_ERROR_NOT_INITIALIZED;

	ret = sceKernelDeleteMutex(s_dbgFontMutex);
	if (ret >= 0) {
		s_dbgFontInit = 0;
		s_dbgFontMutex = -1;
		return SCE_OK;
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
		return SCE_DBGFONT_ERROR_INVALID_POINTER;
	if (s_dbgFontInit == 0)
		return SCE_DBGFONT_ERROR_NOT_INITIALIZED;

	for (p = (const unsigned char *)str; *p != '\0'; p++) {
		if (*p != '\n')
			nonNewline++;
	}
	if (nonNewline > DBGFONT_MAX_GLYPHS || (SceUInt32)s_glyphCount >= DBGFONT_MAX_GLYPHS)
		return SCE_DBGFONT_ERROR_BUFFER_FULL;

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
			s_glyphs[count].glyphIdx = (SceInt8)(*p - 32);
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
	const SceDbgFontFrameBufInfo *fb = (const SceDbgFontFrameBufInfo *)fbInfo;
	SceUInt32 *fb32;
	SceInt32 fontSize, halfSize, pitch;
	int i, count, ret;

	if (fb == SCE_NULL)
		return SCE_DBGFONT_ERROR_INVALID_POINTER;
	if (s_dbgFontInit == 0)
		return SCE_DBGFONT_ERROR_NOT_INITIALIZED;
	if (fb->base == SCE_NULL)
		return SCE_DBGFONT_ERROR_INVALID_BASE;
	if (fb->width <= 0 || fb->height <= 0 || fb->pitch <= 0)
		return SCE_DBGFONT_ERROR_INVALID_DIMENSION;
	if (fb->pixelFormat != SCE_DBGFONT_PIXELFORMAT_A8B8G8R8)
		return SCE_DBGFONT_ERROR_INVALID_PIXELFORMAT;

	count = s_glyphCount;
	if (count == 0)
		return SCE_OK;

	ret = sceKernelLockMutex(s_dbgFontMutex, 1, SCE_NULL);
	if (ret < 0)
		return ret;

	fb32 = (SceUInt32 *)fb->base;
	fontSize = s_fontSize;
	halfSize = fontSize / 2;
	pitch = fb->pitch;

	for (i = 0; i < count; i++) {
		SceInt32 gx = s_glyphs[i].x;
		SceInt32 gy = s_glyphs[i].y;
		SceUInt32 color = s_glyphs[i].color;
		SceInt32 idx = s_glyphs[i].glyphIdx;
		SceUInt32 mask = 0;
		SceUInt32 bits = 0;
		SceInt32 row, col;

		if (gx < 0 || gy < 0 || gx + fontSize > fb->width || gy + fontSize > fb->height)
			continue;
		if (idx < 0 || idx >= 96)
			continue;

		for (row = 0; row < fontSize; row++) {
			if (row == 0) {
				mask = 1u;
				bits = s_fontBitmap[idx * 2];
			} else if (row == halfSize) {
				mask = 1u;
				bits = s_fontBitmap[idx * 2 + 1];
			}

			if (fontSize == 8) {
				SceUInt32 *dst = &fb32[(gy + row) * pitch + gx];
				for (col = 0; col < 8; col++) {
					if ((bits & mask) != 0)
						dst[col] = color;
					mask <<= 1;
				}
			} else {
				SceUInt32 *dst0 = &fb32[(gy + row) * pitch + gx];
				SceUInt32 *dst1 = &fb32[(gy + row + 1) * pitch + gx];
				for (col = 0; col < fontSize; col++) {
					if ((bits & mask) != 0) {
						dst0[col] = color;
						dst1[col] = color;
					}
					if ((row % 2) == 1 && (col % 2) == 1)
						mask <<= 1;
				}
			}
		}
	}

	s_glyphCount = 0;
	ret = sceKernelUnlockMutex(s_dbgFontMutex, 1);
	return (ret < 0) ? ret : SCE_OK;
}
