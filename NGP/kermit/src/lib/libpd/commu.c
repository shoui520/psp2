/*
 * NGP/kermit/src/lib/libpd/commu.c
 *
 * Jig communication control commands (ping, echo, software/hardware version,
 * interface switching, and debug log retrieval).
 */

#include "libpd.h"

int jigCmdGetSoftVer(SceUInt32 *outVer);

int pdLibJigCommuPing(SceUInt8 *res, SceUInt32 *resLen)
{
	SceUInt32 ok = 0;
	memcpy(res, &ok, sizeof(ok));
	*resLen = sizeof(ok);
	return SCE_OK;
}

int pdLibJigCommuGetVersion(SceUInt8 *res, SceUInt32 *resLen)
{
	SceUInt32 ver = 0;
	SceUInt32 hwType = (SceUInt32)pdLibCommonGetHwType();
	jigCmdGetSoftVer(&ver);
	memcpy(res, &ver, 4);
	memcpy(res + 4, &hwType, 4);
	*resLen = 8;
	return SCE_OK;
}

int pdLibJigCommuEcho(const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen)
{
	if (req != SCE_NULL && reqLen > 0)
		memcpy(res, req, reqLen);
	*resLen = reqLen;
	return SCE_OK;
}

int pdLibJigCommuDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                          SceUInt8 *res, SceUInt32 *resLen)
{
	switch (cmdId & 0xFFu) {
	case 0x00: return pdLibJigCommuPing(res, resLen);
	case 0x01: return pdLibJigCommuGetVersion(res, resLen);
	case 0x02: return pdLibJigCommuEcho(req, reqLen, res, resLen);
	case 0x03: return pdDbgPrintDumpFile();
	default:
		PD_LOG_ERR("commu.c", 120, "unknown commu cmd=0x%04x\n", cmdId);
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
