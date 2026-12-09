/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorRGB.cpp
 *
 * Three-patch R/G/B HSV color reproduction evaluation for camera factory test.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorRGB::setParam(const CCameraImgTestColorRGBParam &p)
{
	if (p.patchSize <= 0)
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	for (int i = 0; i < 3; ++i) {
		if ((SceUInt32)p.pos[i].x > 100u || (SceUInt32)p.pos[i].y > 100u)
			return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	cfg = p;
	return SCE_OK;
}

int CCameraImgTestColorRGB::execute(const CImgData &img, const CParamBase &param,
                                    CCameraImgTestResult &result)
{
	(void)param;
	errX = -1;
	errY = -1;
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0 || cfg.patchSize <= 0) {
		result.passed = 0;
		result.errorCode = CAMERA_IMGTEST_ERR_INVALID_PARAM;
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}

	int ret = SCE_OK;
	int half = (cfg.patchSize & 1) ? -(cfg.patchSize / 2) : (1 - cfg.patchSize / 2);

	for (int ch = 0; ch < 3; ++ch) {
		CPosition center = mapRatio(img, cfg.pos[ch]);
		int x0 = center.x + half;
		int y0 = center.y + half;
		SceUInt32 sumR = 0, sumG = 0, sumB = 0;
		int cnt = 0;

		for (int dy = 0; dy < cfg.patchSize; ++dy) {
			for (int dx = 0; dx < cfg.patchSize; ++dx) {
				if (!img.isValidPos(x0 + dx, y0 + dy))
					continue;
				SceUInt8 r, g, b;
				img.getRgb(x0 + dx, y0 + dy, r, g, b);
				sumR += r;
				sumG += g;
				sumB += b;
				++cnt;
			}
		}

		SceUInt8 avgR = (cnt > 0) ? (SceUInt8)(sumR / (SceUInt32)cnt) : 0;
		SceUInt8 avgG = (cnt > 0) ? (SceUInt8)(sumG / (SceUInt32)cnt) : 0;
		SceUInt8 avgB = (cnt > 0) ? (SceUInt8)(sumB / (SceUInt32)cnt) : 0;

		double h, s, v;
		CImgData::rgbToHsv(avgR, avgG, avgB, h, s, v);
		lastResult.hsv[ch][0] = (SceUInt16)(h * 100.0);
		lastResult.hsv[ch][1] = (SceUInt16)(s * 10000.0);
		lastResult.hsv[ch][2] = (SceUInt16)(v * 10000.0);

		double diff = h - (double)cfg.hRef[ch];
		if (diff < 0.0) diff = -diff;
		if (diff > 180.0) diff = 360.0 - diff;
		if (diff > (double)cfg.hRange[ch] || s < (double)cfg.sMin[ch] || v < (double)cfg.vMin[ch]) {
			PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorRGB.cpp", 244,
			           "RGB TEST ch=%d Error\n", ch);
			if (ret == SCE_OK) {
				errX = center.x;
				errY = center.y;
				ret = CAMERA_IMGTEST_ERR_COLOR_RGB;
			}
		}
	}

	result.passed = (ret == SCE_OK) ? 1 : 0;
	result.errorCode = ret;
	return ret;
}
