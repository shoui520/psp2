/*
 * NGP/kermit/src/application/factTest/manualTest.c
 *
 * Interactive manual factory test menus (modes 0x00, 0x01, 0x0C, 0x0D, 0x13).
 */

#include "factTest.h"

static const char *const s_manualMenuItems[] = {
	"1. Display Pattern Test",
	"2. Touch Panel Test",
	"3. Audio Test",
	"4. Camera Test",
	"5. Controller Test",
	"6. Motion / Compass Test",
	"7. GPU Oriduru 3D Test",
	"8. BT / WLAN Scan Test",
	"9. HDMI Output Test",
	"0. Exit Manual Test"
};

int pdTestManualMenu(void)
{
	int sel = 0;
	const int itemCount = 10;
	SceCtrlData pad;
	SceUInt32 prevButtons = 0;
	int running = 1;

	PD_LOG_DBG("manualTest.c", 48, "pdTestManualMenu() start\n");

	while (running) {
		void *fb = pdTestGetCurrentFrameBuffer();
		int i;

		if (fb != SCE_NULL) {
			pdLibDispFillColor(fb, 960, 544, 960, 0xFF000020u);
			pdLibFontDrawString(fb, 32, 24, 0xFFFFFFFFu, "PSP2 FactTest Manual Menu (SDK 4.00)");
			for (i = 0; i < itemCount; i++) {
				SceUInt32 col = (i == sel) ? 0xFF00FF00u : 0xFFCCCCCCu;
				pdLibFontDrawString(fb, 48, 72 + i * 32, col, s_manualMenuItems[i]);
			}
			sceDisplayWaitVblankStart();
		}

		memset(&pad, 0, sizeof(pad));
		if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0) {
			SceUInt32 trig = pad.buttons & ~prevButtons;
			prevButtons = pad.buttons;

			if (trig & SCE_CTRL_UP)
				sel = (sel + itemCount - 1) % itemCount;
			else if (trig & SCE_CTRL_DOWN)
				sel = (sel + 1) % itemCount;
			else if (trig & SCE_CTRL_CIRCLE) {
				switch (sel) {
				case 0: pdTestDisplayColorCheck(); break;
				case 1: pdTestTouchPanelDraw(0);   break;
				case 2: pdTestAudioHeadphoneCheck(); break;
				case 3: pdTestCameraPreview(0);    break;
				case 4: pdTestCtrlRun();           break;
				case 5: pdTestCompassRun();        break;
				case 6: pdTestGxmOriduruRun(120);  break;
				case 7: {
					int cnt = 0, rssi = 0;
					pdTestWlanScan(&cnt, &rssi);
					pdTestBtInquiry(&cnt);
					break;
				}
				case 8: pdTestHdmiRun();           break;
				case 9: running = 0;               break;
				}
				displayBringBackNormalDisp();
			} else if (trig & SCE_CTRL_CROSS) {
				running = 0;
			}
		}
		sceKernelDelayThread(16000);
	}
	return 0;
}

int pdTestManualFactory(void)
{
	PD_LOG_DBG("manualTest.c", 140, "pdTestManualFactory() start\n");
	pdTestDisplayColorCheck();
	pdTestCtrlRun();
	return 0;
}

int pdTestManualVisual(void)
{
	int p;
	PD_LOG_DBG("manualTest.c", 160, "pdTestManualVisual() start\n");
	for (p = 0; p < 6; p++) {
		pdTestDisplayPattern(p);
		pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1);
	}
	return 0;
}

int pdTestManualAging(void)
{
	PD_LOG_DBG("manualTest.c", 180, "pdTestManualAging() start\n");
	pdTestPowerStartArmCoreLoad(0x0F, 80);
	pdTestGxmOriduruRun(300);
	pdTestPowerStopArmCoreLoad();
	return 0;
}

int pdTestManualDisplayCheck(void)
{
	PD_LOG_DBG("manualTest.c", 200, "pdTestManualDisplayCheck() start\n");
	pdTestDisplaySweep2();
	pdTestWaitKeyCtrlNum(SCE_CTRL_CIRCLE, 1);
	pdTestDisplayBlack();
	return 0;
}
