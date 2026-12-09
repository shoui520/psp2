/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorSolari.cpp
 *
 * Solarization / highlight inversion detection for camera factory test.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorSolari::execute(const CImgData &img, const CParamBase &param,
                                       CCameraImgTestResult &result)
{
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorSolari.cpp", 44, "invalid image data\n");
		result.passed = 0;
		result.errorCode = SCE_PD_ERROR_INVALID_ARG;
		return SCE_PD_ERROR_INVALID_ARG;
	}

	int minCenter = 255;
	int cx = img.width / 2, cy = img.height / 2;
	for (int y = cy - 16; y < cy + 16; ++y) {
		for (int x = cx - 16; x < cx + 16; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			int luma = (r + g + b) / 3;
			if (luma < minCenter) minCenter = luma;
		}
	}

	result.metric = (float)minCenter;
	result.passed = (minCenter >= param.thresholdMin) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}
