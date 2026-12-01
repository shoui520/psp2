/*
 * Low-level SceNpTrophy IPMI sync/async RPC stubs (0x8100EEDC..0x8101066C).
 */
#include "np_trophy_internal.h"

static inline SceSize localStrlenPlusOne(const char *s)
{
	SceSize len = 0;
	while (s[len] != '\0')
		++len;
	return len + 1;
}

/* 0x8100EEDC */
int npTrophyRpcCreateContext(IPMI::Client *client, int *outCtxId, int mode,
			     const void *commId, SceSize signSize, const void *commSign,
			     SceUInt64 options)
{
	struct {
		int mode;
		SceSize signSize;
		SceUInt64 options;
	} inParam;
	inParam.mode = mode;
	inParam.signSize = signSize;
	inParam.options = options;

	IPMI::DataInfo inBufs[3];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = commId;
	inBufs[1].dataSize = 12;
	inBufs[2].pData = commSign;
	inBufs[2].dataSize = signSize;

	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outCtxId;
	outBuf.bufferSize = sizeof(int);

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_CREATE_CONTEXT, inBufs, 3,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100EF58 */
int npTrophyRpcDestroyContext(IPMI::Client *client, int ctxId)
{
	IPMI::DataInfo inBuf;
	inBuf.pData = &ctxId;
	inBuf.dataSize = sizeof(ctxId);

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_DESTROY_CONTEXT, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100EFA8 */
int npTrophyRpcCreateTitleSession(IPMI::Client *client, int handleId, int sessionFlags,
				  int limit, SceUInt64 options, int *outTitleSession)
{
	struct {
		int handleId;
		int sessionFlags;
		int limit;
		int pad;
		SceUInt64 options;
	} inParam;
	inParam.handleId = handleId;
	inParam.sessionFlags = sessionFlags;
	inParam.limit = limit;
	inParam.options = options;

	IPMI::DataInfo inBuf;
	inBuf.pData = &inParam;
	inBuf.dataSize = sizeof(inParam);

	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outTitleSession;
	outBuf.bufferSize = sizeof(int);

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_CREATE_TITLE_SESSION, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F01E */
int npTrophyRpcDestroyTitleSession(IPMI::Client *client, int titleSession)
{
	IPMI::DataInfo inBuf;
	inBuf.pData = &titleSession;
	inBuf.dataSize = sizeof(titleSession);

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_DESTROY_TITLE_SESSION, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100F06E */
int npTrophyRpcGetHandleProgress(IPMI::Client *client, int handleId, int *outProgress)
{
	IPMI::DataInfo inBuf;
	inBuf.pData = &handleId;
	inBuf.dataSize = sizeof(handleId);

	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outProgress;
	outBuf.bufferSize = sizeof(int);

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_GET_HANDLE_PROGRESS, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F0C6 */
int npTrophyRpcRegisterContextData(IPMI::Client *client, const char *key,
				   const void *buf, SceSize size)
{
	IPMI::DataInfo inBufs[3];
	inBufs[0].pData = &size;
	inBufs[0].dataSize = sizeof(size);
	inBufs[1].pData = key;
	inBufs[1].dataSize = localStrlenPlusOne(key);
	inBufs[2].pData = buf;
	inBufs[2].dataSize = size;

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_REGISTER_CONTEXT_DATA, inBufs, 3,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100F13A */
int npTrophyRpcReadContextData(IPMI::Client *client, const char *key,
			       void *outBuf, SceSize size)
{
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &size;
	inBufs[0].dataSize = sizeof(size);
	inBufs[1].pData = key;
	inBufs[1].dataSize = localStrlenPlusOne(key);

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outBuf;
	outInfo.bufferSize = size;

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_READ_CONTEXT_DATA, inBufs, 2,
					   &res, &outInfo, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F1B4 */
int npTrophyRpcUpdateContextData(IPMI::Client *client, int ctxId,
				 const void *buf, SceSize size)
{
	struct {
		int ctxId;
		SceSize size;
	} inParam;
	inParam.ctxId = ctxId;
	inParam.size = size;

	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = buf;
	inBufs[1].dataSize = size;

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_UPDATE_CONTEXT_DATA, inBufs, 2,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100F20A */
int npTrophyRpcRemoveAllTitlesReq(IPMI::Client *client, int *reqId,
				  const BlockingIpc::Client::Handle *ev,
				  int handleId, int titleSession)
{
	int inParam[2] = { handleId, titleSession };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_REMOVE_ALL_TITLES, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F25A */
int npTrophyRpcRemoveAllTitlesRes(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_REMOVE_ALL_TITLES_RES, reqId, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100F29A */
int npTrophyRpcCheckRecoveryReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession)
{
	int inParam[2] = { handleId, titleSession };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_CHECK_RECOVERY, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F2EA */
int npTrophyRpcCheckRecoveryRes(IPMI::Client *client, int reqId, int *outRequired)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outRequired;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_CHECK_RECOVERY_RES, reqId, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F338 */
int npTrophyRpcPerformRecoveryReq(IPMI::Client *client, int *reqId,
				  const BlockingIpc::Client::Handle *ev,
				  int handleId, int titleSession)
{
	int inParam[2] = { handleId, titleSession };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_PERFORM_RECOVERY, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F388 */
int npTrophyRpcPerformRecoveryRes(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_PERFORM_RECOVERY_RES, reqId, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100F3CA */
int npTrophyRpcGetUserFileStatusReq(IPMI::Client *client, int *reqId,
				    const BlockingIpc::Client::Handle *ev,
				    int handleId, int titleSession)
{
	int inParam[2] = { handleId, titleSession };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_USER_FILE_STATUS, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F41A */
int npTrophyRpcGetUserFileStatusRes(IPMI::Client *client, int reqId, void *outStatus)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outStatus;
	outBuf.bufferSize = 16;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_USER_FILE_STATUS_RES, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F468 */
int npTrophyRpcGetUserTitleInfoReq(IPMI::Client *client, int *reqId,
				   const BlockingIpc::Client::Handle *ev,
				   int handleId, int titleSession)
{
	int inParam[2] = { handleId, titleSession };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_USER_TITLE_INFO, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F4B8 */
int npTrophyRpcGetUserTitleInfoRes(IPMI::Client *client, int reqId, void *outInfo)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outInfo;
	outBuf.bufferSize = 32;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_USER_TITLE_INFO_RES, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F506 */
int npTrophyRpcGetNextTitleStatusReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int cursor)
{
	int inParam[3] = { handleId, titleSession, cursor };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_NEXT_TITLE_STATUS, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F55C */
int npTrophyRpcGetNextTitleStatusRes(IPMI::Client *client, int reqId,
				     int *outNextCursor, void *outEntry)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outNextCursor;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outEntry;
	outBufs[1].bufferSize = 104;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_NEXT_TITLE_STATUS_RES, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100F5B0 */
int npTrophyRpcGetTitleForRemovalReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession)
{
	int inParam[2] = { handleId, titleSession };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TITLE_FOR_REMOVAL, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F600 */
int npTrophyRpcGetTitleForRemovalRes(IPMI::Client *client, int reqId,
				     void *outInfo, void *outExtra, void *outDetails)
{
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = outInfo;
	outBufs[0].bufferSize = 104;
	outBufs[1].pBuffer = outExtra;
	outBufs[1].bufferSize = 8;
	outBufs[2].pBuffer = outDetails;
	outBufs[2].bufferSize = 1180;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TITLE_FOR_REMOVAL_RES, reqId,
				       &res, outBufs, 3);
	return (ret == 0) ? res : ret;
}

/* 0x8100F660 */
int npTrophyRpcCheckNetSyncReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, SceUInt64 options)
{
	struct {
		int handleId;
		int titleSession;
		SceUInt64 options;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.options = options;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_CHECK_NET_SYNC, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F6BC */
int npTrophyRpcCheckNetSyncRes(IPMI::Client *client, int reqId, int *outNeedSync)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outNeedSync;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_CHECK_NET_SYNC_RES, reqId, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F70A */
int npTrophyRpcNetSyncTitlesReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession, SceUInt64 options)
{
	struct {
		int handleId;
		int titleSession;
		SceUInt64 options;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.options = options;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_NET_SYNC_TITLES, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F766 */
int npTrophyRpcNetSyncTitlesRes(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_NET_SYNC_TITLES_RES, reqId, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100F7A8 */
int npTrophyRpcGetTitleStatusForGameReq(IPMI::Client *client, int *reqId,
					const BlockingIpc::Client::Handle *ev,
					int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TITLE_STATUS_GAME, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F7FE */
int npTrophyRpcGetTitleStatusForGameRes(IPMI::Client *client, int reqId, int *outStatus)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outStatus;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TITLE_STATUS_GAME_RES, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F84C */
int npTrophyRpcInstallTitleReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_INSTALL_TITLE, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F8A2 */
int npTrophyRpcInstallTitleRes(IPMI::Client *client, int reqId, int *outResult)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outResult;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_INSTALL_TITLE_RES, reqId, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F8F0 */
int npTrophyRpcUpdateTitleReq(IPMI::Client *client, int *reqId,
			      const BlockingIpc::Client::Handle *ev,
			      int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_UPDATE_TITLE, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F946 */
int npTrophyRpcUpdateTitleRes(IPMI::Client *client, int reqId, int *outResult)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outResult;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_UPDATE_TITLE_RES, reqId, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100F994 */
int npTrophyRpcSetupTitleReq(IPMI::Client *client, int *reqId,
			     const BlockingIpc::Client::Handle *ev,
			     int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_SETUP_TITLE, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100F9EA */
int npTrophyRpcSetupTitleRes(IPMI::Client *client, int reqId, int *outResult)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outResult;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_SETUP_TITLE_RES, reqId, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100FA38 */
int npTrophyRpcRemoveTitleReq(IPMI::Client *client, int *reqId,
			      const BlockingIpc::Client::Handle *ev,
			      int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_REMOVE_TITLE, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FA8E */
int npTrophyRpcRemoveTitleRes(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_REMOVE_TITLE_RES, reqId, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100FAD0 */
int npTrophyRpcGetTitleFileStatusReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TITLE_FILE_STATUS, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FB26 */
int npTrophyRpcGetTitleFileStatusRes(IPMI::Client *client, int reqId, void *outStatus)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outStatus;
	outBuf.bufferSize = 104;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TITLE_FILE_STATUS_RES, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100FB74 */
int npTrophyRpcGetTitleSyncStatusReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TITLE_SYNC_STATUS, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FBCA */
int npTrophyRpcGetTitleSyncStatusRes(IPMI::Client *client, int reqId, void *outStatus)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outStatus;
	outBuf.bufferSize = 8;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TITLE_SYNC_STATUS_RES, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100FC18 */
int npTrophyRpcGetUnlockedFlagArrayReq(IPMI::Client *client, int *reqId,
				       const BlockingIpc::Client::Handle *ev,
				       int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_UNLOCKED_FLAG_ARRAY, &inBuf, 1,
					    reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FC6E */
int npTrophyRpcGetUnlockedFlagArrayRes(IPMI::Client *client, int reqId,
				       void *outFlags, SceUInt32 *outCount)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outFlags;
	outBufs[0].bufferSize = 16;
	outBufs[1].pBuffer = outCount;
	outBufs[1].bufferSize = sizeof(SceUInt32);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_UNLOCKED_FLAG_ARR_RES, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100FCC2 */
int npTrophyRpcGetTrophyTitleDataReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TROPHY_TITLE_DATA, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FD18 */
int npTrophyRpcGetTrophyTitleDataRes(IPMI::Client *client, int reqId,
				     void *outInfo, void *outStats)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outInfo;
	outBufs[0].bufferSize = 108;
	outBufs[1].pBuffer = outStats;
	outBufs[1].bufferSize = 136;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TROPHY_TITLE_DATA_RES, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100FD6C */
int npTrophyRpcGetTrophyGroupDataReq(IPMI::Client *client, int *reqId,
				     const BlockingIpc::Client::Handle *ev,
				     int handleId, int titleSession, int ctxId, int groupId)
{
	int inParam[4] = { handleId, titleSession, ctxId, groupId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TROPHY_GROUP_DATA, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FDC8 */
int npTrophyRpcGetTrophyGroupDataRes(IPMI::Client *client, int reqId,
				     void *outInfo, void *outStats)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outInfo;
	outBufs[0].bufferSize = 68;
	outBufs[1].pBuffer = outStats;
	outBufs[1].bufferSize = 56;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TROPHY_GROUP_DATA_RES, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100FE1C */
int npTrophyRpcGetTrophyDataReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession, int ctxId, int trophyId)
{
	int inParam[4] = { handleId, titleSession, ctxId, trophyId };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TROPHY_DATA, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FE78 */
int npTrophyRpcGetTrophyDataRes(IPMI::Client *client, int reqId,
				void *outInfo, void *outStats)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outInfo;
	outBufs[0].bufferSize = 36;
	outBufs[1].pBuffer = outStats;
	outBufs[1].bufferSize = 40;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TROPHY_DATA_RES, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100FECC */
int npTrophyRpcGetGameInfoReq(IPMI::Client *client, int *reqId,
			      const BlockingIpc::Client::Handle *ev,
			      int handleId, int titleSession, int ctxId, SceUInt64 options)
{
	struct {
		int handleId;
		int titleSession;
		int ctxId;
		int pad;
		SceUInt64 options;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.ctxId = ctxId;
	inParam.options = options;

	IPMI::DataInfo inBuf;
	inBuf.pData = &inParam;
	inBuf.dataSize = sizeof(inParam);
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_GAME_INFO, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FF36 */
int npTrophyRpcGetGameInfoRes(IPMI::Client *client, int reqId,
			      void *outDetails, void *outData)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outDetails;
	outBufs[0].bufferSize = 1180;
	outBufs[1].pBuffer = outData;
	outBufs[1].bufferSize = 28;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_GAME_INFO_RES, reqId, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100FF8C */
int npTrophyRpcGetGroupInfoReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, int ctxId, int groupId,
			       SceUInt64 options)
{
	struct {
		int handleId;
		int titleSession;
		int ctxId;
		int groupId;
		SceUInt64 options;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.ctxId = ctxId;
	inParam.groupId = groupId;
	inParam.options = options;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_GROUP_INFO, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8100FFF6 */
int npTrophyRpcGetGroupInfoRes(IPMI::Client *client, int reqId,
			       void *outDetails, void *outData)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outDetails;
	outBufs[0].bufferSize = 1180;
	outBufs[1].pBuffer = outData;
	outBufs[1].bufferSize = 32;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_GROUP_INFO_RES, reqId, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8101004C */
int npTrophyRpcGetTrophyInfoReq(IPMI::Client *client, int *reqId,
				const BlockingIpc::Client::Handle *ev,
				int handleId, int titleSession, int ctxId, int trophyId,
				SceUInt64 options)
{
	struct {
		int handleId;
		int titleSession;
		int ctxId;
		int trophyId;
		SceUInt64 options;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.ctxId = ctxId;
	inParam.trophyId = trophyId;
	inParam.options = options;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_GET_TROPHY_INFO, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x810100B6 */
int npTrophyRpcGetTrophyInfoRes(IPMI::Client *client, int reqId,
				void *outDetails, void *outData)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outDetails;
	outBufs[0].bufferSize = 1172;
	outBufs[1].pBuffer = outData;
	outBufs[1].bufferSize = 24;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_GET_TROPHY_INFO_RES, reqId, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8101010C */
int npTrophyRpcDebugUnlockTrophyReq(IPMI::Client *client, int *reqId,
				    const BlockingIpc::Client::Handle *ev,
				    int handleId, int titleSession, int ctxId,
				    const void *target)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = target;
	inBufs[1].dataSize = 8;

	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_DEBUG_UNLOCK_TROPHY, inBufs, 2, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8101016A */
int npTrophyRpcDebugUnlockTrophyRes(IPMI::Client *client, int reqId, int *outPlatinumId)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outPlatinumId;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_DEBUG_UNLOCK_TROPHY_RES, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x810101B8 */
int npTrophyRpcDebugLockTrophyReq(IPMI::Client *client, int *reqId,
				  const BlockingIpc::Client::Handle *ev,
				  int handleId, int titleSession, int ctxId,
				  const void *target)
{
	int inParam[3] = { handleId, titleSession, ctxId };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = target;
	inBufs[1].dataSize = 8;

	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_DEBUG_LOCK_TROPHY, inBufs, 2, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x81010216 */
int npTrophyRpcDebugLockTrophyRes(IPMI::Client *client, int reqId, int *outPlatinumId)
{
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outPlatinumId;
	outBuf.bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_DEBUG_LOCK_TROPHY_RES, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81010264 */
int npTrophyRpcUnlockTrophyReq(IPMI::Client *client, int *reqId,
			       const BlockingIpc::Client::Handle *ev,
			       int handleId, int titleSession, int ctxId, int trophyId,
			       int platinumId, const int *inFlag)
{
	int inParam[5] = { handleId, titleSession, ctxId, trophyId, platinumId };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = inFlag;
	inBufs[1].dataSize = sizeof(int);

	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_UNLOCK_TROPHY, inBufs, 2, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x810102D4 */
int npTrophyRpcUnlockTrophyRes(IPMI::Client *client, int reqId,
			       int *outPlatinumId, int *outFlag)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outPlatinumId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outFlag;
	outBufs[1].bufferSize = sizeof(int);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_UNLOCK_TROPHY_RES, reqId, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81010328 */
int npTrophyRpcOpenTitleIconStreamReq(IPMI::Client *client, int *reqId,
				      const BlockingIpc::Client::Handle *ev,
				      int handleId, int titleSession, int ctxId,
				      SceUInt64 options, int wantSize)
{
	struct {
		int handleId;
		int titleSession;
		int ctxId;
		int pad;
		SceUInt64 options;
		int wantSize;
		int pad2;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.ctxId = ctxId;
	inParam.options = options;
	inParam.wantSize = wantSize;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_OPEN_TITLE_ICON_STREAM, &inBuf, 1,
					    reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x81010392 */
int npTrophyRpcOpenTitleIconStreamRes(IPMI::Client *client, int reqId,
				      int *outStreamId, SceUInt64 *outSize)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outStreamId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceUInt64);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_OPEN_TITLE_ICON_RES, reqId, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x810103E6 */
int npTrophyRpcOpenGroupIconStreamReq(IPMI::Client *client, int *reqId,
				      const BlockingIpc::Client::Handle *ev,
				      int handleId, int titleSession, int ctxId, int groupId,
				      SceUInt64 options, int wantSize)
{
	struct {
		int handleId;
		int titleSession;
		int ctxId;
		int groupId;
		SceUInt64 options;
		int wantSize;
		int pad;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.ctxId = ctxId;
	inParam.groupId = groupId;
	inParam.options = options;
	inParam.wantSize = wantSize;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_OPEN_GROUP_ICON_STREAM, &inBuf, 1,
					    reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x81010458 */
int npTrophyRpcOpenGroupIconStreamRes(IPMI::Client *client, int reqId,
				      int *outStreamId, SceUInt64 *outSize)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outStreamId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceUInt64);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_OPEN_GROUP_ICON_RES, reqId, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x810104AC */
int npTrophyRpcOpenTrophyIconStreamReq(IPMI::Client *client, int *reqId,
				       const BlockingIpc::Client::Handle *ev,
				       int handleId, int titleSession, int ctxId, int trophyId,
				       SceUInt64 options, int wantSize)
{
	struct {
		int handleId;
		int titleSession;
		int ctxId;
		int trophyId;
		SceUInt64 options;
		int wantSize;
		int pad;
	} inParam;
	inParam.handleId = handleId;
	inParam.titleSession = titleSession;
	inParam.ctxId = ctxId;
	inParam.trophyId = trophyId;
	inParam.options = options;
	inParam.wantSize = wantSize;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_OPEN_TROPHY_ICON_STREAM, &inBuf, 1,
					    reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x8101051E */
int npTrophyRpcOpenTrophyIconStreamRes(IPMI::Client *client, int reqId,
				       int *outStreamId, SceUInt64 *outSize)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outStreamId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceUInt64);
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_OPEN_TROPHY_ICON_RES, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81010572 */
int npTrophyRpcReadStreamReq(IPMI::Client *client, int *reqId,
			     const BlockingIpc::Client::Handle *ev,
			     int handleId, int streamId, SceSize readSize)
{
	struct {
		int handleId;
		int streamId;
		SceSize readSize;
	} inParam;
	inParam.handleId = handleId;
	inParam.streamId = streamId;
	inParam.readSize = readSize;

	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(NP_TROPHY_CMD_READ_STREAM, &inBuf, 1, reqId,
					    reinterpret_cast<const IPMI::EventFlagInfo *>(ev));
	return (ret == 0) ? 0 : ret;
}

/* 0x810105C8 */
int npTrophyRpcReadStreamRes(IPMI::Client *client, int reqId,
			     SceSize readSize, SceSize *outReadSize, void *outBuf)
{
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outReadSize;
	outBufs[0].bufferSize = sizeof(SceSize);
	outBufs[1].pBuffer = outBuf;
	outBufs[1].bufferSize = readSize;
	int res = 0;
	int ret = client->tryGetResult(NP_TROPHY_CMD_READ_STREAM_RES, reqId, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8101061C */
int npTrophyRpcCloseStream(IPMI::Client *client, int streamId)
{
	IPMI::DataInfo inBuf;
	inBuf.pData = &streamId;
	inBuf.dataSize = sizeof(streamId);

	int res = 0;
	int ret = client->invokeSyncMethod(NP_TROPHY_CMD_CLOSE_STREAM, &inBuf, 1, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}
