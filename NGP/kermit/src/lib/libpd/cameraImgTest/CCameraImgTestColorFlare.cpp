/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorFlare.cpp
 *
 * Optical lens flare / 3-peak high/low luma stripe transition checker.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorFlare::setParam(const CCameraImgTestColorFlareParam &p)
{
	for (int i = 0; i < 4; ++i) {
		if ((SceUInt32)p.pos[i].x > 100u || (SceUInt32)p.pos[i].y > 100u) {
			PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorFlare.cpp", 87, "ErrorPosition\n");
			return CAMERA_IMGTEST_ERR_INVALID_PARAM;
		}
	}
	cfg = p;
	return SCE_OK;
}

static int check_flare_line(const CImgData &img, const CPosition &start, int axis,
                            int scanLen, SceUInt8 upperLuma, SceUInt8 lowerLuma)
{
	int state = 0;
	int run = 0;
	int upperCount = 0;
	int lowerCount = 0;

	if (scanLen <= 0)
		return CAMERA_IMGTEST_ERR_COLOR_FLARE;

	for (int i = 0; i < scanLen; ++i) {
		int x = (axis == 0) ? (start.x + i) : start.x;
		int y = (axis == 1) ? (start.y + i) : start.y;
		if (!img.isValidPos(x, y)) {
			PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorFlare.cpp", 287,
			           "samplig pos error!! x[%d] y[%d]\n", x, y);
			return CAMERA_IMGTEST_ERR_ACCESS_POS;
		}
		int luma = img.getLuma(x, y);
		switch (state) {
		case 0:
			if (luma > (int)upperLuma) { state = 1; run = 0; }
			break;
		case 1:
			if (luma > (int)upperLuma) {
				if (++run > 2) { state = 2; ++upperCount; }
			} else {
				state = 0;
			}
			break;
		case 2:
			if (luma < (int)lowerLuma) { state = 3; run = 0; }
			break;
		case 3:
			if (luma < (int)upperLuma) {
				if (++run > 2) { state = 0; ++lowerCount; }
			} else {
				state = 2;
			}
			break;
		}
	}

	if (upperCount != 3 || lowerCount <= 1) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorFlare.cpp", 229,
		           "CAMERA_IMGTEST_ERR_COLOR_FRALE_ERROR x[%d] y[%d]\n", start.x, start.y);
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorFlare.cpp", 230,
		           "UpperCount %d  LowCount %d\n", upperCount, lowerCount);
		return CAMERA_IMGTEST_ERR_COLOR_FLARE;
	}
	return SCE_OK;
}

int CCameraImgTestColorFlare::execute(const CImgData &img, const CParamBase &param,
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

	static const int kAxis[4] = { 0, 1, 1, 0 };
	for (int i = 0; i < 4; ++i) {
		CPosition start = mapRatio(img, cfg.pos[i]);
		int ret = check_flare_line(img, start, kAxis[i], cfg.scanLength, cfg.upperLuma, cfg.lowerLuma);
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
