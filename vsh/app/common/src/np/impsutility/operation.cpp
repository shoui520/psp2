/*
 * operation.cpp: SceNpImpsUtility asynchronous friend/block-list operations.
 */
#include "np_imps_utility.h"

int sceNpImpsUtilityAddPlayerToBlockListAsync(int reqId, const SceNpId *npId,
					      SceNpImpsUtilityOpCompleteCallback cb)
{
	int id = reqId;

	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (reqId == 0 || npId == NULL || cb == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	if (g_npImpsUtilityState.addBlockReqId != -1)
		return NP_IMPS_UTIL_ERR_BUSY;

	IpmiWrapper::Client *wrapper = g_npImpsUtilityState.wrapperClient;
	NP_IMPS_UTIL_ASSERT(wrapper != NULL,
			    "operation.cpp", 208, "sceNpImpsUtilityAddPlayerToBlockListAsync");

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	if (client == NULL)
		return NP_IMPS_UTIL_ERR_INTERNAL;

	g_npImpsUtilityState.addBlockCb = cb;
	return npImpsUtilityIpcAddPlayerToBlockListAsync(client,
							 &g_npImpsUtilityState.addBlockReqId,
							 NULL, &id, npId);
}
