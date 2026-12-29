/*
 * SceMtpClient public API: lifecycle, async Begin/End operations, SendData/RecvData,
 * synchronous operations, BgCopy interface, and status observer thread
 * (0x8100007C..0x810038BB, 0x81007CDC..0x810085AB).
 */
#include <std/string>
#include "mtp_client_internal.h"

#define MTP_DATA_PHASE_OK		8193
#define MTP_DATA_PHASE_ERROR		8194
#define MTP_SERVICE_ERROR_PAUSED	((int)0x80540046)
#define MTP_SERVICE_ERROR_NO_THUMBNAIL	((int)0x8054003F)
#define MTP_SERVICE_ERROR_NOT_EXIST	((int)0x80540025)
#define MTP_HTTP_REMAP_ERROR		((int)0x804101A3)

/* a copy the background copy service is asked for or told about (av_content_handler's names) */
struct MtpBgCopyTaskReq {
	int type;			/* the kind of content */
	SceUInt64 size;			/* bytes left to copy */
	int status;			/* an error to report, else 0 */
	paf::string name;
	int progress;			/* in tenths */
	int doneCount;
	int totalCount;
	int remainingTime;
};

/* the copy the background copy service runs */
struct MtpBgCopyTaskInfo {
	int type;
	paf::string path;		/* the folder its contents go to */
};

/* what the background copy service is told about the copy it runs (host_collabo's names) */
struct MtpBgCopySetInfo {
	int status;
	paf::string path;
	int progress;
	int copiedCount;
	int totalCount;
	int remainingTime;
};

#ifndef MTP_CLIENT_EXTERNAL_LIFECYCLE
static int observerThreadEntry(SceSize args, void *argp);

/* 0x8100007C */
static __attribute__((noinline)) int finalizeClient(MtpClient *self)
{
	self->m_observerRunning = 0;

	if (self->m_client->disconnect() != 0)
		self->m_client->terminateConnection();
	self->m_client->destroy();

	self->m_callbackClient->disconnect();
	self->m_callbackClient->destroy();

	if (self->m_observerThread != -1) {
		int ret = sceKernelWaitThreadEnd(self->m_observerThread, NULL, NULL);
		if (ret < 0)
			sceClibPrintf("[MTP %s] Error %s(%u): failed sceKernelWaitThreadEnd 0x%x",
				      "CLIENT", "finalizeClient", 326, ret);
		ret = sceKernelDeleteThread(self->m_observerThread);
		if (ret < 0)
			sceClibPrintf("[MTP %s] Error %s(%u): failed sceKernelDeleteThread 0x%x",
				      "CLIENT", "finalizeClient", 330, ret);
		self->m_observerThread = -1;
		self->m_listeners[0] = NULL;
	}

	sce_paf_free(self->m_client);
	self->m_client = NULL;
	sce_paf_free(self->m_callbackClient);
	self->m_callbackClient = NULL;
	self->m_session = -1;
	return 0;
}

/* 0x81000142 */
extern "C" int SceMtpClient_8313A28C(MtpClient *self)
{
	if (self->m_client == NULL || self->m_callbackClient == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	mtpRpcDisableNotify(self->m_client);
	mtpRpcDisableNotify(self->m_callbackClient);
	self->m_contexts.Finalize();
	return finalizeClient(self);
}

#ifdef MTP_CLIENT_DATA2
/* backup_restore's copy is the destructor of its global client */
MtpClient::~MtpClient()
{
	if (m_client != NULL && m_callbackClient != NULL) {
		mtpRpcDisableNotify(m_client);
		mtpRpcDisableNotify(m_callbackClient);
		m_contexts.Finalize();
		::finalizeClient(this);
	}
}
#else
/* 0x81000172 */
extern "C" MtpClient *SceMtpClient_90A60690(MtpClient *self)
{
	if (self->m_client != NULL && self->m_callbackClient != NULL) {
		mtpRpcDisableNotify(self->m_client);
		mtpRpcDisableNotify(self->m_callbackClient);
		self->m_contexts.Finalize();
		finalizeClient(self);
	}
	self->m_requests.~map();
	self->m_contexts.~MtpClientContextMgr();
	return self;
}
#endif

/* 0x810001C0 */
static __attribute__((noinline)) int initializeClient(MtpClient *self,
						      IPMI::Client **outClient,
						      IPMI::Client::Config config)
{
	if (outClient == NULL)
		return MTP_SERVICE_ERROR_INVAL;
	if (*outClient != NULL)
		return MTP_SERVICE_ERROR_ALREADY;

	IPMI::Client *client = NULL;
	SceSize bufSize = IPMI::Client::getBufferSize(&config);
	void *mem = sce_paf_malloc(bufSize);
	if (mem == NULL) {
		sceClibPrintf("[MTP %s] Error %s(%u): no memory\n",
			      "CLIENT", "initializeClient", 211);
		return MTP_SERVICE_ERROR_NOMEM;
	}

	int ret = IPMI::Client::create(&client, &config, self, mem);
	if (ret != 0) {
		sce_paf_free(mem);
		return ret;
	}

	int serverResult = 0;
	ret = client->connect(NULL, 0, &serverResult);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): Connect failed: 0x%x\n",
			      "CLIENT", "initializeClient", 224, ret);
		client->destroy();
		sce_paf_free(mem);
		return ret;
	}

	*outClient = client;
	if (serverResult != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): ServerResult: 0x%x\n",
			      "CLIENT", "initializeClient", 233, serverResult);
		finalizeClient(self);
		return serverResult;
	}
	return 0;
}

/* 0x810002E0 */
static __attribute__((noinline)) int initClientConfig(MtpClient *self,
						      IPMI::Client::Config *config,
						      int isCallback)
{
	(void)self;
	if (config == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	if (isCallback != 0) {
		sce_paf_strncpy(config->serviceName, "SceMtpServiceCa", 16);
	} else {
		sce_paf_strncpy(config->serviceName, "SceMtpService", 16);
		config->maxSyncCallInSize += 0x10000U;
		config->maxSyncCallOutSize += 0x10000U;
		config->asyncCallCount = 3;
		config->maxAsyncCallInSize += 0x10000U;
		config->maxAsyncCallOutSize += 0x10000U;
	}
	config->eventFlagCount = 3;
	config->msgQueueCount = 2;
	config->budget = 2;
	config->msgQueueBufferSize[0] = 256;
	config->msgQueueBufferSize[1] = 40960;
	return 0;
}

/* the status observer started */
static inline int startObserver(MtpClient *self)
{
	SceKernelThreadOptParam opt;
	MtpClient *arg;
	SceUID thid;
	int ret;

	sce_paf_memset(&opt, 0, 8U);
	thid = sceKernelCreateThread("SceMtpStatusObserver", observerThreadEntry, 89, 0x8000U, 0, 0, &opt);
	if (thid < 0) {
		finalizeClient(self);
		return MTP_SERVICE_ERROR_FATAL;
	}
	self->m_observerThread = thid;
	self->m_observerRunning = 1;
	arg = self;
	ret = 0;
	if (sceKernelStartThread(thid, 4U, &arg) < 0) {
		sceKernelDeleteThread(self->m_observerThread);
		self->m_observerThread = -1;
		finalizeClient(self);
		ret = MTP_SERVICE_ERROR_FATAL;
	}
	return ret;
}

/* 0x81000354 */
extern "C" int SceMtpClient_99E4CEED(MtpClient *self)
{
	IPMI::Client::Config mainCfg;
	int ret = initClientConfig(self, &mainCfg, 0);
	if (ret < 0)
		return ret;

	ret = initializeClient(self, &self->m_client, mainCfg);
	if (ret < 0)
		return ret;

	IPMI::Client::Config cbCfg;
	ret = initClientConfig(self, &cbCfg, 1);
	if (ret < 0)
		return ret;

	ret = initializeClient(self, &self->m_callbackClient, cbCfg);
	if (ret < 0)
		return ret;

	ret = startObserver(self);
	if (ret < 0)
		return ret;

	ret = self->m_contexts.Initialize(1, 2);
	if (ret < 0) {
		finalizeClient(self);
		return ret;
	}

	ret = mtpRpcGetSessionId(self->m_client, &self->m_session);
	if (ret < 0) {
		self->m_contexts.Finalize();
		finalizeClient(self);
		return ret;
	}

	int cbSession = 0;
	ret = mtpRpcGetSessionId(self->m_callbackClient, &cbSession);
	if (ret < 0) {
		self->m_contexts.Finalize();
		finalizeClient(self);
	}
	return ret;
}
#endif

/* 0x810006CA */
extern "C" int SceMtpClient_C15D8AAB(MtpClient *self, void *listener)
{
	if (listener == NULL)
		return MTP_SERVICE_ERROR_INVAL;
	if (self->m_listeners[0] != NULL)
		return MTP_SERVICE_ERROR_ALREADY;
	self->m_listeners[0] = static_cast<MtpClientEventListener *>(listener);
	return 0;
}

/* 0x810006EC */
extern "C" int SceMtpClient_D0C57E1A(MtpClient *self)
{
	if (self->m_listeners[0] == NULL)
		return MTP_SERVICE_ERROR_ALREADY;
	self->m_listeners[0] = NULL;
	return 0;
}

/* 0x81000702 */
extern "C" int SceMtpClient_B59EF409(MtpClient *self, int parentOhfi, int sortType, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetNumOfObject(self->m_client, &reqId, &ev, parentOhfi, sortType);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetNumOfObject failed: 0x%x\n",
			      "CLIENT", "BeginGetNumOfObject", 389, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x810007B4 */
extern "C" int SceMtpClient_91EE6358(MtpClient *self, int handle, int *outCount)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	int count = 0;
	ret = mtpRpcEndGetNumOfObject(self->m_client, reqId, &count);
	if (ret >= 0) {
		self->m_contexts.Delete(handle);
		if (outCount != NULL)
			*outCount = count;
		return ret;
	}
	if (ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetNumOfObject failed: 0x%x\n",
			      "CLIENT", "EndGetNumOfObject", 418, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x8100086C */
extern "C" int SceMtpClient_D560E789(MtpClient *self, int parentOhfi, int index, int count, int sortType,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetObjectMetadata(self->m_client, &reqId, &ev, parentOhfi, index, count, sortType);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
		self->m_ended = 0;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetObjectMetadata failed: 0x%x\n",
			      "CLIENT", "BeginGetObjectMetadata", 453, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x8100092C */
extern "C" int SceMtpClient_041DE727(MtpClient *self, int handle, int result)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId;
	int ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;

	self->m_ended = 1;
	return mtpRpcSetDataPhaseResult(self->m_client, reqId, result);
}

/* 0x81000980 */
extern "C" int SceMtpClient_76323C27(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndGetObjectMetadata(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetObjectMetadata failed: 0x%x\n",
			      "CLIENT", "EndGetObjectMetadata", 485, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81000A46 */
extern "C" int SceMtpClient_5D58CAC8(MtpClient *self, int ohfi, const char *path, int pathSize,
				     int *outHandle, const char *name, int resume)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	if (name != NULL)
		ret = mtpRpcBeginImportObject(self->m_client, &reqId, &ev, ohfi, path, pathSize, name, resume);
	else
		ret = mtpRpcBeginImportObject(self->m_client, &reqId, &ev, ohfi, path, pathSize, "", resume);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginImportObject failed: 0x%x\n",
			      "CLIENT", "BeginImportObject", 521, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81000B34 */
extern "C" int SceMtpClient_5A91E79A(MtpClient *self, int handle, SceUInt64 *outOhfi)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	SceUInt64 ohfi = 0;
	ret = mtpRpcEndImportObject(self->m_client, reqId, &ohfi);
	if (ret >= 0) {
		self->m_contexts.Delete(handle);
		if (outOhfi != NULL)
			*outOhfi = ohfi;
		return ret;
	}
	if (ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndImportObject failed: 0x%x\n",
			      "CLIENT", "EndImportObject", 551, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81000BF6 */
extern "C" int SceMtpClient_4CFAD42B(MtpClient *self, SceUInt64 ohfi, int destination, int option,
				     int *outHandle, int check)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginExportObjectWithCheck(self->m_client, &reqId, &ev, ohfi, destination, option, check);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginExportObjectWithCheck failed: 0x%x\n",
			      "CLIENT", "BeginExportObjectWithCheck", 586, ret);
		self->m_contexts.Delete(handle);
		return ret;
	}
	self->m_contexts.Set(handle, reqId);
	*outHandle = handle;
	return ret;
}

/* 0x81000CBE */
extern "C" int SceMtpClient_7146806F(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndExportObject(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_PAUSED && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndExportObject failed: 0x%x\n",
			      "CLIENT", "EndExportObject", 617, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81000D66 */
extern "C" int SceMtpClient_48C9F280(MtpClient *self, const char *name, int nameSize, int parentOhfi,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginCreateHostDir(self->m_client, &reqId, &ev, name, nameSize, parentOhfi);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginCreateHostDir failed: 0x%x\n",
			      "CLIENT", "BeginCreateHostDir", 647, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81000E24 */
extern "C" int SceMtpClient_302DD6F9(MtpClient *self, int handle, int *outOhfi)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	int ohfi = 0;
	ret = mtpRpcEndCreateHostDir(self->m_client, reqId, &ohfi);
	if (ret >= 0) {
		self->m_contexts.Delete(handle);
		if (outOhfi != NULL)
			*outOhfi = ohfi;
		return ret;
	}
	if (ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndCreateHostDir failed: 0x%x\n",
			      "CLIENT", "EndCreateHostDir", 676, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81000EDC */
extern "C" int SceMtpClient_5F67E346(MtpClient *self, const char *name, int nameSize, int ohfi,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginRenameHostDir(self->m_client, &reqId, &ev, name, nameSize, ohfi);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginRenameHostDir failed: 0x%x\n",
			      "CLIENT", "BeginRenameHostDir", 710, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81000F9A */
extern "C" int SceMtpClient_8BEA9700(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndRenameHostDir(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndRenameHostDir failed: 0x%x\n",
			      "CLIENT", "EndRenameHostDir", 738, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001038 */
extern "C" int SceMtpClient_009B1959(MtpClient *self, int ohfi, int parentOhfi, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginMoveHostDir(self->m_client, &reqId, &ev, ohfi, parentOhfi);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginMoveHostDir failed: 0x%x\n",
			      "CLIENT", "BeginMoveHostDir", 768, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x810010EA */
extern "C" int SceMtpClient_56159D40(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndMoveHostDir(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndMoveHostDir failed: 0x%x\n",
			      "CLIENT", "EndMoveHostDir", 796, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001188 */
extern "C" int SceMtpClient_25FA91E0(MtpClient *self, const char *name, int nameSize, int parentOhfi,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginCreateHostFile(self->m_client, &reqId, &ev, name, nameSize, parentOhfi);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginCreateHostFile failed: 0x%x\n",
			      "CLIENT", "BeginCreateHostFile", 826, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81001246 */
extern "C" int SceMtpClient_A17E7303(MtpClient *self, int handle, int *outOhfi)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	int ohfi = 0;
	ret = mtpRpcEndCreateHostFile(self->m_client, reqId, &ohfi);
	if (ret >= 0) {
		self->m_contexts.Delete(handle);
		if (outOhfi != NULL)
			*outOhfi = ohfi;
		return ret;
	}
	if (ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndCreateHostFile failed: 0x%x\n",
			      "CLIENT", "EndCreateHostFile", 855, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x810012FE */
extern "C" int SceMtpClient_A1567EB4(MtpClient *self, int ohfi, int thumbnailType, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetObjectThumbnail(self->m_client, &reqId, &ev, ohfi, thumbnailType);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
		self->m_ended = 0;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetObjectThumbnail failed: 0x%x\n",
			      "CLIENT", "BeginGetObjectThumbnail", 889, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x810013B4 */
extern "C" int SceMtpClient_E8592D2B(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndGetObjectThumbnail(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_NO_THUMBNAIL && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetObjectThumbnail failed: 0x%x\n",
			      "CLIENT", "EndGetObjectThumbnail", 922, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001484 */
extern "C" int SceMtpClient_BD00B140(MtpClient *self, int parentOhfi, const char *name, int nameSize,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetObjectStatus2(self->m_client, &reqId, &ev, parentOhfi, name, nameSize);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
		self->m_ended = 0;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetObjectStatus2 failed: 0x%x\n",
			      "CLIENT", "BeginGetObjectStatus", 952, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81001546 */
extern "C" int SceMtpClient_38855715(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndGetObjectStatus(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetObjectStatus failed: 0x%x\n",
			      "CLIENT", "EndGetObjectStatus", 983, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x8100160C */
extern "C" int SceMtpClient_13F702BF(MtpClient *self, int ohfi, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginDeleteObject(self->m_client, &reqId, &ev, ohfi);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginDeleteObject failed: 0x%x\n",
			      "CLIENT", "BeginDeleteObject", 1013, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x810016BA */
extern "C" int SceMtpClient_F7AC9BB2(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndDeleteObject(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndDeleteObject failed: 0x%x\n",
			      "CLIENT", "EndDeleteObject", 1041, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001758 */
extern "C" int SceMtpClient_ED1009CB(MtpClient *self, const char *url, SceSize size,
				     SceInt64 offset, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginHttpGetDataWithUrl(self->m_client, &reqId, &ev, url, size, offset);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
		self->m_ended = 0;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginHttpGetDataWithUrl failed: 0x%x\n",
			      "CLIENT", "BeginHttpGetDataWithUrl", 1071, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81001820 */
extern "C" int SceMtpClient_9BE13016(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndHttpGetDataWithUrl(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED) {
		sceClibPrintf("[MTP %s] Error %s(%u): EndHttpGetDataWithUrl failed: 0x%x\n",
			      "CLIENT", "EndHttpGetDataWithUrl", 1102, ret);
		if (ret == MTP_SERVICE_ERROR_INCOMPLETE_TRANSFER || ret == MTP_SERVICE_ERROR_HOST_DISCONNECTED)
			ret = MTP_HTTP_REMAP_ERROR;
	}
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001902 */
extern "C" int SceMtpClient_9FBD0560(MtpClient *self, const char *url, int urlSize, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginHttpGetPropertyWithUrl(self->m_client, &reqId, &ev, url, urlSize);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginHttpGetPropertyWithUrl failed: 0x%x\n",
			      "CLIENT", "BeginHttpGetPropertyWithUrl", 1136, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x810019B4 */
extern "C" int SceMtpClient_6053FA22(MtpClient *self, int handle, void *out8, void *out16)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndHttpGetPropertyWithUrl(self->m_client, reqId, out8, out16);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndHttpGetPropertyWithUrl failed: 0x%x\n",
			      "CLIENT", "EndHttpGetPropertyWithUrl", 1166, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001A62 */
extern "C" int SceMtpClient_3BD81AD9(MtpClient *self, int settingType, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetSystemSetting(self->m_client, &reqId, &ev, settingType);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
		self->m_ended = 0;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetSystemSetting failed: 0x%x\n",
			      "CLIENT", "BeginGetSystemSetting", 1196, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81001B14 */
extern "C" int SceMtpClient_F68A4C8D(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndGetSystemSetting(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetSystemSetting failed: 0x%x\n",
			      "CLIENT", "EndGetSystemSetting", 1227, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001BDA */
extern "C" int SceMtpClient_CBA778A1(MtpClient *self, int settingType, int size, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginSetSystemSetting(self->m_client, &reqId, &ev, settingType, size);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginSetSystemSetting failed: 0x%x\n",
			      "CLIENT", "BeginSetSystemSetting", 1257, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81001C8C */
extern "C" int SceMtpClient_64B12F0C(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndSetSystemSetting(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndSetSystemSetting failed: 0x%x\n",
			      "CLIENT", "EndSetSystemSetting", 1285, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001D2A */
extern "C" int SceMtpClient_C2AE9036(MtpClient *self, int size, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetNpAccountInfo(self->m_client, &reqId, &ev, size);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetNpAccountInfo failed: 0x%x\n",
			      "CLIENT", "BeginGetNpAccountInfo", 1315, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81001DD8 */
extern "C" int SceMtpClient_33BBDBF5(MtpClient *self, int handle, int *outErr)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	int npErr;
	ret = mtpRpcEndGetNpAccountInfo(self->m_client, reqId, &npErr);
	if (ret < 0) {
		if (ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
			sceClibPrintf("[MTP %s] Error %s(%u): EndGetNpAccountInfo failed: 0x%x, 0x%x\n",
				      "CLIENT", "EndGetNpAccountInfo", 1344, ret, npErr);
		if (outErr != NULL)
			*outErr = npErr;
	}
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81001E8C */
extern "C" int SceMtpClient_E59BD57C(MtpClient *self, int ohfi, SceUInt64 offset, SceUInt64 size,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginReadObjectWithOffset(self->m_client, &reqId, &ev, ohfi, offset, size);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
		self->m_ended = 0;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginReadObjectWithOffset failed: 0x%x\n",
			      "CLIENT", "BeginReadObjectWithOffset", 1377, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81001F5C */
extern "C" int SceMtpClient_FD780F8B(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndReadObjectWithOffset(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndReadObjectWithOffset failed: 0x%x\n",
			      "CLIENT", "EndReadObjectWithOffset", 1408, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81002016 */
extern "C" int SceMtpClient_4F90EE05(MtpClient *self, int ohfi, SceUInt64 offset, SceUInt64 size,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginWriteObjectWithOffset(self->m_client, &reqId, &ev, ohfi, offset, size);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginWriteObjectWithOffset failed: 0x%x\n",
			      "CLIENT", "BeginWriteObjectWithOffset", 1436, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x810020E2 */
extern "C" int SceMtpClient_81C63E0D(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndWriteObjectWithOffset(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndWriteObjectWithOffset failed: 0x%x\n",
			      "CLIENT", "EndWriteObjectWithOffset", 1464, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81002174 */
extern "C" int SceMtpClient_D637EAE2(MtpClient *self, int storageId, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetHostStorageSize(self->m_client, &reqId, &ev, storageId);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetHostStorageSize failed: 0x%x\n",
			      "CLIENT", "BeginGetHostStorageSize", 1492, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81002222 */
extern "C" int SceMtpClient_6F043EE9(MtpClient *self, int handle, void *out28)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (out28 == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndGetHostStorageSize(self->m_client, reqId, out28);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetHostStorageSize failed: 0x%x\n",
			      "CLIENT", "EndGetHostStorageSize", 1524, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x810022CC */
extern "C" int SceMtpClient_916ABAE8(MtpClient *self, SceUInt64 ohfi, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginCheckSameObjectExist(self->m_client, &reqId, &ev, ohfi);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginCheckSameObjectExist failed: 0x%x\n",
			      "CLIENT", "BeginCheckSameObjectExist", 1552, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81002382 */
extern "C" int SceMtpClient_8B80B696(MtpClient *self, int handle, int *outExist)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	int exist = 0;
	ret = mtpRpcEndCheckSameObjectExist(self->m_client, reqId, &exist);
	if (ret >= 0) {
		if (outExist != NULL)
			*outExist = exist;
	} else if (ret != MTP_SERVICE_ERROR_NOT_EXIST && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED) {
		sceClibPrintf("[MTP %s] Error %s(%u): EndCheckSameObjectExist failed: 0x%x\n",
			      "CLIENT", "EndCheckSameObjectExist", 1583, ret);
	}
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81002438 */
extern "C" int SceMtpClient_7B05E3FD(MtpClient *self, int handle, int *out4, void *out8)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (out4 == NULL || out8 == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndGetTotalObjectSize(self->m_client, reqId, out4, out8);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetTotalObjectSize failed: 0x%x\n",
			      "CLIENT", "EndGetTotalObjectSize", 1656, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81002510 */
static __attribute__((noinline)) int sendChunkData(MtpClient *self, int handle,
						   const void *data, SceSize size)
{
	int reqId;
	int ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;

	const SceUInt8 *ptr = static_cast<const SceUInt8 *>(data);
	while (size != 0) {
		SceSize chunk = (size > 0x10000U) ? 0x10000U : size;
		SceSize sent = 0;
		SceUInt64 rem = 0;
		ret = mtpRpcSendDataSync(self->m_client, reqId, ptr, chunk, &sent, &rem);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): SendData failed: 0x%x\n",
				      "CLIENT", "sendChunkData", 2587, ret);
			return ret;
		}
		if (sent > chunk) {
			sceClibPrintf("[MTP %s] Error %s(%u): ssize %u is bigger than size %u\n",
				      "CLIENT", "sendChunkData", 2592, sent, chunk);
			int abortReqId;
			if (self->m_client != NULL &&
			    self->m_contexts.Get(handle, &abortReqId) >= 0) {
				self->m_ended = 1;
				mtpRpcSetDataPhaseResult(self->m_client, abortReqId,
							 MTP_DATA_PHASE_ERROR);
			}
			return MTP_SERVICE_ERROR_FATAL;
		}
		size -= sent;
		ptr += sent;
	}
	return ret;
}

/* 0x8100260A */
extern "C" int SceMtpClient_3828F8D2(MtpClient *self, const void *list, SceSize count,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetTotalObjectSize(self->m_client, &reqId, &ev, static_cast<int>(count));
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetTotalObjectSize failed: 0x%x\n",
			      "CLIENT", "BeginGetTotalObjectSize", 1613, ret);
		self->m_contexts.Delete(handle);
		return ret;
	}

	self->m_contexts.Set(handle, reqId);
	*outHandle = handle;
	self->m_ended = 0;

	ret = sendChunkData(self, handle, list, count * 4U);
	if (ret < 0) {
		int endCount;
		SceUInt64 endTotal;
		int endRet = SceMtpClient_7B05E3FD(self, handle, &endCount, &endTotal);
		if (endRet < 0)
			ret = endRet;
	}
	return ret;
}

/* 0x810026E8 */
extern "C" int SceMtpClient_0ADF80E0(MtpClient *self, int ohfi, const void *list, SceSize count,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginGetSpecifiedMetadata(self->m_client, &reqId, &ev, ohfi, list, count);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
		self->m_ended = 0;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginGetSpecifiedObjectMetadata failed: 0x%x\n",
			      "CLIENT", "BeginGetSpecifiedObjectMetadata", 1685, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x810027AA */
extern "C" int SceMtpClient_A0607634(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	if (self->m_ended == 0) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, MTP_DATA_PHASE_OK);
		}
	}

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndGetSpecifiedMetadata(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndGetSpecifiedObjectMetadata failed: 0x%x\n",
			      "CLIENT", "EndGetSpecifiedObjectMetadata", 1717, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81002864 */
extern "C" int SceMtpClient_BE451FA4(MtpClient *self, const void *inBuf, SceSize inSize,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginNpDrmGetRtc(self->m_client, &reqId, &ev, inBuf, inSize);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginNpDrmGetRtc failed: 0x%x\n",
			      "CLIENT", "BeginNpDrmGetRtc", 1745, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81002916 */
extern "C" int SceMtpClient_F7DA2EA7(MtpClient *self, int handle, void *out304, SceSize *outSize)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (out304 == NULL || outSize == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndNpDrmGetRtc(self->m_client, reqId, out304, outSize);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndNpDrmGetRtc failed: 0x%x\n",
			      "CLIENT", "EndNpDrmGetRtc", 1777, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x810029C6 */
extern "C" int SceMtpClient_9920926A(MtpClient *self, int retry, const void *inBuf, SceSize inSize,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginNpDrmActivate(self->m_client, &reqId, &ev, retry, inBuf, inSize);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginNpDrmActivate failed: 0x%x\n",
			      "CLIENT", "BeginNpDrmActivate", 1805, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81002A84 */
extern "C" int SceMtpClient_1EA892F7(MtpClient *self, int handle, void *out4240,
				     SceSize *outSize, int *out2, int *out3)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (out4240 == NULL || outSize == NULL || out2 == NULL || out3 == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndNpDrmActivate(self->m_client, reqId, out4240, outSize, out2, out3);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndNpDrmActivate failed: 0x%x\n",
			      "CLIENT", "EndNpDrmActivate", 1837, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81002B4A */
extern "C" int SceMtpClient_97C8E4A1(MtpClient *self, int retry, const void *inBuf, SceSize inSize,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginNpDrmDeactivate(self->m_client, &reqId, &ev, retry, inBuf, inSize);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginNpDrmDeactivate failed: 0x%x\n",
			      "CLIENT", "BeginNpDrmDeactivate", 1865, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81002C08 */
extern "C" int SceMtpClient_4E2FECCD(MtpClient *self, int handle, int *out0, int *out1, int *out2)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (out0 == NULL || out1 == NULL || out2 == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndNpDrmDeactivate(self->m_client, reqId, out0, out1, out2);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndNpDrmDeactivate failed: 0x%x\n",
			      "CLIENT", "EndNpDrmDeactivate", 1897, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81002CC6 */
extern "C" int SceMtpClient_BFB9E02B(MtpClient *self, const void *in48, const void *inBuf,
				     SceSize inSize, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL || in48 == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginNpDrmGetLicense(self->m_client, &reqId, &ev, in48, inBuf, inSize);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginNpDrmGetLicense failed: 0x%x\n",
			      "CLIENT", "BeginNpDrmGetLicense", 1925, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81002D86 */
extern "C" int SceMtpClient_0FF15EF8(MtpClient *self, int handle, void *out516, SceSize *outSize)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (out516 == NULL || outSize == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndNpDrmGetLicense(self->m_client, reqId, out516, outSize);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndNpDrmGetLicense failed: 0x%x\n",
			      "CLIENT", "EndNpDrmGetLicense", 1957, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

#ifdef MTP_CLIENT_DATA2
/*
 * RecvData2 and SendData2 (Sony's names, from their messages): RecvData and SendData in
 * MTP_DATA2_CHUNK pieces, each piece begun before the last one is ended. Only the copy of
 * the library backup_restore links has them.
 */
#define MTP_DATA2_CHUNK		0x10000

/* where a piece's transfer is */
enum {
	MTP_DATA2_IDLE = 0,
	MTP_DATA2_BEGUN = 1,
	MTP_DATA2_DONE = 2,		/* waited for */
	MTP_DATA2_ENDED = 3
};

extern "C" int RecvData2(MtpClient *self, int handle, void *buf, SceSize size, SceSize *outRecv,
			 SceUInt64 *outRemaining)
{
	int reqId;
	SceUInt32 outBits;
	SceUInt timeout;
	int state[2] = { MTP_DATA2_IDLE, MTP_DATA2_IDLE };
	int xferReqId[2];
	IPMI::EventFlagInfo ev[2];
	SceSize total = 0;
	int i = 0;
	int ret;

	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;
	ret = self->m_contexts.CreateSendRecvEvent(handle, &ev[0]);
	if (ret < 0)
		return ret;

	SceUID evf = sceKernelOpenEventFlag("SceMtpServiceWorkerRunning");
	if (evf < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): sceKernelOpenEventFlag failed: 0x%x\n",
			      "CLIENT", "RecvData2", 2075, evf);
		return evf;
	}
	for (;;) {
		outBits = 0;
		timeout = 5000000;
		ret = sceKernelWaitEventFlag(evf, 3U, 1U, &outBits, &timeout);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): sceKernelWaitEventFlag failed: 0x%x\n",
				      "CLIENT", "RecvData2", 2084, ret);
			break;
		}
		if ((outBits & 2U) == 0 || (outBits & 1U) != 0)
			break;
		sceKernelClearEventFlag(evf, 0U);
	}
	sceKernelCloseEventFlag(evf);
	if (ret < 0)
		return ret;

	char *dst = (char *)buf;
	SceSize chunk = size > MTP_DATA2_CHUNK ? MTP_DATA2_CHUNK : size;

	*outRecv = size;
	*outRemaining = size;
	ret = mtpRpcBeginRecvData(self->m_client, &xferReqId[0], &ev[0], reqId, chunk);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginRecvData failed: 0x%x\n",
			      "CLIENT", "RecvData2", 2106, ret);
		return ret;
	}
	int slot = 0;
	SceSize left = size - chunk;
	state[0] = MTP_DATA2_BEGUN;
	while (left != 0 && *outRemaining != 0) {
		int last = slot;

		slot = (slot + 1) % 2;
		ret = self->m_contexts.CreateSendRecvEvent(handle, &ev[slot]);
		if (ret < 0)
			break;
		chunk = left > MTP_DATA2_CHUNK ? MTP_DATA2_CHUNK : left;
		ret = mtpRpcBeginRecvData(self->m_client, &xferReqId[slot], &ev[slot], reqId, chunk);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): BeginRecvData failed: 0x%x\n",
				      "CLIENT", "RecvData2", 2125, ret);
			break;
		}
		state[slot] = MTP_DATA2_BEGUN;
		ret = self->m_contexts.WaitSendRecvResult(self->m_client, handle);
		state[last] = MTP_DATA2_DONE;
		if (ret < 0)
			break;
		ret = mtpRpcEndRecvData(self->m_client, xferReqId[last], dst, outRecv, outRemaining);
		state[last] = MTP_DATA2_ENDED;
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): EndRecvData failed: 0x%x\n",
				      "CLIENT", "RecvData2", 2139, ret);
			break;
		}
		dst += *outRecv;
		total += *outRecv;
		if (*outRemaining == 0)
			break;
		left -= *outRecv;
	}

	/* the pieces still under way */
	while (i < 2) {
		switch (state[i]) {
		case MTP_DATA2_BEGUN: {
			int err = self->m_contexts.WaitSendRecvResult(self->m_client, handle);

			if (err < 0 && ret >= 0)
				ret = err;
			state[i] = MTP_DATA2_DONE;
			break;
		}
		case MTP_DATA2_DONE: {
			int err = mtpRpcEndRecvData(self->m_client, xferReqId[i], dst, outRecv,
						    outRemaining);

			if (ret >= 0) {
				if (err == MTP_SERVICE_ERROR_NO_DATA) {
					ret = 0;
					*outRecv = total;
				} else if (err >= 0) {
					total += *outRecv;
					*outRecv = total;
				} else {
					sceClibPrintf("[MTP %s] Error %s(%u): EndRecvData failed: 0x%x\n",
						      "CLIENT", "RecvData2", 2170, ret);
					ret = err;
				}
			}
			state[i] = MTP_DATA2_ENDED;
			break;
		}
		default:
			i++;
			break;
		}
	}
	return ret;
}

/* what it returns is 0 unless the library is not initialized */
extern "C" int SendData2(MtpClient *self, int handle, const void *buf, SceSize size,
			 SceSize *outSent, SceUInt64 *outRemaining)
{
	int reqId;
	SceUInt32 outBits;
	SceUInt timeout;
	int state[2] = { MTP_DATA2_IDLE, MTP_DATA2_IDLE };
	int xferReqId[2];
	IPMI::EventFlagInfo ev[2];
	SceSize total = 0;
	int i = 0;
	int result = 0;
	int ret;

	if (self->m_client == NULL) {
		result = MTP_SERVICE_ERROR_NOTINIT;
		return result;
	}
	if (self->m_contexts.Get(handle, &reqId) < 0)
		return result;
	if (self->m_contexts.CreateSendRecvEvent(handle, &ev[0]) < 0)
		return result;

	SceUID evf = sceKernelOpenEventFlag("SceMtpServiceWorkerRunning");
	if (evf < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): sceKernelOpenEventFlag failed: 0x%x\n",
			      "CLIENT", "SendData2", 2284, evf);
		return result;
	}
	for (;;) {
		outBits = 0;
		timeout = 5000000;
		ret = sceKernelWaitEventFlag(evf, 3U, 1U, &outBits, &timeout);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): sceKernelWaitEventFlag failed: 0x%x\n",
				      "CLIENT", "SendData2", 2293, ret);
			break;
		}
		if ((outBits & 2U) == 0 || (outBits & 1U) != 0)
			break;
		sceKernelClearEventFlag(evf, 0U);
	}
	sceKernelCloseEventFlag(evf);
	if (ret < 0)
		return result;

	SceSize chunk = size > MTP_DATA2_CHUNK ? MTP_DATA2_CHUNK : size;

	*outSent = size;
	*outRemaining = size;
	ret = mtpRpcBeginSendData(self->m_client, &xferReqId[0], &ev[0], reqId, buf, chunk);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginSendData failed: 0x%x\n",
			      "CLIENT", "SendData2", 2314, ret);
		return result;
	}
	SceSize left = size - chunk;
	state[0] = MTP_DATA2_BEGUN;
	int slot = 0;
	const char *src = (const char *)buf + chunk;
	while (left != 0 && *outRemaining != 0) {
		int last = slot;

		slot = (slot + 1) % 2;
		ret = self->m_contexts.CreateSendRecvEvent(handle, &ev[slot]);
		if (ret < 0)
			break;
		chunk = left > MTP_DATA2_CHUNK ? MTP_DATA2_CHUNK : left;
		ret = mtpRpcBeginSendData(self->m_client, &xferReqId[slot], &ev[slot], reqId, src,
					  chunk);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): BeginSendData failed: 0x%x\n",
				      "CLIENT", "SendData2", 2333, ret);
			break;
		}
		state[slot] = MTP_DATA2_BEGUN;
		ret = self->m_contexts.WaitSendRecvResult(self->m_client, handle);
		state[last] = MTP_DATA2_DONE;
		if (ret < 0)
			break;
		ret = mtpRpcEndSendData(self->m_client, xferReqId[last], outSent, outRemaining);
		state[last] = MTP_DATA2_ENDED;
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): EndSendData failed: 0x%x\n",
				      "CLIENT", "SendData2", 2347, ret);
			break;
		}
		if (*outSent != MTP_DATA2_CHUNK) {
			ret = MTP_SERVICE_ERROR_FATAL;
			sceClibPrintf("[MTP %s] Error %s(%u): EndSendData failed: 0x%x\n",
				      "CLIENT", "SendData2", 2352, ret);
			break;
		}
		left -= chunk;
		src += chunk;
		total += MTP_DATA2_CHUNK;
	}

	/* the pieces still under way */
	while (i < 2) {
		switch (state[i]) {
		case MTP_DATA2_BEGUN: {
			int err = self->m_contexts.WaitSendRecvResult(self->m_client, handle);

			if (err < 0 && ret >= 0)
				ret = err;
			state[i] = MTP_DATA2_DONE;
			break;
		}
		case MTP_DATA2_DONE: {
			int err = mtpRpcEndSendData(self->m_client, xferReqId[i], outSent,
						    outRemaining);

			if (ret >= 0) {
				if (err >= 0) {
					total += *outSent;
					*outSent = total;
				} else {
					sceClibPrintf("[MTP %s] Error %s(%u): EndSendData failed: 0x%x\n",
						      "CLIENT", "SendData2", 2376, ret);
					ret = err;
				}
			}
			state[i] = MTP_DATA2_ENDED;
			break;
		}
		default:
			i++;
			break;
		}
	}
	return result;
}
#endif /* MTP_CLIENT_DATA2 */

/* 0x81002E36 */
extern "C" int SceMtpClient_C4CDB80A(MtpClient *self, int handle, void *buf, SceSize size,
				     SceSize *outRecv, SceUInt64 *outRemaining)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId;
	int ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;

	IPMI::EventFlagInfo ev;
	ret = self->m_contexts.CreateSendRecvEvent(handle, &ev);
	if (ret < 0)
		return ret;

	SceUID evf = sceKernelOpenEventFlag("SceMtpServiceWorkerRunning");
	if (evf < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): sceKernelOpenEventFlag failed: 0x%x\n",
			      "CLIENT", "RecvData", 1987, evf);
		return evf;
	}

	while (1) {
		SceUInt32 outBits = 0;
		SceUInt timeout = 5000000;
		ret = sceKernelWaitEventFlag(evf, 3U, 1U, &outBits, &timeout);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): sceKernelWaitEventFlag failed: 0x%x\n",
				      "CLIENT", "RecvData", 1995, ret);
			break;
		}
		if ((outBits & 2U) == 0 || (outBits & 1U) != 0)
			break;
		sceKernelClearEventFlag(evf, ~2U);
	}
	sceKernelCloseEventFlag(evf);
	if (ret < 0)
		return ret;

	int xferReqId;
	ret = mtpRpcBeginRecvData(self->m_client, &xferReqId, &ev, reqId, size);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginRecvData failed: 0x%x\n",
			      "CLIENT", "RecvData", 2011, ret);
		return ret;
	}

	*outRecv = size;
	int waitRet = self->m_contexts.WaitSendRecvResult(self->m_client, handle);
	if (waitRet < 0) {
		mtpRpcEndRecvData(self->m_client, xferReqId, buf, outRecv, outRemaining);
		return waitRet;
	}

	ret = mtpRpcEndRecvData(self->m_client, xferReqId, buf, outRecv, outRemaining);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_TERMINATED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndRecvData failed: 0x%x\n",
			      "CLIENT", "RecvData", 2027, ret);
	return ret;
}

/* 0x81003000 */
extern "C" int SceMtpClient_2E21C90B(MtpClient *self, int handle, const void *buf, SceSize size,
				     SceSize *outSent, SceUInt64 *outRemaining)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId;
	int ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;

	IPMI::EventFlagInfo ev;
	ret = self->m_contexts.CreateSendRecvEvent(handle, &ev);
	if (ret < 0)
		return ret;

	SceUID evf = sceKernelOpenEventFlag("SceMtpServiceWorkerRunning");
	if (evf < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): sceKernelOpenEventFlag failed: 0x%x\n",
			      "CLIENT", "SendData", 2210, evf);
		return evf;
	}

	while (1) {
		SceUInt32 outBits = 0;
		SceUInt timeout = 5000000;
		ret = sceKernelWaitEventFlag(evf, 3U, 1U, &outBits, &timeout);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): sceKernelWaitEventFlag failed: 0x%x\n",
				      "CLIENT", "SendData", 2218, ret);
			break;
		}
		if ((outBits & 2U) == 0 || (outBits & 1U) != 0)
			break;
		sceKernelClearEventFlag(evf, 0U);
	}
	sceKernelCloseEventFlag(evf);
	if (ret < 0)
		return ret;

	int xferReqId;
	ret = mtpRpcBeginSendData(self->m_client, &xferReqId, &ev, reqId, buf, size);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginSendData failed: 0x%x\n",
			      "CLIENT", "SendData", 2234, ret);
		return ret;
	}

	int waitRet = self->m_contexts.WaitSendRecvResult(self->m_client, handle);
	if (waitRet < 0) {
		mtpRpcEndSendData(self->m_client, xferReqId, outSent, outRemaining);
		return waitRet;
	}

	ret = mtpRpcEndSendData(self->m_client, xferReqId, outSent, outRemaining);
	if (ret < 0)
		sceClibPrintf("[MTP %s] Error %s(%u): EndSendData failed: 0x%x\n",
			      "CLIENT", "SendData", 2246, ret);
	return ret;
}

/* 0x810031B8 */
extern "C" int SceMtpClient_84B9E2B5(MtpClient *self, int handle, void *out24)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId;
	int ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;
	return mtpRpcGetContextProgress(self->m_client, reqId, out24);
}

/* 0x81003206 */
extern "C" int SceMtpClient_BF23FD43(MtpClient *self, void *out104)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetHostStatus(self->m_client, out104);
}

/* 0x8100321C */
extern "C" int SceMtpClient_B0C21E0C(MtpClient *self, void *out36)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetHostVersion(self->m_client, out36);
}

/* 0x81003232 */
extern "C" int SceMtpClient_6AF22A07(MtpClient *self, int handle)
{
	if (self->m_callbackClient == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId;
	int ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;
	return mtpRpcCancelExecution(self->m_callbackClient, reqId, self->m_session);
}

/* 0x8100327E */
extern "C" int SceMtpClient_9C1F2B96(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (out4 == NULL)
		return MTP_SERVICE_ERROR_INVAL;
	return mtpRpcCheckHostReset(self->m_client, out4);
}

/* 0x810032A0 */
extern "C" int SceMtpClient_F1D7DF6A(MtpClient *self, int request, int *result, int *status)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcMarlinActivate(self->m_client, request, result, status);
}

/* 0x810032B6 */
extern "C" int SceMtpClient_39FD740C(MtpClient *self, int request, int *result, int *status)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcMarlinDeactivate(self->m_client, request, result, status);
}

/* 0x810032CC */
extern "C" int SceMtpClient_AA493244(MtpClient *self, const char *path, int option, int flags, int *result)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcMarlinLicenseMove(self->m_client, path, option, flags, result);
}

/* 0x810032EE */
extern "C" int SceMtpClient_EDE2B35C(MtpClient *self, const char *path, int option, int flags, int *result)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcMarlinLicenseCopy(self->m_client, path, option, flags, result);
}

/* 0x81003310 */
extern "C" int SceMtpClient_5D0B186B(MtpClient *self, const char *path, int option, int flags, int *result)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcMarlinLicenseCheck(self->m_client, path, option, flags, result);
}

/* 0x81003332 */
extern "C" int SceMtpClient_916AB0C9(MtpClient *self, const char *path, int option, int *result)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcMarlinSharedInfoAcq(self->m_client, path, option, result);
}

/* 0x81003348 */
extern "C" int SceMtpClient_0B691312(MtpClient *self, const void *in1329, void *out8)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcAddObjectData(self->m_client, in1329, out8);
}

/* 0x8100335E */
extern "C" int SceMtpClient_3D16DCB7(MtpClient *self, SceUInt64 ohfi)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcRemoveObjectData(self->m_client, ohfi);
}

/* 0x81003374 */
extern "C" int SceMtpClient_566A3331(MtpClient *self, SceUInt64 ohfi, void *out1329)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetObjectData(self->m_client, ohfi, out1329);
}

/* 0x81003392 */
extern "C" int SceMtpClient_2AC9277A(MtpClient *self, const char *path, void *out8)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcFindObjectByPath(self->m_client, path, out8);
}

/* 0x810033A8 */
extern "C" int SceMtpClient_CE97EADE(MtpClient *self, SceUInt64 ohfi, const void *in306)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcUpdateObjectData(self->m_client, ohfi, in306);
}

/* 0x810033C6 */
extern "C" int SceMtpClient_171023EA(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcResetStorage(self->m_client);
}

/* 0x810033DC */
extern "C" int SceMtpClient_77A32E52(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetCurrentInterface(self->m_client, out4);
}

/* 0x810033F2 */
extern "C" int SceMtpClient_D3DE318D(MtpClient *self, int mode)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcStartInterface(self->m_client, mode);
}

/* 0x81003408 */
extern "C" int SceMtpClient_2090F18E(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcStopInterface(self->m_client);
}

/* 0x8100341E */
extern "C" int SceMtpClient_EFC0794A(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcIsStarted(self->m_client, out4);
}

/* 0x81003434 */
extern "C" int SceMtpClient_9AF1B427(MtpClient *self, int mode)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcSwitchUsbMode(self->m_client, mode);
}

/* 0x8100344A */
extern "C" int SceMtpClient_6409CD0F(MtpClient *self, int *outState)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return SceMtpClient_2D784D2F(self->m_client, outState);
}

/* 0x81003460 */
extern "C" int SceMtpClient_7383EC49(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetPublicStatus(self->m_client, out4);
}

/* 0x81003476 */
extern "C" int SceMtpClient_51AC1C9D(MtpClient *self, int capId, void *out32)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetCapability(self->m_client, capId, out32);
}

/* 0x8100348C */
extern "C" int SceMtpClient_54FD4700(MtpClient *self, int active)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcSetCmaActive(self->m_client, active);
}

/* 0x810034A4 */
extern "C" int SceMtpClient_B69C2081(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcStartHostDiscovery(self->m_client);
}

/* 0x810034BA */
extern "C" int SceMtpClient_FD3F7F71(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcStopHostDiscovery(self->m_client);
}

/* 0x810034D0 */
extern "C" int SceMtpClient_60CC8042(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetHostDiscoveryState(self->m_client, out4);
}

/* 0x810034E6 */
extern "C" int SceMtpClient_B4097DE2(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetNumDiscoveredHosts(self->m_client, out4);
}

/* 0x810034FC */
extern "C" int SceMtpClient_F1E562CB(MtpClient *self, int idx, void *out200)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetDiscoveredHost(self->m_client, idx, out200);
}

/* 0x81003512 */
extern "C" int SceMtpClient_FCEBB14C(MtpClient *self, const void *in200,
				     MtpClientEventListener *listener)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	int ret = mtpRpcStartNetRegister(self->m_client, in200);
	if (ret == 0)
		self->m_listeners[1] = listener;
	return ret;
}

/* 0x81003532 */
extern "C" int SceMtpClient_A93340CA(MtpClient *self, const void *in8)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcSendNetRegisterPin(self->m_client, in8);
}

/* 0x81003548 */
extern "C" int SceMtpClient_656178D1(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	int ret = mtpRpcStopNetRegister(self->m_client);
	self->m_listeners[1] = NULL;
	return ret;
}

/* 0x81003564 */
extern "C" int SceMtpClient_6D71BBD2(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetNumRegisteredHosts(self->m_client, out4);
}

/* 0x8100357A */
extern "C" int SceMtpClient_6C381167(MtpClient *self, int idx, void *out200)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetRegisteredHost(self->m_client, idx, out200);
}

/* 0x81003590 */
extern "C" int SceMtpClient_C6798CBE(MtpClient *self, const void *in200)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcUnregisterHost(self->m_client, in200);
}

/* 0x810035A6 */
extern "C" int SceMtpClient_C948D975(MtpClient *self, const void *in200, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcIsHostOnline(self->m_client, in200, out4);
}

/* 0x810035BC */
extern "C" int SceMtpClient_4EFD945B(MtpClient *self, const void *in200, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcIsHostRegistered(self->m_client, in200, out4);
}

/* 0x810035D2 */
extern "C" int SceMtpClient_2580EB16(MtpClient *self, const void *in200)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcAssignHost(self->m_client, in200);
}

/* 0x810035E8 */
extern "C" int SceMtpClient_6ADD7B54(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcUnassignHost(self->m_client);
}

/* 0x810035FE */
extern "C" int SceMtpClient_58CFD938(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcIsHostAssigned(self->m_client, out4);
}

/* 0x81003614 */
extern "C" int SceMtpClient_406E3F0E(MtpClient *self, void *out200)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetAssignedHost(self->m_client, out200);
}

/* 0x8100362A */
extern "C" int SceMtpClient_402A9AAE(MtpClient *self, const void *host, int mode)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int handle = 0;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginConnectToHost(self->m_client, &reqId, &ev, host, mode);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret >= 0) {
			ret = mtpRpcEndConnectToHost(self->m_client, waitReqId);
			if (ret < 0)
				sceClibPrintf("[MTP %s] Error %s(%u): EndConnectToHost failed: 0x%x\n",
					      "CLIENT", "NetMtpConnectToHost", 5724, ret);
		} else {
			sceClibPrintf("[MTP %s] Error %s(%u): WaitResult failed: 0x%x\n",
				      "CLIENT", "NetMtpConnectToHost", 5718, ret);
		}
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginConnectToHost failed: 0x%x\n",
			      "CLIENT", "NetMtpConnectToHost", 5710, ret);
	}
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81003738 */
extern "C" int SceMtpClient_0456BF30(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcStopInterfaceAlt(self->m_client);
}

/* 0x8100374E */
extern "C" int SceMtpClient_AA2F9599(MtpClient *self, const void *in16)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int handle = 0;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginHandover(self->m_client, &reqId, &ev, in16);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret >= 0) {
			ret = mtpRpcEndHandover(self->m_client, waitReqId);
			if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
				sceClibPrintf("[MTP %s] Error %s(%u): EndHandover failed: 0x%x\n",
					      "CLIENT", "NetMtpHandover", 5781, ret);
		} else {
			sceClibPrintf("[MTP %s] Error %s(%u): WaitResult failed: 0x%x\n",
				      "CLIENT", "NetMtpHandover", 5772, ret);
		}
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginHandover failed: 0x%x\n",
			      "CLIENT", "NetMtpHandover", 5764, ret);
	}
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x8100385A */
extern "C" int SceMtpClient_42ED91E1(MtpClient *self, void *out16)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcGetDeviceId(self->m_client, out16);
}

/* 0x81003870 */
extern "C" int SceMtpClient_B62AE7A2(MtpClient *self, int *out4)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcStartConsoleInfo(self->m_client, out4);
}

/* 0x81003886 */
extern "C" int SceMtpClient_BB38FFFC(MtpClient *self, void *outBuf, SceSize bufSize,
				     SceSize *outSize)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcBeginSendConsoleInfoData(self->m_client, outBuf, bufSize, outSize);
}

/* 0x8100389C */
extern "C" int SceMtpClient_3B7F84F1(MtpClient *self, int result)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcEndSendConsoleInfoData(self->m_client, result);
}

/* 0x810038B2 */
extern "C" int SceMtpClient_D47C33B5(MtpClient *self)
{
	return mtpRpcCancelConsoleInfo(self->m_client);
}

/* 0x81007CDC */
extern "C" int SceMtpClient_FDDEF602(MtpClient *self, int ohfi, const char *name, int searchFlags,
				     int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginSearchObject(self->m_client, &reqId, &ev, ohfi, name, searchFlags);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginSearchObject failed: 0x%x\n",
			      "CLIENT", "BeginSearchObject", 5636, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81007D9A */
extern "C" int SceMtpClient_8D80C937(MtpClient *self, int handle, int *result, int *status)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (result == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	int searchResult = 0;
	int searchStatus = -1;
	ret = mtpRpcEndSearchObject(self->m_client, reqId, &searchResult, &searchStatus);
	if (ret >= 0) {
		self->m_contexts.Delete(handle);
		*result = searchResult;
		if (status != NULL)
			*status = searchStatus;
		return ret;
	}
	if (ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED) {
		const char *errStr = SceMtpClient_B31B725B(self, static_cast<SceUInt32>(ret));
		sceClibPrintf("[MTP %s] Error %s(%u): EndSearchObject failed: 0x%x(%s)\n",
			      "CLIENT", "EndSearchObject", 5670, ret, errStr);
	}
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x81007E82 */
extern "C" int SceMtpClient_38241E4E(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId;
	int ret = self->m_contexts.Get(handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcPauseExportObject(self->m_client, reqId, self->m_session);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): PauseExportObject failed: 0x%x\n",
			      "CLIENT", "PauseExportObject", 5816, ret);
	return ret;
}

/* 0x81007F02 */
extern "C" int SceMtpClient_6A9B661B(MtpClient *self, void *buf, SceSize bufSize,
				     SceSize *outSize, SceUInt32 *timeout)
{
	if (buf == NULL || bufSize == 0 || outSize == NULL) {
		sceClibPrintf("[MTP %s] Error %s(%u): Invalid args\n",
			      "CLIENT", "GetMsgFromServer", 6027);
		return MTP_SERVICE_ERROR_INVAL;
	}
	return self->m_client->getMsg(1, buf, outSize, bufSize, timeout);
}

/* 0x81007F50 */
extern "C" int SceMtpClient_618CB42D(MtpClient *self, int *outHandle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginResumeExportObject(self->m_client, &reqId, &ev);
	if (ret >= 0) {
		self->m_contexts.Set(handle, reqId);
		*outHandle = handle;
	} else {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginResumeExportObject failed: 0x%x\n",
			      "CLIENT", "BeginResumeExportObject", 5842, ret);
		self->m_contexts.Delete(handle);
	}
	return ret;
}

/* 0x81007FF2 */
extern "C" int SceMtpClient_661FE8F7(MtpClient *self, int handle)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	ret = mtpRpcEndResumeExportObject(self->m_client, reqId);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_PAUSED && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndResumeExportObject failed: 0x%x\n",
			      "CLIENT", "EndResumeExportObject", 5872, ret);
	self->m_contexts.Delete(handle);
	return ret;
}

/* 0x8100808E */
extern "C" int SceMtpClient_28B9EFE6(MtpClient *self, int ohfi, SceUInt64 offset, SceUInt64 size,
				     int *outHandle, const char *path)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (outHandle == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	int handle;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	int reqId;
	ret = mtpRpcBeginResumeImportObject(self->m_client, &reqId, &ev, ohfi, offset, size, path);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): BeginResumeImportObject failed: 0x%x\n",
			      "CLIENT", "BeginResumeImportObject", 5900, ret);
		self->m_contexts.Delete(handle);
		return ret;
	}
	self->m_contexts.Set(handle, reqId);
	*outHandle = handle;
	return ret;
}

/* 0x8100816A */
extern "C" int SceMtpClient_B33EF208(MtpClient *self, int handle, SceUInt64 *outOhfi)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	int reqId = -1;
	int ret = self->m_contexts.WaitResult(self->m_client, handle, &reqId);
	if (ret < 0)
		return ret;

	SceUInt64 ohfi = 0;
	ret = mtpRpcEndResumeImportObject(self->m_client, reqId, &ohfi);
	if (ret < 0 && ret != MTP_SERVICE_ERROR_PAUSED && ret != MTP_SERVICE_ERROR_EXECUTION_CANCELED)
		sceClibPrintf("[MTP %s] Error %s(%u): EndResumeImportObject failed: 0x%x\n",
			      "CLIENT", "EndResumeImportObject", 5932, ret);
	self->m_contexts.Delete(handle);
	if (outOhfi != NULL)
		*outOhfi = ohfi;
	return ret;
}

/* 0x8100822A */
extern "C" int SceMtpClient_596BE5C8(MtpClient *self, int flag)
{
	return mtpRpcSetBgCopyFlag(self->m_client, flag);
}

/* 0x81008234 */
extern "C" int SceMtpClient_310B7721(MtpClient *self)
{
	return mtpRpcSendSessionInfo(self->m_client);
}

/* 0x8100823E */
extern "C" int SceMtpClient_5EE32DB6(MtpClient *self, SceUInt32 index, SceUInt32 bitPattern,
				     SceUInt32 *outPattern)
{
	if (outPattern == NULL) {
		sceClibPrintf("[MTP %s] Error %s(%u): resultPattern ptr is NULL!\n",
			      "CLIENT", "WaitRegisterBgEventFlag", 5978);
		return MTP_SERVICE_ERROR_INVAL;
	}
	int ret = self->m_client->waitEventFlag(index, bitPattern, 5, outPattern, NULL);
	if (ret != 0)
		sceClibPrintf("[MTP %s] Error %s(%u): MtpIpcClient waitEventFlag() failed: 0x%x\n",
			      "CLIENT", "WaitRegisterBgEventFlag", 5984, ret);
	return ret;
}

/* 0x810082AA */
extern "C" int SceMtpClient_E3481E4D(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcBeginLargeBuffer(self->m_client);
}

/* 0x810082C0 */
extern "C" int SceMtpClient_9F4CECB6(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcEndLargeBuffer(self->m_client);
}

/* 0x810082D6 */
extern "C" int SceMtpClient_D9D5892C(MtpClient *self, const MtpBgCopyTaskReq *req,
				     paf::string *outPath)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	char buf[1024] = { 0 };
	int ret = mtpRpcBgCopyRequestTask(self->m_client, req->type, req->size,
					  req->name.c_str(), buf);
	outPath->assign(buf, sce_paf_strlen(buf));
	return ret;
}

/* 0x81008356 */
extern "C" int SceMtpClient_E7ACF409(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcBgCopyEndTask(self->m_client);
}

/* 0x8100836C */
extern "C" int SceMtpClient_B12F38B8(MtpClient *self, const void *buf, SceSize size, int option)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcBgCopyWriteData(self->m_client, buf, size, option);
}

/* 0x81008382 */
extern "C" int SceMtpClient_4FF4AB63(MtpClient *self, void *outBuf, int request, SceSize size,
				     int option, SceSize *outRead)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;

	SceSize nread = 0;
	int ret = mtpRpcBgCopyReadData(self->m_client, outBuf, request, size, option, &nread);
	if (outRead != NULL)
		*outRead = nread;
	return ret;
}

/* 0x810083D0 */
extern "C" int SceMtpClient_2957D9DA(MtpClient *self, MtpBgCopyTaskInfo *info)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (info == NULL)
		return MTP_SERVICE_ERROR_INVAL;

	char buf[1024];
	int ret = mtpRpcBgCopyGetTaskInfo(self->m_client, &info->type, buf);
	info->path.assign(buf, sce_paf_strlen(buf));
	return ret;
}

/* 0x81008434 */
extern "C" int SceMtpClient_93BF786F(MtpClient *self, const MtpBgCopySetInfo *info)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcBgCopySetTaskInfo(self->m_client, info->status, info->path.c_str(),
				       info->progress, info->copiedCount, info->totalCount,
				       info->remainingTime);
}

/* 0x8100846E */
extern "C" int SceMtpClient_513E056C(MtpClient *self, int notification, const MtpBgCopyTaskReq *info)
{
	if (self->m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	return mtpRpcBgCopyNotifyTask(self->m_client, notification, info->type, info->size,
				      info->name.c_str(), info->status, info->progress,
				      info->doneCount, info->totalCount, info->remainingTime);
}

/* 0x810084B6 */
int mtpClientSetCallbackListener(MtpClient *self, MtpCallbackListenerBase *listener)
{
	if (listener == NULL)
		return MTP_SERVICE_ERROR_INVAL;
	if (self->m_listeners[2] != NULL)
		return MTP_SERVICE_ERROR_ALREADY;
	self->m_listeners[2] = reinterpret_cast<MtpClientEventListener *>(listener);
	return 0;
}

/* 0x810084D8 */
int mtpClientClearCallbackListener(MtpClient *self)
{
	if (self->m_listeners[2] == NULL)
		return MTP_SERVICE_ERROR_ALREADY;
	self->m_listeners[2] = NULL;
	return 0;
}

#ifndef MTP_CLIENT_EXTERNAL_LIFECYCLE
/* 0x810084EE */
static int observerThreadEntry(SceSize args, void *argp)
{
	(void)args;
	MtpClient *self = *static_cast<MtpClient **>(argp);

	struct {
		int type;
		SceUInt8 data[108];
	} msg;

	while (self->m_observerRunning != 0) {
		SceSize size = 4;
		int ret = self->m_client->getMsg(0, &msg, &size, sizeof(msg), NULL);
		if (ret != 0) {
			if (ret != static_cast<int>(0x8002058E))
				sceClibPrintf(
					"[MTP %s] Error %s(%u): failed to get message "
					"fregisterBgCopyMtpTaskrom server 0x%x\n",
					"CLIENT", "observerThreadEntry", 100, ret);
			break;
		}
		switch (msg.type) {
		case 0:
			if (self->m_listeners[0] != NULL)
				self->m_listeners[0]->onEvent(msg.data);
			break;
		case 1:
			if (self->m_listeners[1] != NULL)
				self->m_listeners[1]->onEvent(msg.data);
			break;
		case 2:
			if (self->m_listeners[2] != NULL)
				self->m_listeners[2]->onEvent(msg.data);
			break;
		default:
			break;
		}
	}
	return 0;
}
#endif
