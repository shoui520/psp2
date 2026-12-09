/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CCameraImgTestColorRGB.cpp
 *
 * Color balance (R/G/B patch mean) evaluation + white-field defect/shading checks
 * and C entry point pdLibCameraRunImgTest.
 */

#include "CameraImgTest.h"

int CCameraImgTestColorRGB::execute(const CImgData &img, const CParamBase &param,
                                    CCameraImgTestResult &result)
{
	if (img.data == SCE_NULL || img.width <= 0 || img.height <= 0) {
		PD_LOG_ERR("./cameraImgTest/CCameraImgTestColorRGB.cpp", 54, "invalid image data\n");
		result.passed = 0;
		result.errorCode = SCE_PD_ERROR_INVALID_ARG;
		return SCE_PD_ERROR_INVALID_ARG;
	}

	SceUInt64 sumR = 0, sumG = 0, sumB = 0;
	int count = img.width * img.height;
	for (int y = 0; y < img.height; ++y) {
		for (int x = 0; x < img.width; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			sumR += r; sumG += g; sumB += b;
		}
	}

	float avg = (count > 0) ? ((float)(sumR + sumG + sumB) / (float)(count * 3)) : 0.0f;
	result.metric = avg;
	result.passed = (avg >= (float)param.thresholdMin && avg <= (float)param.thresholdMax) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}

int CCameraImgTestWhiteCheckDot::execute(const CImgData &img, const CParamBase &param,
                                         CCameraImgTestResult &result)
{
	int defects = 0;
	for (int y = 1; y < img.height - 1; ++y) {
		for (int x = 1; x < img.width - 1; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			int luma = (r + g + b) / 3;
			if (luma < param.thresholdMin)
				++defects;
		}
	}
	result.metric = (float)defects;
	result.passed = (defects <= param.thresholdMax) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}

int CCameraImgTestWhiteCheckSpot::execute(const CImgData &img, const CParamBase &param,
                                          CCameraImgTestResult &result)
{
	CCameraImgTestWhiteCheckDot dotCheck;
	return dotCheck.execute(img, param, result);
}

int CCameraImgTestWhiteCheckBlack::execute(const CImgData &img, const CParamBase &param,
                                           CCameraImgTestResult &result)
{
	int bright = 0;
	for (int y = 0; y < img.height; ++y) {
		for (int x = 0; x < img.width; ++x) {
			SceUInt8 r, g, b;
			img.getRgb(x, y, r, g, b);
			if (((r + g + b) / 3) > param.thresholdMax)
				++bright;
		}
	}
	result.metric = (float)bright;
	result.passed = (bright == 0) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}

int CCameraImgTestWhiteCheckShading::execute(const CImgData &img, const CParamBase &param,
                                             CCameraImgTestResult &result)
{
	SceUInt8 r, g, b;
	img.getRgb(img.width / 2, img.height / 2, r, g, b);
	float center = (float)(r + g + b) / 3.0f;
	img.getRgb(8, 8, r, g, b);
	float corner = (float)(r + g + b) / 3.0f;
	result.metric = (center > 0.0f) ? (corner * 100.0f / center) : 0.0f;
	result.passed = (result.metric >= (float)param.thresholdMin) ? 1 : 0;
	result.errorCode = SCE_OK;
	return SCE_OK;
}

extern "C" int pdLibCameraRunImgTest(int testType, const void *imgBuf, int width, int height,
                                     const void *paramPtr, void *resultPtr)
{
	CImgData img((const SceUInt8 *)imgBuf, width, height);
	CParamBase defaultParam(10, 245);
	const CParamBase &param = paramPtr ? *(const CParamBase *)paramPtr : defaultParam;
	CCameraImgTestResult localRes;
	CCameraImgTestResult &res = resultPtr ? *(CCameraImgTestResult *)resultPtr : localRes;

	switch (testType) {
	case 0: { CCameraImgTestColorRedSquare t;   return t.execute(img, param, res); }
	case 1: { CCameraImgTestColorResolution t;  return t.execute(img, param, res); }
	case 2: { CCameraImgTestColorRGB t;         return t.execute(img, param, res); }
	case 3: { CCameraImgTestColorFlare t;       return t.execute(img, param, res); }
	case 4: { CCameraImgTestColorSolari t;      return t.execute(img, param, res); }
	case 5: { CCameraImgTestWhiteCheckDot t;    return t.execute(img, param, res); }
	case 6: { CCameraImgTestWhiteCheckSpot t;   return t.execute(img, param, res); }
	case 7: { CCameraImgTestWhiteCheckBlack t;  return t.execute(img, param, res); }
	case 8: { CCameraImgTestWhiteCheckShading t; return t.execute(img, param, res); }
	default: return SCE_PD_ERROR_INVALID_ARG;
	}
}
