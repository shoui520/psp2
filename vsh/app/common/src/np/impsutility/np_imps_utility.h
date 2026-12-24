/*
 * SceNpImpsUtility client library (vsh/app/common/src/np/impsutility/).
 * Talks to the shell's "SceNpImpsUtil" IPMI service for friend/block-list
 * operations and event message polling.
 */
#ifndef VSH_APP_COMMON_NP_IMPS_UTILITY_H
#define VSH_APP_COMMON_NP_IMPS_UTILITY_H

#include <stddef.h>
#include <stdint.h>
#include <fw.h>
#include <scetypes.h>
#include <np/np_common.h>
#include <ipmi/client.h>
#include <ipmi_wrapper/ipmi_wrapper_client.h>
#include "../impsutility_ipc/np_imps_utility_ipc_message_client.h"

extern "C" {
int sceClibPrintf(const char *fmt, ...);
void *sceClibMemset(void *dst, int c, SceSize len);
void *sceClibMemcpy(void *dst, const void *src, SceSize len);
char *sceClibStrncpy(char *dst, const char *src, SceSize len);
}

#define NP_IMPS_UTIL_ERR_INTERNAL		((int)0x80551B01)	/* -2141906175 */
#define NP_IMPS_UTIL_ERR_INVALID_ARG		((int)0x80551B02)	/* -2141906174 */
#define NP_IMPS_UTIL_ERR_ALREADY_INIT		((int)0x80551B03)	/* -2141906173 */
#define NP_IMPS_UTIL_ERR_NOT_INIT		((int)0x80551B04)	/* -2141906172 */
#define NP_IMPS_UTIL_ERR_BUSY			((int)0x80551B07)	/* -2141906169 */
#define NP_IMPS_UTIL_ERR_NO_REQUEST		((int)0x80551B08)	/* -2141906168 */
#define NP_IMPS_UTIL_ERR_NO_MEMORY		((int)0x80551B09)	/* -2141906167 */

#if FW_TYPE_TOOL
#define NP_IMPS_UTIL_BUILD_ROOT	"W:\\Build\\J01509658\\vsh\\app\\common\\src\\np\\impsutility\\"
#else
#define NP_IMPS_UTIL_BUILD_ROOT	"W:\\Build\\J01509657\\vsh\\app\\common\\src\\np\\impsutility\\"
#endif

#define NP_IMPS_UTIL_ASSERT(cond, file, line, func)					\
	do {										\
		if (!(cond)) {								\
			sceClibPrintf("## ASSERTION FAILURE in %s(%d): %s() \n",	\
				      NP_IMPS_UTIL_BUILD_ROOT file, (line), (func));	\
			*(volatile int *)0 = 0;						\
		}									\
	} while (0)

typedef void (*SceNpImpsUtilityOpCompleteCallback)(int result, int reqId, const SceNpId *npId);

struct SceNpImpsUtilityInitParam {
	void *(*alloc)(SceSize size);
	void (*free)(void *ptr);
	int memoryType;
};

/* Internal shared state across np_imps_utility_api.cpp, operation.cpp, callbacks.cpp, result_getters.cpp */
struct NpImpsUtilityState {
	bool initialized;
	void *(*alloc)(SceSize size);
	void (*free)(void *ptr);
	int reserved;			/* nothing reads or writes it */
	void *clientMem;
	IpmiWrapper::Client *wrapperClient;
	NpImpsUtilityIpcCallbacks eventCallbacks;
	int addFriendReqId;
	int removeFriendReqId;
	int approveFriendReqId;
	int addBlockReqId;
	int removeBlockReqId;
	SceNpImpsUtilityOpCompleteCallback addFriendCb;
	SceNpImpsUtilityOpCompleteCallback removeFriendCb;
	SceNpImpsUtilityOpCompleteCallback approveFriendCb;
	SceNpImpsUtilityOpCompleteCallback addBlockCb;
	SceNpImpsUtilityOpCompleteCallback removeBlockCb;
};

extern NpImpsUtilityState g_npImpsUtilityState;

/* Public API */
int sceNpImpsUtilityInit(const SceNpImpsUtilityInitParam *param);
int sceNpImpsUtilityTerm(void);
int sceNpImpsUtilityCheckCallback(void);
int sceNpImpsUtilityCreateRequest(int *outReqId);
int sceNpImpsUtilityAbortRequest(int reqId);
int sceNpImpsUtilityDeleteRequest(int reqId);
int sceNpImpsUtilityAddPlayerToBlockListAsync(int reqId, const SceNpId *npId,
					      SceNpImpsUtilityOpCompleteCallback cb);
#ifdef NP_IMPS_UTILITY_OBSERVER_API
int sceNpImpsUtilityRegisterObserver(const NpImpsUtilityIpcCallbacks *callbacks);
int sceNpImpsUtilityUnregisterObserver(void);
int sceNpImpsUtilityGetFriendPrivacyLevel(const SceNpId *npId, int *inOutPrivacyLevel);
int sceNpImpsUtilityClearOnlinePlayHistory(void);
#endif

/* Internal callbacks (callbacks.cpp) */
int npImpsUtilityRegisterCallbacks(IpmiWrapper::Client *client);
int npImpsUtilityUnregisterCallbacks(IpmiWrapper::Client *client);

/* Internal result getters (result_getters.cpp) */
int _sceNpImpsUtilityGetResultFromAddingFriendAsync(int *outResult, int *outReqId, SceNpId *outNpId);
int _sceNpImpsUtilityGetResultFromApprovingFriendAsync(int *outResult, int *outReqId, SceNpId *outNpId);
int _sceNpImpsUtilityGetResultFromRemovingFriendAsync(int *outResult, int *outReqId, SceNpId *outNpId);
int _sceNpImpsUtilityGetResultFromAddingPlayerOnBlockListAsync(int *outResult, int *outReqId, SceNpId *outNpId);
int _sceNpImpsUtilityGetResultFromRemovingPlayerOnBlockListAsync(int *outResult, int *outReqId, SceNpId *outNpId);

/* Internal IPMI IPC wrappers (ipc_client.cpp) */
int npImpsUtilityIpcCreateRequest(IPMI::Client *client, int *outReqId);
int npImpsUtilityIpcDeleteRequest(IPMI::Client *client, const int *reqId);
int npImpsUtilityIpcAbortRequest(IPMI::Client *client, const int *reqId);
int npImpsUtilityIpcGetAddFriendResult(IPMI::Client *client, int asyncReqId, int *outReqId,
				       SceNpId *outNpId, int *outResult);
int npImpsUtilityIpcGetApproveFriendResult(IPMI::Client *client, int asyncReqId, int *outReqId,
					   SceNpId *outNpId, int *outResult);
int npImpsUtilityIpcGetRemoveFriendResult(IPMI::Client *client, int asyncReqId, int *outReqId,
					  SceNpId *outNpId, int *outResult);
int npImpsUtilityIpcAddPlayerToBlockListAsync(IPMI::Client *client, int *outAsyncReqId,
					      const IPMI::EventFlagInfo *evFlag,
					      const int *reqId, const SceNpId *npId);
int npImpsUtilityIpcGetAddBlockResult(IPMI::Client *client, int asyncReqId, int *outReqId,
				      SceNpId *outNpId, int *outResult);
int npImpsUtilityIpcGetRemoveBlockResult(IPMI::Client *client, int asyncReqId, int *outReqId,
					 SceNpId *outNpId, int *outResult);
#ifdef NP_IMPS_UTILITY_OBSERVER_API
int npImpsUtilityIpcGetFriendPrivacyLevel(IPMI::Client *client, const SceNpId *npId,
					  int flag, int *outPrivacyLevel);
int npImpsUtilityIpcClearOnlinePlayHistory(IPMI::Client *client);
int npImpsUtilityIpcRegisterObserver(IPMI::Client *client, const unsigned char *flags);
int npImpsUtilityIpcUnregisterObserver(IPMI::Client *client);
#endif

#endif /* VSH_APP_COMMON_NP_IMPS_UTILITY_H */
