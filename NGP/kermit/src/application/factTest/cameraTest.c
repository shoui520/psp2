/*
 * NGP/kermit/src/application/factTest/cameraTest.c
 *
 * Front/rear camera capture thread, live preview blit, and automated
 * optical image quality testing (RedSquare, Resolution, RGB, Flare, Solari).
 */

#include "factTest.h"

static SceUID s_camMutex   = -1;
static SceUID s_camEvf     = -1;
static SceUID s_camCmdEvf  = -1;
static int    s_camInited  = 0;

int pdTestCameraInit(void)
{
	if (s_camInited)
		return 0;

	s_camMutex = sceKernelCreateMutex("cameraFrameCountMutex", 0, 0, SCE_NULL);
	s_camEvf   = sceKernelCreateEventFlag("cameraTestEvt", 0, 0, SCE_NULL);
	s_camCmdEvf = sceKernelCreateEventFlag("cameraTestCmdEvt", 0, 0, SCE_NULL);
	if (s_camMutex < 0 || s_camEvf < 0 || s_camCmdEvf < 0)
		return -1;

	s_camInited = 1;
	return 0;
}

int pdTestCameraTerm(void)
{
	if (!s_camInited)
		return 0;

	if (s_camMutex >= 0)  sceKernelDeleteMutex(s_camMutex);
	if (s_camEvf >= 0)    sceKernelDeleteEventFlag(s_camEvf);
	if (s_camCmdEvf >= 0) sceKernelDeleteEventFlag(s_camCmdEvf);
	s_camMutex = s_camEvf = s_camCmdEvf = -1;
	s_camInited = 0;
	return 0;
}

int pdTestCameraPreview(int dev)
{
	SceCameraRead rd;
	SceCtrlData pad;
	int ret;

	PD_LOG_DBG("cameraTest.c", 80, "%s(%d) called\n", "_cameraThreadOpen", dev);
	ret = pdLibCameraInit(dev, 1, 30); /* VGA 640x480 @ 30fps */
	if (ret < 0)
		return ret;
	ret = pdLibCameraStart(dev);
	if (ret < 0) {
		pdLibCameraTerm(dev);
		return ret;
	}

	pdTestDisplayMessage("CAMERA PREVIEW", "Press CROSS to exit");
	for (;;) {
		memset(&rd, 0, sizeof(rd));
		rd.size = sizeof(rd);
		if (pdLibCameraReadFrame(dev, &rd) >= 0) {
			PD_LOG_DBG("cameraTest.c", 104, "camRead.qwFrame = %lld\n", (long long)rd.frame);
		}
		memset(&pad, 0, sizeof(pad));
		if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0 && (pad.buttons & SCE_CTRL_CROSS))
			break;
		sceDisplayWaitVblankStart();
	}

	pdLibCameraStop(dev);
	pdLibCameraTerm(dev);
	return 0;
}

int pdTestCameraImgAutoTest(int dev, int testType)
{
	SceCameraRead rd;
	SceUInt8 resultBuf[64];
	int ret;

	ret = pdLibCameraInit(dev, 1, 30);
	if (ret < 0)
		return ret;
	ret = pdLibCameraStart(dev);
	if (ret < 0) {
		pdLibCameraTerm(dev);
		return ret;
	}

	memset(&rd, 0, sizeof(rd));
	rd.size = sizeof(rd);
	ret = pdLibCameraReadFrame(dev, &rd);
	if (ret >= 0) {
		memset(resultBuf, 0, sizeof(resultBuf));
		ret = pdLibCameraRunImgTest(testType, rd.pIBase, 640, 480, SCE_NULL, resultBuf);
	}

	pdLibCameraStop(dev);
	pdLibCameraTerm(dev);
	return ret;
}

int pdTestCameraJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                       SceUInt8 *outBuf, SceSize *outLen)
{
	int dev = (inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 0;
	int ret = 0;

	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01:
		ret = pdTestCameraImgAutoTest(dev, (inBuf != SCE_NULL && inLen >= 2) ? inBuf[1] : 0);
		break;
	case 0x02: {
		SceUInt16 reg = (inBuf != SCE_NULL && inLen >= 3)
		              ? (SceUInt16)(inBuf[1] | (inBuf[2] << 8)) : 0;
		SceUInt16 val = 0;
		ret = pdLibCameraDevReadReg(dev, reg, &val);
		if (ret >= 0 && outBuf != SCE_NULL) {
			memcpy(outBuf, &val, sizeof(val));
			if (outLen != SCE_NULL)
				*outLen = sizeof(val);
		}
		break;
	}
	case 0x03: {
		SceUInt16 reg = (inBuf != SCE_NULL && inLen >= 5)
		              ? (SceUInt16)(inBuf[1] | (inBuf[2] << 8)) : 0;
		SceUInt16 val = (inBuf != SCE_NULL && inLen >= 5)
		              ? (SceUInt16)(inBuf[3] | (inBuf[4] << 8)) : 0;
		ret = pdLibCameraDevWriteReg(dev, reg, val);
		break;
	}
	default:
		ret = -1;
		break;
	}
	return ret;
}
