/*
 * NGP/kermit/src/lib/libpd/cypress.c
 *
 * Cypress TrueTouch (rear touch panel) factory calibration, self-test,
 * and 18x10 reference/raw panel scan driver over ScePdTouch.
 */

#include "libpd.h"

#define PD_TOUCH_ERR_PARAM          ((int)0x80EE6401)
#define PD_TOUCH_ERR_NOT_STOPPED    ((int)0x80EE6420)
#define PD_TOUCH_ERR_CALIB_FAIL     ((int)0x80EE6421)
#define PD_TOUCH_ERR_CALIB_BUSY     ((int)0x80EE6422)
#define PD_TOUCH_ERR_ZERO_DATA      ((int)0x80EE6423)

int pdLibTouchSetPowerConfig(int idleAcq, int activeAcq);

typedef struct CypPanelScanReq {
	SceUInt8  port;
	SceUInt8  dataId;
	SceUInt16 offset;
	SceUInt16 count;
} CypPanelScanReq;

typedef struct CypPanelScanResp {
	SceUInt8  readNum;
	SceUInt8  status;
	SceUInt16 data[16];
} CypPanelScanResp;

static SceUInt32 s_savedSamplingState = 0;
static int       s_scanStopped = 0;
static SceUID    s_calibThreadId = -1;

static int cypress_calib_thread(SceSize args, void *argp)
{
	SceUInt8 senseMode = *(const SceUInt8 *)argp;
	int ret;

	(void)args;
	PD_LOG_DBG("cypress.c", 519, "senseMode=%d\n", senseMode);
	ret = ScePdTouch_1A0EDF60(1, senseMode);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 524, "scePdTouchCalibrate(), ret=0x%08x\n", ret);
		if (ret == (int)0x8025810A)
			ret = PD_TOUCH_ERR_CALIB_FAIL;
	}
	sceKernelExitThread(ret);
	return ret;
}

int pdLibTouchDevCypExecSelfTestAll(SceUInt32 port, int testId, void *outResult)
{
	int ret, resumeRet;

	if (port > 1u) {
		PD_LOG_ERR("cypress.c", 302, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}
	if (outResult == SCE_NULL) {
		PD_LOG_ERR("cypress.c", 306, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = ScePdTouch_17952C80((SceUInt8)port);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 312, "scePdTouchSuspendScanning() : 0x%08x\n", ret);
		resumeRet = ScePdTouch_3D3A557D((SceUInt8)port);
		if (resumeRet < 0)
			PD_LOG_ERR("cypress.c", 329, "scePdTouchResumeScanning() : 0x%08x\n", resumeRet);
		return ret;
	}

	ret = ScePdTouch_B10D70E7(port, testId, outResult);
	if (ret < 0)
		PD_LOG_ERR("cypress.c", 319, "scePdTouchExecSelfTestExtention() : 0x%08x\n", ret);

	resumeRet = ScePdTouch_3D3A557D((SceUInt8)port);
	if (resumeRet < 0) {
		PD_LOG_ERR("cypress.c", 329, "scePdTouchResumeScanning() : 0x%08x\n", resumeRet);
		if (ret == 0)
			return resumeRet;
	}
	return ret;
}

int pdLibTouchDevCypStopTouchDataScan(int port)
{
	int ret;

	if (port != 1) {
		PD_LOG_ERR("cypress.c", 349, "Param Error, ch=%d\n", port);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = sceTouchGetSamplingState(1u, &s_savedSamplingState);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 356, "sceTouchGetSamplingState(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = ScePdTouch_4CA60A34();
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 363, "scePdTouchUpdateInit(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = pdLibTouchSetPowerConfig(-1, 255);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 370, "pdLibTouchSetPowerConfig(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = ScePdTouch_17952C80(1);
	if (ret < 0)
		PD_LOG_ERR("cypress.c", 377, "scePdTouchSuspendScanning(), ret=0x%08x\n", ret);
	else
		s_scanStopped = 1;
	return ret;
}

int pdLibTouchDevCypRestartTouchDataScan(int port)
{
	int ret;

	if (port != 1) {
		PD_LOG_ERR("cypress.c", 394, "Param Error, ch=%d\n", port);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = ScePdTouch_E84C0074(2);
	if (ret == (int)0x80350003)
		return SCE_OK;
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 405, "scePdTouchUpdateRestart(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = ScePdTouch_3D3A557D(1);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 412, "scePdTouchResumeScanning(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = ScePdTouch_0F5848A6();
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 419, "scePdTouchUpdateTerm(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = sceTouchSetSamplingState(1u, s_savedSamplingState);
	if (ret < 0)
		PD_LOG_ERR("cypress.c", 426, "sceTouchSetSamplingState(), ret=0x%08x\n", ret);
	else
		s_scanStopped = 0;
	return ret;
}

int pdLibTouchDevCypExecCalibration(int port, int mode)
{
	int ret, delRet, exitStatus = 0;
	SceUInt8 senseMode = (SceUInt8)mode;
	SceUInt timeout = 10000000u;

	if (port != 1) {
		PD_LOG_ERR("cypress.c", 446, "Param Error, ch=%d\n", port);
		return PD_TOUCH_ERR_PARAM;
	}
	if (s_scanStopped != 1) {
		PD_LOG_ERR("cypress.c", 453, "Parameter error\n");
		return PD_TOUCH_ERR_NOT_STOPPED;
	}
	if (s_calibThreadId != -1) {
		PD_LOG_ERR("cypress.c", 458, "Calibration During Execution\n");
		return PD_TOUCH_ERR_CALIB_BUSY;
	}

	s_calibThreadId = sceKernelCreateThread("pdLibTouchDevCypExecCalib", cypress_calib_thread,
	                                        0x10000100, 0x40000u, 0, 0x70000, SCE_NULL);
	if (s_calibThreadId < 0) {
		ret = s_calibThreadId;
		s_calibThreadId = -1;
		PD_LOG_ERR("cypress.c", 470, "sceKernelCreateThread(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = sceKernelStartThread(s_calibThreadId, 1u, &senseMode);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 477, "sceKernelStartThread(), ret=0x%08x\n", ret);
	} else {
		ret = sceKernelWaitThreadEnd(s_calibThreadId, &exitStatus, &timeout);
		if (ret < 0) {
			PD_LOG_ERR("cypress.c", 485, "sceKernelWaitThreadEnd(), ret=0x%08x\n", ret);
		} else if (exitStatus < 0) {
			PD_LOG_ERR("cypress.c", 490, "exitStatus = 0x%08x\n", exitStatus);
			ret = exitStatus;
		}
	}

	delRet = sceKernelDeleteThread(s_calibThreadId);
	if (delRet < 0) {
		if (ret >= 0)
			ret = delRet;
		PD_LOG_ERR("cypress.c", 498, "sceKernelDeleteThread() ret=0x%x\n", delRet);
	} else {
		s_calibThreadId = -1;
	}
	return ret;
}

int pdLibTouchDevCypGetCalibrationData(const void *req, void *resp)
{
	const SceUInt8 *reqBytes = (const SceUInt8 *)req;
	SceUInt8 *respBytes = (SceUInt8 *)resp;
	int ret;

	if (reqBytes == SCE_NULL || respBytes == SCE_NULL) {
		PD_LOG_ERR("cypress.c", 546, "Param Error\n");
		return PD_TOUCH_ERR_PARAM;
	}
	if (reqBytes[0] != 1u) {
		PD_LOG_ERR("cypress.c", 551, "Param Error, ch=%d\n", reqBytes[0]);
		return PD_TOUCH_ERR_PARAM;
	}
	if (s_scanStopped != 1) {
		PD_LOG_ERR("cypress.c", 558, "Parameter error\n");
		return PD_TOUCH_ERR_NOT_STOPPED;
	}

	ret = ScePdTouch_4C2BF081(reqBytes, respBytes);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 565, "scePdTouchRetrieveDataStructure(), ret=0x%08x\n", ret);
		return ret;
	}
	if (reqBytes[4] != respBytes[0]) {
		PD_LOG_ERR("cypress.c", 570, "ReadDataNum Error, req=%d, resp=%d\n",
		           reqBytes[4], respBytes[0]);
		return PD_TOUCH_ERR_ZERO_DATA;
	}
	return ret;
}

int pdLibTouchDevCypInitPanelScan(int port, int mode)
{
	int ret;

	if (port != 1) {
		PD_LOG_ERR("cypress.c", 598, "Param Error, ch=%d\n", port);
		return PD_TOUCH_ERR_PARAM;
	}
	if (s_scanStopped != 1) {
		PD_LOG_ERR("cypress.c", 605, "Parameter error\n");
		return PD_TOUCH_ERR_NOT_STOPPED;
	}
	ret = ScePdTouch_2E9F320D(1, mode);
	if (ret < 0)
		PD_LOG_ERR("cypress.c", 612, "scePdTouchInitializePanelScan(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevCypExecPanelScan(int port, int mode)
{
	int ret;

	if (port != 1) {
		PD_LOG_ERR("cypress.c", 628, "Param Error, ch=%d\n", port);
		return PD_TOUCH_ERR_PARAM;
	}
	if (s_scanStopped != 1) {
		PD_LOG_ERR("cypress.c", 635, "Parameter error\n");
		return PD_TOUCH_ERR_NOT_STOPPED;
	}
	ret = ScePdTouch_245ED490(1, mode);
	if (ret < 0)
		PD_LOG_ERR("cypress.c", 642, "scePdTouchExecPanelScan(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchDevCypGetPanelScanData(void *outBuf, int count, int port, int mode)
{
	SceUInt8 *dst = (SceUInt8 *)outBuf;
	SceUInt32 dataNum = (SceUInt32)count;
	CypPanelScanReq req;
	CypPanelScanResp resp;
	int ret = SCE_OK;

	if (outBuf == SCE_NULL) {
		PD_LOG_ERR("cypress.c", 662, "Param Error\n");
		return PD_TOUCH_ERR_PARAM;
	}
	if (port != 1) {
		PD_LOG_ERR("cypress.c", 667, "Param Error, ch=%d\n", port);
		return PD_TOUCH_ERR_PARAM;
	}
	if (s_scanStopped != 1) {
		PD_LOG_ERR("cypress.c", 674, "Parameter error\n");
		return PD_TOUCH_ERR_NOT_STOPPED;
	}

	req.port   = 1;
	req.dataId = (SceUInt8)mode;
	req.offset = 0;
	req.count  = 16;

	do {
		memset(&resp, 0, sizeof(resp));
		ret = ScePdTouch_BC3EBAC4(&req, &resp);
		if (ret < 0) {
			PD_LOG_ERR("cypress.c", 690, "scePdTouchRetrievePanelScan(), ret=0x%08x\n", ret);
			return ret;
		}
		PD_LOG_DBG("cypress.c", 694, "readDataNum = %d\n", resp.readNum);
		if (resp.readNum == 0u) {
			PD_LOG_DBG("cypress.c", 698, "ReadDataNum Error, dataNum = %d, read.dataNum = %d\n",
			           (int)dataNum, (int)req.offset);
			return PD_TOUCH_ERR_ZERO_DATA;
		}
		memcpy(dst, resp.data, (size_t)resp.readNum * 2u);
		dst += resp.readNum * 2;
		req.offset = (SceUInt16)(req.offset + resp.readNum);
		PD_LOG_DBG("cypress.c", 719, "input offset=%d\n", (int)req.offset);
	} while (req.offset < dataNum);

	PD_LOG_DBG("cypress.c", 723, "dataNum Over Finish, dataNum = %d, read.dataNum = %d\n",
	           (int)dataNum, (int)req.offset);
	return ret;
}

int pdLibTouchDevCypGetReferenceAll(SceUInt32 port, SceUInt32 cmdMode, void *buf, SceUInt32 bufSize,
                                    SceInt32 *outRows, SceInt32 *outCols)
{
	SceUInt32 dataNum;
	SceUInt8 dataId;
	int ret, restartRet;

	PD_LOG_DBG("cypress.c", 186, "%s() called\n", "pdLibTouchDevCypGetReferenceAll");
	PD_LOG_DBG("cypress.c", 188, "ch : 0x%08x\n", port);
	PD_LOG_DBG("cypress.c", 189, "cmd_mode : 0x%02x\n", cmdMode);
	PD_LOG_DBG("cypress.c", 190, "bufsz : 0x%08x\n", bufSize);

	if (port > 1u) {
		PD_LOG_ERR("cypress.c", 194, "ret=0x%x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}
	if (buf == SCE_NULL || outRows == SCE_NULL || outCols == SCE_NULL) {
		PD_LOG_ERR("cypress.c", 198, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	if (cmdMode == 16u) {
		dataId = 2;
		dataNum = 180u;
	} else if (cmdMode == 17u) {
		dataId = 5;
		dataNum = 28u;
	} else if (cmdMode <= 2u) {
		dataId = (SceUInt8)cmdMode;
		dataNum = 180u;
	} else if (cmdMode <= 5u) {
		dataId = (SceUInt8)cmdMode;
		dataNum = 28u;
	} else {
		PD_LOG_ERR("cypress.c", 215, "ret=0x%08x\n", PD_TOUCH_ERR_PARAM);
		return PD_TOUCH_ERR_PARAM;
	}

	if (bufSize < dataNum) {
		PD_LOG_ERR("cypress.c", 237, "dataNum > bufsz Error, dataNum=%d, bufsz=%d\n",
		           (int)dataNum, (int)bufSize);
		restartRet = pdLibTouchDevCypRestartTouchDataScan((int)port);
		if (restartRet < 0)
			PD_LOG_ERR("cypress.c", 268, "pdLibTouchDevCypRestartTouchDataScan() : 0x%08x\n", restartRet);
		return PD_TOUCH_ERR_PARAM;
	}

	ret = pdLibTouchDevCypStopTouchDataScan((int)port);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 244, "pdLibTouchDevCypStopTouchDataScan(), ret=0x%08x\n", ret);
		return ret;
	}

	ret = pdLibTouchDevCypExecPanelScan((int)port, 0);
	if (ret < 0) {
		PD_LOG_ERR("cypress.c", 250, "pdLibTouchDevCypExecPanelScan() : 0x%08x\n", ret);
	} else {
		ret = pdLibTouchDevCypGetPanelScanData(buf, (int)dataNum, 1, dataId);
		if (ret < 0) {
			PD_LOG_ERR("cypress.c", 256, "pdLibTouchDevCypGetPanelScanData() : 0x%08x\n", ret);
		} else {
			*outRows = 18;
			*outCols = 10;
		}
	}

	restartRet = pdLibTouchDevCypRestartTouchDataScan((int)port);
	if (restartRet < 0) {
		if (ret == 0)
			ret = restartRet;
		PD_LOG_ERR("cypress.c", 268, "pdLibTouchDevCypRestartTouchDataScan() : 0x%08x\n", restartRet);
	}
	return ret;
}

int pdLibTouchDevCypExecSelfTest(SceUInt32 *outRes, int port, int testType)
{
	int ret;

	if (outRes == SCE_NULL) {
		PD_LOG_ERR("cypress.c", 740, "Param Error\n");
		return PD_TOUCH_ERR_PARAM;
	}
	if (port != 1) {
		PD_LOG_ERR("cypress.c", 745, "Param Error, ch=%d\n", port);
		return PD_TOUCH_ERR_PARAM;
	}
	if (s_scanStopped != 1) {
		PD_LOG_ERR("cypress.c", 752, "Parameter error\n");
		return PD_TOUCH_ERR_NOT_STOPPED;
	}

	ret = ScePdTouch_B10D70E7(1, testType, outRes);
	if (ret < 0)
		PD_LOG_ERR("cypress.c", 759, "scePdTouchExecSelfTestExtention(), ret=0x%08x\n", ret);
	return ret;
}

int pdLibTouchCalibrate(int port)
{
	int ret = pdLibTouchDevCypStopTouchDataScan(port);
	if (ret < 0)
		return ret;
	ret = pdLibTouchDevCypExecCalibration(port, 0);
	pdLibTouchDevCypRestartTouchDataScan(port);
	return ret;
}

int pdLibTouchPanelScan(int port, int scanType, void *outBuf, SceSize outSize)
{
	SceInt32 rows = 0, cols = 0;
	return pdLibTouchDevCypGetReferenceAll((SceUInt32)port, (SceUInt32)scanType,
	                                       outBuf, outSize, &rows, &cols);
}

int pdLibTouchCypressGetVersion(int port, SceUInt32 *version)
{
	SceUInt8 info[32];
	int ret = sceTouchGetDeviceInfo((SceUInt32)port, info);
	if (ret >= 0 && version != SCE_NULL)
		memcpy(version, info, sizeof(*version));
	return ret;
}
