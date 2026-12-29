/*
 * signup_bgm_client.cpp: IPMI client for the shell BGM player service
 * (SceShellSvc methods 0xD0000, 0xD0001, 0xD0002, 0xD0004, 0xD0007).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <shell_svc_client.h>

extern "C" int sceAppMgrSetBgmProxyApp(const char *name);

struct SignupBgmOpenParam {
	int32_t loopCount;
	uint8_t mode;
	uint8_t pad[3];
	int32_t reserved[2];
};

struct SignupBgmSession {
	uint32_t handle;
	uint8_t mode;
	uint8_t pad[3];
	uint32_t flags;
};

struct SignupBgmControlParam {
	uint8_t cmd;
	uint8_t pad[3];
	int32_t arg;
};

static const int32_t SCE_BGM_PLAYER_ERROR_INVALID_ARG = static_cast<int32_t>(0x80101900);
static const int32_t SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED = static_cast<int32_t>(0x80101901);
static const int32_t SCE_BGM_PLAYER_ERROR_ALREADY_INITIALIZED = static_cast<int32_t>(0x80101902);
static const int32_t SCE_BGM_PLAYER_ERROR_NOT_OPENED = static_cast<int32_t>(0x80101903);

static uint8_t s_bgmInitialized = 0;
static uint8_t s_bgmOpened = 0;
static SignupBgmSession s_bgmSession;

int32_t signupBgmIpcInit(IPMI::Client *client, const SignupBgmSession *session)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = session;
	inInfo.dataSize = sizeof(SignupBgmSession);

	int32_t ret = client->invokeSyncMethod(0xD0000, &inInfo, 1, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t signupBgmIpcTerm(IPMI::Client *client, const SignupBgmSession *session)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = session;
	inInfo.dataSize = sizeof(SignupBgmSession);

	int32_t ret = client->invokeSyncMethod(0xD0001, &inInfo, 1, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t signupBgmIpcSetFile(IPMI::Client *client, const SignupBgmSession *session,
			    const char *path, const SignupBgmOpenParam *param)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo[3];

	inInfo[0].pData = session;
	inInfo[0].dataSize = sizeof(SignupBgmSession);
	inInfo[1].pData = path;
	inInfo[1].dataSize = 0x401;
	inInfo[2].pData = param;
	inInfo[2].dataSize = sizeof(SignupBgmOpenParam);

	int32_t ret = client->invokeSyncMethod(0xD0002, inInfo, 3, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t signupBgmIpcControl(IPMI::Client *client, const SignupBgmSession *session,
			    uint8_t cmd, int32_t arg)
{
	int32_t outResult = 0;
	SignupBgmControlParam ctrl;
	IPMI::DataInfo inInfo[2];

	ctrl.cmd = cmd;
	ctrl.arg = arg;

	inInfo[0].pData = &ctrl;
	inInfo[0].dataSize = sizeof(SignupBgmControlParam);
	inInfo[1].pData = session;
	inInfo[1].dataSize = sizeof(SignupBgmSession);

	int32_t ret = client->invokeSyncMethod(0xD0004, inInfo, 2, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t signupBgmIpcSetRepeat(IPMI::Client *client, const SignupBgmSession *session,
			      uint8_t repeatMode)
{
	int32_t outResult = 0;
	uint8_t mode = repeatMode;
	IPMI::DataInfo inInfo[2];

	inInfo[0].pData = &mode;
	inInfo[0].dataSize = sizeof(uint8_t);
	inInfo[1].pData = session;
	inInfo[1].dataSize = sizeof(SignupBgmSession);

	int32_t ret = client->invokeSyncMethod(0xD0007, inInfo, 2, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t signupBgmInit(uint8_t mode)
{
	if (s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_ALREADY_INITIALIZED;

	if (mode != 0 && mode != 1)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	if (mode == 0)
		sceAppMgrSetBgmProxyApp("NPXS19999");

	SignupBgmSession session;
	session.handle = 0;
	session.mode = mode;
	session.flags = 0;

	int32_t ret = signupBgmIpcInit(SceShellSvc_B31E7F1C(), &session);
	if (ret == 0) {
		s_bgmSession.mode = session.mode;
		s_bgmSession.flags = session.flags;
		s_bgmInitialized = 1;
		s_bgmOpened = 0;
	}
	return ret;
}

int32_t signupBgmTerm()
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;

	SignupBgmSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	int32_t ret = signupBgmIpcTerm(SceShellSvc_B31E7F1C(), &session);
	if (ret == 0) {
		s_bgmSession.mode = 0;
		s_bgmSession.flags = 0;
		s_bgmInitialized = 0;
		s_bgmOpened = 0;
	}
	return ret;
}

int32_t signupBgmSetFile(const char *path, const SignupBgmOpenParam *param)
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;
	if (path == NULL)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	if (param->mode != 0 && param->mode != 1)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	SignupBgmSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	char pathBuf[0x401];
	memset(pathBuf, 0, sizeof(pathBuf));
	memcpy(pathBuf, path, sizeof(pathBuf));

	SignupBgmOpenParam openParam;
	memset(&openParam, 0, sizeof(openParam));
	if (param != NULL)
		openParam = *param;

	int32_t ret = signupBgmIpcSetFile(SceShellSvc_B31E7F1C(), &session, pathBuf, &openParam);
	if (ret == 0)
		s_bgmOpened = 1;
	return ret;
}

int32_t signupBgmControl(uint8_t cmd, int32_t arg)
{
	(void)arg;
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;
	if (!s_bgmOpened)
		return SCE_BGM_PLAYER_ERROR_NOT_OPENED;

	if (cmd != 0 && cmd != 1 && cmd != 2 && cmd != 3 && cmd != 4 && cmd != 5 &&
	    cmd != 6 && cmd != 7 && cmd != 8 && cmd != 9 && cmd != 10 && cmd != 11 &&
	    cmd != 12 && cmd != 13 && cmd != 14 && cmd != 15 && cmd != 16 && cmd != 17)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	SignupBgmSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	return signupBgmIpcControl(SceShellSvc_B31E7F1C(), &session, cmd, cmd);
}

int32_t signupBgmSetRepeat(uint8_t repeatMode)
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;

	if (repeatMode != 0 && repeatMode != 1 && repeatMode != 2)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	SignupBgmSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	return signupBgmIpcSetRepeat(SceShellSvc_B31E7F1C(), &session, repeatMode);
}
