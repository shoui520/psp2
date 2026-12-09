/*
 * NGP/kermit/src/application/factTest/idWriteCommand.c
 *
 * Jig IDStorage provisioning and factory serial/QA/process-ID write commands.
 */

#include "factTest.h"

int pdTestDispatchIdWriteCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                             SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt32 resLen = 0;
	int ret;

	if (outLen != SCE_NULL)
		*outLen = 0;

	PD_LOG_DBG("idWriteCommand.c", 28, "idWrite cmd=0x%04x len=%u\n",
	           (unsigned)cmd, (unsigned)inLen);

	switch (cmd) {
	case 0x0401: {
		SceUInt8 leaf[512];
		memset(leaf, 0, sizeof(leaf));
		ret = pdLibIdStorageWriteLeaf(0x0118u, leaf);
		break;
	}
	case 0x0402:
		if (inBuf == SCE_NULL || inLen < 2)
			return -1;
		ret = pdLibIdStorageWriteExecCnt(inBuf[0]);
		break;
	case 0x0403:
		ret = vshIdStorageFlush();
		break;
	default:
		ret = pdLibJigCmdDispatch(cmd, inBuf, (SceUInt32)inLen, outBuf, &resLen);
		if (outLen != SCE_NULL)
			*outLen = (SceSize)resLen;
		break;
	}
	return ret;
}
