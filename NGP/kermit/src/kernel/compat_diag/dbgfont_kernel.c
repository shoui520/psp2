/*
 * Lib-PSP2libdbgfont (kernel debug font renderer linked into compat_diag.skprx)
 * Mirrors 0x810009e8..0x81000da2 and 8x8 ASCII bitmap 0x810727a8..0x81072ab0.
 */

#include "compat_diag.h"

typedef struct SceDbgFontGlyph {
	int      x;
	int      y;
	uint32_t color;
	int8_t   code;
	uint8_t  pad[3];
} SceDbgFontGlyph;

static int             g_dbgFontSize;
static SceDbgFontGlyph g_dbgFontQueue[SCE_DBGFONT_MAX_GLYPHS];
static int             g_dbgFontCount;
static SceUID          g_dbgFontMutex;
static int             g_dbgFontInitialized;

/* Exact Sony Lib-PSP2libdbgfont 8x8 bitmap (ASCII 0x20..0x7F + sentinel, 194 u32 words) */
static const uint32_t g_dbgFontBitmap[194] = {
	0x00000000U, 0x00000000U, 0x10101010U, 0x00100000U, 0x00282828U, 0x00000000U,
	0x287C2828U, 0x0028287CU, 0x38147810U, 0x00103C50U, 0x10204C0CU, 0x00606408U,
	0x08141408U, 0x00582454U, 0x00102040U, 0x00000000U, 0x10102040U, 0x00402010U,
	0x10100804U, 0x00040810U, 0x10385410U, 0x00105438U, 0x7C101000U, 0x00001010U,
	0x00000000U, 0x08101000U, 0x7C000000U, 0x00000000U, 0x00000000U, 0x00181800U,
	0x10204000U, 0x00000408U, 0x54644438U, 0x0038444CU, 0x10141810U, 0x007C1010U,
	0x20404438U, 0x007C0418U, 0x30404438U, 0x00384440U, 0x24283020U, 0x0020207CU,
	0x403C047CU, 0x00384440U, 0x3C040830U, 0x00384444U, 0x1020447CU, 0x00101010U,
	0x38444438U, 0x00384444U, 0x78444438U, 0x00182040U, 0x00100000U, 0x00001000U,
	0x00100000U, 0x08101000U, 0x0C183060U, 0x00603018U, 0x007C0000U, 0x0000007CU,
	0x6030180CU, 0x000C1830U, 0x20404438U, 0x00100010U, 0x54744438U, 0x00380474U,
	0x44442810U, 0x0044447CU, 0x3C48483CU, 0x003C4848U, 0x04044830U, 0x00304804U,
	0x4848281CU, 0x001C2848U, 0x3C04047CU, 0x007C0404U, 0x3C04047CU, 0x00040404U,
	0x74044438U, 0x00384444U, 0x7C444444U, 0x00444444U, 0x10101038U, 0x00381010U,
	0x20202070U, 0x00182420U, 0x0C142444U, 0x00442414U, 0x04040404U, 0x007C0404U,
	0x54546C44U, 0x00444444U, 0x544C4C44U, 0x00446464U, 0x44444438U, 0x00384444U,
	0x3C44443CU, 0x00040404U, 0x44444438U, 0x00582454U, 0x3C44443CU, 0x00442414U,
	0x38044438U, 0x00384440U, 0x1010107CU, 0x00101010U, 0x44444444U, 0x00384444U,
	0x44444444U, 0x00102828U, 0x54444444U, 0x00446C54U, 0x10284444U, 0x00444428U,
	0x38444444U, 0x00101010U, 0x1020407CU, 0x007C0408U, 0x10101070U, 0x00701010U,
	0x10080400U, 0x00004020U, 0x1010101CU, 0x001C1010U, 0x00442810U, 0x00000000U,
	0x00000000U, 0x007C0000U, 0x00100804U, 0x00000000U, 0x40380000U, 0x00784478U,
	0x4C340404U, 0x00344C44U, 0x44380000U, 0x00384404U, 0x64584040U, 0x00586444U,
	0x44380000U, 0x0038047CU, 0x7C105020U, 0x00101010U, 0x64580000U, 0x38405864U,
	0x4C340404U, 0x00444444U, 0x10180010U, 0x00381010U, 0x10180010U, 0x0C121010U,
	0x14240404U, 0x0024140CU, 0x10101018U, 0x00381010U, 0x542C0000U, 0x00545454U,
	0x4C340000U, 0x00444444U, 0x44380000U, 0x00384444U, 0x4C340000U, 0x0404344CU,
	0x64580000U, 0x40405864U, 0x4C340000U, 0x00040404U, 0x04780000U, 0x003C403CU,
	0x083C0808U, 0x00304808U, 0x24240000U, 0x00582424U, 0x44440000U, 0x00102844U,
	0x54440000U, 0x00285454U, 0x28440000U, 0x00442810U, 0x44440000U, 0x38405864U,
	0x207C0000U, 0x007C0810U, 0x04080830U, 0x00300808U, 0x10101010U, 0x00101010U,
	0x2010100CU, 0x000C1010U, 0x0000007CU, 0x00000000U, 0x00000000U, 0x00000000U,
	0x00000000U, 0x00000000U,
};

int sceDbgFontInit(const SceDbgFontConfig *cfg)
{
	SceUID mtx;

	if (cfg == NULL)
		return SCE_DBGFONT_ERROR_INVALID_ARG;
	if (g_dbgFontInitialized != 0)
		return SCE_DBGFONT_ERROR_ALREADY_INIT;

	g_dbgFontCount = 0;
	if (cfg->mode == SCE_DBGFONT_MODE_8X8) {
		g_dbgFontSize = 8;
	} else if (cfg->mode == SCE_DBGFONT_MODE_16X16) {
		g_dbgFontSize = 16;
	} else {
		return SCE_DBGFONT_ERROR_INVALID_MODE;
	}

	g_dbgFontMutex = -1;
	mtx = sceKernelCreateMutex("SceDbgFontMutex", 0x2000U, 0, NULL);
	if (mtx < 0)
		return mtx;

	g_dbgFontMutex = mtx;
	g_dbgFontInitialized = 1;
	return 0;
}

int sceDbgFontExit(void)
{
	int ret;

	g_dbgFontCount = 0;
	g_dbgFontSize = 8;
	ret = sceKernelDeleteMutex(g_dbgFontMutex);
	if (ret < 0)
		return ret;

	g_dbgFontMutex = -1;
	g_dbgFontInitialized = 0;
	return 0;
}

int sceDbgFontPrint(int x, int y, uint32_t color, const char *str)
{
	const char *p;
	uint32_t printable = 0U;
	int count;
	int curX;
	int curY;
	int ret;

	if (str == NULL)
		return SCE_DBGFONT_ERROR_INVALID_ARG;
	if (g_dbgFontInitialized == 0)
		return SCE_DBGFONT_ERROR_NOT_INITIALIZED;

	for (p = str; *p != '\0'; p++) {
		if (*p != '\n')
			printable++;
	}

	count = g_dbgFontCount;
	if ((uint32_t)count >= SCE_DBGFONT_MAX_GLYPHS ||
	    printable > SCE_DBGFONT_MAX_GLYPHS) {
		return SCE_DBGFONT_ERROR_QUEUE_FULL;
	}

	ret = sceKernelLockMutex(g_dbgFontMutex, 1, NULL);
	if (ret < 0)
		return ret;

	curX = x;
	curY = y;
	for (p = str; *p != '\0'; p++) {
		signed char ch = (signed char)*p;
		if (ch == '\n') {
			curY += g_dbgFontSize;
			curX = x;
			continue;
		}
		g_dbgFontQueue[count].x = curX;
		g_dbgFontQueue[count].y = curY;
		g_dbgFontQueue[count].color = color;
		g_dbgFontQueue[count].code = (int8_t)(ch - 0x20);
		count++;
		curX += g_dbgFontSize;
		if (count == SCE_DBGFONT_MAX_GLYPHS)
			break;
	}

	g_dbgFontCount = count;
	ret = sceKernelUnlockMutex(g_dbgFontMutex, 1);
	if (ret < 0)
		return ret;
	return count;
}

int sceDbgFontFlush(const SceDbgFontFbInfo *fb)
{
	uint32_t *pixels;
	int fontSize;
	int halfSize;
	int i;
	int ret;

	if (fb == NULL)
		return SCE_DBGFONT_ERROR_INVALID_ARG;
	if (g_dbgFontInitialized == 0)
		return SCE_DBGFONT_ERROR_NOT_INITIALIZED;
	if (fb->base == NULL)
		return SCE_DBGFONT_ERROR_INVALID_FB;
	if (fb->width <= 0 || fb->height <= 0 || fb->pitch <= 0)
		return SCE_DBGFONT_ERROR_INVALID_DIM;
	if (fb->format != 0)
		return SCE_DBGFONT_ERROR_INVALID_FORMAT;

	if (g_dbgFontCount == 0)
		return 0;

	ret = sceKernelLockMutex(g_dbgFontMutex, 1, NULL);
	if (ret < 0)
		return ret;

	pixels = (uint32_t *)fb->base;
	fontSize = g_dbgFontSize;
	halfSize = fontSize / 2;

	for (i = 0; i < g_dbgFontCount; i++) {
		const SceDbgFontGlyph *g = &g_dbgFontQueue[i];
		uint32_t bits = 0U;
		uint32_t mask = 0U;
		int row;
		int col;
		int baseIdx;

		if (g->y < 0 || g->x < 0 ||
		    g->y + fontSize > fb->height ||
		    g->x + fontSize > fb->width) {
			continue;
		}

		baseIdx = (int)g->code * 2;
		for (row = 0; row < fontSize; row++) {
			if (row == 0) {
				bits = g_dbgFontBitmap[baseIdx];
				mask = 1U;
			} else if (row == halfSize) {
				bits = g_dbgFontBitmap[baseIdx + 1];
				mask = 1U;
			}

			for (col = 0; col < fontSize; col++) {
				int px = g->x + col;
				int py = g->y + row;

				if (fontSize == 8) {
					if ((bits & mask) != 0U)
						pixels[py * fb->pitch + px] = g->color;
					mask <<= 1;
				} else {
					if ((bits & mask) != 0U) {
						pixels[py * fb->pitch + px] = g->color;
						pixels[(py + 1) * fb->pitch + px] = g->color;
					}
					if ((row % 2) == 1 && (col % 2) == 1)
						mask <<= 1;
				}
			}
		}
	}

	g_dbgFontCount = 0;
	ret = sceKernelUnlockMutex(g_dbgFontMutex, 1);
	if (ret < 0)
		return ret;
	return 0;
}
