/*
 * NGP/kermit/src/application/factTest/pupUpdateDisplay.c
 *
 * Display handoff and title configuration between factTest's framebuffer
 * thread and the Manufacturing Updater display layer.
 */

#include "factTest.h"

int pdTestPupUpdateDisplaySwitch(int toUpdater, int restartMode)
{
	int ret;

	if (toUpdater != 0) {
		ret = pdTestStopSetFramebufThread();
		if (ret < 0)
			pdDbgPrint("%s:%d: error: pdTestStopSetFramebufThread() failed, ret=0x%08x\n",
			           "pupUpdateDisplay.c", 35, ret);
		else
			pdDbgPrint("%s:%d: debug: Stopped SetFramebufThread\n", "pupUpdateDisplay.c", 38);
		return ret;
	}

	if (restartMode == 2) {
		ret = displayBringBackNormalDisp();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: displayBringBackNornalDisp(), ret=0x%08x\n",
			           "pupUpdateDisplay.c", 44, ret);
			return ret;
		}
		ret = pdTestStartSetFramebufThread();
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: pdTestStartSetFramebufThread(), ret=0x%08x\n",
			           "pupUpdateDisplay.c", 49, ret);
			return ret;
		}
		return ret;
	}

	memset(g_factFbParam[0].base, 0, 0x1FE000u);
	memset(g_factFbParam[1].base, 0, 0x1FE000u);
	return 0;
}

int pdTestPupUpdateDisplaySetTitle(int isAuto)
{
	const char *title = (isAuto != 0)
		? "Manufacturing Updater\n(by factTest auto update)"
		: "Manufacturing Updater\n(by factTest Command)";
	return pdLibUpdaterDispSetTitle(title);
}
