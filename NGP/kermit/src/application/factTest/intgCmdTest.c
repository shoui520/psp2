/*
 * NGP/kermit/src/application/factTest/intgCmdTest.c
 *
 * Pre-test hardware sanity check (preCheckFactTest) and integrated
 * multi-subsystem jig commands (I2C check, IDStorage init, ARM core load).
 */

#include "factTest.h"

int preCheckFactTest(void)
{
	int ret;

	ret = pdFactCheckI2cBus();
	if (ret < 0) {
		PD_LOG_ERR("intgCmdTest.c", 42, "pdFactCheckI2cBus(), ret=0x%08x\n", ret);
		return ret;
	}
	return 0;
}

int pdTestDispatchIntgCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                          SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt32 resLen = 0;
	int ret = 0;

	if (outLen != SCE_NULL)
		*outLen = 0;

	switch (cmd) {
	case 0x0C01:
		ret = pdFactCheckI2cBus();
		if (ret < 0)
			PD_LOG_ERR("intgCmdTest.c", 68, "pdFactCheckI2cBus(), ret=0x%08x\n", ret);
		break;

	case 0x0C02: {
		SceUInt8 leaf[512];
		memset(leaf, 0, sizeof(leaf));
		ret = pdLibIdStorageWriteLeaf(0x0118u, leaf);
		if (ret < 0)
			PD_LOG_ERR("intgCmdTest.c", 76, "pdLibJigCmdInitIdStorage(), ret=0x%08x\n", ret);
		break;
	}

	case 0x0C03:
		if (inBuf == SCE_NULL || inLen < 2) {
			PD_LOG_ERR("intgCmdTest.c", 84,
			           "invalid argument ret=0x%08x *prmLen=0x%08lx\n", -1, (unsigned long)inLen);
			return -1;
		}
		ret = pdLibIdStorageWriteExecCnt(inBuf[0]);
		if (ret < 0)
			PD_LOG_ERR("intgCmdTest.c", 90, "pdLibJigCmdWriteProcessId(), ret=0x%08x\n", ret);
		break;

	case 0x0C04: {
		int coreMask = (inBuf != SCE_NULL && inLen >= 1) ? inBuf[0] : 0x0F;
		int level    = (inBuf != SCE_NULL && inLen >= 2) ? inBuf[1] : 100;
		ret = pdTestPowerStartArmCoreLoad(coreMask, level);
		break;
	}

	case 0x0C05: {
		int active = 0;
		ret = pdTestPowerStopArmCoreLoad();
		if (ret >= 0) {
			int tries = 50;
			while (tries-- > 0) {
				ret = pdTestPowerGetArmCoreLoadStatus(&active);
				if (ret < 0) {
					PD_LOG_ERR("intgCmdTest.c", 118,
					           "__powerCtrlGetArmCoreLoadStatus(), ret=0x%08x\n", ret);
					break;
				}
				if (!active)
					break;
				PD_LOG_DBG("intgCmdTest.c", 122,
				           "powerCtrlGetArmCoredLoadStatus wait stopping - processing...\n");
				sceKernelDelayThread(20000);
			}
		}
		break;
	}

	default:
		ret = pdLibJigCmdDispatch(cmd, inBuf, (SceUInt32)inLen, outBuf, &resLen);
		if (outLen != SCE_NULL)
			*outLen = (SceSize)resLen;
		break;
	}

	return ret;
}
