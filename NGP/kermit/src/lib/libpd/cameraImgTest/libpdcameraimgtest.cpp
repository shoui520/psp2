/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/libpdcameraimgtest.cpp
 *
 * White-field defect/spot/shading/black checks + C bridge API (pdLibCameraImg*)
 * for Sony's SDK 4.00 libpd camera quality inspection suite.
 */

#include "CameraImgTest.h"

static SceInt32 s_lastErrX = -1;
static SceInt32 s_lastErrY = -1;

typedef struct CameraImgTestManager {
	CCameraImgTestWhiteCheckDot     whiteDot;
	CCameraImgTestWhiteCheckSpot    whiteSpot;
	CCameraImgTestWhiteCheckShading whiteShading;
	CCameraImgTestWhiteCheckBlack   whiteBlack;
	CCameraImgTestColorRedSquare    colorSquare;
	CCameraImgTestColorResolution   colorReso;
	CCameraImgTestColorFlare        colorFlare;
	CCameraImgTestColorRGB          colorRgb;
	CCameraImgTestColorSolari       colorSolari;
	int                             initialized;
} CameraImgTestManager;

static CameraImgTestManager s_mgr;

static CameraImgTestManager *get_mgr(void)
{
	if (!s_mgr.initialized) {
		s_mgr.initialized = 1;
	}
	return &s_mgr;
}

static int avg_luma_rect(const CImgData &img, int x0, int y0, int x1, int y1)
{
	SceUInt64 sum = 0;
	SceUInt32 cnt = 0;
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 >= img.width) x1 = img.width - 1;
	if (y1 >= img.height) y1 = img.height - 1;
	for (int y = y0; y <= y1; ++y) {
		for (int x = x0; x <= x1; ++x) {
			int l = img.getLuma(x, y);
			if (l >= 0) { sum += (SceUInt64)l; ++cnt; }
		}
	}
	return (cnt > 0u) ? (int)(sum / cnt) : 0;
}

int CCameraImgTestWhiteCheckDot::execute(const CImgData &img, const CParamBase &param,
                                         CCameraImgTestResult &result)
{
	(void)param;
	errX = -1;
	errY = -1;
	int defects = 0;
	for (int y = 1; y < img.height - 1; ++y) {
		for (int x = 1; x < img.width - 1; ++x) {
			int c = img.getLuma(x, y);
			int avg = (img.getLuma(x - 1, y) + img.getLuma(x + 1, y) +
			           img.getLuma(x, y - 1) + img.getLuma(x, y + 1)) / 4;
			int diff = c - avg;
			if (diff < 0) diff = -diff;
			if (diff > cfg.diffThreshold) {
				if (defects == 0) { errX = x; errY = y; }
				++defects;
			}
		}
	}
	result.metric = (float)defects;
	result.passed = (defects == 0) ? 1 : 0;
	result.errorCode = (defects == 0) ? SCE_OK : CAMERA_IMGTEST_ERR_WHITE_DOT;
	return result.errorCode;
}

int CCameraImgTestWhiteCheckSpot::execute(const CImgData &img, const CParamBase &param,
                                          CCameraImgTestResult &result)
{
	(void)param;
	errX = -1;
	errY = -1;
	int step = (cfg.blockStep > 0) ? cfg.blockStep : 16;
	int spots = 0;
	int avgAll = avg_luma_rect(img, 0, 0, img.width - 1, img.height - 1);
	for (int y = 0; y < img.height; y += step) {
		for (int x = 0; x < img.width; x += step) {
			int blk = avg_luma_rect(img, x, y, x + step - 1, y + step - 1);
			if (avgAll > 0 && (avgAll - blk) > cfg.outerSize) {
				if (spots == 0) { errX = x; errY = y; }
				++spots;
			}
		}
	}
	result.metric = (float)spots;
	result.passed = (spots <= cfg.maxSpots) ? 1 : 0;
	result.errorCode = (spots <= cfg.maxSpots) ? SCE_OK : CAMERA_IMGTEST_ERR_WHITE_SPOT;
	return result.errorCode;
}

int CCameraImgTestWhiteCheckBlack::execute(const CImgData &img, const CParamBase &param,
                                           CCameraImgTestResult &result)
{
	(void)param;
	errX = -1;
	errY = -1;
	for (int y = 0; y < img.height; ++y) {
		for (int x = 0; x < img.width; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			if (r != 0u || g != 0u || b != 0u) {
				result.passed = 1;
				result.errorCode = SCE_OK;
				return SCE_OK;
			}
		}
	}
	result.passed = 0;
	result.errorCode = CAMERA_IMGTEST_ERR_WHITE_BLACK;
	return CAMERA_IMGTEST_ERR_WHITE_BLACK;
}

int CCameraImgTestWhiteCheckShading::execute(const CImgData &img, const CParamBase &param,
                                             CCameraImgTestResult &result)
{
	(void)param;
	errX = -1;
	errY = -1;
	int bs = cfg.blockSize;
	if (bs <= 0 || bs > img.width || bs > img.height)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;

	int half = bs / 2;
	int center = avg_luma_rect(img, img.width / 2 - half, img.height / 2 - half,
	                           img.width / 2 - half + bs - 1, img.height / 2 - half + bs - 1);
	if (center <= 0) {
		lastResult.cornerDropPct[0] = lastResult.cornerDropPct[1] =
		lastResult.cornerDropPct[2] = lastResult.cornerDropPct[3] = 0;
		result.passed = 1;
		result.errorCode = SCE_OK;
		return SCE_OK;
	}

	int cx[4] = { 0, 0, img.width - bs, img.width - bs };
	int cy[4] = { 0, img.height - bs, 0, img.height - bs };
	int failed = 0;

	for (int i = 0; i < 4; ++i) {
		int c = avg_luma_rect(img, cx[i], cy[i], cx[i] + bs - 1, cy[i] + bs - 1);
		int drop = 100 - (int)((double)c / (double)center * 100.0);
		lastResult.cornerDropPct[i] = (SceInt16)drop;
		if (drop >= cfg.maxDropPct && !failed) {
			failed = 1;
			errX = cx[i] + half;
			errY = cy[i] + half;
		}
	}

	result.passed = failed ? 0 : 1;
	result.errorCode = failed ? CAMERA_IMGTEST_ERR_WHITE_SHADING : SCE_OK;
	return result.errorCode;
}

static CImgData make_img_from_surface(const PdCameraImgSurface *surf)
{
	int fmt = (surf->flags == 1u) ? 2 : ((surf->flags == 2u) ? 0 : 1);
	int bpp = (fmt == 0) ? 2 : 4;
	return CImgData((const SceUInt8 *)surf->fb, (int)surf->width, (int)surf->height,
	                (int)surf->pitch * bpp, fmt);
}

/* =========================================================================
 * C Bridge API (pdLibCameraImg*)
 * ========================================================================= */
extern "C" {

int pdLibCameraImgTestInit(void)
{
	get_mgr();
	s_lastErrX = -1;
	s_lastErrY = -1;
	return SCE_OK;
}

int pdLibCameraImgTestTerm(void)
{
	s_mgr.initialized = 0;
	return SCE_OK;
}

int pdLibCameraImgTestGetErrPos(SceInt32 *outX, SceInt32 *outY)
{
	if (outX != SCE_NULL) *outX = s_lastErrX;
	if (outY != SCE_NULL) *outY = s_lastErrY;
	return SCE_OK;
}

int pdLibCameraImgSetWhiteDotParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	get_mgr()->whiteDot.cfg.diffThreshold = w[0];
	return SCE_OK;
}

int pdLibCameraImgGetWhiteDotParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	w[0] = get_mgr()->whiteDot.cfg.diffThreshold;
	return SCE_OK;
}

int pdLibCameraImgSetWhiteSpotParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	CCameraImgTestWhiteCheckSpotParam &c = get_mgr()->whiteSpot.cfg;
	if (((w[0] | w[1]) & 1) == 0 || w[2] <= 0 || w[3] < 0 || w[4] < 0 || w[5] < 0 || w[6] < 0)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	c.innerSize   = w[0];
	c.outerSize   = w[1];
	c.blockStep   = w[2];
	c.darkMin     = w[3];
	c.darkRatio   = (float)w[4] / 10.0f;
	c.brightMin   = w[5];
	c.brightRatio = (float)w[6] / 10.0f;
	c.maxSpots    = w[7];
	c.maxPixels   = w[8];
	return SCE_OK;
}

int pdLibCameraImgGetWhiteSpotParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	const CCameraImgTestWhiteCheckSpotParam &c = get_mgr()->whiteSpot.cfg;
	w[0] = c.innerSize;
	w[1] = c.outerSize;
	w[2] = c.blockStep;
	w[3] = c.darkMin;
	w[4] = (SceInt32)(c.darkRatio * 10.0f);
	w[5] = c.brightMin;
	w[6] = (SceInt32)(c.brightRatio * 10.0f);
	w[7] = c.maxSpots;
	w[8] = c.maxPixels;
	return SCE_OK;
}

int pdLibCameraImgSetWhiteShadingParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	if (w[0] <= 0 || w[1] < 0 || w[1] > 100)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	get_mgr()->whiteShading.cfg.blockSize  = w[0];
	get_mgr()->whiteShading.cfg.maxDropPct = w[1];
	return SCE_OK;
}

int pdLibCameraImgGetWhiteShadingParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	w[0] = get_mgr()->whiteShading.cfg.blockSize;
	w[1] = get_mgr()->whiteShading.cfg.maxDropPct;
	return SCE_OK;
}

int pdLibCameraImgSetColorSquareParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	CCameraImgTestColorRedSquareParam p;
	p.searchW       = w[0];
	p.searchH       = w[1];
	p.minSide       = w[2];
	p.distortionPct = w[3];
	p.hRef          = w[4];
	p.hRange        = w[5];
	p.sMin          = (float)w[6] / 100.0f;
	p.vMin          = (float)w[7] / 100.0f;
	return get_mgr()->colorSquare.setParam(p);
}

int pdLibCameraImgGetColorSquareParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	const CCameraImgTestColorRedSquareParam &p = get_mgr()->colorSquare.cfg;
	w[0] = p.searchW;
	w[1] = p.searchH;
	w[2] = p.minSide;
	w[3] = p.distortionPct;
	w[4] = p.hRef;
	w[5] = p.hRange;
	w[6] = (SceInt32)(p.sMin * 100.0f + 0.5f);
	w[7] = (SceInt32)(p.vMin * 100.0f + 0.5f);
	return SCE_OK;
}

int pdLibCameraImgSetColorFlareParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	const SceUInt8 *b = (const SceUInt8 *)param;
	CCameraImgTestColorFlareParam p;
	p.pos[0]     = CPositionRatio(w[0], w[1]);
	p.pos[1]     = CPositionRatio(w[2], w[3]);
	p.pos[2]     = CPositionRatio(w[4], w[5]);
	p.pos[3]     = CPositionRatio(w[6], w[7]);
	p.scanLength = w[8];
	p.upperLuma  = b[36];
	p.lowerLuma  = b[37];
	return get_mgr()->colorFlare.setParam(p);
}

int pdLibCameraImgGetColorFlareParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	SceUInt8 *b = (SceUInt8 *)param;
	const CCameraImgTestColorFlareParam &p = get_mgr()->colorFlare.cfg;
	w[0] = p.pos[0].x; w[1] = p.pos[0].y;
	w[2] = p.pos[1].x; w[3] = p.pos[1].y;
	w[4] = p.pos[2].x; w[5] = p.pos[2].y;
	w[6] = p.pos[3].x; w[7] = p.pos[3].y;
	w[8] = p.scanLength;
	b[36] = p.upperLuma;
	b[37] = p.lowerLuma;
	return SCE_OK;
}

int pdLibCameraImgSetColorResoParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	CCameraImgTestColorResolutionParam p;
	for (int i = 0; i < 5; ++i)
		p.pos[i] = CPositionRatio(w[i * 2], w[i * 2 + 1]);
	p.blockSize  = w[10];
	p.thresholdH = (float)w[11] / 100.0f;
	p.thresholdV = (float)w[12] / 100.0f;
	return get_mgr()->colorReso.setParam(p);
}

int pdLibCameraImgGetColorResoParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	const CCameraImgTestColorResolutionParam &p = get_mgr()->colorReso.cfg;
	for (int i = 0; i < 5; ++i) {
		w[i * 2]     = p.pos[i].x;
		w[i * 2 + 1] = p.pos[i].y;
	}
	w[10] = p.blockSize;
	w[11] = (SceInt32)(p.thresholdH * 100.0f + 0.5f);
	w[12] = (SceInt32)(p.thresholdV * 100.0f + 0.5f);
	return SCE_OK;
}

int pdLibCameraImgSetColorRgbParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	CCameraImgTestColorRGBParam p;
	p.hRef[0] = w[0]; p.hRange[0] = w[1]; p.sMin[0] = (float)w[2]  / 100.0f; p.vMin[0] = (float)w[3]  / 100.0f;
	p.hRef[1] = w[4]; p.hRange[1] = w[5]; p.sMin[1] = (float)w[6]  / 100.0f; p.vMin[1] = (float)w[7]  / 100.0f;
	p.hRef[2] = w[8]; p.hRange[2] = w[9]; p.sMin[2] = (float)w[10] / 100.0f; p.vMin[2] = (float)w[11] / 100.0f;
	p.pos[0]  = CPositionRatio(w[12], w[13]);
	p.pos[1]  = CPositionRatio(w[14], w[15]);
	p.pos[2]  = CPositionRatio(w[16], w[17]);
	p.patchSize = w[18];
	return get_mgr()->colorRgb.setParam(p);
}

int pdLibCameraImgGetColorRgbParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	const CCameraImgTestColorRGBParam &p = get_mgr()->colorRgb.cfg;
	w[0] = p.hRef[0]; w[1] = p.hRange[0]; w[2]  = (SceInt32)(p.sMin[0] * 100.0f + 0.5f); w[3]  = (SceInt32)(p.vMin[0] * 100.0f + 0.5f);
	w[4] = p.hRef[1]; w[5] = p.hRange[1]; w[6]  = (SceInt32)(p.sMin[1] * 100.0f + 0.5f); w[7]  = (SceInt32)(p.vMin[1] * 100.0f + 0.5f);
	w[8] = p.hRef[2]; w[9] = p.hRange[2]; w[10] = (SceInt32)(p.sMin[2] * 100.0f + 0.5f); w[11] = (SceInt32)(p.vMin[2] * 100.0f + 0.5f);
	w[12] = p.pos[0].x; w[13] = p.pos[0].y;
	w[14] = p.pos[1].x; w[15] = p.pos[1].y;
	w[16] = p.pos[2].x; w[17] = p.pos[2].y;
	w[18] = p.patchSize;
	return SCE_OK;
}

int pdLibCameraImgSetColorSolariParam(const void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	const SceInt32 *w = (const SceInt32 *)param;
	const SceUInt8 *b = (const SceUInt8 *)param;
	CCameraImgTestColorSolariParam p;
	p.centerPos     = CPositionRatio(w[0], w[1]);
	p.leftPos       = CPositionRatio(w[2], w[3]);
	p.rightPos      = CPositionRatio(w[4], w[5]);
	p.testLength    = w[6];
	p.stepThreshold = b[28];
	return get_mgr()->colorSolari.setParam(p);
}

int pdLibCameraImgGetColorSolariParam(void *param)
{
	if (param == SCE_NULL) return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceInt32 *w = (SceInt32 *)param;
	SceUInt8 *b = (SceUInt8 *)param;
	const CCameraImgTestColorSolariParam &p = get_mgr()->colorSolari.cfg;
	w[0] = p.centerPos.x; w[1] = p.centerPos.y;
	w[2] = p.leftPos.x;   w[3] = p.leftPos.y;
	w[4] = p.rightPos.x;  w[5] = p.rightPos.y;
	w[6] = p.testLength;
	b[28] = p.stepThreshold;
	return SCE_OK;
}

int pdLibCameraImgGetWhiteResult(void *outBuf, SceUInt32 maxLen)
{
	if (outBuf == SCE_NULL || maxLen < 8u)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	memcpy(outBuf, get_mgr()->whiteShading.lastResult.cornerDropPct, 8u);
	return 8;
}

int pdLibCameraImgGetColorResult(void *outBuf, SceUInt32 maxLen)
{
	if (outBuf == SCE_NULL || maxLen < 28u)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	SceUInt8 *dst = (SceUInt8 *)outBuf;
	memcpy(dst,      get_mgr()->colorReso.lastResult.contrastH, 10u);
	memcpy(dst + 10, get_mgr()->colorRgb.lastResult.hsv,        18u);
	return 28;
}

static int run_single_test(const PdCameraImgSurface *surf, CCameraImgTestBase &test)
{
	if (surf == SCE_NULL || surf->fb == SCE_NULL)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	s_lastErrX = -1;
	s_lastErrY = -1;
	CImgData img = make_img_from_surface(surf);
	CParamBase dummy;
	CCameraImgTestResult res;
	int ret = test.execute(img, dummy, res);
	if (ret < 0) {
		s_lastErrX = test.errX;
		s_lastErrY = test.errY;
	}
	return ret;
}

static int run_color_with_redsquare(const PdCameraImgSurface *surf, ICameraImgTestColor &test)
{
	CameraImgTestManager *m = get_mgr();
	int ret = run_single_test(surf, m->colorSquare);
	if (ret < 0)
		return ret;
	test.setCorners(m->colorSquare.detectedCorners);
	return run_single_test(surf, test);
}

int pdLibCameraImgExecWhiteDot(const PdCameraImgSurface *surf)
{
	return run_single_test(surf, get_mgr()->whiteDot);
}

int pdLibCameraImgExecWhiteSpot(const PdCameraImgSurface *surf)
{
	return run_single_test(surf, get_mgr()->whiteSpot);
}

int pdLibCameraImgExecWhiteShading(const PdCameraImgSurface *surf)
{
	return run_single_test(surf, get_mgr()->whiteShading);
}

int pdLibCameraImgExecWhiteAll(const PdCameraImgSurface *surf)
{
	CameraImgTestManager *m = get_mgr();
	int ret = run_single_test(surf, m->whiteBlack);
	if (ret < 0) return ret;
	ret = run_single_test(surf, m->whiteDot);
	if (ret < 0) return ret;
	ret = run_single_test(surf, m->whiteSpot);
	if (ret < 0) return ret;
	return run_single_test(surf, m->whiteShading);
}

int pdLibCameraImgExecColorSquare(const PdCameraImgSurface *surf)
{
	return run_single_test(surf, get_mgr()->colorSquare);
}

int pdLibCameraImgExecColorFlare(const PdCameraImgSurface *surf)
{
	return run_color_with_redsquare(surf, get_mgr()->colorFlare);
}

int pdLibCameraImgExecColorReso(const PdCameraImgSurface *surf)
{
	return run_color_with_redsquare(surf, get_mgr()->colorReso);
}

int pdLibCameraImgExecColorRgb(const PdCameraImgSurface *surf)
{
	return run_color_with_redsquare(surf, get_mgr()->colorRgb);
}

int pdLibCameraImgExecColorSolari(const PdCameraImgSurface *surf)
{
	return run_color_with_redsquare(surf, get_mgr()->colorSolari);
}

int pdLibCameraImgExecColorAll(const PdCameraImgSurface *surf)
{
	CameraImgTestManager *m = get_mgr();
	int ret = run_single_test(surf, m->colorSquare);
	if (ret < 0) return ret;

	ICameraImgTestColor *tests[4] = {
		&m->colorFlare, &m->colorRgb, &m->colorReso, &m->colorSolari
	};
	for (int i = 0; i < 4; ++i) {
		tests[i]->setCorners(m->colorSquare.detectedCorners);
		ret = run_single_test(surf, *tests[i]);
		if (ret < 0) return ret;
	}
	return SCE_OK;
}

int pdLibCameraRunImgTest(int testType, const void *imgBuf, int width, int height,
                          const void *paramPtr, void *resultPtr)
{
	CImgData img((const SceUInt8 *)imgBuf, width, height);
	CParamBase defaultParam(10, 245);
	const CParamBase &param = paramPtr ? *(const CParamBase *)paramPtr : defaultParam;
	CCameraImgTestResult localRes;
	CCameraImgTestResult &res = resultPtr ? *(CCameraImgTestResult *)resultPtr : localRes;
	CameraImgTestManager *m = get_mgr();

	switch (testType) {
	case 0: return m->colorSquare.execute(img, param, res);
	case 1: return m->colorReso.execute(img, param, res);
	case 2: return m->colorRgb.execute(img, param, res);
	case 3: return m->colorFlare.execute(img, param, res);
	case 4: return m->colorSolari.execute(img, param, res);
	case 5: return m->whiteDot.execute(img, param, res);
	case 6: return m->whiteSpot.execute(img, param, res);
	case 7: return m->whiteBlack.execute(img, param, res);
	case 8: return m->whiteShading.execute(img, param, res);
	default: return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
}

} /* extern "C" */
