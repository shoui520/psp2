/*
 * NGP/kermit/src/application/factTest/manualTest.c
 *
 * Interactive operator factory test state machines (DISP, OLED+Speaker, PAD,
 * and Touch Probe) for Sony's SDK 4.00 PlayStation Vita factory test app.
 */

#include "factTest.h"

#define MAN_ERR_CANCELED     ((int)0x80EE8402)
#define MAN_ERR_RETRY_REQ    ((int)0x80EE8441)
#define MAN_ERR_PAD_NG       ((int)0x80EE8442)
#define MAN_ERR_DEFAULT_RTE  ((int)0x80EE84A0)
#define MAN_RETRY_KEY        4

int pdTestManualFactory(void)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;
	int state = 0;
	int procState = 4;
	int ret = MAN_ERR_CANCELED;

	ret = pdLibCommonPowerLock();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibCommonPowerLock(), ret=0x%08x\n", "manualTest.c", 50, ret);
		return ret;
	}

	surf.fb = g_factFbParam[0].base;
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 0;
	style.fgColor = 0x00FFFFFFu;
	style.bgColor = 0;
	pdLibSetPoint(&pt, 480, 200);

	ret = MAN_ERR_CANCELED;
	pdDbgPrint("%s:%d: debug: Called %s\n", "manualTest.c", 91, "_pdTestStartManualTestProc");

	for (;;) {
		switch (state) {
		case 0: {
			int ctrl = pdTestDisplayStartTitleWithCtrl("Manual(DISP)", 3);
			ret = ctrl;
			if (ctrl == 2) {
				ret = MAN_ERR_CANCELED;
				procState = 3;
				state = 4;
			} else {
				state = 1;
			}
			pdDbgPrint("%s:%d: debug: CTRL = %d\n", "manualTest.c", 105, ret);
			break;
		}
		case 1:
			ret = pdTestDisplayLoopMain();
			if (ret < 0)
				state = 4;
			else
				state = (g_factInfo.camera_display == 1) ? 5 : 2;
			break;
		case 2:
			ret = pdTestAnadevCalibRun();
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdTestAnadevCalib : 0x%08x\n", "manualTest.c", 130, ret);
				if (ret == MAN_ERR_RETRY_REQ)
					pdDbgPrint("%s:%d: debug: Retry request\n", "manualTest.c", 132);
				else
					state = 4;
			} else {
				state = 3;
			}
			break;
		case 3:
			pdTestKeyInputStandbyStop();
			ret = pdTestCtrlRun();
			if (ret < 0) {
				if (ret == MAN_ERR_RETRY_REQ) {
					pdDbgPrint("%s:%d: debug: Retry request\n", "manualTest.c", 147);
				} else if (ret == MAN_ERR_PAD_NG) {
					style.fgColor = 0x000000FFu;
					pdLibFontDrawCenter(&surf, &pt, "Test NG! Retry Test!", &style);
					ret = pdTestWaitKeyRetry();
					if (ret != MAN_RETRY_KEY)
						state = 4;
				} else {
					pdDbgPrint("%s:%d: error: pdTestPadTest : 0x%08x\n", "manualTest.c", 159, ret);
					state = 4;
				}
			} else {
				state = 4;
			}
			pdTestKeyInputStandbyStart();
			break;
		case 4: {
			int idRet, resKey;
			if (ret >= 0)
				procState = 1;
			pdDbgPrint("%s:%d: debug: id=0x%x, state=0x%x, ret=0x%08x\n",
			           "manualTest.c", 172, 3, procState, ret);
			idRet = pdLibIdStorageWriteTestResult(3, procState);
			if (idRet < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessId: 0x%08x\n",
				           "manualTest.c", 175, idRet);
				if (ret >= 0)
					ret = idRet;
			}
			resKey = pdTestDisplayResultWithCtrl("Manual(DISP)", ret, 5);
			procState = resKey;
			if (resKey == MAN_RETRY_KEY) {
				idRet = pdLibIdStorageWriteTestResult(3, 2);
				if (idRet < 0) {
					pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessIdWithError: 0x%08x\n",
					           "manualTest.c", 187, idRet);
					if (ret >= 0)
						ret = idRet;
				} else {
					state = 0;
				}
				break;
			}
			if (ret >= 0 && resKey < 0) {
				pdDbgPrint("%s:%d: error: _pdTestStartManualTestProc(), ret=0x%08x\n",
				           "manualTest.c", 56, resKey);
				return resKey;
			}
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: _pdTestStartManualTestProc(), ret=0x%08x\n",
				           "manualTest.c", 56, ret);
			}
			return ret;
		}
		case 5:
			ret = pdTestDisplayCameraCaptures(0, 4);
			state = (ret < 0) ? 4 : 2;
			break;
		}
	}
}

int pdTestManualVisual(void)
{
	SceUID ledTid = -1;
	int state, procState = 4;
	int ret;

	ret = pdLibIdStorageWriteTestResult(3, 4);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessId() : 0x%08x\n", "manualTest.c", 231, ret);
		state = 4;
	} else {
		state = 1;
	}

	for (;;) {
		if (state == 0) {
			int ctrl = pdTestDisplayStartTitleWithCtrl("Manual(DISP)", 3);
			ret = ctrl;
			if (ctrl == 2) {
				ret = MAN_ERR_CANCELED;
				procState = 3;
				state = 4;
			} else {
				state = 1;
			}
			pdDbgPrint("%s:%d: debug: CTRL = %d\n", "manualTest.c", 250, ret);
			continue;
		}
		if (state == 1) {
			int spkRet, ledRet;
			ret = pdTestLedBlinkStart(&ledTid);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: pdTestSpeakerStart : 0x%08x\n", "manualTest.c", 256, ret);
				state = 4;
				continue;
			}
			if ((pdLibCommonGetHwType() & PD_HW_TYPE_MICROUSB_MASK) == 0) {
				spkRet = pdTestAudioSpeakerStart(768);
				if (spkRet < 0) {
					pdDbgPrint("%s:%d: error: pdTestSpeakerStart : 0x%08x\n", "manualTest.c", 264, spkRet);
					ret = spkRet;
					pdTestLedBlinkStop(&ledTid);
					state = 4;
					continue;
				}
			}
			ret = pdTestDisplayLoopMain();
			if (ret < 0)
				pdDbgPrint("%s:%d: error: pdTestOledTestStart() : 0x%08x\n", "manualTest.c", 271, ret);

			spkRet = pdTestAudioSpeakerStop();
			if (spkRet < 0) {
				pdDbgPrint("%s:%d: error: pdTestSpeakerStop : 0x%08x\n", "manualTest.c", 278, spkRet);
				if (ret >= 0)
					ret = spkRet;
				pdTestLedBlinkStop(&ledTid);
				state = 4;
				continue;
			}
			ledRet = pdTestLedBlinkStop(&ledTid);
			if (ledRet < 0 && ret >= 0)
				ret = ledRet;
			state = 4;
			continue;
		}
		if (state == 4) {
			int writeState = (ret < 0) ? procState : 1;
			int idRet;
			pdDbgPrint("%s:%d: debug: id=0x%x, state=0x%x, ret=0x%08x\n",
			           "manualTest.c", 303, 3, writeState, ret);
			idRet = pdLibIdStorageWriteTestResult(3, writeState);
			if (idRet >= 0 && ret >= 0)
				return ret;
			if (idRet < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessId: 0x%08x\n",
				           "manualTest.c", 306, idRet);
				if (ret >= 0)
					ret = idRet;
			}
			procState = pdTestDisplayResultWithCtrl("Manual(DISP)", ret, 4);
			if (procState != MAN_RETRY_KEY)
				return ret;
			idRet = pdLibIdStorageWriteTestResult(3, 2);
			if (idRet < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessIdWithError: 0x%08x\n",
				           "manualTest.c", 319, idRet);
			} else {
				state = 0;
			}
			continue;
		}
		ret = MAN_ERR_DEFAULT_RTE;
		pdDbgPrint("%s:%d: error: default route\n", "manualTest.c", 339);
		state = 4;
	}
}

int pdTestManualAging(void)
{
	PdDrawSurface surf;
	PdFontStyle style;
	PdPoint pt;
	int state, procState = 4;
	int ret;

	surf.fb = g_factFbParam[0].base;
	surf.height = 544;
	surf.width = 960;
	surf.pitch = 960;
	style.sizeOrAlign = 0;
	style.fgColor = 0x00FFFFFFu;
	style.bgColor = 0;
	pdLibSetPoint(&pt, 480, 200);

	ret = pdLibIdStorageWriteTestResult(24, 4);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessId() : 0x%08x\n", "manualTest.c", 376, ret);
		state = 4;
	} else {
		state = 3;
	}

	for (;;) {
		while (state == 3) {
			for (;;) {
				ret = pdTestCtrlRun();
				if (ret != MAN_ERR_RETRY_REQ)
					break;
				pdDbgPrint("%s:%d: debug: Retry request\n", "manualTest.c", 397);
			}
			if (ret == MAN_ERR_PAD_NG) {
				style.fgColor = 0x000000FFu;
				pdLibFontDrawCenter(&surf, &pt, "Test NG! Retry Test!", &style);
				ret = pdTestWaitKeyRetry();
				state = (ret == MAN_RETRY_KEY) ? 3 : 4;
			} else {
				if (ret < 0)
					pdDbgPrint("%s:%d: error: pdTestPadTest() : 0x%08x\n", "manualTest.c", 409, ret);
				state = 4;
			}
		}

		{
			int writeState = (ret < 0) ? procState : 1;
			int idRet;
			pdDbgPrint("%s:%d: debug: id=0x%x, state=0x%x, ret=0x%08x\n",
			           "manualTest.c", 418, 24, writeState, ret);
			idRet = pdLibIdStorageWriteTestResult(24, writeState);
			if (idRet >= 0 && ret >= 0)
				return ret;
			if (idRet < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessId: 0x%08x\n",
				           "manualTest.c", 421, idRet);
				if (ret >= 0)
					ret = idRet;
			}
			procState = pdTestDisplayResultWithCtrl("Manual(PAD)", ret, 4);
			if (procState != MAN_RETRY_KEY)
				return ret;
			idRet = pdLibIdStorageWriteTestResult(24, 2);
			if (idRet < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessIdWithError: 0x%08x\n",
				           "manualTest.c", 434, idRet);
			} else if (pdTestDisplayStartTitleWithCtrl("Manual(PAD)", 3) == 2) {
				ret = MAN_ERR_CANCELED;
				procState = 3;
			} else {
				state = 3;
			}
		}
	}
}

int pdTestManualDisplayCheck(void)
{
	PdPoint pt;
	int state, procState = 4;
	int ret;

	pdLibSetPoint(&pt, 480, 200);
	ret = pdLibIdStorageWriteTestResult(7, 4);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessId() : 0x%08x\n", "manualTest.c", 481, ret);
		state = 4;
	} else {
		state = 6;
	}

	for (;;) {
		while (state != 4) {
			ret = pdTestTouchProbeTest();
			if (ret != MAN_RETRY_KEY)
				state = 4;
		}

		{
			int writeState = (ret < 0) ? procState : 1;
			int idRet;
			pdDbgPrint("%s:%d: debug: id=0x%x, state=0x%x, ret=0x%08x\n",
			           "manualTest.c", 512, 7, writeState, ret);
			idRet = pdLibIdStorageWriteTestResult(7, writeState);
			if (idRet >= 0 && ret >= 0)
				return ret;
			if (idRet < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessId: 0x%08x\n",
				           "manualTest.c", 515, idRet);
				if (ret >= 0)
					ret = idRet;
			}
			procState = pdTestDisplayResultWithCtrl("Manual(TP)", ret, 4);
			if (procState != MAN_RETRY_KEY)
				return ret;
			idRet = pdLibIdStorageWriteTestResult(7, 2);
			if (idRet < 0) {
				pdDbgPrint("%s:%d: error: pdLibIdStorageWriteProcessIdWithError: 0x%08x\n",
				           "manualTest.c", 528, idRet);
			} else if (pdTestDisplayStartTitleWithCtrl("Manual(TP)", 3) == 2) {
				ret = MAN_ERR_CANCELED;
				procState = 3;
			} else {
				state = 6;
			}
		}
	}
}

int pdTestManualMenu(void)
{
	return pdTestManualFactory();
}
