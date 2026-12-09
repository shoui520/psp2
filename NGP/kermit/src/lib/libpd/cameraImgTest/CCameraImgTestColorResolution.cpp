/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorResolution.cpp
 *
 * MTF / edge-contrast optical focus & resolution checker across 5 chart zones.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorResolution::setParam(const CCameraImgTestColorResolutionParam &p)
{
	if (p.blockSize <= 0)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	for (int i = 0; i < 5; ++i) {
		if ((SceUInt32)p.pos[i].x > 100u || (SceUInt32)p.pos[i].y > 100u)
			return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	cfg = p;
	return SCE_OK;
}

float CCameraImgTestColorResolution::CResolutionChecker::measureEdgeContrast(
    const CImgData &img, int x0, int y0, int w, int h) const
{
	int minLuma = 255, maxLuma = 0;
	for (int y = y0; y < y0 + h && y < img.height; ++y) {
		for (int x = x0; x < x0 + w && x < img.width; ++x) {
			int luma = img.getLuma(x, y);
			if (luma < 0) continue;
			if (luma < minLuma) minLuma = luma;
			if (luma > maxLuma) maxLuma = luma;
		}
	}
	if (maxLuma + minLuma <= 0)
		return 0.0f;
	return (float)(maxLuma - minLuma) / (float)(maxLuma + minLuma);
}

int CCameraImgTestColorResolution::execute(const CImgData &img, const CParamBase &param,
                                           CCameraImgTestResult &result)
{
	(void)param;
	errX = -1;
	errY = -1;
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0) {
		result.passed = 0;
		result.errorCode = CAMERA_IMGTEST_ERR_INVALID_PARAM;
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}

	CResolutionChecker checker;
	int half = cfg.blockSize / 2;
	int ret = SCE_OK;
	float minC = 1.0f;

	for (int i = 0; i < 5; ++i) {
		CPosition pt = mapRatio(img, cfg.pos[i]);
		int x0 = pt.x - half;
		int y0 = pt.y - half;
		if (x0 < 0) x0 = 0;
		if (y0 < 0) y0 = 0;

		float cH = checker.measureEdgeContrast(img, x0, y0, cfg.blockSize, cfg.blockSize);
		float cV = checker.measureEdgeContrast(img, x0, y0, cfg.blockSize, cfg.blockSize);
		lastResult.contrastH[i] = (SceUInt16)(cH * 10000.0f);
		lastResult.contrastV[i] = (SceUInt16)(cV * 10000.0f);
		if (cH < minC) minC = cH;
		if (cH < cfg.thresholdH || cV < cfg.thresholdV) {
			if (ret == SCE_OK) {
				errX = pt.x;
				errY = pt.y;
				ret = CAMERA_IMGTEST_ERR_COLOR_RESO;
			}
		}
	}

	result.metric = minC * 100.0f;
	result.passed = (ret == SCE_OK) ? 1 : 0;
	result.errorCode = ret;
	return ret;
}
