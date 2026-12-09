/*
 * NGP/kermit/src/application/factTest/touchTest.c
 *
 * Front & rear capacitive touch panel self-tests, visual touch draw check,
 * Cypress touch controller firmware/config update threads, and jig commands.
 */

#include "factTest.h"

int pdTestTouchSelfTest(int port)
{
	SceUInt8 rawBuf[256];
	SceUInt32 fwVer = 0;
	int ret;

	PD_LOG_DBG("touchTest.c", 60, "[%s] port=%d\n", "_touchSelftest4ThreadMain", port);
	ret = pdLibTouchCypressGetVersion(port, &fwVer);
	if (ret < 0) {
		PD_LOG_ERR("touchTest.c", 64, "ret=0x%08x\n", ret);
		return ret;
	}

	memset(rawBuf, 0, sizeof(rawBuf));
	ret = pdLibTouchPanelScan(port, 0, rawBuf, sizeof(rawBuf));
	if (ret < 0) {
		PD_LOG_ERR("touchTest.c", 72, "ret=0x%08x\n", ret);
		return ret;
	}
	return pdLibTouchCalibrate(port);
}

int pdTestTouchPanelDraw(int port)
{
	SceTouchData touch;
	SceCtrlData pad;
	void *fb = pdTestGetCurrentFrameBuffer();
	int i;

	if (fb == SCE_NULL)
		return -1;

	sceTouchSetSamplingState(port, 1);
	pdLibDispFillColor(fb, 960, 544, 960, 0xFF000000u);
	pdLibFontDrawString(fb, 24, 16, 0xFFFFFFFFu,
	                    port == 0 ? "FRONT TOUCH TEST (CROSS to exit)" : "REAR TOUCH TEST (CROSS to exit)");

	for (;;) {
		memset(&touch, 0, sizeof(touch));
		if (sceTouchPeek(port, &touch, 1) > 0) {
			SceUInt32 *px = (SceUInt32 *)fb;
			for (i = 0; i < (int)touch.reportNum && i < 8; i++) {
				int x = (int)touch.report[i].x / 2;
				int y = (int)touch.report[i].y / 2;
				int dy, dx;
				for (dy = -3; dy <= 3; dy++) {
					for (dx = -3; dx <= 3; dx++) {
						int pxX = x + dx;
						int pxY = y + dy;
						if (pxX >= 0 && pxX < 960 && pxY >= 0 && pxY < 544)
							px[pxY * 960 + pxX] = 0xFF00FF00u;
					}
				}
			}
		}

		memset(&pad, 0, sizeof(pad));
		if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0 && (pad.buttons & SCE_CTRL_CROSS))
			break;
		sceDisplayWaitVblankStart();
	}

	sceTouchSetSamplingState(port, 0);
	return 0;
}

int pdTestTouchFwUpdate(int port, const char *path)
{
	SceIoStat st;
	SceUID fd;
	void *buf;
	int ret;

	PD_LOG_DBG("touchTest.c", 140, "%s() : thread start\n", "_touchFirmTestThread");
	pdTestDisplayMessage("TP FWupdate(B)", "FW updating...");

	if (path == SCE_NULL || sceIoGetstat(path, &st) < 0 || st.st_size <= 0)
		return -1;

	buf = malloc((SceSize)st.st_size);
	if (buf == SCE_NULL)
		return -2;

	fd = sceIoOpen(path, SCE_O_RDONLY, 0);
	if (fd < 0) {
		free(buf);
		return fd;
	}
	ret = sceIoRead(fd, buf, (SceSize)st.st_size);
	sceIoClose(fd);

	if (ret == (int)st.st_size)
		ret = pdLibTouchUpdateFirmware(port, buf, (SceSize)st.st_size);
	else
		ret = -3;

	free(buf);
	return ret;
}

int pdTestTouchConfigUpdate(int port, const char *path)
{
	int ret;

	PD_LOG_DBG("touchTest.c", 180, "[%s] port=%d\n", "_touchConfigTestThread", port);
	pdTestDisplayMessage("TPConfig(B)", "config updating...");
	ret = pdTestTouchFwUpdate(port, path);
	if (ret >= 0)
		pdTestDisplayMessage("TPConfig(B)", "config updating...done");
	PD_LOG_DBG("touchTest.c", 190, "%s() Exit ret=0x%08x\n", "_touchConfigTestThread", ret);
	return ret;
}

int pdTestTouchJigCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                      SceUInt8 *outBuf, SceSize *outLen)
{
	int port = (inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 0;
	int ret = 0;

	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd & 0xFFu) {
	case 0x01:
		ret = pdTestTouchSelfTest(port);
		break;
	case 0x02: {
		SceUInt32 ver = 0;
		ret = pdLibTouchCypressGetVersion(port, &ver);
		if (ret >= 0 && outBuf != SCE_NULL) {
			memcpy(outBuf, &ver, sizeof(ver));
			if (outLen != SCE_NULL)
				*outLen = sizeof(ver);
		}
		break;
	}
	case 0x03:
		ret = pdLibTouchCalibrate(port);
		break;
	default:
		ret = -1;
		break;
	}
	return ret;
}
