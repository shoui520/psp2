/*
 * NGP/kermit/src/lib/libpd/libpdjigcmd.c
 *
 * Jig command library initialization and top-level command dispatcher.
 */

#include "libpd.h"

int jigCmdSetSoftVer(SceUInt32 ver);
int pdLibJigCmdPupUpdateInit(void);
int pdLibJigCommuDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                          SceUInt8 *res, SceUInt32 *resLen);
int pdLibJigIdDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                       SceUInt8 *res, SceUInt32 *resLen);
int pdLibJigDesignDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                           SceUInt8 *res, SceUInt32 *resLen);
int pdLibJigProcessDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                            SceUInt8 *res, SceUInt32 *resLen);

static SceUInt32 s_appType = 0;

int pdLibJigCmdInit(const PdJigCmdInitParam *param)
{
	int ret;

	if (param == SCE_NULL)
		return SCE_PD_ERROR_INVALID_ARG;

	ret = pdLibJigCmdPupUpdateInit();
	if (ret < 0) {
		PD_LOG_ERR("libpdjigcmd.c", 37, "pdLibJigCmdPupUpdateInit() ret = 0x%08x\n", ret);
		return ret;
	}

	s_appType = param->mode;
	PD_LOG_DBG("libpdjigcmd.c", 41, "appType: 0x%08x\n", param->mode);
	PD_LOG_DBG("libpdjigcmd.c", 42, "softVer: 0x%08x\n", param->version);
	jigCmdSetSoftVer(param->version);
	return SCE_OK;
}

int pdLibJigCmdDispatch(SceUInt16 cmdId, const SceUInt8 *req, SceUInt32 reqLen,
                        SceUInt8 *res, SceUInt32 *resLen)
{
	SceUInt8 category = (SceUInt8)((cmdId >> 8) & 0xFFu);

	if (resLen != SCE_NULL)
		*resLen = 0;

	switch (category) {
	case 0x00:
		return pdLibJigCommuDispatch(cmdId, req, reqLen, res, resLen);
	case 0x01:
	case 0x02:
		return pdLibJigIdDispatch(cmdId, req, reqLen, res, resLen);
	case 0x03:
	case 0x04:
		return pdLibJigDesignDispatch(cmdId, req, reqLen, res, resLen);
	default:
		return pdLibJigProcessDispatch(cmdId, req, reqLen, res, resLen);
	}
}
