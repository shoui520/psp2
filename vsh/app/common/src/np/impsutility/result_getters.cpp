/*
 * result_getters.cpp: SceNpImpsUtility async result retrieval helpers.
 */
#include "np_imps_utility.h"

int _sceNpImpsUtilityGetResultFromAddingFriendAsync(int *outResult, int *outReqId, SceNpId *outNpId)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (outResult == NULL || outReqId == NULL || outNpId == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	if (g_npImpsUtilityState.addFriendReqId == -1)
		return NP_IMPS_UTIL_ERR_NO_REQUEST;

	IpmiWrapper::Client *wrapper = g_npImpsUtilityState.wrapperClient;
	NP_IMPS_UTIL_ASSERT(wrapper != NULL, "result_getters.cpp", 33,
			    "_sceNpImpsUtilityGetResultFromAddingFriendAsync");

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	int ret = npImpsUtilityIpcGetAddFriendResult(client, g_npImpsUtilityState.addFriendReqId,
						     outReqId, outNpId, outResult);
	g_npImpsUtilityState.addFriendReqId = -1;
	return ret;
}

int _sceNpImpsUtilityGetResultFromApprovingFriendAsync(int *outResult, int *outReqId,
						       SceNpId *outNpId)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (outResult == NULL || outReqId == NULL || outNpId == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	if (g_npImpsUtilityState.approveFriendReqId == -1)
		return NP_IMPS_UTIL_ERR_NO_REQUEST;

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	int ret = npImpsUtilityIpcGetApproveFriendResult(client,
							 g_npImpsUtilityState.approveFriendReqId,
							 outReqId, outNpId, outResult);
	g_npImpsUtilityState.approveFriendReqId = -1;
	return ret;
}

int _sceNpImpsUtilityGetResultFromRemovingFriendAsync(int *outResult, int *outReqId,
						      SceNpId *outNpId)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (outResult == NULL || outReqId == NULL || outNpId == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	if (g_npImpsUtilityState.removeFriendReqId == -1)
		return NP_IMPS_UTIL_ERR_NO_REQUEST;

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	int ret = npImpsUtilityIpcGetRemoveFriendResult(client,
							g_npImpsUtilityState.removeFriendReqId,
							outReqId, outNpId, outResult);
	g_npImpsUtilityState.removeFriendReqId = -1;
	return ret;
}

int _sceNpImpsUtilityGetResultFromAddingPlayerOnBlockListAsync(int *outResult, int *outReqId,
							       SceNpId *outNpId)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (outResult == NULL || outReqId == NULL || outNpId == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	if (g_npImpsUtilityState.addBlockReqId == -1)
		return NP_IMPS_UTIL_ERR_NO_REQUEST;

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	int ret = npImpsUtilityIpcGetAddBlockResult(client, g_npImpsUtilityState.addBlockReqId,
						    outReqId, outNpId, outResult);
	g_npImpsUtilityState.addBlockReqId = -1;
	return ret;
}

int _sceNpImpsUtilityGetResultFromRemovingPlayerOnBlockListAsync(int *outResult, int *outReqId,
								 SceNpId *outNpId)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (outResult == NULL || outReqId == NULL || outNpId == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	if (g_npImpsUtilityState.removeBlockReqId == -1)
		return NP_IMPS_UTIL_ERR_NO_REQUEST;

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	int ret = npImpsUtilityIpcGetRemoveBlockResult(client,
						       g_npImpsUtilityState.removeBlockReqId,
						       outReqId, outNpId, outResult);
	g_npImpsUtilityState.removeBlockReqId = -1;
	return ret;
}
