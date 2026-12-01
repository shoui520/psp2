/*
 * High-level SceNpTrophy BlockingIpc wrappers (0x8100D178..0x8100EEDC).
 */
#include "np_trophy_internal.h"

/* 0x8100D178 */
int npTrophyIpcCheckNetSync(int handleId, int titleSession, SceUInt64 options, int *outNeedSync)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcCheckNetSyncReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					 &op.ipcHandle, handleId, titleSession, options);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcCheckNetSyncRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId, outNeedSync);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D266 */
int npTrophyIpcNetSyncTitles(int handleId, int titleSession, SceUInt64 options, int *progressOut)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcNetSyncTitlesReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					  &op.ipcHandle, handleId, titleSession, options);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, progressOut);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcNetSyncTitlesRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, progressOut);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D354 */
int npTrophyIpcCheckRecovery(int handleId, int titleSession, int *outRequired)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcCheckRecoveryReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					  &op.ipcHandle, handleId, titleSession);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcCheckRecoveryRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId, outRequired);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D43A */
int npTrophyIpcPerformRecovery(int handleId, int titleSession)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcPerformRecoveryReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					    &op.ipcHandle, handleId, titleSession);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcPerformRecoveryRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D514 */
int npTrophyIpcGetTitleForRemoval(int handleId, int titleSession, void *outInfo,
				  void *outExtra, void *outDetails)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTitleForRemovalReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					       &op.ipcHandle, handleId, titleSession);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTitleForRemovalRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					       outInfo, outExtra, outDetails);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D606 */
int npTrophyIpcRemoveTitle(int handleId, int titleSession, int ctxId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcRemoveTitleReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					&op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcRemoveTitleRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D6EC */
int npTrophyIpcRemoveAllTitles(int handleId, int titleSession)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcRemoveAllTitlesReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					    &op.ipcHandle, handleId, titleSession);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcRemoveAllTitlesRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D7C8 */
int npTrophyIpcCreateTitleSession(int handleId, int sessionFlags, int limit,
				  SceUInt64 options, int *outTitleSession)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	ret = npTrophyRpcCreateTitleSession(npTrophyIpcGetClient(), handleId, sessionFlags,
					    limit, options, outTitleSession);
	if (ret >= 0)
		return 0;

	*outTitleSession = 0;
	return ret;
}

/* 0x8100D810 */
int npTrophyIpcDestroyTitleSession(int titleSession)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;
	return npTrophyRpcDestroyTitleSession(npTrophyIpcGetClient(), titleSession);
}

/* 0x8100D82A */
int npTrophyIpcGetUserFileStatus(int handleId, int titleSession, void *outStatus)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetUserFileStatusReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					      &op.ipcHandle, handleId, titleSession);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetUserFileStatusRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					      outStatus);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D910 */
int npTrophyIpcGetUserTitleInfo(int handleId, int titleSession, void *outInfo)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetUserTitleInfoReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					     &op.ipcHandle, handleId, titleSession);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetUserTitleInfoRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId, outInfo);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D9F8 */
int npTrophyIpcReadStream(int handleId, int streamId, void *buf, SceSize bufSize,
			  SceSize *outReadSize)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	if (bufSize > NP_TROPHY_STREAM_CHUNK_SIZE)
		bufSize = NP_TROPHY_STREAM_CHUNK_SIZE;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcReadStreamReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
				       &op.ipcHandle, handleId, streamId, bufSize);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcReadStreamRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
				       bufSize, outReadSize, buf);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100DAF8 */
int npTrophyIpcCloseStream(int streamId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;
	return npTrophyRpcCloseStream(npTrophyIpcGetClient(), streamId);
}

/* 0x8100DB14 */
int npTrophyIpcGetTrophyTitleData(int handleId, int titleSession, int ctxId,
				  void *outInfo, void *outStats)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTrophyTitleDataReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					       &op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTrophyTitleDataRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					       outInfo, outStats);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100DC06 */
int npTrophyIpcGetTrophyGroupData(int handleId, int titleSession, int ctxId, int groupId,
				  void *outInfo, void *outStats)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTrophyGroupDataReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					       &op.ipcHandle, handleId, titleSession,
					       ctxId, groupId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTrophyGroupDataRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					       outInfo, outStats);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100DCFE */
int npTrophyIpcGetTrophyData(int handleId, int titleSession, int ctxId, int trophyId,
			     void *outInfo, void *outStats)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTrophyDataReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					  &op.ipcHandle, handleId, titleSession, ctxId, trophyId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTrophyDataRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					  outInfo, outStats);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100DDF8 */
int npTrophyIpcGetNextTitleStatus(int handleId, int titleSession, int cursor,
				  int *outNextCursor, void *outEntry)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetNextTitleStatusReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					       &op.ipcHandle, handleId, titleSession, cursor);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetNextTitleStatusRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					       outNextCursor, outEntry);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100DEEC */
int npTrophyIpcOpenTitleIconStream(int handleId, int titleSession, int ctxId,
				   SceUInt64 options, int *outStreamId, SceUInt64 *outSize)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	SceUInt64 tmpSize;
	ret = npTrophyRpcOpenTitleIconStreamReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
						&op.ipcHandle, handleId, titleSession, ctxId,
						options, outSize != NULL ? 1 : 0);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcOpenTitleIconStreamRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
						outStreamId, &tmpSize);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	if (ret < 0)
		return ret;

	if (outSize != NULL)
		*outSize = tmpSize;
	return 0;
}

/* 0x8100E010 */
int npTrophyIpcOpenGroupIconStream(int handleId, int titleSession, int ctxId, int groupId,
				   SceUInt64 options, int *outStreamId, SceUInt64 *outSize)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	SceUInt64 tmpSize;
	ret = npTrophyRpcOpenGroupIconStreamReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
						&op.ipcHandle, handleId, titleSession, ctxId,
						groupId, options, outSize != NULL ? 1 : 0);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcOpenGroupIconStreamRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
						outStreamId, &tmpSize);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	if (ret < 0)
		return ret;

	if (outSize != NULL)
		*outSize = tmpSize;
	return 0;
}

/* 0x8100E13C */
int npTrophyIpcOpenTrophyIconStream(int handleId, int titleSession, int ctxId, int trophyId,
				    SceUInt64 options, int *outStreamId, SceUInt64 *outSize)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	SceUInt64 tmpSize;
	ret = npTrophyRpcOpenTrophyIconStreamReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
						 &op.ipcHandle, handleId, titleSession, ctxId,
						 trophyId, options, outSize != NULL ? 1 : 0);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcOpenTrophyIconStreamRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
						 outStreamId, &tmpSize);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	if (ret < 0)
		return ret;

	if (outSize != NULL)
		*outSize = tmpSize;
	return 0;
}

/* 0x8100E268 */
int npTrophyIpcGetGameInfo(int handleId, int titleSession, int ctxId, SceUInt64 options,
			   void *outDetails, void *outData)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetGameInfoReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					&op.ipcHandle, handleId, titleSession, ctxId, options);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetGameInfoRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					outDetails, outData);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100E368 */
int npTrophyIpcGetGroupInfo(int handleId, int titleSession, int ctxId, int groupId,
			    SceUInt64 options, void *outDetails, void *outData)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetGroupInfoReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					 &op.ipcHandle, handleId, titleSession, ctxId,
					 groupId, options);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetGroupInfoRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					 outDetails, outData);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100E472 */
int npTrophyIpcGetTrophyInfo(int handleId, int titleSession, int ctxId, int trophyId,
			     SceUInt64 options, void *outDetails, void *outData)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTrophyInfoReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					  &op.ipcHandle, handleId, titleSession, ctxId,
					  trophyId, options);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTrophyInfoRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					  outDetails, outData);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100E57C */
int npTrophyIpcGetTitleStatusForGame(int handleId, int titleSession, int ctxId, int *outStatus)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTitleStatusForGameReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
						  &op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTitleStatusForGameRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
						  outStatus);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100E668 */
int npTrophyIpcInstallTitle(int handleId, int titleSession, int ctxId, int *outResult)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcInstallTitleReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					 &op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcInstallTitleRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId, outResult);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100E754 */
int npTrophyIpcUpdateTitle(int handleId, int titleSession, int ctxId, int *outResult)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcUpdateTitleReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					&op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcUpdateTitleRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId, outResult);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100E840 */
int npTrophyIpcSetupTitle(int handleId, int titleSession, int ctxId, int *outResult)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcSetupTitleReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
				       &op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcSetupTitleRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId, outResult);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100E92C */
int npTrophyIpcGetTitleFileStatus(int handleId, int titleSession, int ctxId, void *outStatus)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTitleFileStatusReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					       &op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTitleFileStatusRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					       outStatus);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100EA18 */
int npTrophyIpcGetTitleSyncStatus(int handleId, int titleSession, int ctxId, void *outStatus)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetTitleSyncStatusReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					       &op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetTitleSyncStatusRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					       outStatus);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100EB04 */
int npTrophyIpcDebugUnlockTrophy(int handleId, int titleSession, int ctxId,
				 const void *target, int *outPlatinumId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcDebugUnlockTrophyReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					      &op.ipcHandle, handleId, titleSession,
					      ctxId, target);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcDebugUnlockTrophyRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					      outPlatinumId);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100EBF8 */
int npTrophyIpcDebugLockTrophy(int handleId, int titleSession, int ctxId,
			       const void *target, int *outPlatinumId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcDebugLockTrophyReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					    &op.ipcHandle, handleId, titleSession, ctxId, target);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcDebugLockTrophyRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					    outPlatinumId);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100ECEC */
int npTrophyIpcUnlockTrophy(int handleId, int titleSession, int ctxId, int trophyId,
			    int *ioPlatinumId, int *ioFlag)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcUnlockTrophyReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
					 &op.ipcHandle, handleId, titleSession, ctxId,
					 trophyId, *ioPlatinumId, ioFlag);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcUnlockTrophyRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
					 ioPlatinumId, ioFlag);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100EDE8 */
int npTrophyIpcGetUnlockedFlagArray(int handleId, int titleSession, int ctxId,
				    void *outFlags, SceUInt32 *outCount)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	AsyncOp op;
	ret = op.begin(handleId);
	if (ret < 0)
		return ret;

	int reqId;
	ret = npTrophyRpcGetUnlockedFlagArrayReq(SceIpmi_1372C7B7(g_trophyIpcClient), &reqId,
						 &op.ipcHandle, handleId, titleSession, ctxId);
	if (ret < 0)
		return ret;

	ret = op.wait(handleId, NULL);
	if (ret < 0)
		return ret;

	ret = npTrophyRpcGetUnlockedFlagArrayRes(SceIpmi_1372C7B7(g_trophyIpcClient), reqId,
						 outFlags, outCount);
	if (ret < 0)
		return ret;

	ret = op.end(handleId, NULL);
	return (ret >= 0) ? 0 : ret;
}
