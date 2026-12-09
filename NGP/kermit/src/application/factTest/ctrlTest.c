/*
 * NGP/kermit/src/application/factTest/ctrlTest.c
 *
 * Digital button pad test, dual analog stick test/calibration/verification UI,
 * and Jig PadTest/AnadevTest command handlers for SDK 4.00 factTest.
 */

#include "factTest.h"

#define CTRL_ERR_THRESHOLD       ((int)0x80EE8440)
#define CTRL_ERR_ABORT_CROSS     ((int)0x80EE8441)
#define CTRL_ERR_DOUBLE_PRESS    ((int)0x80EE8442)
#define CTRL_ERR_CALIB_COMPARE   ((int)0x80EE8443)
#define CTRL_ERR_CALIB_INVALID   ((int)0x80EE8444)
#define CTRL_ERR_PAD_ALREADY_RUN ((int)0x80EE8446)
#define CTRL_ERR_PAD_ALREADY_STP ((int)0x80EE8447)
#define CTRL_ERR_ANA_ALREADY_RUN ((int)0x80EE8448)
#define CTRL_ERR_ANA_ALREADY_STP ((int)0x80EE8449)
#define CTRL_ERR_NOMEM           ((int)0x8001000C)

#define CTRL_ALL_BUTTONS_MASK    0x4031F3F9u

typedef struct CtrlButtonCircle {
	SceUInt32   mask;
	SceInt32    x;
	SceInt32    y;
	const char *label;
	SceInt32    checked;
} CtrlButtonCircle;

typedef struct CtrlAnaPlainHist {
	SceUInt32 maxSamples[4][5][3]; /* [0]=LX, [1]=LY, [2]=RX, [3]=RY */
	SceUInt32 minSamples[4][5][3];
	SceUInt32 maxRingIdx[4][5];
	SceUInt32 minRingIdx[4][5];
} CtrlAnaPlainHist;

/* 16 digital buttons table (0x818ED868..0x818ED9A8) */
static CtrlButtonCircle s_padButtons[16] = {
	{ 0x00000100u, 130,  80, "L",        0 },
	{ 0x00000010u, 230, 160, "UP",       0 },
	{ 0x00000080u, 130, 240, "LEFT",     0 },
	{ 0x00000020u, 330, 240, "RIGHT",    0 },
	{ 0x00000040u, 230, 320, "DOWN",     0 },
	{ 0x00000200u, 830,  80, "R",        0 },
	{ 0x00001000u, 730, 160, "TRIANGLE", 0 },
	{ 0x00008000u, 630, 240, "SQUARE",   0 },
	{ 0x00002000u, 830, 240, "CIRCLE",   0 },
	{ 0x00004000u, 730, 320, "CROSS",    0 },
	{ 0x00000001u, 730, 400, "SELECT",   0 },
	{ 0x00000008u, 830, 400, "START",    0 },
	{ 0x00010000u, 230, 400, "PS",       0 },
	{ 0x00200000u, 530,  80, "VOL-",     0 },
	{ 0x00100000u, 630,  80, "VOL+",     0 },
	{ 0x40000000u, 330,  80, "POWER",    0 },
};

/* 16 analog zone markers (0x818ED9A8..0x818EDAE8) */
static CtrlButtonCircle s_anaCardinalRight[4] = {
	{ 0x01u, 690, 110, "", 0 },
	{ 0x02u, 860, 280, "", 0 },
	{ 0x04u, 690, 450, "", 0 },
	{ 0x08u, 520, 280, "", 0 },
};

static CtrlButtonCircle s_anaCardinalLeft[4] = {
	{ 0x10u, 270, 110, "", 0 },
	{ 0x20u, 440, 280, "", 0 },
	{ 0x40u, 270, 450, "", 0 },
	{ 0x80u, 100, 280, "", 0 },
};

static CtrlButtonCircle s_anaCornerRight[4] = {
	{ 0x01u, 570, 160, "", 0 },
	{ 0x02u, 810, 160, "", 0 },
	{ 0x04u, 570, 400, "", 0 },
	{ 0x08u, 810, 400, "", 0 },
};

static CtrlButtonCircle s_anaCornerLeft[4] = {
	{ 0x10u, 150, 160, "", 0 },
	{ 0x20u, 390, 160, "", 0 },
	{ 0x40u, 150, 400, "", 0 },
	{ 0x80u, 390, 400, "", 0 },
};

static const PdPoint s_anaCheckPoints[4] = {
	{ 270, 110 },
	{ 440, 280 },
	{ 270, 450 },
	{ 100, 280 },
};

static SceUInt32        s_anaPassColor = 0x00FF00;
static SceUID           s_anadevStopEvf = -1;
static SceUID           s_padStopEvf = -1;
static SceUID           s_anadevThreadId = -1;
static SceUID           s_padThreadId = -1;

static SceUInt8         s_anaHitMap[2][17];
static SceUInt32        s_lastHighlightBtn;
static CtrlAnaPlainHist s_anaPlainHist;
static SceInt32         s_apDevInfoCached;
static SceInt8          s_apDevInfo[12];
static SceUInt8         s_jigAnadevResultR;
static SceUInt8         s_jigAnadevResultL;
static SceUInt32        s_jigPadPrevButtons;
static SceUInt32        s_jigPadAccumButtons;
static SceInt32         s_jigPadLastErr;
static SceUInt32        s_manualPadPrevButtons;

static int _pdCtrlUpdateZoneMask(const SceUInt8 stick[4], int isLeft)
{
	SceUInt32 x = isLeft ? stick[0] : stick[2];
	SceUInt32 y = isLeft ? stick[1] : stick[3];
	int seg = 16;
	int mask;
	int i;

	if ((x == 0 && y <= 8) || (y == 0 && x <= 8))
		seg = 0;
	else if (y == 0 && (SceUInt8)(x - 48) <= 0x1Fu)
		seg = 1;
	else if (y == 0 && (SceUInt8)(x - 112) <= 0x1Fu)
		seg = 2;
	else if (y == 0 && (SceUInt8)(x + 80) <= 0x1Fu)
		seg = 3;
	else if ((x == 255 && y <= 8) || (y == 0 && x > 0xF7u))
		seg = 4;
	else if (x == 255 && (SceUInt8)(y - 48) <= 0x1Fu)
		seg = 5;
	else if (x == 255 && (SceUInt8)(y - 112) <= 0x1Fu)
		seg = 6;
	else if (x == 255 && (SceUInt8)(y + 80) <= 0x1Fu)
		seg = 7;
	else if ((x == 255 && y > 0xF7u) || (y == 255 && x > 0xF7u))
		seg = 8;
	else if (y == 255 && (SceUInt8)(x + 80) <= 0x1Fu)
		seg = 9;
	else if (y == 255 && (SceUInt8)(x - 112) <= 0x1Fu)
		seg = 10;
	else if (y == 255 && (SceUInt8)(x - 48) <= 0x1Fu)
		seg = 11;
	else if ((x == 0 && y > 0xF7u) || (y == 255 && x <= 8))
		seg = 12;
	else if (x == 0 && (SceUInt8)(y + 80) <= 0x1Fu)
		seg = 13;
	else if (x == 0 && (SceUInt8)(y - 112) <= 0x1Fu)
		seg = 14;
	else if (x == 0 && (SceUInt8)(y - 48) <= 0x1Fu)
		seg = 15;

	SceUInt8 cnt = (SceUInt8)(s_anaHitMap[isLeft][seg] + 1);
	if (cnt == 255)
		cnt = 1;
	s_anaHitMap[isLeft][seg] = cnt;

	mask = isLeft ? 0xF0 : 0x0F;
	for (i = 0; i < 5; i++) {
		if (s_anaHitMap[isLeft][i] == 0) {
			mask &= ~(isLeft ? 0x10 : 0x01);
			break;
		}
	}
	for (i = 4; i < 9; i++) {
		if (s_anaHitMap[isLeft][i] == 0) {
			mask &= ~(isLeft ? 0x20 : 0x02);
			break;
		}
	}
	for (i = 8; i < 13; i++) {
		if (s_anaHitMap[isLeft][i] == 0) {
			mask &= ~(isLeft ? 0x40 : 0x04);
			break;
		}
	}
	for (i = 12; i < 16; i++) {
		if (s_anaHitMap[isLeft][i] == 0) {
			mask &= ~(isLeft ? 0x80 : 0x08);
			break;
		}
	}
	return mask;
}

static int _pdCtrlFreeANCheck(const SceUInt8 stick[4])
{
	int ret = 0;
	int i;

	for (i = 0; i < 4; i++) {
		if ((SceUInt32)(stick[i] - 96) > 0x40u) {
			ret = CTRL_ERR_THRESHOLD;
			pdDbgPrint("%s:%d: error: ThresholdError!(0x%02x)\n", "ctrlTest.c", 1636, stick[i]);
		} else {
			pdDbgPrint("%s:%d: debug: Threshold OK!(%d:0x%02x)\n", "ctrlTest.c", 1634, i, stick[i]);
		}
	}
	return ret;
}

static int _pdCtrlDrawPadLayout(void)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;
	int ret;
	int i;

	pdTestClearMainFb();
	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 2;
	style.fgColor = 0xFFFFFF;
	style.bgColor = 0;

	ret = pdLibDrawPaint(&surf, 0xFFFFFF);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibDrawPaint = 0x%08x\n", "ctrlTest.c", 874, ret);
		return ret;
	}
	for (i = 0; i < 16; i++) {
		s_padButtons[i].checked = 0;
		pt.x = s_padButtons[i].x;
		pt.y = s_padButtons[i].y;
		pdLibDrawCircleFill(&surf, &pt, 30, 0x0000FF);
		style.fgColor = 0xFFFFFF;
		style.bgColor = 0x0000FF;
		ret = pdLibFontDrawCenter(&surf, &pt, s_padButtons[i].label, &style);
		style.bgColor = 0;
	}
	return ret;
}

static int _pdCtrlHighlightPadButton(SceUInt32 buttons)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;
	int i;

	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	s_lastHighlightBtn = buttons;
	style.sizeOrAlign = 2;
	style.fgColor = 0xFFFFFF;
	style.bgColor = 0;

	for (i = 0; i < 16; i++) {
		pt.x = s_padButtons[i].x;
		pt.y = s_padButtons[i].y;
		if (s_padButtons[i].mask == buttons && s_lastHighlightBtn == buttons) {
			pdLibDrawCircleFill(&surf, &pt, 30, 0x00FFFF);
		} else {
			pdLibDrawCircleFill(&surf, &pt, 30, 0x0000FF);
			style.fgColor = 0xFFFFFF;
			style.bgColor = 0x0000FF;
			pdLibFontDrawCenter(&surf, &pt, s_padButtons[i].label, &style);
			style.bgColor = 0;
		}
	}
	return 0;
}

static int _pdCtrlDrawPassLabel(void)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;

	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 0;
	style.fgColor = 0x00FF00;
	style.bgColor = 0;
	pdLibSetPoint(&pt, 680, 240);
	pdLibFontDrawCenter(&surf, &pt, "PASS", &style);
	return 0;
}

static int _pdCtrlCheckFreeAnalog(void)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt1, pt2;
	SceCtrlData pad;
	SceUInt8 stick[4];
	int ret;
	int ret2;
	int i;

	ret = pdLibCtrlSetSamplingMode(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 1359, ret);
	} else {
		sceDisplayWaitVblankStart();
		sceDisplayWaitVblankStart();
		surf.fb = pdTestGetCurrentFrameBuffer();
		surf.height = 544;
		surf.width = 960;
		surf.pitch = 960;
		style.sizeOrAlign = 0;
		style.fgColor = 0xFFFFFF;
		style.bgColor = 0;
		pdLibSetPoint(&pt1, 480, 180);
		pdLibSetPoint(&pt2, 480, 220);
		pdTestClearMainFb();
		pdLibFontDrawCenter(&surf, &pt1, "Please release analog pads", &style);
		pdLibFontDrawCenter(&surf, &pt2, "and push circle button.", &style);
		pdTestWaitKeyCtrlNum(1, 0, 0);

		for (i = 0; i < 10; i++) {
			ret = pdLibCtrlDevReadBufferPositive(0, 0, &pad, 1);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibCtrlDevReadBufferPositive = 0x%08x\n", "ctrlTest.c", 1376, ret);
				break;
			}
			stick[0] = pad.lx;
			stick[1] = pad.ly;
			stick[2] = pad.rx;
			stick[3] = pad.ry;
			ret = _pdCtrlFreeANCheck(stick);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: _pdCtrlFreeANCheck = 0x%08x\n", "ctrlTest.c", 1388, ret);
				break;
			}
		}
	}

	ret2 = pdLibCtrlSetSamplingMode(0);
	if (ret2 < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 1397, ret2);
		if (ret >= 0)
			return ret2;
	}
	return ret;
}

static int _pdCtrlDrawAnadevLayout(int useCorners)
{
	PdDrawSurface surf;
	PdPoint p1, p2, p3, p4, c;
	const CtrlButtonCircle *rightTbl = useCorners ? s_anaCornerRight : s_anaCardinalRight;
	const CtrlButtonCircle *leftTbl = useCorners ? s_anaCornerLeft : s_anaCardinalLeft;
	int ret = 0;
	int i;

	pdTestClearMainFb();
	pdLibSetPoint(&p1, 150, 160);
	pdLibSetPoint(&p2, 390, 400);
	pdLibSetPoint(&p3, 570, 160);
	pdLibSetPoint(&p4, 810, 400);
	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	pdLibDrawRect(&surf, &p1, &p2, 0x00FFFF);
	pdLibDrawRect(&surf, &p3, &p4, 0x00FFFF);

	for (i = 0; i < 4; i++) {
		c.x = rightTbl[i].x;
		c.y = rightTbl[i].y;
		pdLibDrawCircleFill(&surf, &c, 20, 0x00FFFF);
	}
	for (i = 0; i < 4; i++) {
		c.x = leftTbl[i].x;
		c.y = leftTbl[i].y;
		ret = pdLibDrawCircleFill(&surf, &c, 20, 0x00FFFF);
	}
	return ret;
}

static int _pdCtrlGetBucketIndex(SceUInt32 val)
{
	if (val <= 0x33u)
		return 0;
	if (val - 52u <= 0x32u)
		return 1;
	if (val - 103u <= 0x31u)
		return 2;
	if ((SceUInt8)(val + 103u) <= 0x32u)
		return 3;
	return 4;
}

static int _pdCtrlRecordPlainSample(const SceUInt8 stick[4], const SceUInt32 plain[4])
{
	int axis;
	for (axis = 0; axis < 4; axis++) {
		int other = axis ^ 1;
		int bucket = _pdCtrlGetBucketIndex(stick[other]);
		if (stick[axis] == 255 && plain[axis] >= 0x8000u) {
			SceUInt32 idx = s_anaPlainHist.maxRingIdx[axis][bucket];
			s_anaPlainHist.maxSamples[axis][bucket][idx] = plain[axis];
			if (++idx == 3)
				idx = 0;
			s_anaPlainHist.maxRingIdx[axis][bucket] = idx;
		}
		if (stick[axis] == 0 && plain[axis] <= 0x7FFEu) {
			SceUInt32 idx = s_anaPlainHist.minRingIdx[axis][bucket];
			s_anaPlainHist.minSamples[axis][bucket][idx] = plain[axis];
			if (++idx == 3)
				idx = 0;
			s_anaPlainHist.minRingIdx[axis][bucket] = idx;
		}
	}
	return 0;
}

static int _pdCtrlCheckIncomplete(int mode)
{
	int i;

	if (mode == 1) {
		for (i = 0; i < 16; i++) {
			if (s_padButtons[i].checked != 1)
				return 1;
		}
		return 0;
	}
	if (mode == 2 || mode == 8) {
		const CtrlButtonCircle *zones = (mode == 8) ? s_anaCardinalLeft : s_anaCardinalRight;
		int baseAxis = (mode == 8) ? 0 : 2;
		SceUInt32 maxX[5], minX[5], maxY[5], minY[5];

		for (i = 0; i < 4; i++) {
			if (zones[i].checked == 0)
				return 1;
		}
		for (i = 0; i < 5; i++) {
			int k;
			SceUInt32 mx = 0, mnx = 0xFFFFFFFFu, my = 0, mny = 0xFFFFFFFFu;
			for (k = 0; k < 3; k++) {
				SceUInt32 vxMax = s_anaPlainHist.maxSamples[baseAxis][i][k];
				SceUInt32 vxMin = s_anaPlainHist.minSamples[baseAxis][i][k];
				SceUInt32 vyMax = s_anaPlainHist.maxSamples[baseAxis + 1][i][k];
				SceUInt32 vyMin = s_anaPlainHist.minSamples[baseAxis + 1][i][k];
				if (vxMax == 0x7FFFu || vxMin == 0x7FFFu || vyMax == 0x7FFFu || vyMin == 0x7FFFu)
					return 1;
				if (k == 0 || vxMax > mx) mx = vxMax;
				if (k == 0 || vxMin < mnx) mnx = vxMin;
				if (k == 0 || vyMax > my) my = vyMax;
				if (k == 0 || vyMin < mny) mny = vyMin;
			}
			maxX[i] = mx;
			minX[i] = mnx;
			maxY[i] = my;
			minY[i] = mny;
		}
		if (maxX[0] < maxX[2] && maxX[2] >= maxX[4] &&
		    minX[0] > minX[2] && minX[2] <= minX[4] &&
		    maxY[0] < maxY[2] && maxY[2] >= maxY[4] &&
		    minY[0] > minY[2]) {
			return (minY[2] > minY[4]) ? 1 : 0;
		}
		return 1;
	}
	return 0;
}

static int _pdCtrlAnaChkInit(int isLeft)
{
	int i, k;
	int baseAxis = isLeft ? 0 : 2;
	CtrlButtonCircle *zones = isLeft ? s_anaCardinalLeft : s_anaCardinalRight;

	memset(s_anaHitMap[isLeft], 0, 17);
	for (i = 0; i < 4; i++)
		zones[i].checked = 0;

	for (i = 0; i < 5; i++) {
		for (k = 0; k < 3; k++) {
			s_anaPlainHist.maxSamples[baseAxis][i][k] = 0x7FFFu;
			s_anaPlainHist.maxSamples[baseAxis + 1][i][k] = 0x7FFFu;
			s_anaPlainHist.minSamples[baseAxis][i][k] = 0x7FFFu;
			s_anaPlainHist.minSamples[baseAxis + 1][i][k] = 0x7FFFu;
		}
		s_anaPlainHist.maxRingIdx[baseAxis][i] = 0;
		s_anaPlainHist.maxRingIdx[baseAxis + 1][i] = 0;
		s_anaPlainHist.minRingIdx[baseAxis][i] = 0;
		s_anaPlainHist.minRingIdx[baseAxis + 1][i] = 0;
	}
	return 0;
}

static int _pdCtrlCompareCalibData(void)
{
	SceUInt8 nvsBuf[16];
	SceUInt8 ramBuf[16];
	int ret;
	int i;

	memset(nvsBuf, 0, sizeof(nvsBuf));
	memset(ramBuf, 0, sizeof(ramBuf));

	ret = pdLibCtrlDevReadApParam(nvsBuf);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlDevReadApParam(), ret=0x%08x\n", "ctrlTest.c", 423, ret);
		return ret;
	}
	ret = pdLibCtrlDevApGetParam(ramBuf, sizeof(ramBuf));
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlDevApGetParam(), ret=0x%08x\n", "ctrlTest.c", 430, ret);
		return ret;
	}

	for (i = 0; i < 8; i++) {
		SceInt32 nvsVal = (SceInt32)(nvsBuf[i * 2] | (nvsBuf[i * 2 + 1] << 8));
		SceInt32 ramVal = (SceInt32)(ramBuf[i * 2] | (ramBuf[i * 2 + 1] << 8));
		SceInt32 diffVal = (ramVal >= nvsVal) ? (ramVal - nvsVal) : (nvsVal - ramVal);

		pdDbgPrint("%s:%d: debug: [%d]: nvs_val = 0x%04x, ram_val = 0x%04x, diff_val = 0x%04x, thr_val = 0x%04x\n",
		           "ctrlTest.c", 440, i, nvsVal, ramVal, diffVal, g_factInfo.anadev_threshold);

		if ((i & 1) != 0) {
			if (nvsVal > ramVal) {
				pdDbgPrint("%s:%d: error: Invalid Anadev CalibrationData, ret=0x%08x\n",
				           "ctrlTest.c", 446, CTRL_ERR_CALIB_INVALID);
				return CTRL_ERR_CALIB_INVALID;
			}
		} else {
			if (nvsVal < ramVal) {
				pdDbgPrint("%s:%d: error: Invalid Anadev CalibrationData, ret=0x%08x\n",
				           "ctrlTest.c", 453, CTRL_ERR_CALIB_INVALID);
				return CTRL_ERR_CALIB_INVALID;
			}
		}
		if (diffVal > g_factInfo.anadev_threshold) {
			pdDbgPrint("%s:%d: error: [%d]: nvs_val = 0x%04x, ram_val = 0x%04x, diff_val = 0x%04x, thr_val = 0x%04x\n",
			           "ctrlTest.c", 461, i, nvsVal, ramVal, diffVal, g_factInfo.anadev_threshold);
			pdDbgPrint("%s:%d: error: AnadevCalib/AnadevTest Compare Error(), ret=0x%08x\n",
			           "ctrlTest.c", 462, CTRL_ERR_CALIB_COMPARE);
			return CTRL_ERR_CALIB_COMPARE;
		}
	}
	return 0;
}

static int _pdCtrlGetAnalogPadPlainData(SceUInt32 outPlain[4])
{
	SceUInt8 raw[8];
	int ret;

	memset(raw, 0, sizeof(raw));
	ret = pdLibCtrlDevGetApDataRaw(raw, sizeof(raw));
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlDevGetApDataRaw(), ret=0x%08x\n", "ctrlTest.c", 1421, ret);
		return ret;
	}

	if (s_apDevInfoCached == 0) {
		ret = pdLibCtrlDevGetApDeviceInfo(s_apDevInfo);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlDevGetApDeviceInfo(), ret=0x%08x\n", "ctrlTest.c", 2417, ret);
			pdDbgPrint("%s:%d: error: _pdCtrlGetAnalogPadDeviceInfo(), ret=0x%08x\n", "ctrlTest.c", 1433, ret);
			return ret;
		}
		s_apDevInfoCached = 1;
	}

	if (outPlain == NULL) {
		pdDbgPrint("%s:%d: error: Invalid Parameter(NULL)\n", "ctrlTest.c", 1443);
		return FACT_ERR_INVALID_ARG;
	}

	SceInt32 r0 = (SceInt32)(raw[0] | (raw[1] << 8));
	SceInt32 r1 = (SceInt32)(raw[2] | (raw[3] << 8));
	SceInt32 r2 = (SceInt32)(raw[4] | (raw[5] << 8));
	SceInt32 r3 = (SceInt32)(raw[6] | (raw[7] << 8));

	SceInt32 lx = r0 * s_apDevInfo[0] + r1 * s_apDevInfo[1];
	SceInt32 ly = r0 * s_apDevInfo[2] + r1 * s_apDevInfo[3];
	SceInt32 rx = r2 * s_apDevInfo[4] + r3 * s_apDevInfo[5];
	SceInt32 ry = r2 * s_apDevInfo[6] + r3 * s_apDevInfo[7];

	outPlain[0] = (SceUInt32)(lx + ((lx < 0) ? 0xFFFF : 0));
	outPlain[1] = (SceUInt32)(ly + ((ly < 0) ? 0xFFFF : 0));
	outPlain[2] = (SceUInt32)(rx + ((rx < 0) ? 0xFFFF : 0));
	outPlain[3] = (SceUInt32)(ry + ((ry < 0) ? 0xFFFF : 0));
	return 0;
}

static int _pdCtrlAnadevCalibSingleLoop(int isLeft)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint ptL, ptR, ptTxt;
	SceCtrlData pad;
	SceUInt8 stick[4];
	SceUInt32 plain[4];
	CtrlButtonCircle *zones = isLeft ? s_anaCardinalLeft : s_anaCardinalRight;
	SceUInt32 prevBtn = 0;
	int abortCnt = 0;
	int ret;
	int ret2;
	char buf[128];

	memset(&s_anaPlainHist, 0, sizeof(s_anaPlainHist));
	ret = _pdCtrlAnaChkInit(isLeft);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdCtrlAnaChkInit(), ret=0x%08x\n", "ctrlTest.c", 1217, ret);
		goto done;
	}

	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	pdLibSetPoint(&ptL, -2, -2);
	pdLibSetPoint(&ptR, -2, -2);

	ret = pdLibCtrlSetSamplingMode(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 1233, ret);
		goto done;
	}

	for (;;) {
		PdPoint *curPt;
		int zoneMask;
		int i;

		ret = pdLibCtrlReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlReadBufferPositive = 0x%08x\n", "ctrlTest.c", 1245, ret);
			goto done;
		}
		stick[0] = pad.lx;
		stick[1] = pad.ly;
		stick[2] = pad.rx;
		stick[3] = pad.ry;

		if ((pad.buttons & SCE_CTRL_CROSS & ~prevBtn) != 0) {
			ret = 16;
			goto done;
		}

		ret = _pdCtrlGetAnalogPadPlainData(plain);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _pdCtrlGetAnalogPadPlainData(), ret=0x%08x\n", "ctrlTest.c", 1264, ret);
			goto done;
		}

		curPt = isLeft ? &ptL : &ptR;
		ret = pdLibDrawCircleFill(&surf, curPt, 2, 0xFFFFFF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 1273, ret);
			goto done;
		}
		pdLibSetPoint(curPt,
		                  (int)(512 * (isLeft ? stick[0] : stick[2]) / 255) + 14,
		                  (int)(512 * (isLeft ? stick[1] : stick[3]) / 255) + 16);
		ret = pdLibDrawCircleFill(&surf, curPt, 2, 0x0000FF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 1288, ret);
			goto done;
		}

		style.sizeOrAlign = 0;
		style.fgColor = 0xFFFFFF;
		style.bgColor = 0;
		snprintf(buf, sizeof(buf) - 1, "%s ch :", isLeft ? "Left " : "Right");
		pdLibSetPoint(&ptTxt, 750, 100);
		pdLibFontDrawCenter(&surf, &ptTxt, buf, &style);

		style.sizeOrAlign = 1;
		pdLibSetPoint(&ptTxt, 750, 160);
		pdLibFontDrawCenter(&surf, &ptTxt, "LeftCh(AD), RightCh(AD) :", &style);
		snprintf(buf, sizeof(buf) - 1, "(%5.0lf,%5.0lf),(%5.0lf,%5.0lf)",
		         (double)plain[0] * 0.015625238422217136,
		         (double)plain[1] * 0.015625238422217136,
		         (double)plain[2] * 0.015625238422217136,
		         (double)plain[3] * 0.015625238422217136);
		pdLibSetPoint(&ptTxt, 750, 180);
		pdLibFontDrawCenter(&surf, &ptTxt, buf, &style);

		pdLibSetPoint(&ptTxt, 750, 220);
		pdLibFontDrawCenter(&surf, &ptTxt, "LeftCh(Val), RightCh(Val) :", &style);
		snprintf(buf, sizeof(buf) - 1, "(%5d,%5d),(%5d,%5d)", stick[0], stick[1], stick[2], stick[3]);
		pdLibSetPoint(&ptTxt, 750, 240);
		pdLibFontDrawCenter(&surf, &ptTxt, buf, &style);

		zoneMask = _pdCtrlUpdateZoneMask(stick, isLeft);
		for (i = 0; i < 4; i++) {
			if (zones[i].mask == (zones[i].mask & (SceUInt32)zoneMask)) {
				PdPoint zpt = { s_anaCardinalLeft[i].x, s_anaCardinalLeft[i].y };
				zones[i].checked = 1;
				pdLibDrawCircleFill(&surf, &zpt, 19, s_anaPassColor);
			}
		}
		if (zoneMask == (isLeft ? 0xF0 : 0x0F))
			_pdCtrlRecordPlainSample(stick, plain);

		if (!_pdCtrlCheckIncomplete(isLeft ? 8 : 2)) {
			ret = 0;
			goto done;
		}

		if ((pad.buttons & SCE_CTRL_CROSS & ~prevBtn) != 0) {
			pdDbgPrint("%s:%d: debug: abortflag = %d\n", "ctrlTest.c", 1323, ++abortCnt);
			if (abortCnt > 4) {
				ret = CTRL_ERR_ABORT_CROSS;
				pdDbgPrint("%s:%d: error: Pressed Cross Button\n", "ctrlTest.c", 1326);
				goto done;
			}
		}
		prevBtn = pad.buttons;
	}

done:
	ret2 = pdLibCtrlSetSamplingMode(0);
	if (ret2 < 0) {
		if (ret >= 0)
			ret = ret2;
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 1336, ret2);
	}
	return ret;
}

static int _pdCtrlAnadevCornerLoop(int isLeft)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint ptL, ptR, ptTxt;
	SceCtrlData pad;
	CtrlButtonCircle *corners = isLeft ? s_anaCornerLeft : s_anaCornerRight;
	SceUInt16 prevBtn = 0;
	int abortCnt = 0;
	int ret;
	int ret2;
	char buf[68];

	style.sizeOrAlign = 1;
	style.fgColor = 0xFFFFFF;
	style.bgColor = 0;

	ret = _pdCtrlAnaChkInit(isLeft);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdCtrlAnaChkInit(), ret=0x%08x\n", "ctrlTest.c", 925, ret);
		goto done;
	}

	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	pdLibSetPoint(&ptL, -2, -2);
	pdLibSetPoint(&ptR, -2, -2);

	ret = pdLibCtrlSetSamplingMode(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 941, ret);
		goto done;
	}

	for (;;) {
		PdPoint *curPt;
		SceUInt32 sx, sy;
		int idx = -1;

		ret = pdLibCtrlReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlReadBufferPositive = 0x%08x\n", "ctrlTest.c", 950, ret);
			goto done;
		}
		curPt = isLeft ? &ptL : &ptR;
		sx = isLeft ? pad.lx : pad.rx;
		sy = isLeft ? pad.ly : pad.ry;

		ret = pdLibDrawCircleFill(&surf, curPt, 2, 0xFFFFFF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 964, ret);
			goto done;
		}
		pdLibSetPoint(curPt,
		                  (int)(240 * sx / 255) + (isLeft ? 150 : 570),
		                  (int)(240 * sy / 255) + 160);
		ret = pdLibDrawCircleFill(&surf, curPt, 2, 0x0000FF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 982, ret);
			goto done;
		}

		if (sx == 0 && sy == 0) idx = 0;
		else if (sx == 255 && sy == 0) idx = 1;
		else if (sx == 0 && sy == 255) idx = 2;
		else if (sx == 255 && sy == 255) idx = 3;

		if (idx >= 0) {
			PdPoint cpt = { corners[idx].x, corners[idx].y };
			corners[idx].checked = 1;
			pdLibDrawCircleFill(&surf, &cpt, 19, 0x00FF00);
		}

		pdLibSetPoint(&ptTxt, 480, 520);
		snprintf(buf, 63, "Left, Right = ( %3d, %3d ), ( %3d, %3d )", pad.lx, pad.ly, pad.rx, pad.ry);
		pdLibFontDrawCenter(&surf, &ptTxt, buf, &style);

		if (corners[0].checked == 1 && corners[1].checked == 1 &&
		    corners[2].checked == 1 && corners[3].checked == 1) {
			ret = 0;
			goto done;
		}

		if (((SceUInt16)pad.buttons & (SceUInt16)~prevBtn & SCE_CTRL_CROSS) != 0) {
			pdDbgPrint("%s:%d: debug: abortflag = %d\n", "ctrlTest.c", 1024, ++abortCnt);
			if (abortCnt > 4) {
				pdDbgPrint("%s:%d: error: Pressed Cross Button\n", "ctrlTest.c", 1027);
				ret = CTRL_ERR_ABORT_CROSS;
				goto done;
			}
		}
		prevBtn = (SceUInt16)pad.buttons;
	}

done:
	ret2 = pdLibCtrlSetSamplingMode(0);
	if (ret2 < 0) {
		if (ret == 0)
			ret = ret2;
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 1037, ret2);
	}
	return ret;
}

static int _pdCtrlStartAnadevTestThread(SceSize args, void *argp)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint ptL, ptR, ptTxt;
	SceCtrlData pad;
	SceUInt8 raw[8];
	SceUInt32 outBits = 0;
	char buf[68];
	int ret;
	int ret2;
	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: %s() : thread start\n", "ctrlTest.c", 3694, "_pdCtrlStartAnadevTestThread");
	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 1;
	style.fgColor = 0xFFFFFF;
	style.bgColor = 0;
	pdLibSetPoint(&ptL, -2, -2);
	pdLibSetPoint(&ptR, -2, -2);

	ret = pdLibCtrlSetSamplingMode(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 3714, ret);
		goto exit_thread;
	}

	for (;;) {
		int idx;

		sceKernelPowerTick(0);
		ret = pdLibCtrlReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlReadBufferPositive = 0x%08x\n", "ctrlTest.c", 3726, ret);
			break;
		}

		ret = pdLibDrawCircleFill(&surf, &ptR, 2, 0xFFFFFF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 3742, ret);
			break;
		}
		pdLibSetPoint(&ptR, 240 * pad.rx / 255 + 570, 240 * pad.ry / 255 + 160);
		ret = pdLibDrawCircleFill(&surf, &ptR, 2, 0x0000FF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 3754, ret);
			break;
		}

		idx = -1;
		if (pad.rx == 0 && pad.ry == 0) idx = 0;
		else if (pad.rx == 255 && pad.ry == 0) idx = 1;
		else if (pad.rx == 0 && pad.ry == 255) idx = 2;
		else if (pad.rx == 255 && pad.ry == 255) idx = 3;
		if (idx >= 0) {
			PdPoint cpt = { s_anaCornerRight[idx].x, s_anaCornerRight[idx].y };
			s_anaCornerRight[idx].checked = 1;
			s_jigAnadevResultR |= (SceUInt8)(1u << idx);
			pdLibDrawCircleFill(&surf, &cpt, 19, 0x00FF00);
		}

		ret = pdLibDrawCircleFill(&surf, &ptL, 2, 0xFFFFFF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 3795, ret);
			break;
		}
		pdLibSetPoint(&ptL, 240 * pad.lx / 255 + 150, 240 * pad.ly / 255 + 160);
		ret = pdLibDrawCircleFill(&surf, &ptL, 2, 0x0000FF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 3807, ret);
			break;
		}

		idx = -1;
		if (pad.lx == 0 && pad.ly == 0) idx = 0;
		else if (pad.lx == 255 && pad.ly == 0) idx = 1;
		else if (pad.lx == 0 && pad.ly == 255) idx = 2;
		else if (pad.lx == 255 && pad.ly == 255) idx = 3;
		if (idx >= 0) {
			PdPoint cpt = { s_anaCornerLeft[idx].x, s_anaCornerLeft[idx].y };
			s_anaCornerLeft[idx].checked = 1;
			s_jigAnadevResultL |= (SceUInt8)(1u << idx);
			pdLibDrawCircleFill(&surf, &cpt, 19, 0x00FF00);
		}

		pdLibSetPoint(&ptTxt, 150, 460);
		snprintf(buf, 63, "[Normal   ] L,R = (    %3d,    %3d ), (    %3d,    %3d )",
		         pad.lx, pad.ly, pad.rx, pad.ry);
		pdLibFontDrawLeft(&surf, &ptTxt, buf, &style);

		ret = pdLibCtrlDevGetApDataRaw(raw, sizeof(raw));
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlDevGetApDataRaw(), ret=0x%08x\n", "ctrlTest.c", 3855, ret);
			break;
		}
		pdLibSetPoint(&ptTxt, 150, 480);
		snprintf(buf, 63, "[Raw      ] L,R = ( 0x%02x, 0x%02x ), ( 0x%02x, 0x%02x )",
		         raw[0] | (raw[1] << 8), raw[2] | (raw[3] << 8),
		         raw[4] | (raw[5] << 8), raw[6] | (raw[7] << 8));
		pdLibFontDrawLeft(&surf, &ptTxt, buf, &style);

		ret = sceKernelPollEventFlag(s_anadevStopEvf, 0x20u,
		                             SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL,
		                             &outBits);
		if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
			pdDbgPrint("%s:%d: error: sceKernelPollEventFlag(), ret=0x%08x\n", "ctrlTest.c", 3874, ret);
			break;
		}
		if (ret == 0)
			break;
	}

	ret2 = pdLibCtrlSetSamplingMode(0);
	if (ret2 < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 3885, ret2);
		if (ret == 0)
			ret = ret2;
	}

exit_thread:
	pdDbgPrint("%s:%d: debug: %s() : thread end\n", "ctrlTest.c", 3892, "_pdCtrlStartAnadevTestThread");
	sceKernelExitThread(ret);
	return ret;
}

static int _pdCtrlAnadevCalibLoop(int isLeft)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint ptL, ptR, ptTxt;
	SceCtrlData pad;
	SceUInt8 stick[4];
	SceUInt32 plain[4];
	CtrlButtonCircle *zones = isLeft ? s_anaCardinalLeft : s_anaCardinalRight;
	SceUInt32 prevBtn = 0;
	int abortCnt = 0;
	int ret;
	int ret2;
	char buf[128];

	memset(&s_anaPlainHist, 0, sizeof(s_anaPlainHist));
	ret = _pdCtrlAnaChkInit(isLeft);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdCtrlAnaChkInit(), ret=0x%08x\n", "ctrlTest.c", 1069, ret);
		goto done;
	}

	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	pdLibSetPoint(&ptL, -2, -2);
	pdLibSetPoint(&ptR, -2, -2);

	ret = pdLibCtrlSetSamplingMode(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 1085, ret);
		goto done;
	}

	for (;;) {
		PdPoint *curPt;
		int zoneMask;
		int i;

		ret = pdLibCtrlReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlReadBufferPositive = 0x%08x\n", "ctrlTest.c", 1097, ret);
			goto done;
		}
		stick[0] = pad.lx;
		stick[1] = pad.ly;
		stick[2] = pad.rx;
		stick[3] = pad.ry;

		ret = _pdCtrlGetAnalogPadPlainData(plain);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _pdCtrlGetAnalogPadPlainData(), ret=0x%08x\n", "ctrlTest.c", 1109, ret);
			goto done;
		}

		curPt = isLeft ? &ptL : &ptR;
		ret = pdLibDrawCircleFill(&surf, curPt, 2, 0xFFFFFF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 1118, ret);
			goto done;
		}
		pdLibSetPoint(curPt,
		                  (int)(240u * (isLeft ? stick[0] : stick[2]) / 255u) + (isLeft ? 150 : 570),
		                  (int)(240u * (isLeft ? stick[1] : stick[3]) / 255u) + 160);
		ret = pdLibDrawCircleFill(&surf, curPt, 2, 0x0000FF);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibDrawCircleFill(), ret=0x%08x\n", "ctrlTest.c", 1136, ret);
			goto done;
		}

		style.sizeOrAlign = 1;
		style.fgColor = 0xFFFFFF;
		style.bgColor = 0;
		snprintf(buf, sizeof(buf) - 1, "Left, Right = ( %5.0lf, %5.0lf ), ( %5.0lf, %5.0lf )",
		         (double)plain[0] * 0.015625238422217136,
		         (double)plain[1] * 0.015625238422217136,
		         (double)plain[2] * 0.015625238422217136,
		         (double)plain[3] * 0.015625238422217136);
		pdLibSetPoint(&ptTxt, 480, 520);
		pdLibFontDrawCenter(&surf, &ptTxt, buf, &style);

		zoneMask = _pdCtrlUpdateZoneMask(stick, isLeft);
		for (i = 0; i < 4; i++) {
			if (zones[i].mask == (zones[i].mask & (SceUInt32)zoneMask)) {
				PdPoint zpt = { zones[i].x, zones[i].y };
				zones[i].checked = 1;
				pdLibDrawCircleFill(&surf, &zpt, 19, s_anaPassColor);
			}
		}
		if (zoneMask == (isLeft ? 0xF0 : 0x0F))
			_pdCtrlRecordPlainSample(stick, plain);

		if (!_pdCtrlCheckIncomplete(isLeft ? 8 : 2)) {
			ret = 0;
			goto done;
		}

		if ((pad.buttons & SCE_CTRL_CROSS & ~prevBtn) != 0) {
			pdDbgPrint("%s:%d: debug: abortflag = %d\n", "ctrlTest.c", 1171, ++abortCnt);
			if (abortCnt > 4) {
				ret = CTRL_ERR_ABORT_CROSS;
				pdDbgPrint("%s:%d: error: Pressed Cross Button\n", "ctrlTest.c", 1174);
				goto done;
			}
		}
		prevBtn = pad.buttons;
	}

done:
	ret2 = pdLibCtrlSetSamplingMode(0);
	if (ret2 < 0) {
		if (ret == 0)
			ret = ret2;
		pdDbgPrint("%s:%d: error: pdLibCtrlSetSamplingMode() : 0x%08x\n", "ctrlTest.c", 1184, ret2);
	}
	return ret;
}

static int _pdCtrlStrtPadTestThread(SceSize args, void *argp)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdFontStyle btnStyle;
	PdPoint ptHex, ptHp;
	SceCtrlData pad;
	SceUInt32 outBits = 0;
	char hexBuf[16];
	int ret;
	(void)args;
	(void)argp;

	pdDbgPrint("%s:%d: debug: %s() : thread start\n", "ctrlTest.c", 3485, "_pdCtrlStrtPadTestThread");
	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 1;
	style.fgColor = 0xFFFFFF;
	style.bgColor = 0;
	pdLibSetPoint(&ptHex, 860, 520);
	pdLibSetPoint(&ptHp, 300, 520);

	for (;;) {
		ret = pdLibCtrlReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlReadBufferPositive = 0x%08x\n", "ctrlTest.c", 3516, ret);
			break;
		}

		snprintf(hexBuf, sizeof(hexBuf), "%08X", pad.buttons);
		pdLibFontDrawLeft(&surf, &ptHex, hexBuf, &style);
		pdLibFontDrawLeft(&surf, &ptHp,
		                  (pad.buttons & 0x80000u) ? "HP_DET:ON " : "HP_DET:OFF", &style);

		ret = sceKernelPollEventFlag(s_padStopEvf, 0x10u,
		                             SCE_KERNEL_EVF_WAITMODE_OR | SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL,
		                             &outBits);
		if (ret < 0 && ret != SCE_KERNEL_ERROR_EVF_COND) {
			pdDbgPrint("%s:%d: error: sceKernelPollEventFlag(), ret=0x%08x\n", "ctrlTest.c", 3537, ret);
			break;
		}
		if (ret == 0)
			break;

		if (s_jigPadPrevButtons == pad.buttons)
			continue;
		s_jigPadPrevButtons = pad.buttons;

		if (pad.buttons != 0) {
			int matched = 0;
			int i;
			for (i = 0; i < 16; i++) {
				if (pad.buttons == s_padButtons[i].mask) {
					PdPoint bpt = { s_padButtons[i].x, s_padButtons[i].y };
					matched++;
					s_jigPadAccumButtons |= pad.buttons;
					pdLibDrawCircleFill(&surf, &bpt, 40, 0xFF0000);
					pdLibDrawCircleFill(&surf, &bpt, 30, 0x0000FF);
					btnStyle.sizeOrAlign = 2;
					btnStyle.fgColor = 0xFFFFFF;
					btnStyle.bgColor = 0x0000FF;
					pdLibFontDrawCenter(&surf, &bpt, s_padButtons[i].label, &btnStyle);
				}
			}
			if (matched == 0) {
				pdDbgPrint("%s:%d: error: DOUBLE\n", "ctrlTest.c", 3613);
				s_jigPadLastErr = CTRL_ERR_DOUBLE_PRESS;
			}
		}

		ret = _pdCtrlHighlightPadButton(pad.buttons);
		if (ret < 0 || !_pdCtrlCheckIncomplete(1))
			break;
	}

	pdDbgPrint("%s:%d: debug: %s() : thread end\n", "ctrlTest.c", 3567, "_pdCtrlStrtPadTestThread");
	sceKernelExitThread(ret);
	return ret;
}

static int _pdCtrlDrawCalibCheckLayout(void)
{
	PdDrawSurface surf;
	PdPoint p1, p2;
	int ret = 0;
	int i;

	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	pdTestClearMainFb();
	pdLibSetPoint(&p1, 14, 16);
	pdLibSetPoint(&p2, 526, 528);
	pdLibDrawRect(&surf, &p1, &p2, 0x00FFFF);
	for (i = 0; i < 4; i++) {
		PdPoint pt = s_anaCheckPoints[i];
		ret = pdLibDrawCircleFill(&surf, &pt, 20, 0x00FFFF);
	}
	return ret;
}

static int _pdCtrlDrawAnadevTestLayout(void)
{
	PdDrawSurface surf;
	PdPoint p1, p2, p3, p4, c;
	int ret;
	int i;

	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	ret = pdLibDrawPaint(&surf, 0);
	if (ret < 0)
		pdDbgPrint("%s:%d: error: pdLibDrawPaint = 0x%08x\n", "ctrlTest.c", 3638, ret);

	pdLibSetPoint(&p1, 150, 160);
	pdLibSetPoint(&p2, 390, 400);
	pdLibSetPoint(&p3, 570, 160);
	pdLibSetPoint(&p4, 810, 400);
	pdLibDrawRect(&surf, &p1, &p2, 0x00FFFF);
	pdLibDrawRect(&surf, &p3, &p4, 0x00FFFF);

	for (i = 0; i < 4; i++) {
		c.x = s_anaCornerRight[i].x;
		c.y = s_anaCornerRight[i].y;
		pdLibDrawCircleFill(&surf, &c, 20, 0x00FFFF);
	}
	for (i = 0; i < 4; i++) {
		c.x = s_anaCornerLeft[i].x;
		c.y = s_anaCornerLeft[i].y;
		ret = pdLibDrawCircleFill(&surf, &c, 20, 0x00FFFF);
	}
	return ret;
}

int pdTestCtrlPadTest(void)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdFontStyle btnStyle;
	PdPoint ptHex, ptHp;
	SceCtrlData pad;
	char hexBuf[16];
	int crossAbortCnt = 0;
	int ret;

	_pdCtrlDrawPadLayout();
	surf.fb = pdTestGetCurrentFrameBuffer();
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 1;
	style.fgColor = 0xFFFFFF;
	style.bgColor = 0;
	pdLibSetPoint(&ptHex, 860, 520);
	pdLibSetPoint(&ptHp, 300, 520);

	for (;;) {
		ret = pdLibCtrlReadBufferPositive(0, 0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlReadBufferPositive = 0x%08x\n", "ctrlTest.c", 1679, ret);
			return ret;
		}
		snprintf(hexBuf, sizeof(hexBuf), "%08X", pad.buttons);
		pdLibFontDrawLeft(&surf, &ptHex, hexBuf, &style);
		pdLibFontDrawLeft(&surf, &ptHp,
		                  (pad.buttons & 0x80000u) ? "HP_DET:ON " : "HP_DET:OFF", &style);

		if (pad.buttons != s_manualPadPrevButtons) {
			if (pad.buttons == SCE_CTRL_CROSS) {
				if (++crossAbortCnt > 4)
					return CTRL_ERR_ABORT_CROSS;
				s_manualPadPrevButtons = SCE_CTRL_CROSS;
			} else {
				s_manualPadPrevButtons = pad.buttons;
			}
			if (pad.buttons != 0) {
				int matched = 0;
				int i;
				for (i = 0; i < 16; i++) {
					if (pad.buttons == s_padButtons[i].mask) {
						PdPoint bpt = { s_padButtons[i].x, s_padButtons[i].y };
						s_padButtons[i].checked = 1;
						pdLibDrawCircleFill(&surf, &bpt, 40, 0xFF0000);
						pdLibDrawCircleFill(&surf, &bpt, 30, 0x0000FF);
						btnStyle.sizeOrAlign = 2;
						btnStyle.fgColor = 0xFFFFFF;
						btnStyle.bgColor = 0x0000FF;
						pdLibFontDrawCenter(&surf, &bpt, s_padButtons[i].label, &btnStyle);
						matched++;
						pdDbgPrint("%s:%d: debug: %s pushed\n", "ctrlTest.c", 1764, s_padButtons[i].label);
					}
				}
				if (matched == 0) {
					pdDbgPrint("%s:%d: error: DOUBLE\n", "ctrlTest.c", 1769);
					return CTRL_ERR_DOUBLE_PRESS;
				}
			}
			ret = _pdCtrlHighlightPadButton(pad.buttons);
			if (ret < 0 || !_pdCtrlCheckIncomplete(1))
				return ret;
		}
	}
}

int pdTestCtrlAnadevTest(void)
{
	int ret;
	int i;

	pdTestWaitKeyRelease();
	ret = _pdCtrlCheckFreeAnalog();
	if (ret < 0)
		return ret;

	_pdCtrlDrawAnadevLayout(1);
	for (i = 0; i < 4; i++) {
		s_anaCornerLeft[i].checked = 0;
		s_anaCornerRight[i].checked = 0;
	}
	pdTestWaitKeyRelease();

	ret = _pdCtrlAnadevCornerLoop(0);
	if (ret < 0)
		return ret;
	_pdCtrlDrawPassLabel();
	ret = _pdCtrlAnadevCornerLoop(1);
	if (ret < 0)
		return ret;
	return _pdCtrlCompareCalibData();
}

int pdTestCtrlAnadevCalib(void)
{
	int ret;

	_pdCtrlDrawAnadevLayout(0);
	ret = _pdCtrlAnaChkInit(1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: _pdCtrlAnaChkInit(), ret=0x%08x\n", "ctrlTest.c", 730, ret);
	} else {
		ret = _pdCtrlAnaChkInit(0);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _pdCtrlAnaChkInit(), ret=0x%08x\n", "ctrlTest.c", 736, ret);
		} else {
			ret = pdLibCtrlDevApInitParam(1);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: pdLibCtrlDevApInitParam : 0x%08x\n", "ctrlTest.c", 743, ret);
		}
	}
	pdTestWaitKeyRelease();

	s_anaPassColor = 0x00FF00;
	ret = _pdCtrlAnadevCalibLoop(0);
	if (ret < 0)
		return ret;
	pdDbgPrint("%s:%d: debug: Right 1st-Calib End\n", "ctrlTest.c", 505);

	s_anaPassColor = 0xFF0000;
	ret = _pdCtrlAnadevCalibLoop(0);
	if (ret < 0)
		return ret;
	pdDbgPrint("%s:%d: debug: Right calib fin\n", "ctrlTest.c", 511);

	ret = _pdCtrlDrawPassLabel();
	if (ret < 0)
		return ret;

	s_anaPassColor = 0x00FF00;
	ret = _pdCtrlAnadevCalibLoop(1);
	if (ret < 0)
		return ret;
	pdDbgPrint("%s:%d: debug: Left 1st-Calib End\n", "ctrlTest.c", 521);

	s_anaPassColor = 0xFF0000;
	ret = _pdCtrlAnadevCalibLoop(1);
	if (ret < 0)
		return ret;
	pdDbgPrint("%s:%d: debug: Left calib fin\n", "ctrlTest.c", 527);

	ret = _pdCtrlCheckFreeAnalog();
	if (ret < 0)
		return ret;

	SceUInt8 apParam[16];
	memset(apParam, 0, sizeof(apParam));
	ret = pdLibCtrlDevApParamCheck(apParam, sizeof(apParam));
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCtrlDevApParamCheck : 0x%08x\n", "ctrlTest.c", 1471, ret);
		return ret;
	}

	int wret = pdLibIdStorageWriteAnadevCalibData(apParam, sizeof(apParam));
	if (wret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageWriteAnadevCalibData : 0x%08x\n", "ctrlTest.c", 1480, wret);
		return wret;
	}

	if (ret != 0) {
		static const char *const kWarnLabels[8] = {
			"Ch: Left  , Axis: X , Val: MAX",
			"Ch: Left  , Axis: X , Val: MIN",
			"Ch: Left  , Axis: Y , Val: MAX",
			"Ch: Left  , Axis: Y , Val: MIN",
			"Ch: Right , Axis: X , Val: MAX",
			"Ch: Right , Axis: X , Val: MIN",
			"Ch: Right , Axis: Y , Val: MAX",
			"Ch: Right , Axis: Y , Val: MIN",
		};
		PdDrawSurface surf;
		PdFontStyle style;
		PdPoint pt;
		int y = 240;
		int i;

		surf.fb = pdTestGetCurrentFrameBuffer();
		surf.height = 544;
		surf.width = 960;
		surf.pitch = 960;
		style.sizeOrAlign = 0;
		style.fgColor = 0x0000FF;
		style.bgColor = 0;

		pdTestClearMainFb();
		pdLibSetPoint(&pt, 480, 180);
		pdLibFontDrawCenter(&surf, &pt, "Warning !! Output is maximum(minimum).", &style);
		for (i = 0; i < 8; i++) {
			if ((((SceUInt32)ret >> i) & 1u) != 0) {
				pdLibSetPoint(&pt, 480, y);
				y += 30;
				pdLibFontDrawCenter(&surf, &pt, kWarnLabels[i], &style);
			}
		}
		pdTestWaitKeyCtrlNum(1, 0, 0);
		return 0;
	}
	return ret;
}

int pdTestCtrlAnadevCalibInteractive(void)
{
	int ret = pdTestCtrlAnadevCalib();
	pdTestDisplayResultWithCtrl("AnadevCalib", ret, 1);
	return ret;
}

static void _drawCalibVoltRow(const PdDrawSurface *surf, PdFontStyle *style,
                              const char *axisName, SceUInt16 minVal, SceUInt16 maxVal,
                              int yPos, float *outMinV, float *outMaxV)
{
	PdPoint pt;
	char line[128];
	double vMin = (double)minVal * 0.0017578125;
	double vMax = (double)maxVal * 0.0017578125;
	double vDiff = (double)(maxVal - minVal) * 0.0017578125;
	float fMin = (float)vMin;
	float fMax = (float)vMax;

	*outMinV = fMin;
	*outMaxV = fMax;
	snprintf(line, sizeof(line) - 1,
	         "%s : 0x%04x(%1.3fV:%3d%%)     0x%04x(%1.3fV:%3d%%)     0x%04x(%1.3fV:%3d%%)",
	         axisName,
	         minVal, vMin, (unsigned)(vMin / 1.8 * 100.0),
	         maxVal, vMax, (unsigned)(vMax / 1.8 * 100.0),
	         (unsigned)(maxVal - minVal), vDiff, (unsigned)(vDiff / 1.8 * 100.0));
	if (fMin >= 0.9f || fMax <= 0.9f || (fMax - fMin) < 0.77f)
		style->fgColor = 0x0000FF;
	else
		style->fgColor = 0xFFFFFF;
	pdLibSetPoint(&pt, 480, yPos);
	pdLibFontDrawCenter(surf, &pt, line, style);
}

int pdTestCtrlAnadevCalibCheck(void)
{
	static const char *const kAxisNames[4] = { "LX", "LY", "RX", "RY" };
	int ret;

	do {
		SceUInt8 *srcBuf[3] = { NULL, NULL, NULL };
		SceUInt16 vals[3][8]; /* [0]=NVS, [1]=RAM, [2]=IDStorage; 8 = {LXmax,LXmin,...} */
		float cfgMinV[4], cfgMaxV[4], ramMinV[4], ramMaxV[4];
		PdDrawSurface surf;
		PdFontStyle style;
		PdPoint pt;
		char line[128];
		char *csvBuf = NULL;
		SceUID fd = -1;
		int i, a;

		pdTestWaitKeyRelease();
		_pdCtrlDrawCalibCheckLayout();
		for (i = 0; i < 4; i++) {
			s_anaCornerLeft[i].checked = 0;
			s_anaCornerRight[i].checked = 0;
		}
		ret = pdLibCtrlDevApInitParam(0);
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdLibCtrlDevApInitParam(), ret=0x%08x\n", "ctrlTest.c", 708, ret);

		s_anaPassColor = 0x00FF00;
		ret = _pdCtrlAnadevCalibSingleLoop(0);
		if (ret < 0)
			break;
		pdDbgPrint("%s:%d: debug: Right 1st-Calib End\n", "ctrlTest.c", 639);
		if (ret != 16) {
			s_anaPassColor = 0xFF0000;
			ret = _pdCtrlAnadevCalibSingleLoop(0);
			if (ret < 0)
				return ret;
			pdDbgPrint("%s:%d: debug: Right calib fin\n", "ctrlTest.c", 646);
		}

		pdTestWaitKeyRelease();
		_pdCtrlDrawCalibCheckLayout();
		s_anaPassColor = 0x00FF00;
		ret = _pdCtrlAnadevCalibSingleLoop(1);
		if (ret < 0)
			break;
		pdDbgPrint("%s:%d: debug: Left 1st-Calib End\n", "ctrlTest.c", 658);
		if (ret != 16) {
			s_anaPassColor = 0xFF0000;
			ret = _pdCtrlAnadevCalibSingleLoop(1);
			if (ret < 0)
				return ret;
			pdDbgPrint("%s:%d: debug: Left calib fin\n", "ctrlTest.c", 665);
		}

		ret = _pdCtrlCheckFreeAnalog();
		if (ret < 0)
			break;

		surf.fb = pdTestGetCurrentFrameBuffer();
		surf.height = 544;
		surf.width = 960;
		surf.pitch = 960;
		style.sizeOrAlign = 0;
		style.fgColor = 0xFFFFFF;
		style.bgColor = 0;

		for (i = 0; i < 3; i++) {
			srcBuf[i] = (SceUInt8 *)malloc(16);
			if (srcBuf[i] == NULL) {
				ret = CTRL_ERR_NOMEM;
				pdDbgPrint("%s:%d: error: Cannot memory allocate.(malloc) !\n", "ctrlTest.c", 2513);
				goto iter_cleanup;
			}
			memset(srcBuf[i], 0xFF, 16);
		}

		ret = pdLibCtrlDevReadApParam(srcBuf[0]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlDevReadApParam(), ret=0x%08x\n", "ctrlTest.c", 2525, ret);
			goto iter_cleanup;
		}
		ret = pdLibCtrlDevApGetParam(srcBuf[1], 16);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibCtrlDevGetApParam(), ret=0x%08x\n", "ctrlTest.c", 2532, ret);
			goto iter_cleanup;
		}
		ret = pdLibIdStorageReadAnadevCalibData(srcBuf[2], 16);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdLibIdStorageReadAnadevCalibData(), ret=0x%08x\n", "ctrlTest.c", 2539, ret);
			goto iter_cleanup;
		}

		for (i = 0; i < 3; i++) {
			for (a = 0; a < 8; a++)
				vals[i][a] = (SceUInt16)((srcBuf[i][a * 2] | (srcBuf[i][a * 2 + 1] << 8)) >> 6);
		}

		pdTestClearMainFb();
		pdLibSetPoint(&pt, 480, 80);
		pdLibFontDrawCenter(&surf, &pt, "Calibration Results.", &style);
		pdLibSetPoint(&pt, 480, 140);
		pdLibFontDrawCenter(&surf, &pt, "MIN          MAX          DIFF", &style);

		style.sizeOrAlign = 1;
		pdLibSetPoint(&pt, 30, 160);
		pdLibFontDrawLeft(&surf, &pt, "* Config Storage : ", &style);
		for (a = 0; a < 4; a++) {
			_drawCalibVoltRow(&surf, &style, kAxisNames[a],
			                  vals[2][a * 2 + 0], vals[2][a * 2 + 1],
			                  190 + a * 20, &cfgMinV[a], &cfgMaxV[a]);
		}

		style.fgColor = 0xFFFFFF;
		pdLibSetPoint(&pt, 30, 270);
		pdLibFontDrawLeft(&surf, &pt, "* RAM Area : ", &style);
		for (a = 0; a < 4; a++) {
			_drawCalibVoltRow(&surf, &style, kAxisNames[a],
			                  vals[1][a * 2 + 0], vals[1][a * 2 + 1],
			                  300 + a * 20, &ramMinV[a], &ramMaxV[a]);
		}

		style.fgColor = 0xFFFFFF;
		pdLibSetPoint(&pt, 30, 380);
		pdLibFontDrawLeft(&surf, &pt, "* Error Percent : ", &style);
		for (a = 0; a < 4; a++) {
			int dMin = abs((int)vals[2][a * 2 + 0] - (int)vals[1][a * 2 + 0]);
			int dMax = abs((int)vals[2][a * 2 + 1] - (int)vals[1][a * 2 + 1]);
			float pMin = (vals[1][a * 2 + 0] != 0) ? ((float)dMin / (float)vals[1][a * 2 + 0] * 100.0f) : 0.0f;
			float pMax = (vals[1][a * 2 + 1] != 0) ? ((float)dMax / (float)vals[1][a * 2 + 1] * 100.0f) : 0.0f;
			style.fgColor = (fabsf(ramMinV[a] - cfgMinV[a]) < 0.9f &&
			                 fabsf(ramMaxV[a] - cfgMaxV[a]) < 0.9f) ? 0xFFFFFF : 0x0000FF;
			snprintf(line, sizeof(line) - 1, "%s : Min:%3.3f%% , Max:%3.3f%%", kAxisNames[a], pMin, pMax);
			pdLibSetPoint(&pt, 50, 400 + a * 20);
			pdLibFontDrawLeft(&surf, &pt, line, &style);
		}

		for (;;) {
			SceUInt8 mac[6];
			int key;

			pdTestWaitKeyRelease();
			key = pdTestWaitKeyCtrlNum(7, 1, 1);
			if (key == 2) {
				ret = 48;
				break;
			}
			if (key == 4) {
				ret = 32;
				break;
			}
			if (key != 1)
				continue;

			ret = pdLibIdStorageReadMacAddress(mac);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageReadMacAddress(), ret=0x%08x\n", "ctrlTest.c", 2693, ret);
				break;
			}
			snprintf(line, sizeof(line), "%s%s", pdFactGetMediaRoot(), "anadevCalib.csv");
			fd = sceIoOpen(line, SCE_O_RDWR | SCE_O_APPEND | SCE_O_CREAT, 0606);
			if (fd < 0) {
				pdDbgPrint("%s:%d: error: sceIoOpen(), ret=0x%08x\n", "ctrlTest.c", 2700, fd);
				ret = fd;
				break;
			}
			csvBuf = (char *)malloc(0x1000u);
			if (csvBuf == NULL) {
				ret = CTRL_ERR_NOMEM;
				pdDbgPrint("%s:%d: error: Cannnot Allocate Memory!\n", "ctrlTest.c", 2708);
				break;
			}
			memset(csvBuf, 0, 0x1000u);
			snprintf(csvBuf, 0xFFFu,
			         "%02x%02x%02x%02x%02x%02x,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
			         mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
			         vals[2][0], vals[2][1], vals[2][2], vals[2][3],
			         vals[2][4], vals[2][5], vals[2][6], vals[2][7],
			         vals[1][0], vals[1][1], vals[1][2], vals[1][3],
			         vals[1][4], vals[1][5], vals[1][6], vals[1][7],
			         abs((int)vals[2][0] - (int)vals[1][0]), abs((int)vals[2][1] - (int)vals[1][1]),
			         abs((int)vals[2][2] - (int)vals[1][2]), abs((int)vals[2][3] - (int)vals[1][3]),
			         abs((int)vals[2][4] - (int)vals[1][4]), abs((int)vals[2][5] - (int)vals[1][5]),
			         abs((int)vals[2][6] - (int)vals[1][6]), abs((int)vals[2][7] - (int)vals[1][7]));
			ret = sceIoWrite(fd, csvBuf, strlen(csvBuf));
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: sceIoWrite(), ret=0x%08x\n", "ctrlTest.c", 2724, ret);
				break;
			}
			sceIoClose(fd);
			fd = -1;
			free(csvBuf);
			csvBuf = NULL;
		}

iter_cleanup:
		for (i = 0; i < 3; i++) {
			if (srcBuf[i] != NULL)
				free(srcBuf[i]);
		}
		if (csvBuf != NULL)
			free(csvBuf);
		if (fd >= 0)
			sceIoClose(fd);
	} while (ret >= 0 && ret != 32);

	return ret;
}

int pdTestCtrlCmdAnadevTestStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 2764, "_pdCtrlAnadevTestStart");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 2767);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 2776, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	if (s_anadevStopEvf != -1) {
		pdDbgPrint("%s:%d: error: Already Setting\n", "ctrlTest.c", 2782);
		*prmLen = 0;
		return CTRL_ERR_ANA_ALREADY_RUN;
	}
	if (s_anadevThreadId != -1) {
		pdDbgPrint("%s:%d: error: Already Start\n", "ctrlTest.c", 2789);
		*prmLen = 0;
		return CTRL_ERR_ANA_ALREADY_RUN;
	}

	s_jigAnadevResultR = 0;
	s_jigAnadevResultL = 0;
	ret = sceKernelCreateEventFlag("pdFactAnadevTestStopFlag", 0, 0, NULL);
	s_anadevStopEvf = ret;
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateEventFlag() : 0x%08x\n", "ctrlTest.c", 2803, ret);
	} else {
		_pdCtrlDrawAnadevTestLayout();
		ret = sceKernelCreateThread("pdCtrlStartAnadevTestThread", _pdCtrlStartAnadevTestThread,
		                            FACT_THREAD_PRIO_LOW, 0x1000, 0, FACT_CPU_AFFINITY_ALL, NULL);
		s_anadevThreadId = ret;
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceKernelCreateThread() : 0x%08x\n", "ctrlTest.c", 2820, ret);
		} else {
			ret = sceKernelStartThread(ret, 0, NULL);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: sceKernelStartThread() : 0x%08x\n", "ctrlTest.c", 2827, ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCtrlCmdAnadevTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret = FACT_ERR_INVALID_ARG;
	int stat = FACT_ERR_INVALID_ARG;
	SceUInt timeout = 5000000;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 2850, "_pdCtrlAnadevTestStop");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 2853);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 2861, FACT_ERR_INVALID_ARG, (long)*prmLen);
	} else if (s_anadevStopEvf < 0) {
		ret = CTRL_ERR_ANA_ALREADY_STP;
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 2868);
	} else if (s_anadevThreadId < 0) {
		ret = CTRL_ERR_ANA_ALREADY_STP;
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 2875);
	} else {
		int sret = sceKernelSetEventFlag(s_anadevStopEvf, 0x20u);
		if (sret < 0) {
			pdDbgPrint("%s:%d: error: sceKernelSetEventFlag() : 0x%08x\n", "ctrlTest.c", 2882, sret);
			ret = sret;
			sceKernelWaitThreadEnd(s_anadevThreadId, &stat, &timeout);
		} else {
			ret = sceKernelWaitThreadEnd(s_anadevThreadId, &stat, &timeout);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: sceKernelWaitThreadEnd() : 0x%08x\n", "ctrlTest.c", 2890, ret);
			else
				ret = sret;
		}
		int dret = sceKernelDeleteThread(s_anadevThreadId);
		if (dret < 0) {
			if (ret >= 0) ret = dret;
			pdDbgPrint("%s:%d: error: sceKernelDeleteThread() : 0x%08x\n", "ctrlTest.c", 2896, dret);
		} else {
			s_anadevThreadId = -1;
			if (stat < 0 && ret >= 0) {
				pdDbgPrint("%s:%d: error: sceKernelWaitThreadEnd() : 0x%08x\n", "ctrlTest.c", 2906, stat);
				ret = stat;
			}
		}
		dret = sceKernelDeleteEventFlag(s_anadevStopEvf);
		if (dret < 0) {
			if (ret >= 0) ret = dret;
			pdDbgPrint("%s:%d: error: sceKernelDeleteEventFlag() : 0x%08x\n", "ctrlTest.c", 2914, dret);
		} else {
			s_anadevStopEvf = -1;
		}
		g_factJigStopFlag = 1;
	}
	*prmLen = 0;
	return ret;
}

int pdTestCtrlCmdAnadevTestGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 2945, "_pdCtrlAnadevTestGetResult");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 2948);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 2956, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	if (s_anadevStopEvf < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 2963);
		*prmLen = 0;
		return CTRL_ERR_ANA_ALREADY_STP;
	}
	if (s_anadevThreadId < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 2970);
		*prmLen = 0;
		return CTRL_ERR_ANA_ALREADY_STP;
	}
	prmBuf[4] = (SceUInt8)((~s_jigAnadevResultL) & 0x0Fu);
	prmBuf[5] = (SceUInt8)((~s_jigAnadevResultR) & 0x0Fu);
	*prmLen = 2;
	ret = 0;
	return ret;
}

int pdTestCtrlCmdAnadevTestReset(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 2999, "_pdCtrlAnadevTestReset");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 3002);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 3010, FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else if (s_anadevStopEvf < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3017);
		ret = CTRL_ERR_ANA_ALREADY_STP;
	} else if (s_anadevThreadId < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3024);
		ret = CTRL_ERR_ANA_ALREADY_STP;
	} else {
		s_jigAnadevResultR = 0;
		s_jigAnadevResultL = 0;
		_pdCtrlDrawAnadevTestLayout();
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

int pdTestCtrlCmdAnadevTestThreshold(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceCtrlData pad;
	SceUInt8 stick[4];
	int ret;
	int i;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 3054, "_pdCtrlAnadevTestThreshold");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 3057);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 3065, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}

	for (i = 0; i < 10; i++) {
		if (s_anadevStopEvf < 0) {
			pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3074);
			*prmLen = 0;
			return CTRL_ERR_ANA_ALREADY_STP;
		}
		if (s_anadevThreadId < 0) {
			pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3081);
			*prmLen = 0;
			return CTRL_ERR_ANA_ALREADY_STP;
		}
		ret = sceCtrlPeekBufferPositive(0, &pad, 1);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceCtrlPeekBufferPositive() : 0x%08x\n", "ctrlTest.c", 3088, ret);
			*prmLen = 0;
			return ret;
		}
		stick[0] = pad.lx;
		stick[1] = pad.ly;
		stick[2] = pad.rx;
		stick[3] = pad.ry;
		ret = _pdCtrlFreeANCheck(stick);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: _pdCtrlFreeANCheck = 0x%08x\n", "ctrlTest.c", 3100, ret);
			*prmLen = 0;
			return ret;
		}
	}

	ret = _pdCtrlCompareCalibData();
	if (ret < 0)
		pdDbgPrint("%s:%d: error: _pdCtrlCompareCalibData() : 0x%08x\n", "ctrlTest.c", 3108, ret);
	*prmLen = 0;
	return ret;
}

int pdTestCtrlCmdPadTestStart(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 3127, "_pdCtrlPadTestStart");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 3130);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 3139, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	if (s_padStopEvf != -1) {
		pdDbgPrint("%s:%d: error: Already Setting\n", "ctrlTest.c", 3145);
		*prmLen = 0;
		return CTRL_ERR_PAD_ALREADY_RUN;
	}
	if (s_padThreadId != -1) {
		pdDbgPrint("%s:%d: error: Already Start\n", "ctrlTest.c", 3152);
		*prmLen = 0;
		return CTRL_ERR_PAD_ALREADY_RUN;
	}

	s_jigPadAccumButtons = 0;
	s_jigPadLastErr = 0;
	ret = sceKernelCreateEventFlag("pdFactPadTestStopFlag", 0, 0, NULL);
	s_padStopEvf = ret;
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceKernelCreateEventFlag() : 0x%08x\n", "ctrlTest.c", 3166, ret);
	} else {
		_pdCtrlDrawPadLayout();
		ret = sceKernelCreateThread("pdCtrlStrtPadTestThread", _pdCtrlStrtPadTestThread,
		                            FACT_THREAD_PRIO_LOW, 0x1000, 0, FACT_CPU_AFFINITY_ALL, NULL);
		s_padThreadId = ret;
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceKernelCreateThread() : 0x%08x\n", "ctrlTest.c", 3183, ret);
		} else {
			ret = sceKernelStartThread(ret, 0, NULL);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: sceKernelStartThread() : 0x%08x\n", "ctrlTest.c", 3190, ret);
		}
	}
	*prmLen = 0;
	return ret;
}

int pdTestCtrlCmdPadTestStop(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret = FACT_ERR_INVALID_ARG;
	int stat = FACT_ERR_INVALID_ARG;
	SceUInt timeout = 5000000;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 3211, "_pdCtrlPadTestStop");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 3214);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 3222, FACT_ERR_INVALID_ARG, (long)*prmLen);
	} else if (s_padStopEvf < 0) {
		ret = CTRL_ERR_PAD_ALREADY_STP;
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3229);
	} else if (s_padThreadId < 0) {
		ret = CTRL_ERR_PAD_ALREADY_STP;
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3236);
	} else {
		int sret = sceKernelSetEventFlag(s_padStopEvf, 0x10u);
		if (sret < 0) {
			pdDbgPrint("%s:%d: error: sceKernelSetEventFlag() : 0x%08x\n", "ctrlTest.c", 3243, sret);
			ret = sret;
			sceKernelWaitThreadEnd(s_padThreadId, &stat, &timeout);
		} else {
			ret = sceKernelWaitThreadEnd(s_padThreadId, &stat, &timeout);
			if (ret < 0)
				pdDbgPrint("%s:%d: error: sceKernelWaitThreadEnd() : 0x%08x\n", "ctrlTest.c", 3251, ret);
			else
				ret = sret;
		}
		int dret = sceKernelDeleteThread(s_padThreadId);
		if (dret < 0) {
			if (ret >= 0) ret = dret;
			pdDbgPrint("%s:%d: error: sceKernelDeleteThread() : 0x%08x\n", "ctrlTest.c", 3257, dret);
		} else {
			s_padThreadId = -1;
			if (stat < 0 && ret >= 0) {
				pdDbgPrint("%s:%d: error: sceKernelWaitThreadEnd() : 0x%08x\n", "ctrlTest.c", 3267, stat);
				ret = stat;
			}
		}
		dret = sceKernelDeleteEventFlag(s_padStopEvf);
		if (dret < 0) {
			if (ret >= 0) ret = dret;
			pdDbgPrint("%s:%d: error: sceKernelDeleteEventFlag() : 0x%08x\n", "ctrlTest.c", 3275, dret);
		} else {
			s_padStopEvf = -1;
		}
		g_factJigStopFlag = 1;
	}
	*prmLen = 0;
	return ret;
}

int pdTestCtrlCmdPadTestGetState(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceCtrlData pad;
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 3305, "_pdCtrlPadTestGetState");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 3308);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 3316, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	if (s_padStopEvf < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3323);
		*prmLen = 0;
		return CTRL_ERR_PAD_ALREADY_STP;
	}
	if (s_padThreadId < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3330);
		*prmLen = 0;
		return CTRL_ERR_PAD_ALREADY_STP;
	}
	ret = sceCtrlPeekBufferPositive(0, &pad, 1);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceCtrlPeekBufferPositive() : 0x%08x\n", "ctrlTest.c", 3337, ret);
		*prmLen = 0;
		return ret;
	}
	prmBuf[4] = (SceUInt8)(pad.buttons & 0xFF);
	prmBuf[5] = (SceUInt8)((pad.buttons >> 8) & 0xFF);
	prmBuf[6] = (SceUInt8)((pad.buttons >> 16) & 0xFF);
	prmBuf[7] = (SceUInt8)((pad.buttons >> 24) & 0xFF);
	*prmLen = 4;
	return (ret == 1) ? 0 : ret;
}

int pdTestCtrlCmdPadTestReset(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 3368, "_pdCtrlPadTestReset");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 3371);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 3379, FACT_ERR_INVALID_ARG, (long)*prmLen);
		ret = FACT_ERR_INVALID_ARG;
	} else if (s_padStopEvf < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3386);
		ret = CTRL_ERR_PAD_ALREADY_STP;
	} else if (s_padThreadId < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3393);
		ret = CTRL_ERR_PAD_ALREADY_STP;
	} else {
		s_jigPadAccumButtons = 0;
		s_jigPadLastErr = 0;
		_pdCtrlDrawPadLayout();
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

int pdTestCtrlCmdPadTestGetResult(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	pdDbgPrint("%s:%d: debug: Called %s\n", "ctrlTest.c", 3421, "_pdCtrlPadTestGetResult");
	if (prmBuf == NULL || prmLen == NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "ctrlTest.c", 3424);
		return FACT_ERR_INVALID_ARG;
	}
	if (*prmLen != 0) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "ctrlTest.c", 3432, FACT_ERR_INVALID_ARG, (long)*prmLen);
		*prmLen = 0;
		return FACT_ERR_INVALID_ARG;
	}
	if (s_padStopEvf < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3439);
		*prmLen = 0;
		return CTRL_ERR_PAD_ALREADY_STP;
	}
	if (s_padThreadId < 0) {
		pdDbgPrint("%s:%d: error: Already Stop\n", "ctrlTest.c", 3446);
		*prmLen = 0;
		return CTRL_ERR_PAD_ALREADY_STP;
	}
	ret = s_jigPadLastErr;
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: PAD TEST : 0x%08x\n", "ctrlTest.c", 3452, ret);
		*prmLen = 0;
		return ret;
	}
	SceUInt32 missing = (s_jigPadAccumButtons == CTRL_ALL_BUTTONS_MASK)
	                    ? 0u : ((~s_jigPadAccumButtons) & CTRL_ALL_BUTTONS_MASK);
	prmBuf[4] = (SceUInt8)(missing & 0xFF);
	prmBuf[5] = (SceUInt8)((missing >> 8) & 0xFF);
	prmBuf[6] = (SceUInt8)((missing >> 16) & 0xFF);
	prmBuf[7] = (SceUInt8)((missing >> 24) & 0xFF);
	*prmLen = 4;
	return 0;
}

int pdTestCtrlRun(void)
{
	int ret = pdTestCtrlPadTest();
	if (ret < 0)
		return ret;
	return pdTestCtrlAnadevTest();
}
