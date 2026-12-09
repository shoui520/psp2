/*
 * ipc_client.cpp: IPMI method wrappers for SceNpImpsUtility.
 */
#include "np_imps_utility.h"

#define NP_IMPS_IPC_CREATE_REQUEST		0x90017	/* 589847 */
#define NP_IMPS_IPC_DELETE_REQUEST		0x90018	/* 589848 */
#define NP_IMPS_IPC_ABORT_REQUEST		0x90019	/* 589849 */
#define NP_IMPS_IPC_GET_ADD_FRIEND_RES		0x9001C	/* 589852 */
#define NP_IMPS_IPC_GET_APPROVE_FRIEND_RES	0x9001E	/* 589854 */
#define NP_IMPS_IPC_GET_REMOVE_FRIEND_RES	0x90020	/* 589856 */
#define NP_IMPS_IPC_ADD_BLOCK_ASYNC		0x90021	/* 589857 */
#define NP_IMPS_IPC_GET_ADD_BLOCK_RES		0x90022	/* 589858 */
#define NP_IMPS_IPC_GET_REMOVE_BLOCK_RES	0x90024	/* 589860 */
#ifdef NP_IMPS_UTILITY_OBSERVER_API
#define NP_IMPS_IPC_GET_FRIEND_PRIVACY_LEVEL	0x90028	/* 589864 */
#define NP_IMPS_IPC_CLEAR_ONLINE_PLAY_HISTORY	0x9002B	/* 589867 */
#define NP_IMPS_IPC_REGISTER_OBSERVER		0x9002E	/* 589870 */
#define NP_IMPS_IPC_UNREGISTER_OBSERVER		0x9002F	/* 589871 */
#endif

int npImpsUtilityIpcCreateRequest(IPMI::Client *client, int *outReqId)
{
	int methodResult = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outReqId;
	outBuf.bufferSize = sizeof(int);

	int ret = client->invokeSyncMethod(NP_IMPS_IPC_CREATE_REQUEST,
					   (const IPMI::DataInfo *)NULL, 0,
					   &methodResult, &outBuf, 1);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcDeleteRequest(IPMI::Client *client, const int *reqId)
{
	int methodResult = 0;
	IPMI::DataInfo inData;
	inData.pData = reqId;
	inData.dataSize = sizeof(int);

	int ret = client->invokeSyncMethod(NP_IMPS_IPC_DELETE_REQUEST,
					   &inData, 1, &methodResult, NULL, 0);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcAbortRequest(IPMI::Client *client, const int *reqId)
{
	int methodResult = 0;
	IPMI::DataInfo inData;
	inData.pData = reqId;
	inData.dataSize = sizeof(int);

	int ret = client->invokeSyncMethod(NP_IMPS_IPC_ABORT_REQUEST,
					   &inData, 1, &methodResult, NULL, 0);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcGetAddFriendResult(IPMI::Client *client, int asyncReqId, int *outReqId,
				       SceNpId *outNpId, int *outResult)
{
	int methodResult = 0;
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = outReqId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outNpId;
	outBufs[1].bufferSize = sizeof(SceNpId);
	outBufs[2].pBuffer = outResult;
	outBufs[2].bufferSize = sizeof(int);

	int ret = client->tryGetResult(NP_IMPS_IPC_GET_ADD_FRIEND_RES, asyncReqId,
				       &methodResult, outBufs, 3);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcGetApproveFriendResult(IPMI::Client *client, int asyncReqId, int *outReqId,
					   SceNpId *outNpId, int *outResult)
{
	int methodResult = 0;
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = outReqId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outNpId;
	outBufs[1].bufferSize = sizeof(SceNpId);
	outBufs[2].pBuffer = outResult;
	outBufs[2].bufferSize = sizeof(int);

	int ret = client->tryGetResult(NP_IMPS_IPC_GET_APPROVE_FRIEND_RES, asyncReqId,
				       &methodResult, outBufs, 3);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcGetRemoveFriendResult(IPMI::Client *client, int asyncReqId, int *outReqId,
					  SceNpId *outNpId, int *outResult)
{
	int methodResult = 0;
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = outReqId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outNpId;
	outBufs[1].bufferSize = sizeof(SceNpId);
	outBufs[2].pBuffer = outResult;
	outBufs[2].bufferSize = sizeof(int);

	int ret = client->tryGetResult(NP_IMPS_IPC_GET_REMOVE_FRIEND_RES, asyncReqId,
				       &methodResult, outBufs, 3);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcAddPlayerToBlockListAsync(IPMI::Client *client, int *outAsyncReqId,
					      const IPMI::EventFlagInfo *evFlag,
					      const int *reqId, const SceNpId *npId)
{
	IPMI::DataInfo inData[2];
	inData[0].pData = reqId;
	inData[0].dataSize = sizeof(int);
	inData[1].pData = npId;
	inData[1].dataSize = sizeof(SceNpId);

	return client->invokeAsyncMethod(NP_IMPS_IPC_ADD_BLOCK_ASYNC, inData, 2,
					 outAsyncReqId, evFlag);
}

int npImpsUtilityIpcGetAddBlockResult(IPMI::Client *client, int asyncReqId, int *outReqId,
				      SceNpId *outNpId, int *outResult)
{
	int methodResult = 0;
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = outReqId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outNpId;
	outBufs[1].bufferSize = sizeof(SceNpId);
	outBufs[2].pBuffer = outResult;
	outBufs[2].bufferSize = sizeof(int);

	int ret = client->tryGetResult(NP_IMPS_IPC_GET_ADD_BLOCK_RES, asyncReqId,
				       &methodResult, outBufs, 3);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcGetRemoveBlockResult(IPMI::Client *client, int asyncReqId, int *outReqId,
					 SceNpId *outNpId, int *outResult)
{
	int methodResult = 0;
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = outReqId;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = outNpId;
	outBufs[1].bufferSize = sizeof(SceNpId);
	outBufs[2].pBuffer = outResult;
	outBufs[2].bufferSize = sizeof(int);

	int ret = client->tryGetResult(NP_IMPS_IPC_GET_REMOVE_BLOCK_RES, asyncReqId,
				       &methodResult, outBufs, 3);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

#ifdef NP_IMPS_UTILITY_OBSERVER_API
int npImpsUtilityIpcGetFriendPrivacyLevel(IPMI::Client *client, const SceNpId *npId,
					  int flag, int *outPrivacyLevel)
{
	int methodResult = 0;
	int inFlag = flag;
	IPMI::DataInfo inData[2];
	inData[0].pData = &inFlag;
	inData[0].dataSize = sizeof(int);
	inData[1].pData = npId;
	inData[1].dataSize = sizeof(SceNpId);

	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outPrivacyLevel;
	outBuf.bufferSize = sizeof(int);

	int ret = client->invokeSyncMethod(NP_IMPS_IPC_GET_FRIEND_PRIVACY_LEVEL,
					   inData, 2, &methodResult, &outBuf, 1);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcClearOnlinePlayHistory(IPMI::Client *client)
{
	int methodResult = 0;

	int ret = client->invokeSyncMethod(NP_IMPS_IPC_CLEAR_ONLINE_PLAY_HISTORY,
					   (const IPMI::DataInfo *)NULL, 0,
					   &methodResult, NULL, 0);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcRegisterObserver(IPMI::Client *client, const unsigned char *flags)
{
	int methodResult = 0;
	IPMI::DataInfo inData;
	inData.pData = flags;
	inData.dataSize = 14;

	int ret = client->invokeSyncMethod(NP_IMPS_IPC_REGISTER_OBSERVER,
					   &inData, 1, &methodResult, NULL, 0);
	if (ret == 0)
		ret = methodResult;
	return ret;
}

int npImpsUtilityIpcUnregisterObserver(IPMI::Client *client)
{
	int methodResult = 0;

	int ret = client->invokeSyncMethod(NP_IMPS_IPC_UNREGISTER_OBSERVER,
					   (const IPMI::DataInfo *)NULL, 0,
					   &methodResult, NULL, 0);
	if (ret == 0)
		ret = methodResult;
	return ret;
}
#endif
