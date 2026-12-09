/*
 * NGP/kermit/src/application/factTest/processCommand.c
 *
 * Factory manufacturing process-step control command dispatcher
 * (wrapping libpd/process.c and prod*.c command handlers).
 */

#include "factTest.h"

int pdTestDispatchProcessCmd(SceUInt16 cmd, const SceUInt8 *inBuf, SceSize inLen,
                             SceUInt8 *outBuf, SceSize *outLen)
{
	SceUInt32 resLen = 0;
	int ret;

	if (outLen != SCE_NULL)
		*outLen = 0;

	PD_LOG_DBG("processCommand.c", 30, "process cmd=0x%04x len=%u\n",
	           (unsigned)cmd, (unsigned)inLen);

	ret = pdLibJigCmdDispatch(cmd, inBuf, (SceUInt32)inLen, outBuf, &resLen);
	if (outLen != SCE_NULL)
		*outLen = (SceSize)resLen;
	return ret;
}
