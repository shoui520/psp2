/*
 * bgm_player_client: IPMI client for the shell BGM player service
 * (SceShellSvc methods 0xD0000..0xD000E, 0x8103b67c..0x8103bd88).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <shell_svc/shell_svc_client.h>

extern "C" {
int32_t sceAppMgrSetBgmProxyApp(const char *name);
}

struct BgmPlayerStatus {
	uint8_t reserved[0x34];
	int32_t volume;
	uint8_t tail[0x08];
};

struct BgmPlayerEvent {
	int32_t type;
	int32_t result;
};

struct BgmPlayerOpenParam {
	int32_t loopCount;
	uint8_t mode;
	uint8_t pad[3];
	int32_t reserved[2];
};

struct BgmPlayerSession {
	uint32_t handle;
	uint8_t mode;
	uint8_t pad[3];
	uint32_t flags;
};

struct BgmPlayerControlParam {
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
static BgmPlayerSession s_bgmSession;

int32_t bgmPlayerIpcInit(IPMI::Client *client, const BgmPlayerSession *session)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = session;
	inInfo.dataSize = sizeof(BgmPlayerSession);

	int32_t ret = client->invokeSyncMethod(0xD0000, &inInfo, 1, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t bgmPlayerIpcTerm(IPMI::Client *client, const BgmPlayerSession *session)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = session;
	inInfo.dataSize = sizeof(BgmPlayerSession);

	int32_t ret = client->invokeSyncMethod(0xD0001, &inInfo, 1, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t bgmPlayerIpcControl(IPMI::Client *client, const BgmPlayerSession *session,
				   uint8_t cmd, int32_t arg)
{
	int32_t outResult = 0;
	BgmPlayerControlParam ctrl;
	IPMI::DataInfo inInfo[2];

	ctrl.cmd = cmd;
	ctrl.arg = arg;

	inInfo[0].pData = &ctrl;
	inInfo[0].dataSize = sizeof(BgmPlayerControlParam);
	inInfo[1].pData = session;
	inInfo[1].dataSize = sizeof(BgmPlayerSession);

	int32_t ret = client->invokeSyncMethod(0xD0004, inInfo, 2, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t bgmPlayerIpcGetStatus(IPMI::Client *client, const BgmPlayerSession *session,
				     BgmPlayerStatus *status)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo;
	IPMI::BufferInfo outInfo;

	inInfo.pData = session;
	inInfo.dataSize = sizeof(BgmPlayerSession);
	outInfo.pBuffer = status;
	outInfo.bufferSize = sizeof(BgmPlayerStatus);

	int32_t ret = client->invokeSyncMethod(0xD0005, &inInfo, 1, &outResult, &outInfo, 1);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t bgmPlayerIpcSetVolume(IPMI::Client *client, const BgmPlayerSession *session,
				     int32_t volume)
{
	int32_t outResult = 0;
	int32_t vol = volume;
	IPMI::DataInfo inInfo[2];

	inInfo[0].pData = &vol;
	inInfo[0].dataSize = sizeof(int32_t);
	inInfo[1].pData = session;
	inInfo[1].dataSize = sizeof(BgmPlayerSession);

	int32_t ret = client->invokeSyncMethod(0xD0006, inInfo, 2, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t bgmPlayerIpcSetFile(IPMI::Client *client, const BgmPlayerSession *session,
				   const char *path, const BgmPlayerOpenParam *param,
				   uint16_t flags)
{
	int32_t outResult = 0;
	uint16_t fileFlags = flags;
	IPMI::DataInfo inInfo[4];

	inInfo[0].pData = &fileFlags;
	inInfo[0].dataSize = sizeof(uint16_t);
	inInfo[1].pData = session;
	inInfo[1].dataSize = sizeof(BgmPlayerSession);
	inInfo[2].pData = path;
	inInfo[2].dataSize = 0x401;
	inInfo[3].pData = param;
	inInfo[3].dataSize = sizeof(BgmPlayerOpenParam);

	int32_t ret = client->invokeSyncMethod(0xD000D, inInfo, 4, &outResult, NULL, 0);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t bgmPlayerIpcGetEvent(IPMI::Client *client, const BgmPlayerSession *session,
				    BgmPlayerEvent *event)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo;
	IPMI::BufferInfo outInfo;

	inInfo.pData = session;
	inInfo.dataSize = sizeof(BgmPlayerSession);
	outInfo.pBuffer = event;
	outInfo.bufferSize = sizeof(BgmPlayerEvent);

	int32_t ret = client->invokeSyncMethod(0xD000E, &inInfo, 1, &outResult, &outInfo, 1);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t bgmPlayerInit(uint8_t mode)
{
	if (s_bgmInitialized == 1)
		return SCE_BGM_PLAYER_ERROR_ALREADY_INITIALIZED;
	if (mode != 0 && mode != 1)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	if (mode == 0)
		sceAppMgrSetBgmProxyApp("NPXS19999");

	BgmPlayerSession session;
	session.handle = 0;
	session.pad[0] = 0;
	session.pad[1] = 0;
	session.pad[2] = 0;
	session.mode = mode;
	session.flags = 0;

	int32_t ret = bgmPlayerIpcInit(SceShellSvc_B31E7F1C(), &session);
	if (ret == 0) {
		s_bgmSession.mode = session.mode;
		s_bgmSession.flags = session.flags;
		s_bgmInitialized = 1;
		s_bgmOpened = 0;
	}
	return ret;
}

int32_t bgmPlayerTerm()
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;

	BgmPlayerSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	int32_t ret = bgmPlayerIpcTerm(SceShellSvc_B31E7F1C(), &session);
	if (ret == 0) {
		s_bgmSession.mode = 0;
		s_bgmSession.flags = 0;
		s_bgmInitialized = false;
		s_bgmOpened = false;
	}
	return ret;
}

int32_t bgmPlayerControl(uint8_t cmd, int32_t arg)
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

	BgmPlayerSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	return bgmPlayerIpcControl(SceShellSvc_B31E7F1C(), &session, cmd, cmd);
}

int32_t bgmPlayerGetStatus(BgmPlayerStatus *status)
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;
	if (status == NULL)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	BgmPlayerSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	BgmPlayerStatus tmp;
	memset(&tmp, 0, sizeof(tmp));

	int32_t ret = bgmPlayerIpcGetStatus(SceShellSvc_B31E7F1C(), &session, &tmp);
	if (ret == 0)
		*status = tmp;
	return ret;
}

int32_t bgmPlayerSetVolume(uint32_t volume)
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;
	if (static_cast<int32_t>(volume) < 0 || static_cast<int32_t>(volume) > 0x8000)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	BgmPlayerSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	return bgmPlayerIpcSetVolume(SceShellSvc_B31E7F1C(), &session,
				     static_cast<int32_t>(volume));
}

int32_t bgmPlayerSetFile(const char *path, const BgmPlayerOpenParam *param, uint16_t flags)
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;
	if (path == NULL)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	if (param->mode != 0 && param->mode != 1)
		return SCE_BGM_PLAYER_ERROR_INVALID_ARG;

	BgmPlayerSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	char pathBuf[0x401];
	memset(pathBuf, 0, sizeof(pathBuf));
	memcpy(pathBuf, path, sizeof(pathBuf));

	BgmPlayerOpenParam openParam;
	memset(&openParam, 0, sizeof(openParam));
	if (param != NULL)
		openParam = *param;

	int32_t ret =
		bgmPlayerIpcSetFile(SceShellSvc_B31E7F1C(), &session, pathBuf, &openParam, flags);
	if (ret == 0)
		s_bgmOpened = true;
	return ret;
}

int32_t bgmPlayerGetEvent(BgmPlayerEvent *event)
{
	if (!s_bgmInitialized)
		return SCE_BGM_PLAYER_ERROR_NOT_INITIALIZED;

	BgmPlayerSession session;
	session.handle = 0;
	session.mode = s_bgmSession.mode;
	session.flags = s_bgmSession.flags;

	BgmPlayerEvent tmp;
	tmp.type = 0;
	tmp.result = 0;

	int32_t ret = bgmPlayerIpcGetEvent(SceShellSvc_B31E7F1C(), &session, &tmp);
	if (ret == 0)
		*event = tmp;
	return ret;
}
