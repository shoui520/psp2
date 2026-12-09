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

#define CAMERA_IMGTEST_ERR_INVALID_PARAM          ((int)0xC0000001)
#define CAMERA_IMGTEST_ERR_ACCESS_POS             ((int)0xC0000002)
#define CAMERA_IMGTEST_ERR_WHITE_DOT              ((int)0xC0010001)
#define CAMERA_IMGTEST_ERR_WHITE_SPOT             ((int)0xC0010002)
#define CAMERA_IMGTEST_ERR_WHITE_SHADING          ((int)0xC0010003)
#define CAMERA_IMGTEST_ERR_WHITE_BLACK            ((int)0xC0010004)
#define CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_UNKNOWN   ((int)0xC0020001)
#define CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_OUT_LIMIT ((int)0xC0020002)
#define CAMERA_IMGTEST_ERR_COLOR_REDSQUARE_DISTORT   ((int)0xC0020003)
#define CAMERA_IMGTEST_ERR_COLOR_RESO             ((int)0xC0020005)
#define CAMERA_IMGTEST_ERR_COLOR_RGB              ((int)0xC0020007)
#define CAMERA_IMGTEST_ERR_COLOR_FLARE            ((int)0xC0020009)
#define CAMERA_IMGTEST_ERR_COLOR_SOLARI           ((int)0xC002000B)

class CPosition {
public:
	int x;
	int y;
	CPosition(int px = -1, int py = -1) : x(px), y(py) {}
	virtual ~CPosition() {}
};

class CPositionRatio {
public:
	int x;
	int y;
	CPositionRatio(int rx = 0, int ry = 0) : x(rx), y(ry) {}
	virtual ~CPositionRatio() {}
};

class CImgData {
public:
	int             format; /* 0 = YUV422, 1 = ARGB, 2 = ABGR */
	int             width;
	int             height;
	int             stride;
	const SceUInt8 *data;

	CImgData(const SceUInt8 *buf = SCE_NULL, int w = 0, int h = 0, int s = 0, int fmt = 2)
	    : format(fmt), width(w), height(h), stride(s > 0 ? s : w * ((fmt == 0) ? 2 : 4)), data(buf) {}
	virtual ~CImgData() {}

	bool isValidPos(int x, int y) const {
		return (data != SCE_NULL && x >= 0 && y >= 0 && x < width && y < height);
	}

	void getRgb(int x, int y, SceUInt8 &r, SceUInt8 &g, SceUInt8 &b) const {
		if (!isValidPos(x, y)) {
			r = g = b = 0;
			return;
		}
		if (format == 0) {
			SceUInt8 yVal = data[y * stride + x * 2 + 1];
			r = g = b = yVal;
		} else if (format == 1) {
			const SceUInt8 *p = data + y * stride + x * 4;
			b = p[0]; g = p[1]; r = p[2];
		} else {
			const SceUInt8 *p = data + y * stride + x * 4;
			r = p[0]; g = p[1]; b = p[2];
		}
	}

	int getLuma(int x, int y) const {
		if (!isValidPos(x, y))
			return -1;
		if (format == 0)
			return (int)data[y * stride + x * 2 + 1];
		SceUInt8 r, g, b;
		getRgb(x, y, r, g, b);
		return (299 * (int)r + 587 * (int)g + 114 * (int)b + 500) / 1000;
	}

	static void rgbToHsv(SceUInt8 r8, SceUInt8 g8, SceUInt8 b8, double &h, double &s, double &v) {
		double r = (double)r8 / 255.0;
		double g = (double)g8 / 255.0;
		double b = (double)b8 / 255.0;
		double mx = (r >= g) ? r : g;
		if (b > mx) mx = b;
		double mn = (r <= g) ? r : g;
		if (b < mn) mn = b;
		double diff = mx - mn;
		v = mx;
		if (mx < 1e-8) {
			h = 0.0; s = 0.0; v = 0.0;
			return;
		}
		s = diff / mx;
		if (diff < 1e-8) {
			h = 0.0;
		} else if (mx - r < 1e-8) {
			h = (g - b) * 60.0 / diff;
		} else if (mx - g < 1e-8) {
			h = (b - r) * 60.0 / diff + 120.0;
		} else {
			h = (r - g) * 60.0 / diff + 240.0;
		}
		if (h < 0.0)
			h += 360.0;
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
	SceUInt16 hsv[3][3]; /* [R,G,B][H*100, S*10000, V*10000] */
	CCameraImgTestColorRGBResult() { memset(hsv, 0, sizeof(hsv)); }
};

class CCameraImgTestColorResolutionResult : public CCameraImgTestResult {
public:
	SceUInt16 contrastH[5];
	SceUInt16 contrastV[5];
	CCameraImgTestColorResolutionResult() {
		memset(contrastH, 0, sizeof(contrastH));
		memset(contrastV, 0, sizeof(contrastV));
	}
};

class CCameraImgTestWhiteShadingResult : public CCameraImgTestResult {
public:
	SceInt16 cornerDropPct[4]; /* TL, BL, TR, BR */
	CCameraImgTestWhiteShadingResult() {
		cornerDropPct[0] = cornerDropPct[1] = cornerDropPct[2] = cornerDropPct[3] = -1;
	}
};

class ICameraImgTest {
public:
	virtual ~ICameraImgTest() {}
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result) = 0;
};

class CCameraImgTestBase : public ICameraImgTest {
public:
	int errX;
	int errY;
	CCameraImgTestBase() : errX(-1), errY(-1) {}
	virtual ~CCameraImgTestBase() {}
};

class ICameraImgTestColor : public CCameraImgTestBase {
public:
	CPosition corners[4]; /* TL, BL, TR, BR found by RedSquare */
	ICameraImgTestColor() {}
	virtual ~ICameraImgTestColor() {}

	void setCorners(const CPosition c[4]) {
		for (int i = 0; i < 4; ++i) corners[i] = c[i];
	}

	/* Map percentage ratio (0..100, 0..100) onto bilinear chart coordinates */
	CPosition mapRatio(const CImgData &img, const CPositionRatio &ratio) const {
		if (corners[0].x >= 0 && corners[1].x >= 0 && corners[2].x >= 0 && corners[3].x >= 0) {
			float u = (float)ratio.x / 100.0f;
			float v = (float)ratio.y / 100.0f;
			float topX = (float)corners[0].x + u * (float)(corners[2].x - corners[0].x);
			float topY = (float)corners[0].y + u * (float)(corners[2].y - corners[0].y);
			float botX = (float)corners[1].x + u * (float)(corners[3].x - corners[1].x);
			float botY = (float)corners[1].y + u * (float)(corners[3].y - corners[1].y);
			return CPosition((int)(topX + v * (botX - topX) + 0.5f),
			                 (int)(topY + v * (botY - topY) + 0.5f));
		}
		return CPosition((img.width * ratio.x) / 100, (img.height * ratio.y) / 100);
	}
};

/* =========================================================================
 * Authentic Parameter Classes (matched to cameraTest.c wire layouts)
 * ========================================================================= */
class CCameraImgTestWhiteCheckDotParam : public CParamBase {
public:
	SceInt32 diffThreshold;
	CCameraImgTestWhiteCheckDotParam() : diffThreshold(30) {}
};

class CCameraImgTestWhiteCheckSpotParam : public CParamBase {
public:
	SceInt32 innerSize;
	SceInt32 outerSize;
	SceInt32 blockStep;
	SceInt32 darkMin;
	float    darkRatio;
	SceInt32 brightMin;
	float    brightRatio;
	SceInt32 maxPixels;
	SceInt32 maxSpots;
	CCameraImgTestWhiteCheckSpotParam()
	    : innerSize(3), outerSize(35), blockStep(40), darkMin(1), darkRatio(1.5f),
	      brightMin(3), brightRatio(3.0f), maxPixels(25000), maxSpots(50) {}
};

class CCameraImgTestWhiteCheckShadingParam : public CParamBase {
public:
	SceInt32 blockSize;
	SceInt32 maxDropPct;
	CCameraImgTestWhiteCheckShadingParam() : blockSize(32), maxDropPct(40) {}
};

class CCameraImgTestColorRedSquareParam : public CParamBase {
public:
	SceInt32 hRef;
	SceInt32 hRange;
	float    sMin;
	float    vMin;
	SceInt32 searchW;
	SceInt32 searchH;
	SceInt32 minSide;
	SceInt32 distortionPct;
	CCameraImgTestColorRedSquareParam()
	    : hRef(0), hRange(40), sMin(0.20f), vMin(0.30f),
	      searchW(200), searchH(200), minSide(20), distortionPct(10) {}
};

class CCameraImgTestColorFlareParam : public CParamBase {
public:
	SceInt32       scanLength;
	SceUInt8       upperLuma;
	SceUInt8       lowerLuma;
	CPositionRatio pos[4];
	CCameraImgTestColorFlareParam()
	    : scanLength(70), upperLuma(150), lowerLuma(50) {
		pos[0] = CPositionRatio(50, 2);
		pos[1] = CPositionRatio(2, 50);
		pos[2] = CPositionRatio(87, 50);
		pos[3] = CPositionRatio(50, 78);
	}
};

class CCameraImgTestColorResolutionParam : public CParamBase {
public:
	SceInt32       blockSize;
	float          thresholdH;
	float          thresholdV;
	CPositionRatio pos[5];
	CCameraImgTestColorResolutionParam()
	    : blockSize(16), thresholdH(0.30f), thresholdV(0.30f) {
		pos[0] = CPositionRatio(50, 50);
		pos[1] = CPositionRatio(20, 20);
		pos[2] = CPositionRatio(80, 20);
		pos[3] = CPositionRatio(20, 80);
		pos[4] = CPositionRatio(80, 80);
	}
};

class CCameraImgTestColorRGBParam : public CParamBase {
public:
	SceInt32       hRef[3];
	SceInt32       hRange[3];
	float          sMin[3];
	float          vMin[3];
	SceInt32       patchSize;
	CPositionRatio pos[3];
	CCameraImgTestColorRGBParam() : patchSize(16) {
		hRef[0] = 0;   hRange[0] = 40; sMin[0] = 0.2f; vMin[0] = 0.2f; pos[0] = CPositionRatio(30, 50);
		hRef[1] = 120; hRange[1] = 40; sMin[1] = 0.2f; vMin[1] = 0.2f; pos[1] = CPositionRatio(50, 50);
		hRef[2] = 240; hRange[2] = 40; sMin[2] = 0.2f; vMin[2] = 0.2f; pos[2] = CPositionRatio(70, 50);
	}
};

class CCameraImgTestColorSolariParam : public CParamBase {
public:
	CPositionRatio centerPos;
	CPositionRatio leftPos;
	CPositionRatio rightPos;
	SceInt32       testLength;
	SceUInt8       stepThreshold;
	CCameraImgTestColorSolariParam()
	    : centerPos(28, 87), leftPos(24, 87), rightPos(33, 87),
	      testLength(200), stepThreshold(4) {}
};

/* =========================================================================
 * Concrete Test Classes
 * ========================================================================= */
class CCameraImgTestColorRedSquare : public ICameraImgTestColor {
public:
	CCameraImgTestColorRedSquareParam cfg;
	CPosition detectedCorners[4];
	CPosition chartCenter;

	int setParam(const CCameraImgTestColorRedSquareParam &p);
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorResolution : public ICameraImgTestColor {
public:
	CCameraImgTestColorResolutionParam cfg;
	CCameraImgTestColorResolutionResult lastResult;

	class CResolutionCheckerParam : public CParamBase {};
	class CResolutionChecker {
	public:
		float measureEdgeContrast(const CImgData &img, int x0, int y0, int w, int h) const;
	};
	int setParam(const CCameraImgTestColorResolutionParam &p);
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorRGB : public ICameraImgTestColor {
public:
	CCameraImgTestColorRGBParam cfg;
	CCameraImgTestColorRGBResult lastResult;

	int setParam(const CCameraImgTestColorRGBParam &p);
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorFlare : public ICameraImgTestColor {
public:
	CCameraImgTestColorFlareParam cfg;

	int setParam(const CCameraImgTestColorFlareParam &p);
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestColorSolari : public ICameraImgTestColor {
public:
	CCameraImgTestColorSolariParam cfg;

	int setParam(const CCameraImgTestColorSolariParam &p);
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckDot : public CCameraImgTestBase {
public:
	CCameraImgTestWhiteCheckDotParam cfg;
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckSpot : public CCameraImgTestBase {
public:
	CCameraImgTestWhiteCheckSpotParam cfg;
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckBlack : public CCameraImgTestBase {
public:
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

class CCameraImgTestWhiteCheckShading : public CCameraImgTestBase {
public:
	CCameraImgTestWhiteCheckShadingParam cfg;
	CCameraImgTestWhiteShadingResult lastResult;
	virtual int execute(const CImgData &img, const CParamBase &param, CCameraImgTestResult &result);
};

#endif /* NGP_KERMIT_CAMERA_IMG_TEST_H */
