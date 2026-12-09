/*
 * NGP/kermit/src/lib/libpd/libpdjigcmd.c
 *
 * Jig command library initialization and top-level command dispatcher.
 */

#include "libpd.h"

int jigCmdSetSoftVer(SceUInt32 ver);
int pdLibJigCmdPupUpdateInit(void);

extern const PdJigCmdTableEntry g_factJigCmdTable[];
extern const SceUInt32          g_factJigCmdTableCount;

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
	SceUInt32 i;
	SceUInt32 ioLen = reqLen;

	if (res != SCE_NULL && req != SCE_NULL && reqLen > 0)
		memcpy(res, req, reqLen);

	for (i = 0; i < g_factJigCmdTableCount; ++i) {
		if (g_factJigCmdTable[i].cmdId == (SceUInt32)cmdId) {
			int ret = g_factJigCmdTable[i].handler(res, &ioLen);
			if (resLen != SCE_NULL)
				*resLen = ioLen;
			return ret;
		}
	}

	if (resLen != SCE_NULL)
		*resLen = 0;
	return (int)0x80EE7002u;
}
