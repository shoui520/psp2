/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorRedSquare.cpp
 *
 * Red chart target alignment & color-chart ROI locator for camera factory test.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorRedSquare::execute(const CImgData &img, const CParamBase &param,
                                          CCameraImgTestResult &result)
{
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorRedSquare.cpp", 48, "invalid image data\n");
		result.passed = 0;
		result.errorCode = SCE_PD_ERROR_INVALID_ARG;
		return SCE_PD_ERROR_INVALID_ARG;
	}

	int redPixels = 0;
	int total = img.width * img.height;
	for (int y = 0; y < img.height; ++y) {
		for (int x = 0; x < img.width; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			if (r > 128 && (int)r > (int)g + 40 && (int)r > (int)b + 40)
				++redPixels;
		}
	}

	result.metric = (total > 0) ? ((float)redPixels * 100.0f / (float)total) : 0.0f;
	result.passed = (result.metric >= (float)param.thresholdMin) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}
