/*
 * NGP/kermit/src/application/factTest/uniqCnTest.c
 *
 * Multi-connector / accessory port unique connector continuity & ID check.
 */

#include "factTest.h"

int pdTestUniqCnRun(void)
{
	int connected = 0;
	int ret;

	PD_LOG_DBG("uniqCnTest.c", 28, "pdTestUniqCnRun() start\n");
	ret = pdLibCtrlDevGetIfConnect(&connected);
	if (ret < 0) {
		PD_LOG_ERR("uniqCnTest.c", 32, "pdLibCtrlDevGetIfConnect(), ret=0x%08x\n", ret);
		return ret;
	}
	PD_LOG_DBG("uniqCnTest.c", 36, "uniqCn connected=%d\n", connected);
	return connected ? 0 : -1;
}
