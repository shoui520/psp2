/*
 * NGP/kermit/src/application/factTest/idWriteCommand.c
 *
 * ID Write mode termination command handler for Sony's SDK 4.00 PlayStation
 * Vita factory test application.
 */

#include "factTest.h"

#define IDWRITE_ERR_INVALID_ARG ((int)0x80EE8401)

int pdTestIdWriteCmdEnd(SceUInt8 *prmBuf, SceUInt32 *prmLen)
{
	int ret;

	if (prmBuf == SCE_NULL || prmLen == SCE_NULL) {
		pdDbgPrint("%s:%d: error: invalid argument\n", "idWriteCommand.c", 56);
		return IDWRITE_ERR_INVALID_ARG;
	}
	if (*prmLen != 0u) {
		pdDbgPrint("%s:%d: error: Parameter length error\n", "idWriteCommand.c", 63);
		ret = IDWRITE_ERR_INVALID_ARG;
	} else {
		g_factJigStopFlag = 1;
		ret = 0;
	}
	*prmLen = 0;
	return ret;
}

int pdTestDispatchIdWriteCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                             SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt8 prm[16];
	SceUInt32 prmLen = (SceUInt32)inLen;
	int ret;
	(void)outBuf;

	if (inBuf != SCE_NULL && inLen > 0u && inLen <= sizeof(prm))
		memcpy(prm, inBuf, inLen);
	if (cmd == 0x2000)
		ret = pdTestIdWriteCmdEnd(prm, &prmLen);
	else
		ret = IDWRITE_ERR_INVALID_ARG;
	if (outLen != SCE_NULL)
		*outLen = prmLen;
	return ret;
}
