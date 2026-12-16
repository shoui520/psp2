#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <thread/thread.h>
#include <ipmi/client.h>

#include "checkout_bgdl.h"

#define CHECKOUT_BGDL_ERR_DISPATCHER_ABORT  ((int)0x80103A39)
#define CHECKOUT_BGDL_ERR_INTERNAL          ((int)0x80103B00)
#define CHECKOUT_BGDL_ERR_ALREADY_CONNECTED ((int)0x80103B02)
#define CHECKOUT_BGDL_ERR_NOT_CONNECTED     ((int)0x80103B04)
#define CHECKOUT_BGDL_ERR_BAD_PARAM         ((int)0x80103B06)
#define CHECKOUT_BGDL_ERR_OUT_OF_MEMORY     ((int)0x80103B07)
#define CHECKOUT_BGDL_ERR_NOT_INITIALIZED   ((int)0x80103B08)
#define CHECKOUT_BGDL_ERR_CONNECT_REJECTED  ((int)0x80103B21)
#define CHECKOUT_BGDL_ERR_ALLOC_FAILED      ((int)0x80103B30)

#define CHECKOUT_IPMI_ERR_BUSY               ((int)0x8002050A)
#define CHECKOUT_IPMI_ERR_SERVER_RESULT      ((int)0x80020581)
#define CHECKOUT_IPMI_ERR_CONNECTION_REFUSED ((int)0x80020583)

#define CHECKOUT_BGDL_METHOD_CANCEL_ALL           0x12340007U
#define CHECKOUT_BGDL_METHOD_REGISTER_DOWNLOAD    0x12340012U
#define CHECKOUT_BGDL_METHOD_GET_DISPATCHER_STATE 0x12340017U
#define CHECKOUT_BGDL_METHOD_GET_SPACE_INFO       0x1234001AU
#define CHECKOUT_BGDL_METHOD_REQUEST_FGDL_TITLE   0x1234001CU
#define CHECKOUT_BGDL_METHOD_START_AUTO_DOWNLOAD  0x12340021U
#define CHECKOUT_BGDL_METHOD_AUTO_DOWNLOAD_REPLY  0x12340022U
#define CHECKOUT_BGDL_METHOD_START_TITLE_DOWNLOAD 0x12340023U
#define CHECKOUT_BGDL_METHOD_TITLE_DOWNLOAD_REPLY 0x12340024U

struct CheckoutBgdlClientHandle {
	int handleSlots[3];
	IPMI::Client *ipmiClient;
	SceUInt8 *clientBuffer;
	SceUInt8 *scratchBuffer;

	int CancelAll(void);
	int RegisterDownload(const void *req, void *outInfo, SceUInt32 *outTaskId);
	int GetDispatcherState(SceUInt32 taskId, CheckoutBgdlDispatcherState *outState,
			       int *outParam);
	int GetSpaceInfo(SceUInt32 type, void *outSpaceInfo);
	int RequestFgdlTitle(const void *req, int *outParam);
	int StartAutoDownload(const void *param);
	int StartTitleDownload(const void *param);
};

static CheckoutBgdlClientHandle *s_bgdlClient = NULL;
static volatile SceUInt32 s_bgdlClientRefCount = 0;
static int s_dummyDispatcherParam = 0;

static inline __attribute__((always_inline)) SceUInt32 AtomicIncrement(volatile SceUInt32 *target)
{
	return __sync_fetch_and_add(const_cast<SceUInt32 *>(target), 1U);
}

static inline __attribute__((always_inline)) SceUInt32 AtomicDecrement(volatile SceUInt32 *target)
{
	return __sync_fetch_and_sub(const_cast<SceUInt32 *>(target), 1U);
}

static inline __attribute__((always_inline)) void AtomicZero(volatile SceUInt32 *target)
{
	__sync_lock_test_and_set(const_cast<SceUInt32 *>(target), 0U);
}

/* ============================================================================
 * Raw IPMI Method Invokers (0x8104020C..0x810404DC)
 * ============================================================================ */

__attribute__((noinline)) static int BgdlIpmiInvokeCancelAll(IPMI::Client *client)
{
	int serverResult = 0;
	int ret = client->invokeSyncMethod(CHECKOUT_BGDL_METHOD_CANCEL_ALL, NULL, 0,
					   &serverResult, NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeRegisterDownload(IPMI::Client *client,
								    const void *req,
								    void *outInfo,
								    SceUInt32 *outTaskId)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = req;
	inInfo.dataSize = 3520;

	IPMI::BufferInfo outList[2];
	outList[0].pBuffer = outInfo;
	outList[0].bufferSize = 736;
	outList[1].pBuffer = outTaskId;
	outList[1].bufferSize = sizeof(*outTaskId);

	int ret = client->invokeSyncMethod(CHECKOUT_BGDL_METHOD_REGISTER_DOWNLOAD, &inInfo, 1,
					   &serverResult, outList, 2);
	return (ret == 0) ? serverResult : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeGetDispatcherState(
	IPMI::Client *client, SceUInt32 taskId, CheckoutBgdlDispatcherState *outState,
	int *outParam)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = &taskId;
	inInfo.dataSize = sizeof(taskId);

	IPMI::BufferInfo outList[2];
	outList[0].pBuffer = outState;
	outList[0].bufferSize = sizeof(*outState);
	outList[1].pBuffer = outParam;
	outList[1].bufferSize = sizeof(*outParam);

	int ret = client->invokeSyncMethod(CHECKOUT_BGDL_METHOD_GET_DISPATCHER_STATE, &inInfo, 1,
					   &serverResult, outList, 2);
	return (ret == 0) ? serverResult : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeGetSpaceInfo(IPMI::Client *client,
								SceUInt32 type,
								void *outSpaceInfo)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = &type;
	inInfo.dataSize = sizeof(type);

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outSpaceInfo;
	outInfo.bufferSize = 32;

	int ret = client->invokeSyncMethod(CHECKOUT_BGDL_METHOD_GET_SPACE_INFO, &inInfo, 1,
					   &serverResult, &outInfo, 1);
	return (ret == 0) ? serverResult : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeRequestFgdlTitle(IPMI::Client *client,
								    const void *req,
								    int *outParam)
{
	int serverResult = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = req;
	inInfo.dataSize = 84;

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outParam;
	outInfo.bufferSize = sizeof(*outParam);

	int ret = client->invokeSyncMethod(CHECKOUT_BGDL_METHOD_REQUEST_FGDL_TITLE, &inInfo, 1,
					   &serverResult, &outInfo, 1);
	return (ret == 0) ? serverResult : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeStartAutoDownloadAsync(
	IPMI::Client *client, int *outReqId, const IPMI::EventFlagInfo *eventFlag,
	const void *param)
{
	IPMI::DataInfo inInfo;
	inInfo.pData = param;
	inInfo.dataSize = 584;

	int ret = client->invokeAsyncMethod(CHECKOUT_BGDL_METHOD_START_AUTO_DOWNLOAD, &inInfo, 1,
					    outReqId, eventFlag);
	return (ret == 0) ? 0 : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeAutoDownloadReply(IPMI::Client *client,
								     int reqId)
{
	int serverResult = 0;
	int ret = client->tryGetResult(CHECKOUT_BGDL_METHOD_AUTO_DOWNLOAD_REPLY, reqId,
				       &serverResult, NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeStartTitleDownloadAsync(
	IPMI::Client *client, int *outReqId, const IPMI::EventFlagInfo *eventFlag,
	const void *param)
{
	IPMI::DataInfo inInfo;
	inInfo.pData = param;
	inInfo.dataSize = 52;

	int ret = client->invokeAsyncMethod(CHECKOUT_BGDL_METHOD_START_TITLE_DOWNLOAD, &inInfo, 1,
					    outReqId, eventFlag);
	return (ret == 0) ? 0 : ret;
}

__attribute__((noinline)) static int BgdlIpmiInvokeTitleDownloadReply(IPMI::Client *client,
								      int reqId)
{
	int serverResult = 0;
	int ret = client->tryGetResult(CHECKOUT_BGDL_METHOD_TITLE_DOWNLOAD_REPLY, reqId,
				       &serverResult, NULL, 0);
	return (ret == 0) ? serverResult : ret;
}

/* ============================================================================
 * Singleton IPMI Connection Management (0x81039124..0x81039778)
 * ============================================================================ */

__attribute__((noinline)) static int BgdlIpmiConnect(CheckoutBgdlClientHandle *handle,
						     const CheckoutBgdlConnectParam *param)
{
	if (handle->ipmiClient != NULL)
		return CHECKOUT_BGDL_ERR_ALREADY_CONNECTED;

	IPMI::Client::Config cfg;
	int mode = param->budgetMode;
	if (mode == 0)
		cfg.budget = 0;
	else if (mode == 1)
		cfg.budget = 1;
	else if (mode == 3)
		cfg.budget = 3;
	else
		cfg.budget = 2;

	sce_paf_strncpy(cfg.serviceName, "SceDownload", sizeof(cfg.serviceName));
	cfg.maxSyncCallInSize = 7680;
	cfg.maxSyncCallOutSize = 7680;

	SceSize bufSize = IPMI::Client::getBufferSize(&cfg);
	handle->clientBuffer = new SceUInt8[bufSize];
	if (handle->clientBuffer == NULL)
		return CHECKOUT_BGDL_ERR_ALLOC_FAILED;

	handle->scratchBuffer = new SceUInt8[4096];
	if (handle->scratchBuffer == NULL) {
		delete[] handle->clientBuffer;
		return CHECKOUT_BGDL_ERR_ALLOC_FAILED;
	}

	int ret = IPMI::Client::create(&handle->ipmiClient, &cfg, handle, handle->clientBuffer);
	if (ret != 0) {
		delete[] handle->clientBuffer;
		delete[] handle->scratchBuffer;
		return ret;
	}

	int serverResult = 0;
	ret = handle->ipmiClient->connect(param, sizeof(*param), &serverResult);
	if (ret != 0) {
		int mapped = CHECKOUT_BGDL_ERR_INTERNAL;
		if (ret == CHECKOUT_IPMI_ERR_CONNECTION_REFUSED)
			mapped = CHECKOUT_BGDL_ERR_CONNECT_REJECTED;
		else if (ret == CHECKOUT_IPMI_ERR_SERVER_RESULT)
			mapped = serverResult;

		handle->ipmiClient->destroy();
		delete[] handle->clientBuffer;
		delete[] handle->scratchBuffer;
		return mapped;
	}

	handle->handleSlots[0] = -1;
	handle->handleSlots[1] = -1;
	handle->handleSlots[2] = -1;
	return 0;
}

__attribute__((noinline)) static int BgdlIpmiDisconnect(CheckoutBgdlClientHandle *handle)
{
	if (handle->ipmiClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_CONNECTED;
	if (handle->ipmiClient->disconnect() == CHECKOUT_IPMI_ERR_BUSY)
		return CHECKOUT_BGDL_ERR_ALREADY_CONNECTED;

	handle->ipmiClient->destroy();
	handle->ipmiClient = NULL;
	delete[] handle->clientBuffer;
	handle->clientBuffer = NULL;
	delete[] handle->scratchBuffer;
	handle->scratchBuffer = NULL;
	return 0;
}

int CheckoutBgdlInit(const CheckoutBgdlConnectParam *param)
{
	if (param == NULL)
		return CHECKOUT_BGDL_ERR_BAD_PARAM;

	SceUInt32 prevRef = AtomicIncrement(&s_bgdlClientRefCount);
	if (prevRef != 0) {
		if (s_bgdlClient != NULL)
			return 0;
		AtomicZero(&s_bgdlClientRefCount);
		return CHECKOUT_BGDL_ERR_INTERNAL;
	}

	CheckoutBgdlClientHandle *handle = new CheckoutBgdlClientHandle;
	if (handle != NULL) {
		handle->ipmiClient = NULL;
		handle->clientBuffer = NULL;
		handle->scratchBuffer = NULL;
	}
	s_bgdlClient = handle;
	if (handle == NULL) {
		AtomicZero(&s_bgdlClientRefCount);
		return CHECKOUT_BGDL_ERR_OUT_OF_MEMORY;
	}

	int ret = BgdlIpmiConnect(handle, param);
	if (ret != 0) {
		delete s_bgdlClient;
		s_bgdlClient = NULL;
		AtomicZero(&s_bgdlClientRefCount);
	}
	return ret;
}

int CheckoutBgdlTerm(void)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;

	AtomicDecrement(&s_bgdlClientRefCount);
	if (s_bgdlClientRefCount != 0)
		return 0;

	int ret = BgdlIpmiDisconnect(s_bgdlClient);
	if (ret == 0) {
		delete s_bgdlClient;
		s_bgdlClient = NULL;
	}
	return ret;
}

__attribute__((noinline)) int CheckoutBgdlClientHandle::CancelAll(void)
{
	return BgdlIpmiInvokeCancelAll(ipmiClient);
}

__attribute__((noinline)) int CheckoutBgdlClientHandle::RegisterDownload(const void *req,
									 void *outInfo,
									 SceUInt32 *outTaskId)
{
	return BgdlIpmiInvokeRegisterDownload(ipmiClient, req, outInfo, outTaskId);
}

__attribute__((noinline)) int CheckoutBgdlClientHandle::GetDispatcherState(
	SceUInt32 taskId, CheckoutBgdlDispatcherState *outState, int *outParam)
{
	return BgdlIpmiInvokeGetDispatcherState(ipmiClient, taskId, outState, outParam);
}

__attribute__((noinline)) int CheckoutBgdlClientHandle::GetSpaceInfo(SceUInt32 type,
								     void *outSpaceInfo)
{
	return BgdlIpmiInvokeGetSpaceInfo(ipmiClient, type, outSpaceInfo);
}

__attribute__((noinline)) int CheckoutBgdlClientHandle::RequestFgdlTitle(const void *req,
									 int *outParam)
{
	return BgdlIpmiInvokeRequestFgdlTitle(ipmiClient, req, outParam);
}

__attribute__((noinline)) int CheckoutBgdlClientHandle::StartAutoDownload(const void *param)
{
	IPMI::EventFlagInfo eventFlag;
	eventFlag.index = 0;
	eventFlag.bitPattern = 1;

	int ret = BgdlIpmiInvokeStartAutoDownloadAsync(ipmiClient, &handleSlots[2], &eventFlag,
						       param);
	if (ret >= 0) {
		SceUInt32 outPattern;
		ret = ipmiClient->waitEventFlag(eventFlag.index, eventFlag.bitPattern, 5,
						&outPattern, NULL);
		if (ret >= 0)
			ret = BgdlIpmiInvokeAutoDownloadReply(ipmiClient, handleSlots[2]);
	}
	return ret;
}

__attribute__((noinline)) int CheckoutBgdlClientHandle::StartTitleDownload(const void *param)
{
	IPMI::EventFlagInfo eventFlag;
	eventFlag.index = 0;
	eventFlag.bitPattern = 1;

	int ret = BgdlIpmiInvokeStartTitleDownloadAsync(ipmiClient, &handleSlots[2], &eventFlag,
							param);
	if (ret >= 0) {
		SceUInt32 outPattern;
		ret = ipmiClient->waitEventFlag(eventFlag.index, eventFlag.bitPattern, 5,
						&outPattern, NULL);
		if (ret >= 0)
			ret = BgdlIpmiInvokeTitleDownloadReply(ipmiClient, handleSlots[2]);
	}
	return ret;
}

int CheckoutBgdlCancelAll(void)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;
	return s_bgdlClient->CancelAll();
}

int CheckoutBgdlRegisterDownload(const void *req, void *outInfo, SceUInt32 *outTaskId)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL || outInfo == NULL)
		return CHECKOUT_BGDL_ERR_BAD_PARAM;
	return s_bgdlClient->RegisterDownload(req, outInfo, outTaskId);
}

__attribute__((noinline)) int CheckoutBgdlGetDispatcherState(
	SceUInt32 taskId, CheckoutBgdlDispatcherState *outState, int *outParam)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;
	if (outState == NULL)
		return CHECKOUT_BGDL_ERR_BAD_PARAM;
	if (outParam != NULL)
		return s_bgdlClient->GetDispatcherState(taskId, outState, outParam);
	sce_paf_memset(&s_dummyDispatcherParam, 0, sizeof(s_dummyDispatcherParam));
	return s_bgdlClient->GetDispatcherState(taskId, outState, &s_dummyDispatcherParam);
}

int CheckoutBgdlGetSpaceInfo(SceUInt32 type, void *outSpaceInfo)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;
	if (outSpaceInfo == NULL)
		return CHECKOUT_BGDL_ERR_BAD_PARAM;
	return s_bgdlClient->GetSpaceInfo(type, outSpaceInfo);
}

int CheckoutBgdlRequestFgdlTitle(const void *req, int *outParam)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;
	if (req == NULL || outParam == NULL)
		return CHECKOUT_BGDL_ERR_BAD_PARAM;
	int ret = s_bgdlClient->RequestFgdlTitle(req, outParam);
	if (ret == 1)
		return CheckoutBgdlWaitDispatcher(0xF7777777U, outParam);
	return ret;
}

int CheckoutBgdlStartAutoDownload(const void *param)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;
	if (param == NULL)
		return CHECKOUT_BGDL_ERR_BAD_PARAM;
	return s_bgdlClient->StartAutoDownload(param);
}

int CheckoutBgdlStartTitleDownload(const void *param)
{
	if (s_bgdlClient == NULL)
		return CHECKOUT_BGDL_ERR_NOT_INITIALIZED;
	if (param == NULL)
		return CHECKOUT_BGDL_ERR_BAD_PARAM;
	return s_bgdlClient->StartTitleDownload(param);
}

__attribute__((noinline)) int CheckoutBgdlWaitDispatcher(SceUInt32 taskId, int *outParam)
{
	CheckoutBgdlDispatcherState state;
	int ret;

	for (;;) {
		ret = CheckoutBgdlGetDispatcherState(taskId, &state, outParam);
		if (ret != 0) {
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			break;
		}
		if (state.status == 3) {
			ret = state.errorCode;
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			break;
		}
		if (state.status != 1 && state.status != 2) {
			ret = CHECKOUT_BGDL_ERR_DISPATCHER_ABORT;
			sce_paf_printf_dummy();
			sce_paf_printf_dummy();
			break;
		}
		paf::thread::Sleep(250);
	}
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	return ret;
}
