/*
 * SceCompatDiagTest — compat_sm F00D Security Module communication helpers.
 * Mirrors 0x81000890..0x810009e6 of os0:kd/compat_diag.skprx (FW 1.000.000).
 */

#include "compat_diag.h"

#define COMPAT_SM_PATH        "os0:sm/compat_sm.self"
#define COMPAT_SM_CMD_INIT    0x00010006
#define COMPAT_SM_CMD_START   0x00020006

static int g_compatSmId;

static int compatSmOpen(void)
{
	SceSblSmSelfAuthInfo authInfo;
	int ret;

	memset(&authInfo, 0, sizeof(authInfo));
	memset(&authInfo.programAuthorityIdLo, 0, 0x90U);

	authInfo.programAuthorityIdLo = 1U;
	authInfo.programAuthorityIdHi = 0x28080000U;
	authInfo.capability0 = 0x00000080U;
	authInfo.capability1 = 0x00F000C0U;
	authInfo.capability2 = 0U;
	authInfo.capability3 = 0xFFFFFFFFU;
	authInfo.attribute0 = 0x03800980U;
	authInfo.attribute1 = 0x00C30000U;
	authInfo.attribute2 = 0x09800000U;
	authInfo.attribute3 = 0x00000080U;
	authInfo.attribute6 = 0U;
	authInfo.attribute7 = 0xFFFFFFFFU;

	ret = sceSblACMgrGetMediaType(COMPAT_SM_PATH, &authInfo.mediaType);
	if (ret != 0)
		return ret;

	authInfo.flags = (authInfo.flags & 0xFFFFFFF0U) | 2U;
	return SceSblSmCommForKernel_992bb9db(0, COMPAT_SM_PATH, 0, 0, 0, 0,
					      &authInfo, &g_compatSmId);
}

int compatSmInit(int arg)
{
	SceSblSmCommStopContext stopCtx;
	uint32_t req[2];
	int smRet = 0;
	int ret;

	SceKernelSuspendForDriver_4DF40893(0);

	ret = compatSmOpen();
	if (ret == 0) {
		req[0] = (uint32_t)arg;
		req[1] = 0U;
		ret = sceSblSmCommCallFunc(g_compatSmId, COMPAT_SM_CMD_INIT,
					   &smRet, req, sizeof(req));
		if (ret == 0) {
			ret = smRet;
			if (ret == 0)
				ret = sceSblSmCommStopSm(g_compatSmId, &stopCtx);
		}
	}

	SceKernelSuspendForDriver_2BB92967(0);
	return ret;
}

int compatSmStart(void)
{
	SceSblSmCommStopContext stopCtx;
	uint32_t req[2];
	int smRet = 0;
	int ret;

	SceKernelSuspendForDriver_4DF40893(0);

	ret = compatSmOpen();
	if (ret == 0) {
		req[0] = 0U;
		req[1] = 0U;
		ret = sceSblSmCommCallFunc(g_compatSmId, COMPAT_SM_CMD_START,
					   &smRet, req, sizeof(req));
		if (ret == 0) {
			ret = smRet;
			if (ret == 0)
				ret = sceSblSmCommStopSm(g_compatSmId, &stopCtx);
		}
	}

	SceKernelSuspendForDriver_2BB92967(0);
	return ret;
}
