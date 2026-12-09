/*
 * NGP/kermit/src/lib/libpd/id.c
 *
 * Jig ID writing and verification commands (ConsoleId, PSCode, OpenPsId,
 * IDStorage leaf read/write, and NVS data programming).
 */

#include "libpd.h"

int pdLibJigIdGetConsoleInfo(SceUInt8 *res, SceUInt32 *resLen)
{
	SceUInt8 cid[16];
	SceUInt8 pscode[8];
	SceKernelOpenPsId openPsId;
	int ret;

	memset(cid, 0, sizeof(cid));
	memset(pscode, 0, sizeof(pscode));
	memset(&openPsId, 0, sizeof(openPsId));

	ret = _vshSblAimgrGetConsoleId(cid);
	if (ret < 0)
		return ret;
	_vshSblAimgrGetPscode(pscode);
	sceKernelGetOpenPsId(&openPsId);

	memcpy(res, cid, 16);
	memcpy(res + 16, pscode, 8);
	memcpy(res + 24, openPsId.id, 16);
	*resLen = 40;
	return SCE_OK;
}

int pdLibJigIdReadLeaf(const SceUInt8 *req, SceUInt32 reqLen, SceUInt8 *res, SceUInt32 *resLen)
{
	SceUInt16 leaf;
	int ret;

	if (req == SCE_NULL || reqLen < 2)
		return SCE_PD_ERROR_INVALID_ARG;

	memcpy(&leaf, req, sizeof(leaf));
	ret = pdLibIdStorageReadLeaf(leaf, res);
	if (ret >= 0)
		*resLen = 512;
	return ret;
}

int pdLibJigIdWriteLeaf(const SceUInt8 *req, SceUInt32 reqLen)
{
	SceUInt16 leaf;

	if (req == SCE_NULL || reqLen < 514)
		return SCE_PD_ERROR_INVALID_ARG;

	memcpy(&leaf, req, sizeof(leaf));
	return pdLibIdStorageWriteLeaf(leaf, req + 2);
}

int pdLibJigIdDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                       SceUInt8 *res, SceUInt32 *resLen)
{
	switch (cmdId & 0xFFu) {
	case 0x00: return pdLibJigIdGetConsoleInfo(res, resLen);
	case 0x01: return pdLibJigIdReadLeaf(req, reqLen, res, resLen);
	case 0x02: return pdLibJigIdWriteLeaf(req, reqLen);
	case 0x03:
		if (reqLen < 4) return SCE_PD_ERROR_INVALID_ARG;
		return _vshSblSsGetNvsData(*(const SceUInt32 *)req, res, (*resLen = 64));
	case 0x04:
		if (reqLen < 8) return SCE_PD_ERROR_INVALID_ARG;
		return _vshSblSsSetNvsData(*(const SceUInt32 *)req, req + 4, reqLen - 4);
	default:
		PD_LOG_ERR("id.c", 180, "unknown id cmd=0x%04x\n", cmdId);
		return SCE_PD_ERROR_INVALID_ARG;
	}
}
