/*
 * callbacks.cpp: SceNpImpsUtility async operation completion callbacks.
 */
#include "np_imps_utility.h"

static int callbackOnCompleteAddingFriend(SceUInt32 index, void *arg)
{
	(void)arg;
	int opResult;
	int reqId;
	SceNpId npId;

	NP_IMPS_UTIL_ASSERT(index == 0, "callbacks.cpp", 27, "callbackOnCompleteAddingFriend");

	if (g_npImpsUtilityState.addFriendCb != NULL) {
		int err = _sceNpImpsUtilityGetResultFromAddingFriendAsync(&opResult, &reqId, &npId);
		if (err < 0)
			opResult = err;
		g_npImpsUtilityState.addFriendCb(opResult, reqId, &npId);
		g_npImpsUtilityState.addFriendCb = NULL;
	}
	return 0;
}

static int callbackOnCompleteRemovingFriend(SceUInt32 index, void *arg)
{
	(void)arg;
	int opResult;
	int reqId;
	SceNpId npId;

	NP_IMPS_UTIL_ASSERT(index == 2, "callbacks.cpp", 52, "callbackOnCompleteRemovingFriend");

	if (g_npImpsUtilityState.removeFriendCb != NULL) {
		int err = _sceNpImpsUtilityGetResultFromRemovingFriendAsync(&opResult, &reqId, &npId);
		if (err < 0)
			opResult = err;
		g_npImpsUtilityState.removeFriendCb(opResult, reqId, &npId);
		g_npImpsUtilityState.removeFriendCb = NULL;
	}
	return 0;
}

static int callbackOnCompleteApprovingFriend(SceUInt32 index, void *arg)
{
	(void)arg;
	int opResult;
	int reqId;
	SceNpId npId;

	NP_IMPS_UTIL_ASSERT(index == 1, "callbacks.cpp", 76, "callbackOnCompleteApprovingFriend");

	if (g_npImpsUtilityState.approveFriendCb != NULL) {
		int err = _sceNpImpsUtilityGetResultFromApprovingFriendAsync(&opResult, &reqId, &npId);
		if (err < 0)
			opResult = err;
		g_npImpsUtilityState.approveFriendCb(opResult, reqId, &npId);
		g_npImpsUtilityState.approveFriendCb = NULL;
	}
	return 0;
}

static int callbackOnCompleteAddingPlayerOnBlockList(SceUInt32 index, void *arg)
{
	(void)arg;
	int opResult;
	int reqId;
	SceNpId npId;

	NP_IMPS_UTIL_ASSERT(index == 3, "callbacks.cpp", 100,
			    "callbackOnCompleteAddingPlayerOnBlockList");

	if (g_npImpsUtilityState.addBlockCb != NULL) {
		int err = _sceNpImpsUtilityGetResultFromAddingPlayerOnBlockListAsync(&opResult,
										     &reqId, &npId);
		if (err < 0)
			opResult = err;
		g_npImpsUtilityState.addBlockCb(opResult, reqId, &npId);
		g_npImpsUtilityState.addBlockCb = NULL;
	}
	return 0;
}

static int callbackOnCompleteRemovingPlayerOnBlockList(SceUInt32 index, void *arg)
{
	(void)arg;
	int opResult;
	int reqId;
	SceNpId npId;

	NP_IMPS_UTIL_ASSERT(index == 4, "callbacks.cpp", 124,
			    "callbackOnCompleteRemovingPlayerOnBlockList");

	if (g_npImpsUtilityState.removeBlockCb != NULL) {
		int err = _sceNpImpsUtilityGetResultFromRemovingPlayerOnBlockListAsync(&opResult,
										       &reqId, &npId);
		if (err < 0)
			opResult = err;
		g_npImpsUtilityState.removeBlockCb(opResult, reqId, &npId);
		g_npImpsUtilityState.removeBlockCb = NULL;
	}
	return 0;
}

int npImpsUtilityRegisterCallbacks(IpmiWrapper::Client *client)
{
	int ret = client->registerCallback(0, callbackOnCompleteAddingFriend, NULL);
	if (ret < 0)
		return ret;
	ret = client->registerCallback(1, callbackOnCompleteApprovingFriend, NULL);
	if (ret < 0)
		return ret;
	ret = client->registerCallback(2, callbackOnCompleteRemovingFriend, NULL);
	if (ret < 0)
		return ret;
	ret = client->registerCallback(4, callbackOnCompleteRemovingPlayerOnBlockList, NULL);
	if (ret < 0)
		return ret;
	return client->registerCallback(3, callbackOnCompleteAddingPlayerOnBlockList, NULL);
}

int npImpsUtilityUnregisterCallbacks(IpmiWrapper::Client *client)
{
	client->unregisterCallback(4);
	client->unregisterCallback(2);
	client->unregisterCallback(1);
	client->unregisterCallback(3);
	return client->unregisterCallback(0);
}
