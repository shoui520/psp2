/*
 * NGP/kermit/src/application/factTest/pupUpdateDisplay.c
 *
 * Manufacturing updater screen handoff and progress bar rendering.
 */

#include "factTest.h"

int pdTestPupDisplayInit(const char *banner)
{
	int ret;

	ret = pdTestStopSetFramebufThread();
	if (ret < 0) {
		PD_LOG_ERR("pupUpdateDisplay.c", 28,
		           "pdTestStopSetFramebufThread() failed, ret=0x%08x\n", ret);
	} else {
		PD_LOG_DBG("pupUpdateDisplay.c", 31, "Stopped SetFramebufThread\n");
	}

	ret = displayBringBackNormalDisp();
	if (ret < 0) {
		PD_LOG_ERR("pupUpdateDisplay.c", 36,
		           "displayBringBackNornalDisp(), ret=0x%08x\n", ret);
	}

	pdUpdaterDispInit();
	pdUpdaterDispSetMessage(banner ? banner : "Manufacturing Updater\n(by factTest Command)",
	                        "Manufacturing Updater\n(by factTest Command)");
	return 0;
}

int pdTestPupDisplayProgress(int percent, const char *status)
{
	return pdUpdaterDispSetProgress(percent, status);
}
