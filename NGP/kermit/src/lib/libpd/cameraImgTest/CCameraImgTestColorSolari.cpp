/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorSolari.cpp
 *
 * Solarization / brightness inversion checker along 3 vertical scan lines.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorSolari::setParam(const CCameraImgTestColorSolariParam &p)
{
	if ((SceUInt32)p.centerPos.x > 100u || (SceUInt32)p.centerPos.y > 100u) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorSolari.cpp", 69,
		           "invalid param Error!! SolariTest CenterPos x[%d] y[%d]\n", p.centerPos.x, p.centerPos.y);
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	if ((SceUInt32)p.leftPos.x > 100u || (SceUInt32)p.leftPos.y > 100u) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorSolari.cpp", 75,
		           "invalid param Error!! SolariTest LeftPos x[%d] y[%d]\n", p.leftPos.x, p.leftPos.y);
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	if ((SceUInt32)p.rightPos.x > 100u || (SceUInt32)p.rightPos.y > 100u) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorSolari.cpp", 81,
		           "invalid param Error!! SolariTest RightPos x[%d] y[%d]\n", p.rightPos.x, p.rightPos.y);
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	if (p.testLength <= 0) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorSolari.cpp", 87,
		           "invalid param Error!! SolariTest TestLength [%d]\n", p.testLength);
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}
	cfg = p;
	return SCE_OK;
}

static int scan_solari_line(const CImgData &img, const CPosition &start, int len, SceUInt8 stepThresh)
{
	int prevLuma = -1;
	int dropCount = 0;

	for (int i = 0; i < len; ++i) {
		int x = start.x;
		int y = start.y - i;
		if (!img.isValidPos(x, y)) {
			PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorSolari.cpp", 201,
			           "ACCESS POS ERROR x[%d] y[%d]\n", x, y);
			return CAMERA_IMGTEST_ERR_ACCESS_POS;
		}
		int luma = img.getLuma(x, y);
		if (prevLuma >= 0 && (prevLuma - luma) > (int)stepThresh)
			++dropCount;
		prevLuma = luma;
	}
	return (dropCount > (len / 2)) ? CAMERA_IMGTEST_ERR_COLOR_SOLARI : SCE_OK;
}

int CCameraImgTestColorSolari::execute(const CImgData &img, const CParamBase &param,
                                       CCameraImgTestResult &result)
{
	(void)param;
	errX = -1;
	errY = -1;
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0 || cfg.testLength <= 0) {
		result.passed = 0;
		result.errorCode = CAMERA_IMGTEST_ERR_INVALID_PARAM;
		return CAMERA_IMGTEST_ERR_INVALID_PARAM;
	}

	CPositionRatio pts[3] = { cfg.centerPos, cfg.leftPos, cfg.rightPos };
	for (int i = 0; i < 3; ++i) {
		CPosition start = mapRatio(img, pts[i]);
		int ret = scan_solari_line(img, start, cfg.testLength, cfg.stepThreshold);
		if (ret < 0) {
			errX = start.x;
			errY = start.y;
			result.passed = 0;
			result.errorCode = ret;
			return ret;
		}
	}

	result.passed = 1;
	result.errorCode = SCE_OK;
	return SCE_OK;
}
