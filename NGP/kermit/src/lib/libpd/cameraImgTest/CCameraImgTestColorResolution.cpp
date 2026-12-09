/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorResolution.cpp
 *
 * MTF / edge-contrast optical focus & resolution checker for camera factory test.
 */

#include "CameraImgTest.h"

float CCameraImgTestColorResolution::CResolutionChecker::measureEdgeContrast(
    const CImgData &img, int x0, int y0, int w, int h) const
{
	int minLuma = 255, maxLuma = 0;
	for (int y = y0; y < y0 + h && y < img.height; ++y) {
		for (int x = x0; x < x0 + w && x < img.width; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			int luma = (299 * r + 587 * g + 114 * b) / 1000;
			if (luma < minLuma) minLuma = luma;
			if (luma > maxLuma) maxLuma = luma;
		}
	}
	if (maxLuma + minLuma == 0)
		return 0.0f;
	return (float)(maxLuma - minLuma) / (float)(maxLuma + minLuma);
}

int CCameraImgTestColorResolution::execute(const CImgData &img, const CParamBase &param,
                                           CCameraImgTestResult &result)
{
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorResolution.cpp", 62, "invalid image data\n");
		result.passed = 0;
		result.errorCode = SCE_PD_ERROR_INVALID_ARG;
		return SCE_PD_ERROR_INVALID_ARG;
	}

	CResolutionChecker checker;
	float c = checker.measureEdgeContrast(img, img.width / 4, img.height / 4,
	                                      img.width / 2, img.height / 2);
	result.metric = c * 100.0f;
	result.passed = (result.metric >= (float)param.thresholdMin) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}
