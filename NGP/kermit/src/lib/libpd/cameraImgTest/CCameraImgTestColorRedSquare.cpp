/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorRedSquare.cpp
 *
 * Four-corner red square chart marker detector & perspective distortion check.
 */

#include "CameraImgTest.h"

static bool is_hsv_match(SceUInt8 r, SceUInt8 g, SceUInt8 b,
                         int hRef, int hRange, float sMin, float vMin)
{
	double h, s, v;
	CImgData::rgbToHsv(r, g, b, h, s, v);
	if (s < (double)sMin || v < (double)vMin)
		return false;
	double diff = h - (double)hRef;
	if (diff < 0.0) diff = -diff;
	if (diff > 180.0) diff = 360.0 - diff;
	return diff <= (double)hRange;
}

static float dist_2d(const CPosition &a, const CPosition &b)
{
	float dx = (float)(a.x - b.x);
	float dy = (float)(a.y - b.y);
	float d2 = dx * dx + dy * dy;
	if (d2 <= 0.0f) return 0.0f;
	/* Fast Newton-Raphson sqrtf */
	float x = d2 * 0.5f + 1.0f;
	for (int i = 0; i < 8; ++i)
		x = 0.5f * (x + d2 / x);
	return x;
}

int CCameraImgTestColorRedSquare::setParam(const CCameraImgTestColorRedSquareParam &p)
{
	if (p.hRef < 0 || p.hRef >= 360 || p.hRange < 0 || p.hRange > 180) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorRedSquare.cpp", 77,
		           "invalid param Error!! HSV HRef[%d] HRange[%d]\n", p.hRef, p.hRange);
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	if (p.distortionPct < 0) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorRedSquare.cpp", 82,
		           "invalid param Error!! DistortionRate\n");
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	cfg = p;
	return SCE_OK;
}

int CCameraImgTestColorRedSquare::execute(const CImgData &img, const CParamBase &param,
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

	int sw = (cfg.searchW > 0 && cfg.searchW <= img.width) ? cfg.searchW : img.width / 2;
	int sh = (cfg.searchH > 0 && cfg.searchH <= img.height) ? cfg.searchH : img.height / 2;
	int minArea = (cfg.minSide > 0) ? (cfg.minSide * cfg.minSide) : 16;

	for (int q = 0; q < 4; ++q) {
		int x0 = (q & 2) ? (img.width - sw) : 0;
		int y0 = (q & 1) ? (img.height - sh) : 0;
		int x1 = x0 + sw - 1;
		int y1 = y0 + sh - 1;

		SceInt64 sumX = 0, sumY = 0;
		int cnt = 0;
		int minX = x1, maxX = x0, minY = y1, maxY = y0;

		for (int y = y0; y <= y1; ++y) {
			for (int x = x0; x <= x1; ++x) {
				SceUInt8 r, g, b;
				img.getRgb(x, y, r, g, b);
				if (is_hsv_match(r, g, b, cfg.hRef, cfg.hRange, cfg.sMin, cfg.vMin)) {
					sumX += x;
					sumY += y;
					if (x < minX) minX = x;
					if (x > maxX) maxX = x;
					if (y < minY) minY = y;
					if (y > maxY) maxY = y;
					++cnt;
				}
			}
		}

		if (cnt < minArea) {
			PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorRedSquare.cpp", 249,
			           "CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_UNKNOWN SquarePos[%d]\n", q);
			result.passed = 0;
			result.errorCode = CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_UNKNOWN;
			return CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_UNKNOWN;
		}

		int cx = (int)(sumX / cnt);
		int cy = (int)(sumY / cnt);
		if (minX <= x0 || maxX >= x1 || minY <= y0 || maxY >= y1) {
			errX = cx;
			errY = cy;
			PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorRedSquare.cpp", 263,
			           "CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_OUT_LIMIT x[%d] y[%d]\n", cx, cy);
			result.passed = 0;
			result.errorCode = CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_OUT_LIMIT;
			return CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_OUT_LIMIT;
		}
		detectedCorners[q] = CPosition(cx, cy);
	}

	setCorners(detectedCorners);
	chartCenter = CPosition(
	    (detectedCorners[0].x + detectedCorners[1].x + detectedCorners[2].x + detectedCorners[3].x) / 4,
	    (detectedCorners[0].y + detectedCorners[1].y + detectedCorners[2].y + detectedCorners[3].y) / 4);

	float leftLen  = dist_2d(detectedCorners[0], detectedCorners[1]);
	float rightLen = dist_2d(detectedCorners[2], detectedCorners[3]);
	float upperLen = dist_2d(detectedCorners[0], detectedCorners[2]);
	float lowerLen = dist_2d(detectedCorners[1], detectedCorners[3]);

	float lrRatio = (rightLen > 0.0f) ? ((leftLen / rightLen) - 1.0f) * 100.0f : 100.0f;
	float ulRatio = (lowerLen > 0.0f) ? ((upperLen / lowerLen) - 1.0f) * 100.0f : 100.0f;
	if (lrRatio < 0.0f) lrRatio = -lrRatio;
	if (ulRatio < 0.0f) ulRatio = -ulRatio;

	if (lrRatio > (float)cfg.distortionPct || ulRatio > (float)cfg.distortionPct) {
		errX = chartCenter.x;
		errY = chartCenter.y;
		result.passed = 0;
		result.errorCode = CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_DISTORT;
		return CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_DISTORT;
	}

	result.metric = (lrRatio > ulRatio) ? lrRatio : ulRatio;
	result.passed = 1;
	result.errorCode = SCE_OK;
	return SCE_OK;
}
