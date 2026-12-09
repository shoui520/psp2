/*
 * NGP/kermit/src/application/factTest/receivingTest.c
 *
 * Incoming Quality Control (IQC) receiving test state machine: touch panel
 * self-test, LCD IQC visual pattern test, SelfTest OK/NG screens, and standby
 * transition for Sony's SDK 4.00 PlayStation Vita factory test application.
 */

#include "factTest.h"

#define RECV_ERR_DEFAULT        ((int)0x80EE8402)
#define RECV_ERR_LCD_RETRY      ((int)0x80EE84A4)

static const char *const s_iqcTitle = "LCD IQC";

int pdTestReceivingStart(void)
{
	PdDrawSurface fb;
	PdFontStyle style;
	PdPoint pt;
	int ret = RECV_ERR_DEFAULT;
	int state = 0;
	int firstPass = 1;
	int selfTestRes = 0;
	SceUInt32 key = 0;
	char errStr[32];
	char resStr[32];

	fb.fb     = g_factFbParam[0].base;
	fb.height = 544;
	fb.width  = 960;
	fb.pitch  = 960;

	memset(errStr, 0, sizeof(errStr));
	memset(resStr, 0, sizeof(resStr));

	style.sizeOrAlign = 0;
	style.fgColor     = 0xFFFFFFu;
	style.bgColor     = 0;
	pdLibSetPoint(&pt, 480, 200);

	for (;;) {
		switch (state) {
		case 0:
			pdDbgPrint("%s:%d: debug: Receiving SelfTest\n", "receivingTest.c", 61);
			ret = pdLibTouchDevExecSelfTest(0, &selfTestRes);
			if (ret < 0) {
				state = 2;
			} else {
				pdDbgPrint("%s:%d: debug: pdLibTouchDevExecSelfTest() : 0x%02x\n",
				           "receivingTest.c", 68, selfTestRes);
				if (selfTestRes != 0) {
					state = 2;
				} else {
					state = (firstPass == 1) ? 1 : 4;
					firstPass = 0;
				}
			}
			break;

		case 1:
			pdDbgPrint("%s:%d: debug: Receiving Lcd Test\n", "receivingTest.c", 86);
			ret = pdTestDisplayLoopMain();
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdTestLcdTestStart() : 0x%08x\n", "receivingTest.c", 90, ret);
				state = (ret == RECV_ERR_LCD_RETRY) ? 0 : 2;
			} else {
				state = 3;
			}
			break;

		case 2:
			pdDbgPrint("%s:%d: debug: SelfTest NG\n", "receivingTest.c", 102);
			pdTestDisplayStartTitle(s_iqcTitle);

			style.sizeOrAlign = 0;
			style.fgColor     = 0x0000FFu;
			pdLibFontDrawCenter(&fb, &pt, "SelfTest NG", &style);

			pdLibSetPoint(&pt, 480, 260);
			style.fgColor = 0x0000FFu;
			sprintf(errStr, "ERROR CODE : 0x%08x", ret);
			pdLibFontDrawCenter(&fb, &pt, errStr, &style);

			sprintf(resStr, "result : 0x%02x", selfTestRes);
			pdLibSetPoint(&pt, 480, 320);
			style.fgColor = 0x0000FFu;
			pdLibFontDrawCenter(&fb, &pt, resStr, &style);

			pdLibSetPoint(&pt, 800, 440);
			style.sizeOrAlign = 1;
			style.fgColor     = 0xFFFFFFu;
			pdLibFontDrawCenter(&fb, &pt, "x button : standby ", &style);

			for (;;) {
				ret = pdLibCtrlDevWaitInputKey(&key);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: pdLibCtrlDevWaitInputKey = 0x%08x\n",
					           "receivingTest.c", 122, ret);
					break;
				}
				if (key == SCE_CTRL_CROSS) {
					state = 3;
					ret = 0;
					break;
				}
			}
			break;

		case 3:
			pdDbgPrint("%s:%d: debug: goto Standby\n", "receivingTest.c", 157);
			pdLibPowerKeyUnlock();
			scePowerRequestStandby();
			for (;;)
				sceKernelDelayThread(1000);

		case 4:
			pdDbgPrint("%s:%d: debug: SelfTest OK\n", "receivingTest.c", 133);
			pdTestDisplayStartTitle(s_iqcTitle);

			pdLibSetPoint(&pt, 480, 200);
			style.sizeOrAlign = 0;
			style.fgColor     = 0x00FF00u;
			pdLibFontDrawCenter(&fb, &pt, "SelfTest OK", &style);

			pdLibSetPoint(&pt, 800, 440);
			style.sizeOrAlign = 1;
			style.fgColor     = 0xFFFFFFu;
			pdLibFontDrawCenter(&fb, &pt, "o button : next screen ", &style);

			for (;;) {
				ret = pdLibCtrlDevWaitInputKey(&key);
				if (ret < 0) {
					pdDbgPrint("%s:%d: error: pdLibCtrlDevWaitInputKey = 0x%08x\n",
					           "receivingTest.c", 146, ret);
					break;
				}
				if (key == SCE_CTRL_CIRCLE) {
					state = 1;
					ret = 0;
					break;
				}
			}
			break;
		}
	}
	return ret;
}

int pdTestReceivingRun(void)
{
	return pdTestReceivingStart();
}
