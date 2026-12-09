/*
 * NGP/kermit/src/lib/libpd/cameraImgTest/CameraImgTest.h
 *
 * Authentic Sony C++ class hierarchy from factTest RTTI (cxx.tsv):
 *   CImgData, CPosition, CPositionRatio, CParamBase, CCameraImgTestResult,
 *   ICameraImgTest, CCameraImgTestBase, ICameraImgTestColor,
 *   CCameraImgTestColor{RedSquare,Resolution,RGB,Flare,Solari},
 *   CCameraImgTestWhiteCheck{Dot,Spot,Black,Shading}.
 */

#ifndef NGP_KERMIT_CAMERA_IMG_TEST_H
#define NGP_KERMIT_CAMERA_IMG_TEST_H

#include "libpd.h"

class CPosition {
public:
	int x;
	int y;
	CPosition(int px = 0, int py = 0) : x(px), y(py) {}
	virtual ~CPosition() {}
};

class CPositionRatio {
public:
	float x;
	float y;
	CPositionRatio(float rx = 0.0f, float ry = 0.0f) : x(rx), y(ry) {}
	virtual ~CPositionRatio() {}
};

class CImgData {
public:
	const SceUInt8 *data;
	int width;
	int height;
	int stride;

	CImgData(const SceUInt8 *buf = SCE_NULL, int w = 0, int h = 0, int s = 0)
	    : data(buf), width(w), height(h), stride(s > 0 ? s : w * 4) {}
	virtual ~CImgData() {}

	void getRgb(int x, int y, SceUInt8 &r, SceUInt8 &g, SceUInt8 &b) const {
		if (data == SCE_NULL || x < 0 || y < 0 || x >= width || y >= height) {
			r = g = b = 0;
			return;
		}
		const SceUInt8 *p = data + y * stride + x * 4;
		r = p[0];
		g = p[1];
		b = p[2];
	}
};

class CParamBase {
public:
	int thresholdMin;
	int thresholdMax;
	CParamBase(int mn = 0, int mx = 255) : thresholdMin(mn), thresholdMax(mx) {}
	virtual ~CParamBase() {}
};

class CCameraImgTestResult {
public:
	int   passed;
	int   errorCode;
	float metric;
	CCameraImgTestResult() : passed(0), errorCode(0), metric(0.0f) {}
	virtual ~CCameraImgTestResult() {}
};

class CCameraImgTestColorRGBResult : public CCameraImgTestResult {
public:
	float avgR, avgG, avgB;
	CCameraImgTestColorRGBResult() : avgR(0.0f), avgG(0.0f), avgB(0.0f) {}
};

class CCameraImgTestColorResolutionResult : public CCameraImgTestResult {
public:
	float contrastH, contrastV;
	CCameraImgTestColorResolutionResult() : contrastH(0.0f), contrastV(0.0f) {}
};

class CCameraImgTestWhiteShadingResult : public CCameraImgTestResult {
public:
	float centerLuma, cornerMinRatio;
	CCameraImgTestWhiteShadingResult() : centerLuma(0.0f), cornerMinRatio(0.0f) {}
};

class ICameraImgTest {
public:
	virtual ~ICameraImgTest() {}
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result) = 0;
};

class CCameraImgTestBase : public ICameraImgTest {
public:
	virtual ~CCameraImgTestBase() {}
};

class ICameraImgTestColor : public CCameraImgTestBase {
public:
	virtual ~ICameraImgTestColor() {}
};

class CCameraImgTestColorRedSquareParam : public CParamBase {};
class CCameraImgTestColorResolutionParam : public CParamBase {};
class CCameraImgTestColorRGBParam : public CParamBase {};
class CCameraImgTestColorFlareParam : public CParamBase {};
class CCameraImgTestColorSolariParam : public CParamBase {};
class CCameraImgTestWhiteCheckDotParam : public CParamBase {};
class CCameraImgTestWhiteCheckSpotParam : public CParamBase {};
class CCameraImgTestWhiteCheckShadingParam : public CParamBase {};

class CCameraImgTestColorRedSquare : public ICameraImgTestColor {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorResolution : public ICameraImgTestColor {
public:
	class CResolutionCheckerParam : public CParamBase {};
	class CResolutionChecker {
	public:
		float measureEdgeContrast(const CImgData &img, int x0, int y0, int w, int h) const;
	};
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorRGB : public ICameraImgTestColor {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorFlare : public ICameraImgTestColor {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorSolari : public ICameraImgTestColor {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckDot : public CCameraImgTestBase {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckSpot : public CCameraImgTestBase {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckBlack : public CCameraImgTestBase {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckShading : public CCameraImgTestBase {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

#endif /* NGP_KERMIT_CAMERA_IMG_TEST_H */
