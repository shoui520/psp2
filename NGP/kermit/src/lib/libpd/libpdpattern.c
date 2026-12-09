/*
 * NGP/kermit/src/lib/libpd/libpdpattern.c
 *
 * Factory LCD/OLED inspection test pattern generators:
 *   - SMPTE color bars (top 7 bars + bottom 6 bars)
 *   - Horizontal RGB smooth gradient (R / G / B 3-band)
 *   - Subpixel magenta/green checkerboard
 *   - Windowed contrast box (1/3 center inset)
 *   - Vertical 256-step grayscale ramp with black/white borders
 */

#include "libpd.h"

#define PD_DISP_ERROR_PARAM ((int)0x80EE5001)

int pdLibDrawDot(const PdDrawSurface *surf, const PdPoint *pt, SceUInt32 color);
int pdLibDrawRectFull(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 color);

static int calc_top_colorbar_rect(int barIdx, const int reso[2], PdPoint *p0, PdPoint *p1)
{
	int w, h, xEnd, yEnd;
	double barW;

	if (reso == SCE_NULL || p0 == SCE_NULL || p1 == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 57, "Parameter Error\n");
		return -1;
	}
	h = reso[0];
	w = reso[1];
	barW = (double)w * 0.1437;
	yEnd = (int)((double)h * 0.7316 - 1.0);
	xEnd = (int)(barW * (double)(barIdx + 1) - 1.0);
	if (yEnd >= h)
		yEnd = h - 1;
	if (xEnd >= w)
		xEnd = w - 1;
	p0->x = (int)(barW * (double)barIdx);
	p0->y = 0;
	p1->x = xEnd;
	p1->y = yEnd;
	return 0;
}

static int calc_bot_colorbar_rect(int barIdx, const int reso[2], PdPoint *p0, PdPoint *p1)
{
	int w, h, xEnd, yEnd;
	double barW;

	if (reso == SCE_NULL || p0 == SCE_NULL || p1 == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 83, "Parameter Error\n");
		return -1;
	}
	h = reso[0];
	w = reso[1];
	barW = (double)w * 0.1875;
	xEnd = (int)(barW * (double)(barIdx + 1) - 1.0);
	if (xEnd >= w)
		xEnd = w - 1;
	yEnd = (h <= w - 1) ? (h - 1) : (w - 1);
	p0->x = (int)(barW * (double)barIdx);
	p0->y = (int)((double)h * 0.7316);
	p1->x = xEnd;
	p1->y = yEnd;
	return 0;
}

int pdLibPatternColorBar(const PdDrawSurface *surf)
{
	static const SceUInt32 s_topColors[7] = {
		0x00FFFFFFu, 0x0000FFFFu, 0x00FFFF00u, 0x0000FF00u,
		0x00FF00FFu, 0x000000FFu, 0x00FF0000u,
	};
	static const SceUInt32 s_botColors[6] = {
		0x00808080u, 0x00FFFFFFu, 0x00C0C0C0u, 0x00000000u,
		0x00000000u, 0x00000000u,
	};
	int reso[2];
	int i, ret = 0;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 131, "Parameter Error\n");
		return -1;
	}
	reso[0] = (int)surf->height;
	reso[1] = (int)surf->width;
	PD_LOG_DBG("libpdpattern.c", 144, "reso = (%d, %d)\n", reso[1], reso[0]);

	for (i = 0; i < 7; ++i) {
		PdPoint p0, p1;
		calc_top_colorbar_rect(i, reso, &p0, &p1);
		PD_LOG_DBG("libpdpattern.c", 147, "Color[%d] (%d, %d)(%d,%d)\n",
		           i, (int)p0.x, (int)p0.y, (int)p1.x, (int)p1.y);
		ret = pdLibDrawRectFull(surf, &p0, &p1, s_topColors[i]);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 150, "pdLibDrawRectFull = 0x%08x\n", ret);
			return ret;
		}
	}

	for (i = 0; i < 6; ++i) {
		PdPoint p0, p1;
		calc_bot_colorbar_rect(i, reso, &p0, &p1);
		ret = pdLibDrawRectFull(surf, &p0, &p1, s_botColors[i]);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 159, "pdLibDrawRectFull = 0x%08x\n", ret);
			return ret;
		}
	}
	return ret;
}

int pdLibPatternRgbGradation(const PdDrawSurface *surf)
{
	int x, w, h, bandH, ret = -1;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 233, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	w = (int)surf->width;
	h = (int)surf->height;
	if (w <= 1)
		return -1;

	bandH = h / 3;
	for (x = 0; x < w; ++x) {
		PdPoint p0, p1;
		SceUInt32 val = (SceUInt32)((255 * x) / (w - 1));
		pdLibSetPoint(&p0, x, 0);
		pdLibSetPoint(&p1, x, bandH - 1);
		ret = pdLibDrawLine(surf, &p0, &p1, val);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 252, "pdLibDrawLine = 0x%08x\n", ret);
			return ret;
		}
	}
	for (x = 0; x < w; ++x) {
		PdPoint p0, p1;
		SceUInt32 val = (SceUInt32)((255 * x) / (w - 1));
		pdLibSetPoint(&p0, x, bandH);
		pdLibSetPoint(&p1, x, 2 * bandH - 1);
		ret = pdLibDrawLine(surf, &p0, &p1, val << 8);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 262, "pdLibDrawLine = 0x%08x\n", ret);
			return ret;
		}
	}
	for (x = 0; x < w; ++x) {
		PdPoint p0, p1;
		SceUInt32 val = (SceUInt32)((255 * x) / (w - 1));
		pdLibSetPoint(&p0, x, 2 * bandH);
		pdLibSetPoint(&p1, x, h - 1);
		ret = pdLibDrawLine(surf, &p0, &p1, val << 16);
		if (ret < 0) {
			PD_LOG_ERR("libpdpattern.c", 272, "pdLibDrawLine = 0x%08x\n", ret);
			return ret;
		}
	}
	return ret;
}

int pdLibPatternChecker(const PdDrawSurface *surf)
{
	int x, y, w, h, ret = -1;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 522, "Parameter Error\n");
		return -1;
	}
	w = (int)surf->width;
	h = (int)surf->height;
	if (w <= 0 || h <= 0 || (int)surf->pitch <= 0) {
		PD_LOG_ERR("libpdpattern.c", 538, "(%d,%d)\n", w, h);
		return -1;
	}

	for (y = 0; y < h; y += 2) {
		for (x = 0; x < w; x += 2) {
			PdPoint p00, p10, p01, p11;
			pdLibSetPoint(&p00, x,     y);
			pdLibSetPoint(&p10, x + 1, y);
			pdLibSetPoint(&p01, x,     y + 1);
			pdLibSetPoint(&p11, x + 1, y + 1);
			ret = pdLibDrawDot(surf, &p00, 0x00FF00FFu);
			if (ret < 0) { PD_LOG_ERR("libpdpattern.c", 551, "nResult = 0x%08x\n", ret); return ret; }
			ret = pdLibDrawDot(surf, &p10, 0x0000FF00u);
			if (ret < 0) { PD_LOG_ERR("libpdpattern.c", 556, "nResult = 0x%08x\n", ret); return ret; }
			ret = pdLibDrawDot(surf, &p01, 0x0000FF00u);
			if (ret < 0) { PD_LOG_ERR("libpdpattern.c", 561, "nResult = 0x%08x\n", ret); return ret; }
			ret = pdLibDrawDot(surf, &p11, 0x00FF00FFu);
			if (ret < 0) { PD_LOG_ERR("libpdpattern.c", 566, "nResult = 0x%08x\n", ret); return ret; }
		}
	}
	return ret;
}

int pdLibPatternWindow(const PdDrawSurface *surf, SceUInt32 bgColor, SceUInt32 fgColor)
{
	PdPoint p0, p1;
	int w, h;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 645, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	w = (int)surf->width;
	h = (int)surf->height;
	if (w <= 0 || h <= 0 || (int)surf->pitch <= 0)
		return -1;

	pdLibSetPoint(&p0, 0, 0);
	pdLibSetPoint(&p1, w, h);
	pdLibDrawRectFull(surf, &p0, &p1, bgColor);

	pdLibSetPoint(&p0, w / 3, h / 3);
	pdLibSetPoint(&p1, (2 * w) / 3, (2 * h) / 3);
	return pdLibDrawRectFull(surf, &p0, &p1, fgColor);
}

int pdLibPatternGrayGradation(const PdDrawSurface *surf)
{
	PdPoint p0, p1;
	int y, w, h, step = 0, ret;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpdpattern.c", 756, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	w = (int)surf->width;
	h = (int)surf->height;
	if (w <= 0 || h <= 0 || (int)surf->pitch <= 0)
		return PD_DISP_ERROR_PARAM;

	PD_LOG_DBG("libpdpattern.c", 768,
	           "attr->screenSize.nScreenWidth, attr->screenSize.nScreenHeight : %d, %d\n",
	           w, h);

	for (y = 16; y < h - 16; ++y) {
		SceUInt32 c = (SceUInt32)(0x00FFFFFF - 0x00010101 * step);
		pdLibSetPoint(&p0, 0, y);
		pdLibSetPoint(&p1, w - 1, y);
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

int pdLibDrawColorbar(const PdDrawSurface *surf) { return pdLibPatternColorBar(surf); }
int pdLibDrawVColorbar(const PdDrawSurface *surf) { return pdLibPatternRgbGradation(surf); }
int pdLibDrawChecker(const PdDrawSurface *surf) { return pdLibPatternChecker(surf); }
int pdLibDrawBorder(const PdDrawSurface *surf, SceUInt32 fg, SceUInt32 bg) { return pdLibPatternWindow(surf, bg, fg); }
int pdLibDrawGradation(const PdDrawSurface *surf) { return pdLibPatternGrayGradation(surf); }
int pdLibDrawSweep2(const PdDrawSurface *surf) { return pdLibPatternGrayGradation(surf); }
int pdLibDrawTestPattern(const PdDrawSurface *surf) { return pdLibPatternColorBar(surf); }

int pdLibPatternDraw(void *fb, int patternId, int subParam)
{
	PdDrawSurface surf;
	surf.fb     = fb;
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
