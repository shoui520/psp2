/*
 * nc_imps_nchk.cpp: SceNetCheckJob queue/runner, SceNetCtl/SceNpManager wrappers,
 * np_imps_utility_for_nchk_api / callbacks_for_nchk IPMI client, GameUpdateJob,
 * and SceShellSvc patch-check cache IPC client (0x8100271C..0x810033AB,
 * 0x8100AB30..0x8100AD39, 0x81034098..0x810340FD, 0x81037430..0x810375DF).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <libhttp.h>
#include <libssl.h>
#include <framework.h>
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <ipmi/client.h>
#include <ipmi_wrapper/ipmi_wrapper_client.h>
#include <shell_svc/shell_svc_client.h>
#include "nc_common.h"

/* IMPS utility error codes */
#define IMPS_UTIL_ERR_INTERNAL          -2141906175 /* 0x80551B01 */
#define IMPS_UTIL_ERR_INVALID_ARG       -2141906174 /* 0x80551B02 */
#define IMPS_UTIL_ERR_ALREADY_INIT      -2141906173 /* 0x80551B03 */
#define IMPS_UTIL_ERR_NOT_INIT          -2141906172 /* 0x80551B04 */
#define IMPS_UTIL_ERR_BUSY              -2141906169 /* 0x80551B07 */
#define IMPS_UTIL_ERR_NOT_REQUESTED     -2141906168 /* 0x80551B08 */
#define IMPS_UTIL_ERR_NO_MEMORY         -2141906167 /* 0x80551B09 */

/* Job queue busy / null errors */
#define NC_JOB_ERR_BUSY                 -2136014815 /* 0x80AF0021 */
#define NC_JOB_ERR_NULL                 -2136014714 /* 0x80AF0086 */

/* Registry key /CONFIG/NP/debug_upgradable */
#define REG_KEY_NP_DEBUG_UPGRADABLE     3225861     /* 0x00313905 */

/* SceShellSvc patch check IPMI method IDs */
#define SHELL_SVC_METHOD_PATCH_GET_ASYNC   0x00190000U
#define SHELL_SVC_METHOD_PATCH_GET_RESULT  0x00190001U
#define SHELL_SVC_METHOD_PATCH_SET_SYNC    0x00190002U
#define SHELL_SVC_PATCH_EVENT_ID           7

/* SceNpImpsUtil IPMI method IDs */
#define IMPS_METHOD_ENTER_ONLINE_ASYNC  589827U /* 0x90003 */
#define IMPS_METHOD_ENTER_ONLINE_RESULT 589828U /* 0x90004 */
#define IMPS_METHOD_CANCEL_ENTER_ONLINE 589829U /* 0x90005 */
#define IMPS_METHOD_CHECK_STATUS        589881U /* 0x90039 */

/* Layout must match game_update.cpp's GameUpdateCacheEntry */
struct GameUpdateCacheEntry {
	SceUInt64 networkTick;
	SceInt32 status;
	SceUInt32 flags;
};

/* =========================================================================
 * SceShellSvc patch-check cache IPC client (0x81037430..0x810375E0)
 * ========================================================================= */

static int shellSvcIpcGetPatchCacheAsync(IPMI::Client *client, int *outReqId,
					 IPMI::EventFlagInfo *evf, const char *titleId)
{
	IPMI::DataInfo inData;
	inData.pData = (void *)titleId;
	SceSize len = 0;
	if (titleId != NULL) {
		const char *p = titleId;
		while (*p != '\0') {
			++p;
			++len;
		}
	}
	inData.dataSize = len + 1;
	int ret = client->invokeAsyncMethod(SHELL_SVC_METHOD_PATCH_GET_ASYNC,
					    &inData, 1, outReqId, evf);
	return (ret == 0) ? 0 : ret;
}

static int shellSvcIpcGetPatchCacheResult(IPMI::Client *client, int reqId,
					  nc_dlg::GameUpdateCacheInfo *outEntry)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outEntry;
	outBuf.bufferSize = sizeof(*outEntry);
	outBuf.outSize = 0;
	int ret = client->tryGetResult(SHELL_SVC_METHOD_PATCH_GET_RESULT,
				       reqId, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

static int shellSvcIpcSetPatchCacheSync(IPMI::Client *client, const char *titleId,
					const GameUpdateCacheEntry *entry, int updateMask)
{
	int res = 0;
	int maskLocal = updateMask;
	SceSize len = 0;
	if (titleId != NULL) {
		const char *p = titleId;
		while (*p != '\0') {
			++p;
			++len;
		}
	}
	IPMI::DataInfo inData[3];
	inData[0].pData = &maskLocal;
	inData[0].dataSize = sizeof(maskLocal);
	inData[1].pData = (void *)titleId;
	inData[1].dataSize = len + 1;
	inData[2].pData = (void *)entry;
	inData[2].dataSize = sizeof(*entry);
	int ret = client->invokeSyncMethod(SHELL_SVC_METHOD_PATCH_SET_SYNC,
					   inData, 3, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

static int shellSvcGetPatchCheckCache(const char *titleId, nc_dlg::GameUpdateCacheInfo *outEntry)
{
	int reqId = -1;
	IPMI::EventFlagInfo evf;
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	SceShellSvc_A0B067AC(&evf, SHELL_SVC_PATCH_EVENT_ID);
	int ret = shellSvcIpcGetPatchCacheAsync(client, &reqId, &evf, titleId);
	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(SHELL_SVC_PATCH_EVENT_ID, NULL);
		if (ret == 0) {
			client = SceShellSvc_B31E7F1C();
			ret = shellSvcIpcGetPatchCacheResult(client, reqId, outEntry);
		}
	}
	return ret;
}

/* Called by donor TU vsh/app/shell/src/patch_chk_plugin/game_update.cpp (0x8103749C) */
int shellGameUpdateEnqueueCacheWrite(const char *titleId, const GameUpdateCacheEntry *entry,
				     int updateMask)
{
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return shellSvcIpcSetPatchCacheSync(client, titleId, entry, updateMask);
}

namespace nc_dlg {

/* 0x81034098: read cached patch check status (with debug_upgradable override) */
int GetGameUpdateCacheStatus(const char *titleId, GameUpdateCacheInfo *outEntry)
{
	if (outEntry == NULL)
		return NC_ERR_GAMEUPDATE_INVALID_ARG;

	int debugUpgradable = 0;
	int ret = sceRegMgrSystemParamGetInt(REG_KEY_NP_DEBUG_UPGRADABLE, &debugUpgradable);
	if (ret == 0 && debugUpgradable != 0) {
		outEntry->status = 2;
		outEntry->flags = 130;
		return 0;
	}

	GameUpdateCacheInfo tmp;
	ret = shellSvcGetPatchCheckCache(titleId, &tmp);
	outEntry->networkTick = tmp.networkTick;
	outEntry->status = tmp.status;
	outEntry->flags = tmp.flags;
	return ret;
}

/* =========================================================================
 * SceNetCheckJob queue & base jobs (0x8100271C..0x81002ACF)
 * ========================================================================= */

static paf::job::JobQueue *s_netCheckJobQueue = NULL;
static NetCheckResultCallback *s_netCheckJobCb = NULL;

static void jobMgrInitHook()
{
}

static void jobMgrTermHook()
{
}

void JobMgrCreate()
{
	s_netCheckJobQueue = new paf::job::JobQueue("SceNetCheckJob", NULL);
	jobMgrInitHook();
}

void JobMgrDestroy()
{
	jobMgrTermHook();
	if (s_netCheckJobCb != NULL) {
		delete s_netCheckJobCb;
		s_netCheckJobCb = NULL;
	}
	if (s_netCheckJobQueue != NULL) {
		if (s_netCheckJobQueue->NumItems() != 0) {
			s_netCheckJobQueue->CancelAllItems();
			s_netCheckJobQueue->WaitEmpty();
		}
		delete s_netCheckJobQueue;
		s_netCheckJobQueue = NULL;
	}
}

void JobMgrCancelAll()
{
	if (s_netCheckJobQueue != NULL)
		s_netCheckJobQueue->CancelAllItems();
}

void JobMgrEnqueue(NetCheckJobBase *job, NetCheckResultCallback *cb)
{
	s_netCheckJobCb = cb;
	if (job != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		if (s_netCheckJobQueue->NumItems() != 0) {
			NetCheckResultCallback *cur = s_netCheckJobCb;
			if (cur != NULL) {
				s_netCheckJobCb = NULL;
				cur->OnResult(NC_JOB_ERR_BUSY);
				delete cur;
			}
		} else {
			s_netCheckJobQueue->Enqueue(item);
		}
	} else if (cb != NULL) {
		s_netCheckJobCb = NULL;
		cb->OnResult(NC_JOB_ERR_NULL);
		delete cb;
	}
}

NetCheckJobBase::NetCheckJobBase()
	: paf::job::JobItem("SceNetCheckJob", NULL)
{
}

NetCheckJobBase::~NetCheckJobBase()
{
}

void NetCheckJobBase::Finish(int32_t result)
{
	if (IsCanceled())
		result = 1;
	int finalResult = OnFinishResult(result);
	NetCheckResultCallback *cb = s_netCheckJobCb;
	if (cb != NULL) {
		s_netCheckJobCb = NULL;
		cb->OnResult(finalResult);
		delete cb;
	}
}

void JobMgrEnqueueCancelable(NetCheckCancelableJobBase *job, NetCheckResultCallback *cb)
{
	JobMgrEnqueue(job, cb);
}

NetCheckCancelableJobBase::NetCheckCancelableJobBase()
	: NetCheckJobBase()
{
}

NetCheckCancelableJobBase::~NetCheckCancelableJobBase()
{
}

int32_t NetCheckCancelableJobBase::Run()
{
	return 0;
}

void NetCheckCancelableJobBase::Cancel()
{
	paf::job::JobItem::Cancel();
}

int32_t WaitNpInitJob::Run()
{
	int isReady = 0;
	int ret = -1;
	while (!IsCanceled()) {
		ret = GetNpAccountReady(&isReady);
		if (ret == 0 && isReady != 0) {
			ret = 0;
			break;
		}
		paf::thread::Sleep(60);
	}
	return ret;
}

int WaitNpInitJob::OnFinishResult(int result)
{
	return result;
}

/* =========================================================================
 * SceNetCtl / ScePspnetAdhoc / SceNpManager / SceHttp / SceSsl wrappers
 * (0x81002AD0..0x81002D70)
 * ========================================================================= */

void NetCtlCheckCallback()
{
	SceNetCtl_F081EFF9();
}

int NetCtlInitWrapper(void *cb, void *arg, int *cid)
{
	return SceNetCtl_5AD6CBE8(cb, arg, cid);
}

int NetCtlTermWrapper(int cid)
{
	return SceNetCtl_E99EE305(cid);
}

int NetCtlRegisterCallbackWrapper(void *cb, void *arg, int *cid)
{
	return SceNetCtl_A25FE027(cb, arg, cid);
}

int NetCtlUnregisterCallbackWrapper(int cid)
{
	return SceNetCtl_E63C100B(cid);
}

int NetCtlBindProcess(const void *profile)
{
	return SceNetCtl_54848654(profile);
}

int NetCtlAcquireMode(int mode)
{
	if ((mode & 1) != 0 || (mode & 2) != 0 || (mode & 3) != 0) {
		SceNetCtl_E4B3142E(mode);
		SceNetCtl_BC0563A0(mode);
	} else {
		SceNetCtl_E4B3142E(mode);
	}
	return 0;
}

int NetCtlConnectDefaultAdhoc()
{
	SceNetCtl_E4B3142E(1);
	SceNetCtl_BC0563A0(1);
	SceNetCtl_E4B3142E(2);
	SceNetCtl_BC0563A0(2);
	SceNetCtl_E4B3142E(3);
	SceNetCtl_BC0563A0(3);
	return SceNetCtl_C1677C65("SCE_PSP2_IBSS");
}

int NetCtlConnectAdhocSsid(const void *ssid)
{
	SceNetCtl_E4B3142E(1);
	SceNetCtl_BC0563A0(1);
	SceNetCtl_E4B3142E(2);
	SceNetCtl_BC0563A0(2);
	SceNetCtl_E4B3142E(3);
	SceNetCtl_BC0563A0(3);
	return SceNetCtl_C1677C65(ssid);
}

int NetCtlGetIfType(void *outVal) { return SceNetCtl_1581FABC(outVal); }
int NetCtlGetLinkState(void *outVal) { return SceNetCtl_6FFC4D4E(outVal); }
int NetCtlGetInetState(void *outVal, SceUInt32 timeout) { return SceNetCtl_D315EE4F(outVal, timeout); }
int NetCtlGetAdhocState() { return SceNetCtl_DD96DA85(); }
int NetCtlAdhocDisconnectWrapper() { return sceNetCtlAdhocDisconnect(); }
int NetCtlPspAdhocDisconnectWrapper() { return sceNetCtlAdhocDisconnect(); }
int NetCtlConnectInet(int eventType, int *outCode) { return SceNetCtl_300E8877(eventType, outCode); }
int NetCtlDisconnectInet(int eventType, int *outCode) { return SceNetCtl_AC00BA34(eventType, outCode); }
int NetCtlConnectPs3(int *outState) { return SceNetCtl_147B054C(outState); }
int NetCtlGetPs3State(int flag) { return SceNetCtl_CCF30B92(flag); }
int NetCtlGetAdhocSsid(int *outVal) { return SceNetCtl_C15740E9(outVal); }
int NetCtlAdhocGetInAddrWrapper(void *inAddr) { return sceNetCtlAdhocGetInAddr((SceNetInAddr *)inAddr); }
int NetCtlConnectPspAdhoc(const void *ssidList, int count) { return SceNetCtl_6A56FC3A(ssidList, count); }
int NetCtlJoinPspAdhoc(void *outInfo) { return SceNetCtl_27932A1B(outInfo); }

int NetCtlReleaseMode(int mode)
{
	if ((mode & 1) != 0 || (mode & 2) != 0 || (mode & 3) != 0) {
		SceNetCtl_8E379B9C(mode);
		SceNetCtl_AB1462C5(mode);
	} else {
		SceNetCtl_8E379B9C(mode);
	}
	return 0;
}

void RequestGameCacheInfoRefresh()
{
	SceNetCtl_21AD7A46();
}

int GetNetCtlLastPatchTick(SceUInt64 *outTick)
{
	return SceNetCtl_2B34DCCE(outTick);
}

int PspnetAdhocBuildSsid(const void *groupName, void *dst, SceSize len)
{
	sce_paf_memset(dst, 0, len);
	return ScePspnetAdhoc_F87F9518(groupName, dst, len);
}

int NetCtlBuildAdhocSsid(const void *commId, void *dst, SceSize len)
{
	sce_paf_memset(dst, 0, len);
	return SceNetCtl_FFDC123A(commId, dst, len);
}

int NetCtlGetWifiPowerSave()
{
	return SceNetCtl_9D96400C();
}

void PatchCacheCheckTick()
{
	SceNpManager_997CD5A7();
}

int GetNpAccountReady(int *outReady)
{
	return SceNpManager_B24FC028(outReady);
}

int CheckNpStatus()
{
	return SceNpManager_A775A452();
}

/* =========================================================================
 * np_imps_utility_for_nchk_api & callbacks_for_nchk
 * (0x81002CAC..0x810033AB, 0x8100AB30..0x8100AC0B)
 * ========================================================================= */

struct ImpsInitParam {
	void *(*allocFn)(SceSize size);
	void (*freeFn)(void *ptr);
	int isShellMode;
};

static int impsInitInternal(const ImpsInitParam *param);
static int impsTermInternal();
static void impsPollTickInternal();
static int impsEnterOnlineAsyncInternal(void (*cb)(void *), void *arg);
static int impsGetEnterOnlineResultInternal(int *outResult);
static int impsCancelEnterOnlineInternal();
static int impsCheckStatusInternal(SceUInt8 *outStatus);
static int impsEnterOnlineSyncInternal();

int ImpsInitForNetCheck()
{
	ImpsInitParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.allocFn = sce_paf_malloc;
	param.freeFn = sce_paf_free;
	param.isShellMode = (paf::Framework::Instance()->GetMode() == 5) ? 1 : 0;
	return impsInitInternal(&param);
}

int ImpsTermWrapper()
{
	return impsTermInternal();
}

int ImpsEnterOnlineAsyncWrapper(void (*cb)(void *), void *arg)
{
	return impsEnterOnlineAsyncInternal(cb, arg);
}

int ImpsGetEnterOnlineResultWrapper(int *outResult)
{
	return impsGetEnterOnlineResultInternal(outResult);
}

int ImpsCancelEnterOnlineWrapper()
{
	return impsCancelEnterOnlineInternal();
}

void ImpsPollTickWrapper()
{
	impsPollTickInternal();
}

int ImpsCheckStatusWrapper(SceUInt8 *outStatus)
{
	return impsCheckStatusInternal(outStatus);
}

int ImpsEnterOnlineSyncWrapper()
{
	return impsEnterOnlineSyncInternal();
}

int GetNpSigninState(int *outState)
{
	return SceNpManager_44DF26F5(outState);
}

int GetHttpMemPoolStats(void *stats)
{
	return sceHttpGetMemoryPoolStats((SceHttpMemoryPoolStats *)stats);
}

int GetSslMemPoolStats(void *stats)
{
	return sceSslGetMemoryPoolStats((SceSslMemoryPoolStats *)stats);
}

bool IsParentalControlDebugEnabled()
{
	return SceNpCommon_BBC13621() != 0;
}

int GetNpAccountRegion(void *countryCode, int *langCode)
{
	return sceNpManagerGetAccountRegion(countryCode, langCode);
}

int GetNpContentRatingFlag(int *isRestricted, int *age)
{
	return sceNpManagerGetContentRatingFlag(isRestricted, age);
}

static bool s_impsInitialized = false;
static void *(*s_impsAllocFn)(SceSize) = NULL;
static void (*s_impsFreeFn)(void *) = NULL;
static SceUID s_impsMutex = 0;
static void *s_impsClientBuf = NULL;
static IpmiWrapper::Client *s_impsClient = NULL;
static void (*s_impsEnterOnlineCb)(void *) = NULL;
static void *s_impsEnterOnlineArg = NULL;
static int s_impsAsyncReqId = -1;

static const char kAssertFmt[] = "## ASSERTION FAILURE in %s(%d): %s() \n";
static const char kImpsApiFile[] =
	"W:\\Build\\J01509657\\vsh\\app\\common\\src\\np\\impsutility\\np_imps_utility_for_nchk_api.cpp";
static const char kImpsCbFile[] =
	"W:\\Build\\J01509657\\vsh\\app\\common\\src\\np\\impsutility\\callbacks_for_nchk.cpp";

static void impsDummyCompleteCb(void *arg)
{
	(void)arg;
}

static int callbackOnCompleteToEnterOnline(SceUInt32 index, void *pArg)
{
	(void)pArg;
	if (index != 0) {
		sceClibPrintf(kAssertFmt, kImpsCbFile, 26, "callbackOnCompleteToEnterOnline");
		*(volatile int *)0 = 0;
	}
	if (sceKernelLockMutex(s_impsMutex, 1, NULL) != 0) {
		sceClibPrintf(kAssertFmt, kImpsCbFile, 33, "callbackOnCompleteToEnterOnline");
		*(volatile int *)0 = 0;
	}
	void *cbArg = NULL;
	void (*cbFn)(void *) = NULL;
	if (s_impsEnterOnlineCb != NULL) {
		cbArg = s_impsEnterOnlineArg;
		cbFn = s_impsEnterOnlineCb;
		s_impsEnterOnlineCb = NULL;
		s_impsEnterOnlineArg = NULL;
	}
	if (sceKernelUnlockMutex(s_impsMutex, 1) != 0) {
		sceClibPrintf(kAssertFmt, kImpsCbFile, 43, "callbackOnCompleteToEnterOnline");
		*(volatile int *)0 = 0;
	}
	if (cbFn != NULL)
		cbFn(cbArg);
	return 0;
}

static int impsRegisterCallbacks(IpmiWrapper::Client *client)
{
	return client->registerCallback(0, callbackOnCompleteToEnterOnline, NULL);
}

static int impsUnregisterCallbacks(IpmiWrapper::Client *client)
{
	return client->unregisterCallback(0);
}

static int impsIpcEnterOnlineAsync(IPMI::Client *client, int *outReqId,
				   IPMI::EventFlagInfo *evf, SceUInt8 flag)
{
	SceUInt8 localFlag = flag;
	IPMI::DataInfo inData;
	inData.pData = &localFlag;
	inData.dataSize = sizeof(localFlag);
	int ret = client->invokeAsyncMethod(IMPS_METHOD_ENTER_ONLINE_ASYNC,
					    &inData, 1, outReqId, evf);
	return (ret == 0) ? 0 : ret;
}

static int impsIpcGetEnterOnlineResult(IPMI::Client *client, int reqId, int *outResult)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outResult;
	outBuf.bufferSize = sizeof(*outResult);
	outBuf.outSize = 0;
	int ret = client->tryGetResult(IMPS_METHOD_ENTER_ONLINE_RESULT,
				       reqId, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

static int impsIpcCancelEnterOnline(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(IMPS_METHOD_CANCEL_ENTER_ONLINE,
					   NULL, 0, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

static int impsIpcCheckStatus(IPMI::Client *client, SceUInt8 *outStatus)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outStatus;
	outBuf.bufferSize = 1;
	outBuf.outSize = 0;
	int ret = client->invokeSyncMethod(IMPS_METHOD_CHECK_STATUS,
					   NULL, 0, &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

static int impsInitInternal(const ImpsInitParam *param)
{
	IpmiWrapper::Client::Config cfg;
	if (param == NULL || param->allocFn == NULL || param->freeFn == NULL)
		return IMPS_UTIL_ERR_INVALID_ARG;

	s_impsAllocFn = param->allocFn;
	s_impsFreeFn = param->freeFn;
	if (s_impsInitialized) {
		s_impsAllocFn = NULL;
		s_impsFreeFn = NULL;
		return IMPS_UTIL_ERR_ALREADY_INIT;
	}

	SceUID mtx = sceKernelCreateMutex("SceNpImpsUtilitySystemForNetCheckMutex",
					  0x2000U, 0, NULL);
	if (mtx < 0) {
		s_impsAllocFn = NULL;
		s_impsFreeFn = NULL;
		return mtx;
	}
	s_impsMutex = mtx;

	sceClibStrncpy(cfg.name, "SceNpImpsUtil", sizeof(cfg.name));
	cfg.callbackCount = 1;
	cfg.msgQueueCount = 0;
	cfg.budget = (param->isShellMode == 1) ? 3 : 2;

	if (s_impsClientBuf != NULL) {
		sceClibPrintf(kAssertFmt, kImpsApiFile, 65, "create_ipmi_wrapper_client");
		*(volatile int *)0 = 0;
	}

	SceSize bufSize = IpmiWrapper::Client::getBufferSize(&cfg);
	s_impsClientBuf = s_impsAllocFn(bufSize);
	int ret;
	if (s_impsClientBuf != NULL) {
		ret = IpmiWrapper::Client::create(&s_impsClient, &cfg, s_impsClientBuf);
		if (ret < 0) {
			s_impsFreeFn(s_impsClientBuf);
			s_impsClientBuf = NULL;
		} else {
			ret = 0;
		}
	} else {
		ret = IMPS_UTIL_ERR_NO_MEMORY;
	}

	if (ret >= 0) {
		ret = s_impsClient->connect();
		if (ret >= 0) {
			ret = impsRegisterCallbacks(s_impsClient);
			if (ret >= 0) {
				if (s_impsClient->getClient() != NULL) {
					s_impsInitialized = true;
					return 0;
				}
				ret = IMPS_UTIL_ERR_INTERNAL;
				impsUnregisterCallbacks(s_impsClient);
			}
			s_impsClient->disconnect();
		}
		s_impsClient->destroy();
		s_impsClient = NULL;
		s_impsFreeFn(s_impsClientBuf);
		s_impsClientBuf = NULL;
	}

	sceKernelDeleteMutex(s_impsMutex);
	s_impsAllocFn = NULL;
	s_impsFreeFn = NULL;
	return ret;
}

static int impsTermInternal()
{
	if (!s_impsInitialized)
		return IMPS_UTIL_ERR_NOT_INIT;

	impsUnregisterCallbacks(s_impsClient);
	s_impsClient->disconnect();
	s_impsClient->destroy();
	s_impsClient = NULL;
	s_impsFreeFn(s_impsClientBuf);
	s_impsClientBuf = NULL;
	sceKernelDeleteMutex(s_impsMutex);
	s_impsMutex = 0;
	s_impsInitialized = false;
	s_impsClient = NULL;
	return 0;
}

static void impsPollTickInternal()
{
	if (s_impsInitialized)
		s_impsClient->checkCallback(0);
}

static int impsEnterOnlineAsyncInternal(void (*cb)(void *), void *arg)
{
	if (!s_impsInitialized)
		return IMPS_UTIL_ERR_NOT_INIT;
	if (s_impsAsyncReqId != -1)
		return IMPS_UTIL_ERR_BUSY;

	IPMI::Client *ipmi = s_impsClient->getClient();
	if (ipmi == NULL)
		return IMPS_UTIL_ERR_INTERNAL;

	int ret = sceKernelLockMutex(s_impsMutex, 1, NULL);
	if (ret < 0)
		return ret;

	s_impsEnterOnlineCb = cb;
	s_impsEnterOnlineArg = arg;
	ret = sceKernelUnlockMutex(s_impsMutex, 1);
	if (ret < 0)
		return ret;

	return impsIpcEnterOnlineAsync(ipmi, &s_impsAsyncReqId, NULL, 0);
}

static int impsGetEnterOnlineResultInternal(int *outResult)
{
	if (!s_impsInitialized)
		return IMPS_UTIL_ERR_NOT_INIT;
	if (outResult == NULL)
		return IMPS_UTIL_ERR_INVALID_ARG;
	if (s_impsAsyncReqId == -1)
		return IMPS_UTIL_ERR_NOT_REQUESTED;

	IPMI::Client *ipmi = s_impsClient->getClient();
	int ret = impsIpcGetEnterOnlineResult(ipmi, s_impsAsyncReqId, outResult);
	s_impsAsyncReqId = -1;
	return ret;
}

static int impsCancelEnterOnlineInternal()
{
	if (!s_impsInitialized)
		return IMPS_UTIL_ERR_NOT_INIT;
	IPMI::Client *ipmi = s_impsClient->getClient();
	if (ipmi == NULL)
		return IMPS_UTIL_ERR_INTERNAL;
	return impsIpcCancelEnterOnline(ipmi);
}

static int impsCheckStatusInternal(SceUInt8 *outStatus)
{
	if (outStatus == NULL)
		return IMPS_UTIL_ERR_INVALID_ARG;
	if (!s_impsInitialized)
		return IMPS_UTIL_ERR_NOT_INIT;
	IPMI::Client *ipmi = s_impsClient->getClient();
	if (ipmi == NULL)
		return IMPS_UTIL_ERR_INTERNAL;
	return impsIpcCheckStatus(ipmi, outStatus);
}

static int impsEnterOnlineSyncInternal()
{
	if (!s_impsInitialized)
		return IMPS_UTIL_ERR_NOT_INIT;

	IPMI::Client *ipmi = s_impsClient->getClient();
	if (ipmi == NULL)
		return IMPS_UTIL_ERR_INTERNAL;

	int ret = sceKernelLockMutex(s_impsMutex, 1, NULL);
	if (ret < 0)
		return ret;
	s_impsEnterOnlineCb = impsDummyCompleteCb;
	s_impsEnterOnlineArg = NULL;
	ret = sceKernelUnlockMutex(s_impsMutex, 1);
	if (ret < 0)
		return ret;

	ret = impsIpcEnterOnlineAsync(ipmi, &s_impsAsyncReqId, NULL, 1);
	if (ret < 0)
		return ret;

	SceUInt32 timeout = 10000000U;
	ret = ipmi->waitEventFlag(0, 1, 4, NULL, &timeout);
	if (ret < 0)
		return ret;

	int outRes = 0;
	IPMI::Client *ipmi2 = s_impsClient->getClient();
	ret = impsIpcGetEnterOnlineResult(ipmi2, s_impsAsyncReqId, &outRes);
	s_impsAsyncReqId = -1;
	return (ret >= 0) ? outRes : ret;
}

/* =========================================================================
 * GameUpdateJob (0x8100AC0C..0x8100AD39)
 * ========================================================================= */

struct AppMgrStatusBuf {
	SceUInt32 header[3];
	char titleId[116];
};

GameUpdateJob::GameUpdateJob(CallbackFn cb, void *userData)
	: paf::job::JobItem("GameUpdateJob", NULL),
	  m_userData(userData),
	  m_callback(cb)
{
}

GameUpdateJob::~GameUpdateJob()
{
	m_callback = NULL;
	m_userData = NULL;
}

int32_t GameUpdateJob::Run()
{
	sce_paf_memset(&m_cacheInfo, 0, sizeof(m_cacheInfo));
	AppMgrStatusBuf appStatus;
	sce_paf_memset(&appStatus, 0, sizeof(appStatus));
	int ret = sceAppMgrGetStatusByName(NULL, &appStatus);
	if (ret == 0)
		ret = GetGameUpdateCacheStatus(appStatus.titleId, &m_cacheInfo);
	return ret;
}

void GameUpdateJob::Finish(int32_t result)
{
	if (m_callback != NULL)
		m_callback(result, m_cacheInfo, m_userData);
}

} /* namespace nc_dlg */
