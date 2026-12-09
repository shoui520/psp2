/*
 * NGP/kermit/src/lib/libpd/libpdpattern.c
 *
 * Factory LCD/OLED inspection test pattern generators:
 *   - SMPTE color bars
 *   - Horizontal RGB smooth gradient (R / G / B 3-band)
 *   - Subpixel magenta/green checkerboard
 *   - Windowed contrast box (1/3 center inset)
 *   - Vertical 256-step grayscale ramp with black/white borders
 */

#include "libpd.h"

#define PD_DISP_ERROR_PARAM ((int)0x80EE5001)

typedef struct PdDispSurface {
	SceUInt32 *base;
	int        height;
	int        width;
	int        pitch;
} PdDispSurface;

typedef struct PdPoint {
	int x;
	int y;
} PdPoint;

PdPoint *pdLibSetPoint(PdPoint *pt, int x, int y);
int pdLibDrawDot(const PdDispSurface *surf, const PdPoint *pt, SceUInt32 color);
int pdLibDrawLine(const PdDispSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 color);
int pdLibDrawRectFull(const PdDispSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 color);

int pdLibPatternColorBar(const PdDispSurface *surf)
{
	static const SceUInt32 s_topColors[7] = {
		0x00FFFFFFu, 0x0000FFFFu, 0x00FFFF00u, 0x0000FF00u,
		0x00FF00FFu, 0x000000FFu, 0x00FF0000u,
	};
	static const SceUInt32 s_botColors[6] = {
		0x00808080u, 0x00FFFFFFu, 0x00C0C0C0u, 0x00000000u,
		0x00000000u, 0x00000000u,
	};
	int i, ret = 0;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 131, "Parameter Error\n");
		return -1;
	}

	PD_LOG_DBG("libpdpattern.c", 144, "reso = (%d, %d)\n", surf->width, surf->height);

	for (i = 0; i < 7; ++i) {
		PdPoint p0, p1;
		double barW = (double)surf->width * 0.1437;
		int yEnd = (int)((double)surf->height * 0.7316 - 1.0);
		int xEnd = (int)(barW * (double)(i + 1) - 1.0);
		if (yEnd >= surf->height) yEnd = surf->height - 1;
		if (xEnd >= surf->width)  xEnd = surf->width - 1;
		p0.x = (int)(barW * (double)i);
		p0.y = 0;
		p1.x = xEnd;
		p1.y = yEnd;
		PD_LOG_DBG("libpdpattern.c", 147, "Color[%d] (%d, %d)(%d,%d)\n", i, p0.x, p0.y, p1.x, p1.y);
		ret = pdLibDrawRectFull(surf, &p0, &p1, s_topColors[i]);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 150, "pdLibDrawRectFull = 0x%08x\n", ret);
			return ret;
		}
	}

	for (i = 0; i < 6; ++i) {
		PdPoint p0, p1;
		double barW = (double)surf->width * 0.1875;
		int xEnd = (int)(barW * (double)(i + 1) - 1.0);
		if (xEnd >= surf->width) xEnd = surf->width - 1;
		p0.x = (int)(barW * (double)i);
		p0.y = (int)((double)surf->height * 0.7316);
		p1.x = xEnd;
		p1.y = (surf->height <= surf->width - 1) ? (surf->height - 1) : (surf->width - 1);
		ret = pdLibDrawRectFull(surf, &p0, &p1, s_botColors[i]);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 159, "pdLibDrawRectFull = 0x%08x\n", ret);
			return ret;
		}
	}
	return ret;
}

int pdLibPatternRgbGradation(const PdDispSurface *surf)
{
	int x, ret = -1;
	int bandH;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 233, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	if (surf->width <= 1)
		return -1;

	bandH = surf->height / 3;

	for (x = 0; x < surf->width; ++x) {
		PdPoint p0, p1;
		SceUInt32 val = (SceUInt32)((255 * x) / (surf->width - 1));
		pdLibSetPoint(&p0, x, 0);
		pdLibSetPoint(&p1, x, bandH - 1);
		ret = pdLibDrawLine(surf, &p0, &p1, val);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 252, "pdLibDrawLine = 0x%08x\n", ret);
			return ret;
		}
	}

	for (x = 0; x < surf->width; ++x) {
		PdPoint p0, p1;
		SceUInt32 val = (SceUInt32)((255 * x) / (surf->width - 1));
		pdLibSetPoint(&p0, x, bandH);
		pdLibSetPoint(&p1, x, 2 * bandH - 1);
		ret = pdLibDrawLine(surf, &p0, &p1, val << 8);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 262, "pdLibDrawLine = 0x%08x\n", ret);
			return ret;
		}
	}

	for (x = 0; x < surf->width; ++x) {
		PdPoint p0, p1;
		SceUInt32 val = (SceUInt32)((255 * x) / (surf->width - 1));
		pdLibSetPoint(&p0, x, 2 * bandH);
		pdLibSetPoint(&p1, x, surf->height - 1);
		ret = pdLibDrawLine(surf, &p0, &p1, val << 16);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 272, "pdLibDrawLine = 0x%08x\n", ret);
			return ret;
		}
	}
	return ret;
}

int pdLibPatternChecker(const PdDispSurface *surf)
{
	int x, y, ret = 0;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 522, "Parameter Error\n");
		return -1;
	}
	if (surf->width <= 0 || surf->height <= 0 || surf->pitch <= 0) {
		PD_LOG_ERR("libpdpattern.c", 538, "(%d,%d)\n", surf->width, surf->height);
		return -1;
	}

	for (y = 0; y < surf->height; y += 2) {
		for (x = 0; x < surf->width; x += 2) {
			PdPoint p00, p10, p01, p11;
			pdLibSetPoint(&p00, x,     y);
			pdLibSetPoint(&p10, x + 1, y);
			pdLibSetPoint(&p01, x,     y + 1);
			pdLibSetPoint(&p11, x + 1, y + 1);
			if ((ret = pdLibDrawDot(surf, &p00, 0x00FF00FFu)) < 0) return ret;
			if ((ret = pdLibDrawDot(surf, &p10, 0x0000FF00u)) < 0) return ret;
			if ((ret = pdLibDrawDot(surf, &p01, 0x0000FF00u)) < 0) return ret;
			if ((ret = pdLibDrawDot(surf, &p11, 0x00FF00FFu)) < 0) return ret;
		}
	}
	return ret;
}

int pdLibPatternWindow(const PdDispSurface *surf, SceUInt32 bgColor, SceUInt32 fgColor)
{
	PdPoint p0, p1;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 645, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	if (surf->width <= 0 || surf->height <= 0 || surf->pitch <= 0)
		return -1;

	pdLibSetPoint(&p0, 0, 0);
	pdLibSetPoint(&p1, surf->width, surf->height);
	pdLibDrawRectFull(surf, &p0, &p1, bgColor);

	pdLibSetPoint(&p0, surf->width / 3, surf->height / 3);
	pdLibSetPoint(&p1, (2 * surf->width) / 3, (2 * surf->height) / 3);
	return pdLibDrawRectFull(surf, &p0, &p1, fgColor);
}

int pdLibPatternGrayGradation(const PdDispSurface *surf)
{
	PdPoint p0, p1;
	int y, step = 0, ret;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 756, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	if (surf->width <= 0 || surf->height <= 0 || surf->pitch <= 0)
		return PD_DISP_ERROR_PARAM;

	PD_LOG_DBG("libpdpattern.c", 768,
	           "attr->screenSize.nScreenWidth, attr->screenSize.nScreenHeight : %d, %d\n",
	           surf->width, surf->height);

	for (y = 16; y < surf->height - 16; ++y) {
		SceUInt32 c = (SceUInt32)(0x00FFFFFF - 0x00010101 * step);
		pdLibSetPoint(&p0, 0, y);
		pdLibSetPoint(&p1, surf->width - 1, y);
		ret = pdLibDrawLine(surf, &p0, &p1, c);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 778, "pdLibDrawLine : 0x%08x\n", ret);
			return ret;
		}
		if ((y & 1) != 0)
			++step;
	}

	pdLibSetPoint(&p0, 0, 0);
	pdLibSetPoint(&p1, 959, 15);
	ret = pdLibDrawRectFull(surf, &p0, &p1, 0x00000000u);
	if (ret < 0) {
		PD_LOG_ERR("libpdpattern.c", 793, "pdLibDrawRectFull : 0x%08x\n", ret);
		return ret;
	}

	pdLibSetPoint(&p0, 0, 528);
	pdLibSetPoint(&p1, 959, 543);
	ret = pdLibDrawRectFull(surf, &p0, &p1, 0x00FFFFFFu);
	if (ret < 0)
		PD_LOG_ERR("libpdpattern.c", 802, "pdLibDrawRectFull : 0x%08x\n", ret);
	return ret;
}

int pdLibPatternDraw(void *fb, int patternId, int subParam)
{
	PdDispSurface surf;
	surf.base   = (SceUInt32 *)fb;
	surf.width  = 960;
	surf.height = 544;
	surf.pitch  = 960;

	switch (patternId) {
	case 0: return pdLibPatternColorBar(&surf);
	case 1: return pdLibPatternRgbGradation(&surf);
	case 2: return pdLibPatternChecker(&surf);
	case 3: return pdLibPatternWindow(&surf, 0x00000000u, (SceUInt32)subParam);
	case 4: return pdLibPatternGrayGradation(&surf);
	default: return PD_DISP_ERROR_PARAM;
	}
}
