/*
 * np_imps_utility_api.cpp: SceNpImpsUtility lifecycle and request API.
 */
#include "np_imps_utility.h"

NpImpsUtilityState g_npImpsUtilityState = {
	false, NULL, NULL, NULL, NULL,
	{},
	-1, -1, -1, -1, -1,
	NULL, NULL, NULL, NULL, NULL
};

int sceNpImpsUtilityInit(const SceNpImpsUtilityInitParam *param)
{
	IpmiWrapper::Client::Config cfg;
	int ret;

	if (g_npImpsUtilityState.initialized)
		return NP_IMPS_UTIL_ERR_ALREADY_INIT;

	if (param == NULL || param->alloc == NULL || param->free == NULL)
		return NP_IMPS_UTIL_ERR_INVALID_ARG;

	g_npImpsUtilityState.alloc = param->alloc;
	g_npImpsUtilityState.free = param->free;

	sceClibStrncpy(cfg.name, "SceNpImpsUtil", sizeof(cfg.name));
	cfg.callbackCount = 5;
	cfg.msgQueueCount = 1;
	cfg.msgQueue[0].msgSize = 1024;
	cfg.msgQueue[0].msgCount = 256;
	cfg.budget = (param->memoryType == 1) ? IPMI::PHYCONT_BUDGET : IPMI::USER_BUDGET;

	NP_IMPS_UTIL_ASSERT(g_npImpsUtilityState.clientMem == NULL,
			    "np_imps_utility_api.cpp", 115, "create_ipmi_wrapper_client");

	SceSize bufSize = IpmiWrapper::Client::getBufferSize(&cfg);
	void *mem = g_npImpsUtilityState.alloc(bufSize);
	g_npImpsUtilityState.clientMem = mem;
	if (mem != NULL) {
		ret = IpmiWrapper::Client::create(&g_npImpsUtilityState.wrapperClient, &cfg, mem);
		if (ret < 0) {
			g_npImpsUtilityState.free(g_npImpsUtilityState.clientMem);
			g_npImpsUtilityState.clientMem = NULL;
		} else {
			ret = 0;
		}
	} else {
		ret = NP_IMPS_UTIL_ERR_NO_MEMORY;
	}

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
