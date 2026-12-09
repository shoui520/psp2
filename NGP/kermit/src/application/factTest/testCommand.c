/*
 * NGP/kermit/src/application/factTest/testCommand.c
 *
 * Version query and device-info Jig command handlers for Sony's PlayStation
 * Vita factory test application (SDK 4.000.000 and SDK 3.650.011).
 */

#include "factTest.h"

#define TESTCMD_ERR_INVALID_ARG ((int)0x80EE8401)
#define TESTCMD_ERR_BAD_LEN     ((int)0x80EE7001)

#define FACTTEST_APP_VER        10828u
#ifdef KERMIT_FW_365
#define FACTTEST_SYS_VER        96745u      /* 0x000179E9 */
#define FACTTEST_SDK_VER        0x03650011u /* SDK 3.650.011 */
#else
#define FACTTEST_SYS_VER        93996u      /* 0x00016F2C */
#define FACTTEST_SDK_VER        0x04000000u /* SDK 4.000.000 */
#endif
#define FACTTEST_BUILD_OPT      0x00070007u /* 458759 */

int pdTestCmdGetVersion(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "testCommand.c", 604);
		return TESTCMD_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: invalid argument ret=0x%08x *prmLen=%ld\n",
		           "testCommand.c", 611, TESTCMD_ERR_BAD_LEN, (long)*prmLen);
		*prmLen = 0;
		return TESTCMD_ERR_BAD_LEN;
	}

	pdDbgPrint("%s:%d: debug: APP_VER  : %d\n", "testCommand.c", 616, FACTTEST_APP_VER);
	pdDbgPrint("%s:%d: debug: SYS_VER  : %d\n", "testCommand.c", 617, FACTTEST_SYS_VER);
	pdDbgPrint("%s:%d: debug: SDK_VER  : 0x%08x\n", "testCommand.c", 618, FACTTEST_SDK_VER);
	pdDbgPrint("%s:%d: debug: BUILD_OPT: 0x%08x\n", "testCommand.c", 619, FACTTEST_BUILD_OPT);

	{
		SceUInt32 vals[4] = {
			FACTTEST_APP_VER,
			FACTTEST_SYS_VER,
			FACTTEST_SDK_VER,
			FACTTEST_BUILD_OPT
		};
		memcpy(&prmBuf[4], vals, sizeof(vals));
	}
	*prmLen = 16u;
	ret = 0;
	return ret;
}

int pdTestCmdGetDeviceInfo(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	SceUInt32 len;
	int ret = 0;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "testCommand.c", 548);
		return TESTCMD_ERR_INVALID_ARG;
	}

	len = *prmLen;
	if ((pdLibCommonGetHwType() & PD_HW_TYPE_PORTABLE_MASK) != 0) {
		if ((g_factInfo.flags & FACT_FLAG_HEADLESS) != 0u)
			ret = pdLibJigCmdGetDeviceInfoHeadless(prmBuf, &len);
		else
			ret = pdLibJigCmdGetDeviceInfoPortable(prmBuf, &len);
	}
	if ((pdLibCommonGetHwType() & PD_HW_TYPE_DOLCE_MASK) != 0)
		ret = pdLibJigCmdGetDeviceInfoDolce(prmBuf, &len);

	if (ret < 0)
		pdDbgPrint("%s:%d: error: nResult=0x%08x\n", "testCommand.c", 579, ret);

	*prmLen = len;
	return ret;
}

int pdTestCmdGetDeviceInfoAlias(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	return pdTestCmdGetDeviceInfo(prmBuf, prmLen);
}

int pdTestDispatchTestCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                          SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 prm[256];
	SceUInt32 prmLen = (SceUInt32)inLen;
	int ret;

	if (inLen > 128u)
		return TESTCMD_ERR_INVALID_ARG;
	if (inBuf != SCE_NULL && inLen > 0u)
		memcpy(prm, inBuf, inLen);

	switch (cmd) {
	case 0x0001: ret = pdTestCmdGetVersion(prm, &prmLen); break;
	case 0x0002: ret = pdTestCmdGetDeviceInfo(prm, &prmLen); break;
	case 0x0003: ret = pdTestCmdGetDeviceInfoAlias(prm, &prmLen); break;
	default:     return TESTCMD_ERR_INVALID_ARG;
	}

	if (outBuf != SCE_NULL && outLen != SCE_NULL && prmLen > 0u) {
		memcpy(outBuf, &prm[4], prmLen);
		*outLen = prmLen;
	} else if (outLen != SCE_NULL) {
		*outLen = 0;
	}
	return ret;
}
