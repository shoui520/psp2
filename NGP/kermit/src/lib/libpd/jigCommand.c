/*
 * NGP/kermit/src/lib/libpd/jigCommand.c
 *
 * Jig command execution loop binding jigPacket transport to libpdjigcmd handlers.
 */

#include "libpd.h"

#define JIG_CMD_BUF_SIZE 0x4000u

static SceUInt8 s_reqBuf[JIG_CMD_BUF_SIZE];
static SceUInt8 s_resBuf[JIG_CMD_BUF_SIZE];

int pdLibJigCommandProcessOnce(SceUInt32 timeoutMs, SceUInt16 *outCmdId, int *outResult)
{
	SceUInt16 cmdId = 0;
	SceUInt32 reqLen = 0;
	SceUInt32 resLen = 0;
	int ret;

	ret = pdLibJigPacketRecv(&cmdId, s_reqBuf, &reqLen, timeoutMs);
	if (ret < 0)
		return ret;

	if (outCmdId != SCE_NULL)
		*outCmdId = cmdId;

	ret = pdLibJigCmdDispatch(cmdId, s_reqBuf, reqLen, s_resBuf, &resLen);
	if (outResult != SCE_NULL)
		*outResult = ret;

	return pdLibJigPacketSend(cmdId, (SceUInt16)(ret < 0 ? 1 : 0), s_resBuf, resLen);
}
