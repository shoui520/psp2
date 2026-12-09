/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorFlare.cpp
 *
 * Optical lens flare / stray-light evaluation for camera factory test.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorFlare::execute(const CImgData &img, const CParamBase &param,
                                      CCameraImgTestResult &result)
{
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorFlare.cpp", 44, "invalid image data\n");
		result.passed = 0;
		result.errorCode = SCE_PD_ERROR_INVALID_ARG;
		return SCE_PD_ERROR_INVALID_ARG;
	}

	int maxLuma = 0;
	for (int y = 0; y < img.height; ++y) {
		for (int x = 0; x < img.width; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			int luma = (r + g + b) / 3;
			if (luma > maxLuma) maxLuma = luma;
		}
	}

	result.metric = (float)maxLuma;
	result.passed = (maxLuma <= param.thresholdMax) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}
