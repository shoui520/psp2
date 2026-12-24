/*
 * np_imps_utility_api.cpp: SceNpImpsUtility lifecycle and request API.
 */
#include "np_imps_utility.h"

NpImpsUtilityState g_npImpsUtilityState = {
	false, NULL, NULL, 0, NULL, NULL,
	{},
	-1, -1, -1, -1, -1,
	NULL, NULL, NULL, NULL, NULL
};

/* makes the wrapper client in memory of the caller's allocator */
static inline int create_ipmi_wrapper_client(const IpmiWrapper::Client::Config *cfg)
{
	int ret;

	NP_IMPS_UTIL_ASSERT(g_npImpsUtilityState.clientMem == NULL,
			    "np_imps_utility_api.cpp", 115, "create_ipmi_wrapper_client");

	SceSize bufSize = IpmiWrapper::Client::getBufferSize(cfg);
	g_npImpsUtilityState.clientMem = g_npImpsUtilityState.alloc(bufSize);
	if (g_npImpsUtilityState.clientMem == NULL)
		return NP_IMPS_UTIL_ERR_NO_MEMORY;

	ret = IpmiWrapper::Client::create(&g_npImpsUtilityState.wrapperClient, cfg,
					  g_npImpsUtilityState.clientMem);
	if (ret < 0) {
		g_npImpsUtilityState.free(g_npImpsUtilityState.clientMem);
		g_npImpsUtilityState.clientMem = NULL;
		return ret;
	}
	return 0;
}

int sceNpImpsUtilityInit(const SceNpImpsUtilityInitParam *param)
{
	IpmiWrapper::Client::Config cfg;
	int ret;

	if (g_npImpsUtilityState.initialized) {
		ret = NP_IMPS_UTIL_ERR_ALREADY_INIT;
	} else if (param == NULL || param->alloc == NULL || param->free == NULL) {
		ret = NP_IMPS_UTIL_ERR_INVALID_ARG;
	} else {
		int memoryType = param->memoryType;

		g_npImpsUtilityState.alloc = param->alloc;
		g_npImpsUtilityState.free = param->free;

		sceClibStrncpy(cfg.name, "SceNpImpsUtil", sizeof(cfg.name));
		cfg.callbackCount = 5;
		cfg.msgQueueCount = 1;
		cfg.msgQueue[0].msgSize = 1024;
		cfg.msgQueue[0].msgCount = 256;
		cfg.budget = (memoryType == 1) ? IPMI::PHYCONT_BUDGET : IPMI::USER_BUDGET;

		ret = create_ipmi_wrapper_client(&cfg);
		if (ret >= 0) {
			ret = g_npImpsUtilityState.wrapperClient->connect();
			if (ret >= 0) {
				ret = npImpsUtilityRegisterCallbacks(g_npImpsUtilityState.wrapperClient);
				if (ret >= 0) {
					if (g_npImpsUtilityState.wrapperClient->getClient() != NULL) {
						g_npImpsUtilityState.initialized = true;
						return ret;
					}
					ret = NP_IMPS_UTIL_ERR_INTERNAL;
					npImpsUtilityUnregisterCallbacks(g_npImpsUtilityState.wrapperClient);
				}
				g_npImpsUtilityState.wrapperClient->disconnect();
			}
			g_npImpsUtilityState.wrapperClient->destroy();
			g_npImpsUtilityState.wrapperClient = NULL;
			g_npImpsUtilityState.free(g_npImpsUtilityState.clientMem);
			g_npImpsUtilityState.clientMem = NULL;
		}
		g_npImpsUtilityState.alloc = NULL;
		g_npImpsUtilityState.free = NULL;
	}
	return ret;
}

int sceNpImpsUtilityTerm(void)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;

	if (g_npImpsUtilityState.wrapperClient->getClient() == NULL)
		return NP_IMPS_UTIL_ERR_INTERNAL;

	npImpsUtilityUnregisterCallbacks(g_npImpsUtilityState.wrapperClient);
	g_npImpsUtilityState.wrapperClient->disconnect();
	g_npImpsUtilityState.wrapperClient->destroy();
	g_npImpsUtilityState.wrapperClient = NULL;
	g_npImpsUtilityState.free(g_npImpsUtilityState.clientMem);
	g_npImpsUtilityState.clientMem = NULL;
	g_npImpsUtilityState.alloc = NULL;
	g_npImpsUtilityState.free = NULL;
	g_npImpsUtilityState.initialized = false;
	return 0;
}

int sceNpImpsUtilityCheckCallback(void)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;

	IpmiWrapper::Client *client = g_npImpsUtilityState.wrapperClient;
	NP_IMPS_UTIL_ASSERT(client != NULL,
			    "np_imps_utility_api.cpp", 301, "sceNpImpsUtilityCheckCallback");

	client->checkCallback(0);
	client->checkCallback(1);
	client->checkCallback(2);
	client->checkCallback(3);
	client->checkCallback(4);
	npImpsUtilityIpcTryGetMessages((int)g_npImpsUtilityState.wrapperClient,
				       &g_npImpsUtilityState.eventCallbacks, NULL);
	return 0;
}

int sceNpImpsUtilityCreateRequest(int *outReqId)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (outReqId == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	return npImpsUtilityIpcCreateRequest(g_npImpsUtilityState.wrapperClient->getClient(),
					     outReqId);
}

int sceNpImpsUtilityAbortRequest(int reqId)
{
	int id = reqId;
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (reqId == 0)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	return npImpsUtilityIpcAbortRequest(g_npImpsUtilityState.wrapperClient->getClient(), &id);
}

int sceNpImpsUtilityDeleteRequest(int reqId)
{
	int id = reqId;
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (reqId == 0)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;
	return npImpsUtilityIpcDeleteRequest(g_npImpsUtilityState.wrapperClient->getClient(), &id);
}

#ifdef NP_IMPS_UTILITY_OBSERVER_API
int sceNpImpsUtilityRegisterObserver(const NpImpsUtilityIpcCallbacks *callbacks)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (callbacks == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;

	g_npImpsUtilityState.eventCallbacks = *callbacks;

	unsigned char flags[14];
	for (int i = 0; i < 14; ++i)
		flags[i] = 0;

	if (g_npImpsUtilityState.eventCallbacks.serviceState != NULL)
		flags[0] = 1;
	if (g_npImpsUtilityState.eventCallbacks.myOnlineStatus != NULL)
		flags[1] = 1;
	if (g_npImpsUtilityState.eventCallbacks.friendList != NULL)
		flags[2] = 1;
	if (g_npImpsUtilityState.eventCallbacks.friendOnlineStatus != NULL)
		flags[3] = 1;
	if (g_npImpsUtilityState.eventCallbacks.friendGamePresence != NULL)
		flags[4] = 1;
	if (g_npImpsUtilityState.eventCallbacks.friendPartyPresence != NULL)
		flags[5] = 1;
	if (g_npImpsUtilityState.eventCallbacks.inGameDataMessage != NULL)
		flags[6] = 1;
	if (g_npImpsUtilityState.eventCallbacks.friendGamePresenceDetail != NULL)
		flags[7] = 1;
	if (g_npImpsUtilityState.eventCallbacks.blockList != NULL)
		flags[8] = 1;
	if (g_npImpsUtilityState.eventCallbacks.myGamePresenceDetail != NULL)
		flags[9] = 1;
	if (g_npImpsUtilityState.eventCallbacks.friendContext != NULL)
		flags[10] = 1;
	if (g_npImpsUtilityState.eventCallbacks.platformFriendGamePresenceDetail != NULL)
		flags[11] = 1;
	if (g_npImpsUtilityState.eventCallbacks.myPartyPresence != NULL)
		flags[12] = 1;
	if (g_npImpsUtilityState.eventCallbacks.friendRequest != NULL)
		flags[13] = 1;

	IpmiWrapper::Client *wrapper = g_npImpsUtilityState.wrapperClient;
	NP_IMPS_UTIL_ASSERT(wrapper != NULL,
			    "np_imps_utility_api.cpp", 386, "sceNpImpsUtilityRegisterObserver");

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	return npImpsUtilityIpcRegisterObserver(client, flags);
}

int sceNpImpsUtilityUnregisterObserver(void)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;

	IpmiWrapper::Client *wrapper = g_npImpsUtilityState.wrapperClient;
	NP_IMPS_UTIL_ASSERT(wrapper != NULL,
			    "np_imps_utility_api.cpp", 404, "sceNpImpsUtilityUnregisterObserver");

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	int ret = npImpsUtilityIpcUnregisterObserver(client);
	if (ret >= 0) {
		sceClibMemset(&g_npImpsUtilityState.eventCallbacks, 0,
			      sizeof(g_npImpsUtilityState.eventCallbacks));
		return 0;
	}
	return ret;
}

int sceNpImpsUtilityGetFriendPrivacyLevel(const SceNpId *npId, int *inOutPrivacyLevel)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;
	if (npId == NULL || inOutPrivacyLevel == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;

	int flag = *inOutPrivacyLevel;
	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	return npImpsUtilityIpcGetFriendPrivacyLevel(client, npId, flag, inOutPrivacyLevel);
}

int sceNpImpsUtilityClearOnlinePlayHistory(void)
{
	if (!g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_NOT_INIT;

	IPMI::Client *client = g_npImpsUtilityState.wrapperClient->getClient();
	return npImpsUtilityIpcClearOnlinePlayHistory(client);
}
#endif
