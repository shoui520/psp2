/*
 * NGP/kermit/src/lib/libpd/libpddisp.c
 *
 * Factory display and software 2D drawing primitives (dot, Bresenham line,
 * rectangle outline/fill, midpoint circle outline/fill, screen fill, 24-bit
 * BMP loader) plus ScePdDisplay head and output mode control.
 */

#include "libpd.h"

#define PD_DISP_ERROR_PARAM   ((int)0x80EE5001)

typedef struct PdScreenSize {
	int height;
	int width;
	int pitch;
} PdScreenSize;

static int s_screenPitch  = 960;
static int s_screenWidth  = 960;
static int s_screenHeight = 544;
static SceUInt32 s_dispDriverInfo = 0;
static SceUInt8  s_bmpReadBuf[0x20000];

int pdLibDispModuleStart(SceSize args, void *argp)
{
	(void)args;
	(void)argp;
	PD_LOG_DBG("libpddisp.c", 40, "Loaded Display library\n");
	s_screenHeight = 544;
	s_screenWidth  = 960;
	s_screenPitch  = 960;
	return SCE_OK;
}

int pdLibDispModuleStop(void)
{
	return SCE_OK;
}

int pdLibDrawInit(void)
{
	PD_LOG_DBG("libpddisp.c", 64, "pdLibDrawInit called\n");
	s_screenHeight = 544;
	s_screenWidth  = 960;
	s_screenPitch  = 960;
	return SCE_OK;
}

void pdLibSetPoint(PdPoint *pt, SceInt32 x, SceInt32 y)
{
	if (pt != SCE_NULL) {
		pt->x = x;
		pt->y = y;
	}
}

int pdLibDrawSetPitch(int pitch)
{
	s_screenPitch = pitch;
	return SCE_OK;
}

int pdLibDispGetSize(int pitch, int *outWidth, int *outHeight)
{
	if (pitch == 960 || pitch == 1024) {
		*outWidth = 960;
		*outHeight = 544;
		return SCE_OK;
	}
	if (pitch == 512) {
		*outWidth = 480;
		*outHeight = 272;
		return SCE_OK;
	}
	return -1;
}

int pdLibDispGetScreenSize(PdScreenSize *outSize)
{
	if (outSize == SCE_NULL)
		return 0x5001;
	outSize->height = 544;
	outSize->width  = 960;
	outSize->pitch  = 960;
	return SCE_OK;
}

int pdLibDrawDot(const PdDrawSurface *surf, const PdPoint *pt, SceUInt32 color)
{
	if (surf == SCE_NULL || pt == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 219, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	if (pt->x >= 0 && (SceUInt32)pt->x < surf->width && pt->y >= 0 && (SceUInt32)pt->y < surf->height)
		((SceUInt32 *)surf->fb)[(SceUInt32)pt->x + surf->pitch * (SceUInt32)pt->y] = color;
	return SCE_OK;
}

int pdLibDrawLine(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 color)
{
	int x0, y0, x1, y1;
	int dx, dy, sx, sy;
	SceUInt32 *fb;

	if (surf == SCE_NULL || p0 == SCE_NULL || p1 == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 219, "Parameter Error\n");
		PD_LOG_ERR("libpddisp.c", 289, "pdLibDrawDot 0x%08x\n", PD_DISP_ERROR_PARAM);
		return PD_DISP_ERROR_PARAM;
	}

	fb = (SceUInt32 *)surf->fb;
	x0 = p0->x; y0 = p0->y;
	x1 = p1->x; y1 = p1->y;
	dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
	sx = (x1 > x0) ? 1 : -1;
	dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
	sy = (y1 > y0) ? 1 : -1;

	if (dy <= dx) {
		int err = -dx;
		int i;
		for (i = 0; i <= dx; ++i) {
			if (x0 >= 0 && (SceUInt32)x0 < surf->width && y0 >= 0 && (SceUInt32)y0 < surf->height)
				fb[(SceUInt32)x0 + surf->pitch * (SceUInt32)y0] = color;
			err += 2 * dy;
			if (err >= 0) {
				y0 += sy;
				err -= 2 * dx;
			}
			x0 += sx;
		}
	} else {
		int err = -dy;
		int i;
		for (i = 0; i <= dy; ++i) {
			if (x0 >= 0 && (SceUInt32)x0 < surf->width && y0 >= 0 && (SceUInt32)y0 < surf->height)
				fb[(SceUInt32)x0 + surf->pitch * (SceUInt32)y0] = color;
			err += 2 * dx;
			if (err >= 0) {
				x0 += sx;
				err -= 2 * dy;
			}
			y0 += sy;
		}
	}
	return SCE_OK;
}

int pdLibDrawRect(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 color)
{
	int xMin, xMax, yMin, yMax;
	PdPoint tl, tr, bl, br;
	int ret;

	if (surf == SCE_NULL || p0 == SCE_NULL || p1 == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 332, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}

	xMin = (p0->x < p1->x) ? p0->x : p1->x;
	xMax = (p0->x < p1->x) ? p1->x : p0->x;
	yMin = (p0->y < p1->y) ? p0->y : p1->y;
	yMax = (p0->y < p1->y) ? p1->y : p0->y;

	tl.x = xMin; tl.y = yMin;
	tr.x = xMax; tr.y = yMin;
	bl.x = xMin; bl.y = yMax;
	br.x = xMax; br.y = yMax;

	ret = pdLibDrawLine(surf, &tl, &bl, color);
	if (ret < 0) PD_LOG_ERR("libpddisp.c", 357, "nResult = 0x%08x\n", ret);
	ret = pdLibDrawLine(surf, &tl, &tr, color);
	if (ret < 0) PD_LOG_ERR("libpddisp.c", 361, "nResult = 0x%08x\n", ret);
	ret = pdLibDrawLine(surf, &br, &bl, color);
	if (ret < 0) PD_LOG_ERR("libpddisp.c", 365, "nResult = 0x%08x\n", ret);
	ret = pdLibDrawLine(surf, &br, &tr, color);
	if (ret < 0) PD_LOG_ERR("libpddisp.c", 369, "nResult = 0x%08x\n", ret);
	return ret;
}

int pdLibDrawRectFull(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 color)
{
	int xMin, xMax, yMin, yMax;
	int x, y;
	SceUInt32 *fb;

	if (surf == SCE_NULL || p0 == SCE_NULL || p1 == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 390, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}

	fb = (SceUInt32 *)surf->fb;
	xMin = (p0->x < p1->x) ? p0->x : p1->x;
	xMax = (p0->x < p1->x) ? p1->x : p0->x;
	yMin = (p0->y < p1->y) ? p0->y : p1->y;
	yMax = (p0->y < p1->y) ? p1->y : p0->y;

	for (y = yMin; y <= yMax; ++y) {
		if (y < 0 || (SceUInt32)y >= surf->height)
			continue;
		for (x = xMin; x <= xMax; ++x) {
			if (x >= 0 && (SceUInt32)x < surf->width)
				fb[(SceUInt32)x + surf->pitch * (SceUInt32)y] = color;
		}
	}
	return SCE_OK;
}

int pdLibDrawRectFill(const PdDrawSurface *surf, const PdPoint *p0, const PdPoint *p1, SceUInt32 color)
{
	return pdLibDrawRectFull(surf, p0, p1, color);
}

static inline void plot_pixel(const PdDrawSurface *surf, int x, int y, SceUInt32 color)
{
	if (x >= 0 && (SceUInt32)x < surf->width && y >= 0 && (SceUInt32)y < surf->height)
		((SceUInt32 *)surf->fb)[(SceUInt32)x + surf->pitch * (SceUInt32)y] = color;
}

int pdLibDrawCircle(const PdDrawSurface *surf, const PdPoint *center, int radius, SceUInt32 color)
{
	int x, y, d;

	if (surf == SCE_NULL || center == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 219, "Parameter Error\n");
		PD_LOG_ERR("libpddisp.c", 440, "pdLibDrawDot 0x%08x\n", PD_DISP_ERROR_PARAM);
		return PD_DISP_ERROR_PARAM;
	}
	if (radius < 0)
		return SCE_OK;

	x = radius;
	y = 0;
	d = 3 - 2 * radius;
	while (y <= x) {
		plot_pixel(surf, center->x + x, center->y + y, color);
		plot_pixel(surf, center->x - x, center->y + y, color);
		plot_pixel(surf, center->x + x, center->y - y, color);
		plot_pixel(surf, center->x - x, center->y - y, color);
		plot_pixel(surf, center->x + y, center->y + x, color);
		plot_pixel(surf, center->x - y, center->y + x, color);
		plot_pixel(surf, center->x + y, center->y - x, color);
		plot_pixel(surf, center->x - y, center->y - x, color);
		++y;
		if (d >= 0) {
			--x;
			d -= 4 * x;
		}
		d += 4 * y + 2;
	}
	return SCE_OK;
}

static void draw_hline(const PdDrawSurface *surf, int x0, int x1, int y, SceUInt32 color)
{
	int x;
	SceUInt32 *fb;
	if (y < 0 || (SceUInt32)y >= surf->height)
		return;
	fb = (SceUInt32 *)surf->fb;
	for (x = x0; x <= x1; ++x) {
		if (x >= 0 && (SceUInt32)x < surf->width)
			fb[(SceUInt32)x + surf->pitch * (SceUInt32)y] = color;
	}
}

int pdLibDrawCircleFull(const PdDrawSurface *surf, const PdPoint *center, int radius, SceUInt32 color)
{
	int x, y, d;

	if (surf == SCE_NULL || center == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 219, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	if (radius < 0)
		return SCE_OK;

	x = radius;
	y = 0;
	d = 3 - 2 * radius;
	while (y <= x) {
		draw_hline(surf, center->x - x, center->x + x, center->y + y, color);
		draw_hline(surf, center->x - x, center->x + x, center->y - y, color);
		draw_hline(surf, center->x - y, center->x + y, center->y + x, color);
		draw_hline(surf, center->x - y, center->x + y, center->y - x, color);
		++y;
		if (d >= 0) {
			--x;
			d -= 4 * x;
		}
		d += 4 * y + 2;
	}
	return SCE_OK;
}

int pdLibDrawCircleFill(const PdDrawSurface *surf, const PdPoint *center, SceInt32 radius, SceUInt32 color)
{
	return pdLibDrawCircleFull(surf, center, (int)radius, color);
}

int pdLibDrawFill(const PdDrawSurface *surf, SceUInt32 color)
{
	SceUInt32 y, x;
	SceUInt32 *fb;

	if (surf == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 552, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}
	if (surf->fb == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 556, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}

	fb = (SceUInt32 *)surf->fb;
	for (y = 0; y < surf->height; ++y) {
		SceUInt32 *row = fb + y * surf->pitch;
		for (x = 0; x < surf->pitch; ++x)
			row[x] = color;
	}
	return SCE_OK;
}

int pdLibDrawPaint(const PdDrawSurface *surf, SceUInt32 color)
{
	return pdLibDrawFill(surf, color);
}

int pdLibDispFillColor(void *fb, SceUInt32 width, SceUInt32 height, SceUInt32 pitch, SceUInt32 abgr)
{
	PdDrawSurface surf;
	surf.fb     = fb;
	surf.width  = width;
	surf.height = height;
	surf.pitch  = pitch;
	return pdLibDrawFill(&surf, abgr);
}

int pdLibDrawBmp(const PdDrawSurface *surf, const char *path)
{
	SceUInt8 hdr[0x7A];
	SceUID fd;
	int readRet;
	SceUInt32 dataOffset, imgW, imgH;
	int row;
	size_t bufPos = 0, bufAvail = 0;

	if (surf == SCE_NULL || path == SCE_NULL) {
		PD_LOG_ERR("libpddisp.c", 587, "Parameter Error\n");
		return PD_DISP_ERROR_PARAM;
	}

	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		PD_LOG_ERR("libpddisp.c", 605, "sceIoOpen(%s): 0x%08X\n", path, fd);
		return fd;
	}

	readRet = sceIoRead(fd, hdr, sizeof(hdr));
	if (readRet < 0) {
		PD_LOG_DBG("libpddisp.c", 612, "sceIoRead(): 0x%08X\n", readRet);
		sceIoClose(fd);
		return readRet;
	}

	if (hdr[0] != 'B' || hdr[1] != 'M') {
		PD_LOG_DBG("libpddisp.c", 619, "%s is not bitmap file\n", path);
		sceIoClose(fd);
		return -1;
	}

	dataOffset = (SceUInt32)hdr[10] | ((SceUInt32)hdr[11] << 8) |
	             ((SceUInt32)hdr[12] << 16) | ((SceUInt32)hdr[13] << 24);
	imgW = (SceUInt32)hdr[18] | ((SceUInt32)hdr[19] << 8) |
	       ((SceUInt32)hdr[20] << 16) | ((SceUInt32)hdr[21] << 24);
	imgH = (SceUInt32)hdr[22] | ((SceUInt32)hdr[23] << 8) |
	       ((SceUInt32)hdr[24] << 16) | ((SceUInt32)hdr[25] << 24);
	PD_LOG_DBG("libpddisp.c", 626, "filesize = ( %03d, %03d )\n", (int)imgW, (int)imgH);

	if (sceIoLseek(fd, (SceOff)dataOffset, SCE_SEEK_SET) < 0) {
		PD_LOG_DBG("libpddisp.c", 643, "sceIoLseek(): failed\n");
		sceIoClose(fd);
		return -1;
	}

	for (row = (int)imgH - 1; row >= 0; --row) {
		SceUInt32 *dst = (SceUInt32 *)surf->fb + (SceUInt32)row * surf->pitch;
		SceUInt32 x;

		if (bufAvail < 0x10000u) {
			if (bufAvail > 0 && bufPos > 0)
				memmove(s_bmpReadBuf, s_bmpReadBuf + bufPos, bufAvail);
			bufPos = 0;
			int n = sceIoRead(fd, s_bmpReadBuf + bufAvail, 0x10000u);
			if (n < 0) {
				PD_LOG_DBG("libpddisp.c", 662, "sceIoRead(): 0x%08X\n", n);
				sceIoClose(fd);
				return n;
			}
			bufAvail += (size_t)n;
		}

		for (x = 0; x < (SceUInt32)surf->pitch; ++x) {
			if (x < imgW && bufAvail >= 3) {
				SceUInt32 b = s_bmpReadBuf[bufPos];
				SceUInt32 g = s_bmpReadBuf[bufPos + 1];
				SceUInt32 r = s_bmpReadBuf[bufPos + 2];
				dst[x] = (b << 16) | (g << 8) | r;
				bufPos += 3;
				bufAvail -= 3;
			} else if (x >= imgW) {
				dst[x] = 0xFFu;
			}
		}
	}

	sceIoClose(fd);
	return readRet;
}

int pdLibDispSetFrameBuf(SceDisplayFrameBuf *param, SceUInt32 size, void *base,
                         SceUInt32 pitch, SceUInt32 pixelFormat)
{
	int width = 0, height = 0;
	int ret;

	if (size != 0) {
		param->size = size;
		param->base = base;
	}
	param->pitch = pitch;
	param->pixelformat = pixelFormat;

	if (pdLibDispGetSize((int)pitch, &width, &height) < 0) {
		PD_LOG_ERR("libpddisp.c", 124, "pdLibDispGetSize : 0x%08x\n", -1);
		return -1;
	}

	param->width = (SceUInt32)width;
	param->height = (SceUInt32)height;

	ret = sceDisplaySetFrameBuf(param, SCE_DISPLAY_SETBUF_NEXTFRAME);
	if (ret < 0)
		PD_LOG_ERR("libpddisp.c", 133, "sceDisplaySetFrameBuf : 0x%08x\n", ret);
	return ret;
}

int pdLibDispInit(void)
{
	SceUInt32 drv = 0;
	int ret;

	PD_LOG_DBG("libpddisp.c", 63, "pdLibDispInit called\n");
	ScePdDisplay_A5C68C22(&s_dispDriverInfo);
	ret = ScePdDisplay_A5C68C22(&drv);
	if (ret < 0) {
		PD_LOG_ERR("libpddisp.c", 175, "scePdDisplayGetDriver 0x%08x\n", ret);
		PD_LOG_ERR("libpddisp.c", 70, "_pdLibDispSetScreenInitSize : 0x%08x\n", ret);
		return ret;
	}
	s_screenHeight = 544;
	s_screenWidth  = 960;
	s_screenPitch  = 960;
	return ret;
}

int pdLibDispGetDriverInfo(void *outBuf)
{
	int ret = ScePdDisplay_A5C68C22(outBuf);
	if (ret < 0)
		PD_LOG_ERR("libpddisp.c", 87, "scePdDisplayGetDriver 0x%08x\n", ret);
	return ret;
}

int pdLibDispEnableHead(int mode)
{
	int ret;

	if (mode == 0) {
		ret = ScePdDisplay_8B923A64(1);
		if (ret < 0)
			PD_LOG_ERR("libpddisp.c", 104, "scePdDisplayEnableHead: 0x%08x\n", ret);
		return ret;
	}
	if (mode == 1) {
		ret = ScePdDisplay_0997E86F(1);
		if (ret < 0)
			PD_LOG_ERR("libpddisp.c", 110, "scePdDisplayDisableHead: 0x%08x\n", ret);
		return ret;
	}
	PD_LOG_ERR("libpddisp.c", 116, "Parameter Error: 0x%08x\n", PD_DISP_ERROR_PARAM);
	return PD_DISP_ERROR_PARAM;
}

int pdLibDispDisableHead(int head)
{
	return ScePdDisplay_0997E86F(head);
}

int pdLibDispCtrlHead(int action)
{
	int ret;

	switch (action) {
	case 0:
		ret = ScePdDisplay_8B923A64(1);
		if (ret < 0) PD_LOG_ERR("libpddisp.c", 144, "scePdDisplayEnableHead: 0x%08x\n", ret);
		return ret;
	case 1:
		ret = ScePdDisplay_0997E86F(1);
		if (ret < 0) PD_LOG_ERR("libpddisp.c", 150, "scePdDisplayDisableHead: 0x%08x\n", ret);
		return ret;
	case 2:
		ret = ScePdDisplay_8B923A64(0);
		if (ret < 0) PD_LOG_ERR("libpddisp.c", 132, "scePdDisplayEnableHead: 0x%08x\n", ret);
		return ret;
	case 3:
		ret = ScePdDisplay_0997E86F(0);
		if (ret < 0) PD_LOG_ERR("libpddisp.c", 138, "scePdDisplayDisableHead: 0x%08x\n", ret);
		return ret;
	default:
		PD_LOG_ERR("libpddisp.c", 156, "Parameter Error: 0x%08x\n", PD_DISP_ERROR_PARAM);
		return PD_DISP_ERROR_PARAM;
	}
}

int pdLibDispDevGetHeadFromMode(int outMode, int *outHead)
{
	if (outMode == 0) {
		*outHead = 0;
		return SCE_OK;
	}
	if (outMode == 0x8300 || outMode == 0x8500 || outMode == 0x8600) {
		*outHead = 1;
		return SCE_OK;
	}
	return PD_DISP_ERROR_PARAM;
}

int pdLibDispSetOutputMode(int outMode, int colorSpace)
{
	int head = 0;
	int curMode = 0, curCs = 0;
	int ret;

	if (pdLibDispDevGetHeadFromMode(outMode, &head) < 0) {
		PD_LOG_ERR("libpddisp.c", 196, "_pdLibDispDevGetHeadInfo : 0x%08x\n", PD_DISP_ERROR_PARAM);
		return PD_DISP_ERROR_PARAM;
	}

	ret = ScePdDisplay_F39ECC63(head, &curMode, &curCs);
	if (ret < 0) {
		PD_LOG_ERR("libpddisp.c", 202, "scePdDisplayGetOutputMode : 0x%08x\n", ret);
		return ret;
	}

	if (curMode == outMode && curCs == colorSpace)
		return SCE_OK;

	ret = ScePdDisplay_0997E86F(head);
	if (ret < 0) {
		PD_LOG_ERR("libpddisp.c", 212, "scePdDisplayDisableHead : 0x%08x\n", ret);
		return ret;
	}

	ret = ScePdDisplay_65E63975(head, outMode, colorSpace);
	if (ret < 0) {
		PD_LOG_ERR("libpddisp.c", 217, "scePdDisplaySetOutputMode : 0x%08x\n", ret);
		return ret;
	}

	ret = ScePdDisplay_8B923A64(head);
	if (ret < 0)
		PD_LOG_ERR("libpddisp.c", 223, "scePdDisplayEnableHead : 0x%08x\n", ret);
	return ret;
}

int pdLibDispSetBrightness(int level)
{
	return ScePdDisplay_7237387A(level);
}

int pdLibDispGetBrightness(int *level)
{
	if (level == SCE_NULL)
		return PD_DISP_ERROR_PARAM;
	*level = 0;
	return SCE_OK;
}

int pdLibDispSetColorSpace(int mode)
{
	return pdLibDispSetOutputMode(0, mode);
}
