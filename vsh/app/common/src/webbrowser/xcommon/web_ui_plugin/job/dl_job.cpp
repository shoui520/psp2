/*
 * SceWebUIPlugin: job/dl_job.cpp
 * DlJob background worker, LiveArea LSDB NewEvent accessor, and SceDownload IPMI client.
 */
#include "../web_ui_plugin_internal.h"
#include "../../../../../../lowlayer/src/ipmi/client.h"
#include "../../../../../../lowlayer/src/shell_svc/shell_svc_client.h"

using namespace paf;
using namespace paf::job;
using namespace paf::thread;

/* ========================================================================= */
/* WebDlJob (0x81007f70..0x81008109)                                         */
/* ========================================================================= */

WebDlJob::WebDlJob(WebDownloadServiceClient *client, int32_t cmd,
		   void *reqParam, void *finishCb, void *cbContext)
	: JobItem("DlJob", NULL), m_client(client), m_cmd(cmd),
	  m_reqParam(reqParam), m_finishCb(finishCb), m_cbContext(cbContext), m_response()
{
}

WebDlJob::~WebDlJob()
{
}

int32_t WebDlJob::Run()
{
	int32_t ret = WEB_UI_ERR_CANCELED;

	if (m_client != NULL) {
		ret = WEB_UI_ERR_INVALID_ARG;
		switch (m_cmd) {
		case 1:
			ret = m_client->Initialize();
			break;
		case 2:
			ret = m_client->Terminate();
			break;
		case 3:
			if (m_reqParam != NULL && !IsCanceled())
				ret = m_client->QueryMetadata((const WebBgdlRequestInfo *)m_reqParam,
							      (WebBgdlRequestInfo *)&m_response);
			if (IsCanceled())
				ret = WEB_DL_ERR_CANCELED;
			break;
		case 4:
			ret = WEB_DL_ERR_CANCELED;
			if (m_reqParam != NULL && !IsCanceled())
				ret = m_client->StartDownload((const WebBgdlRequestInfo *)m_reqParam,
							      (WebBgdlRequestInfo *)&m_response);
			break;
		case 5:
			if (!IsCanceled())
				ret = m_client->CancelTask();
			break;
		case 6:
			if (!IsCanceled())
				ret = m_client->PauseTask();
			break;
		case 7:
			if (!IsCanceled())
				ret = m_client->ResumeTask();
			break;
		default:
			break;
		}
	}
	m_response.result = ret;
	return ret;
}

void WebDlJob::Finish(int32_t result)
{
	(void)result;
	typedef void (*DlJobFinishCB)(WebDlJob *, void *);
	if (m_finishCb != NULL)
		((DlJobFinishCB)m_finishCb)(this, m_cbContext);
}

/* ========================================================================= */
/* LiveArea LSDB NewEvent accessor (0x8100810a..0x8100871b)                  */
/* ========================================================================= */

#define LSDB_ERR_INVALID_PARAM		((SceInt32)0x80101001)
#define LSDB_ERR_MISSING_KEY		((SceInt32)0x80101008)
#define SHELL_SVC_METHOD_LSDB_ADD_ASYNC	0x00070000U
#define SHELL_SVC_METHOD_LSDB_ADD_RES	0x00070001U

static RMutex s_lsdbNewEventMutex("SceLsdbNewEvtAccImplG", 0);

WebLsdbNewEventData::WebLsdbNewEventData()
	: statusTag(), taskTag(), eventType(0), subType(0), priority(0), flag(false),
	  title(), launchFlags(0), appTitleId(), launchUri()
{
	sce_paf_memset(hdrPadding, 0, sizeof(hdrPadding));
	sce_paf_memset(titlePadding, 0, sizeof(titlePadding));
	sce_paf_memset(bodyPadding, 0, sizeof(bodyPadding));
	sce_paf_memset(tailPadding, 0, sizeof(tailPadding));
}

WebLsdbNewEventData::~WebLsdbNewEventData()
{
}

struct LsdbAddAsyncHeader {
	uint64_t eventId;
	uint32_t eventType;
	uint32_t subType;
	uint32_t priority;
	uint8_t enabledFlag;
	uint8_t secondaryFlag;
	uint16_t hdrAlign;
	uint32_t auxFlagsA;
	uint32_t auxFlagsB;
	uint32_t itemCount;
	uint32_t launchFlags;
	uint32_t metaWordA;
	float metaFloat;
	uint32_t metaWordB;
	uint8_t notifyFlag;
	uint8_t tailAlign[3];
};

static int LsdbInvokeAddAsync(IPMI::Client *client, int *outReqId,
			      const IPMI::EventFlagInfo *evFlag,
			      const WebLsdbNewEventData *data, uint8_t notifyFlag)
{
	LsdbAddAsyncHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	hdr.eventType = (uint32_t)data->eventType;
	hdr.subType = (uint32_t)data->subType;
	hdr.priority = (uint32_t)data->priority;
	hdr.enabledFlag = data->flag ? 1 : 0;
	hdr.launchFlags = (uint32_t)data->launchFlags;
	hdr.notifyFlag = notifyFlag;

	IPMI::DataInfo inList[10];
	inList[0].pData = &hdr;
	inList[0].dataSize = sizeof(hdr);
	inList[1].pData = data->statusTag.c_str();
	inList[1].dataSize = sce_paf_strlen(data->statusTag.c_str()) + 1;
	inList[2].pData = data->taskTag.c_str();
	inList[2].dataSize = sce_paf_strlen(data->taskTag.c_str()) + 1;
	inList[3].pData = data->title.c_str();
	inList[3].dataSize = sce_paf_strlen(data->title.c_str()) + 1;
	inList[4].pData = data->appTitleId.c_str();
	inList[4].dataSize = sce_paf_strlen(data->appTitleId.c_str()) + 1;
	inList[5].pData = data->launchUri.c_str();
	inList[5].dataSize = sce_paf_strlen(data->launchUri.c_str()) + 1;

	return client->invokeAsyncMethod(SHELL_SVC_METHOD_LSDB_ADD_ASYNC,
					 inList, 6, outReqId, evFlag);
}

static int LsdbGetAddResult(IPMI::Client *client, int reqId,
			    uint64_t *outId, uint32_t *outStatus, uint32_t *outFlags)
{
	int rpcResult = 0;
	IPMI::BufferInfo outList[3];

	outList[0].pBuffer = outId;
	outList[0].bufferSize = sizeof(*outId);
	outList[0].outSize = 0;
	outList[1].pBuffer = outStatus;
	outList[1].bufferSize = sizeof(*outStatus);
	outList[1].outSize = 0;
	outList[2].pBuffer = outFlags;
	outList[2].bufferSize = sizeof(*outFlags);
	outList[2].outSize = 0;

	int ret = client->tryGetResult(SHELL_SVC_METHOD_LSDB_ADD_RES, reqId,
				       &rpcResult, outList, 3);
	if (ret == 0)
		ret = rpcResult;
	return ret;
}

static int LsdbSendNewEventImpl(const WebLsdbNewEventData *data, uint8_t notifyFlag)
{
	int reqId = -1;
	IPMI::EventFlagInfo evFlag;

	IPMI::Client *client = SceShellSvc_B31E7F1C();
	SceShellSvc_A0B067AC(&evFlag, 1);

	int ret = LsdbInvokeAddAsync(client, &reqId, &evFlag, data, notifyFlag);
	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(1, NULL);
		if (ret == 0) {
			uint64_t outId = 0;
			uint32_t outStatus = 0;
			uint32_t outFlags = 0;
			IPMI::Client *client2 = SceShellSvc_B31E7F1C();
			ret = LsdbGetAddResult(client2, reqId, &outId, &outStatus, &outFlags);
		}
	}
	return ret;
}

int WebLsdbSendNewEvent(const WebLsdbNewEventData *data, int32_t notifyFlag)
{
	if (data->statusTag.empty() || data->taskTag.empty())
		return LSDB_ERR_MISSING_KEY;
	return LsdbSendNewEventImpl(data, (uint8_t)notifyFlag);
}

/* ========================================================================= */
/* SceDownload IPMI client (0x81009854..0x81009e87)                          */
/* ========================================================================= */

#define DL_IPMI_METHOD_CANCEL		0x12340002U
#define DL_IPMI_METHOD_RESUME		0x12340004U
#define DL_IPMI_METHOD_PAUSE		0x12340005U
#define DL_IPMI_METHOD_QUERY_INFO	0x1234000DU
#define DL_IPMI_METHOD_START_TASK	0x12340011U

#define DL_IPMI_ERR_BUSY		((SceInt32)0x8002050A)
#define DL_IPMI_ERR_SERVER_RETURNED	((SceInt32)0x80020581)
#define DL_IPMI_ERR_CONNECT_REFUSED	((SceInt32)0x80020583)

struct WebDownloadIpmiClient {
	int32_t connState;
	int32_t taskState;
	int32_t ipcState;
	IPMI::Client *ipmiClient;
	uint8_t *ipmiBuffer;
	uint8_t *workBuffer;

	int Connect(const void *param);
	int Disconnect();
	int Cancel(int32_t taskId);
	int Resume(int32_t taskId);
	int Pause(int32_t taskId);
	int QueryInfo(const void *req, const void *auth, void *outInfo);
	int StartTask(const void *req, const void *auth, const void *meta, int32_t *outTaskId);
};

static WebDownloadIpmiClient *s_dlIpmiClient = NULL;
static volatile uint32_t s_dlIpmiRefCount = 0;

static int DlIpmiRpcCancel(IPMI::Client *client, int32_t taskId)
{
	int rpcResult = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = &taskId;
	inInfo.dataSize = sizeof(taskId);
	int ret = client->invokeSyncMethod(DL_IPMI_METHOD_CANCEL, &inInfo, 1, &rpcResult, NULL, 0);
	if (ret == 0)
		ret = rpcResult;
	return ret;
}

static int DlIpmiRpcResume(IPMI::Client *client, int32_t taskId)
{
	int rpcResult = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = &taskId;
	inInfo.dataSize = sizeof(taskId);
	int ret = client->invokeSyncMethod(DL_IPMI_METHOD_RESUME, &inInfo, 1, &rpcResult, NULL, 0);
	if (ret == 0)
		ret = rpcResult;
	return ret;
}

static int DlIpmiRpcPause(IPMI::Client *client, int32_t taskId)
{
	int rpcResult = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = &taskId;
	inInfo.dataSize = sizeof(taskId);
	int ret = client->invokeSyncMethod(DL_IPMI_METHOD_PAUSE, &inInfo, 1, &rpcResult, NULL, 0);
	if (ret == 0)
		ret = rpcResult;
	return ret;
}

static int DlIpmiRpcQueryInfo(IPMI::Client *client, const void *req, const void *auth, void *outInfo)
{
	int rpcResult = 0;
	IPMI::DataInfo inList[2];
	IPMI::BufferInfo outList[1];

	inList[0].pData = req;
	inList[0].dataSize = 2072;
	inList[1].pData = auth;
	inList[1].dataSize = 1089;
	outList[0].pBuffer = outInfo;
	outList[0].bufferSize = 736;
	outList[0].outSize = 0;

	int ret = client->invokeSyncMethod(DL_IPMI_METHOD_QUERY_INFO, inList, 2,
					   &rpcResult, outList, 1);
	if (ret == 0)
		ret = rpcResult;
	return ret;
}

static int DlIpmiRpcStartTask(IPMI::Client *client, const void *req, const void *auth,
			      const void *meta, int32_t *outTaskId)
{
	int rpcResult = 0;
	IPMI::DataInfo inList[3];
	IPMI::BufferInfo outList[1];

	inList[0].pData = req;
	inList[0].dataSize = 2592;
	inList[1].pData = auth;
	inList[1].dataSize = 1089;
	inList[2].pData = meta;
	inList[2].dataSize = 736;
	outList[0].pBuffer = outTaskId;
	outList[0].bufferSize = 4;
	outList[0].outSize = 0;

	int ret = client->invokeSyncMethod(DL_IPMI_METHOD_START_TASK, inList, 3,
					   &rpcResult, outList, 1);
	if (ret == 0)
		ret = rpcResult;
	return ret;
}

int WebDownloadIpmiClient::Connect(const void *param)
{
	if (ipmiClient != NULL)
		return WEB_DL_SVC_ERR_CONNECT;

	IPMI::Client::Config cfg;
	int32_t budget = *((const int32_t *)param + 4);
	if (budget == 3)
		cfg.budget = 3;
	else if (budget >= 0 && budget <= 1)
		cfg.budget = (budget > 0) ? 1 : 0;
	else
		cfg.budget = 2;

	sce_paf_strncpy(cfg.serviceName, "SceDownload", sizeof(cfg.serviceName));
	cfg.maxSyncCallInSize = 7680;
	cfg.maxSyncCallOutSize = 7680;

	SceSize bufSize = IPMI::Client::getBufferSize(&cfg);
	ipmiBuffer = new uint8_t[bufSize];
	if (ipmiBuffer == NULL)
		return WEB_DL_SVC_ERR_UNKNOWN;

	workBuffer = new uint8_t[4096];
	if (workBuffer == NULL) {
		delete[] ipmiBuffer;
		return WEB_DL_SVC_ERR_UNKNOWN;
	}

	int ret = IPMI::Client::create(&ipmiClient, &cfg, this, ipmiBuffer);
	if (ret != 0) {
		delete[] ipmiBuffer;
		delete[] workBuffer;
		return ret;
	}

	int connectResult = 0;
	ret = ipmiClient->connect(param, 20, &connectResult);
	if (ret != 0) {
		int err = WEB_DL_SVC_ERR_ALREADY_INIT;
		if (ret == DL_IPMI_ERR_CONNECT_REFUSED)
			err = WEB_DL_SVC_ERR_AUTH_FAIL;
		else if (ret == DL_IPMI_ERR_SERVER_RETURNED)
			err = connectResult;
		ipmiClient->destroy();
		delete[] ipmiBuffer;
		delete[] workBuffer;
		return err;
	}

	connState = -1;
	taskState = -1;
	ipcState = -1;
	return 0;
}

int WebDownloadIpmiClient::Disconnect()
{
	if (ipmiClient == NULL)
		return WEB_DL_SVC_ERR_BUSY;
	if (ipmiClient->disconnect() == DL_IPMI_ERR_BUSY)
		return WEB_DL_SVC_ERR_CONNECT;

	ipmiClient->destroy();
	ipmiClient = NULL;
	delete[] ipmiBuffer;
	ipmiBuffer = NULL;
	delete[] workBuffer;
	workBuffer = NULL;
	return 0;
}

int WebDownloadIpmiClient::Cancel(int32_t taskId)
{
	return DlIpmiRpcCancel(ipmiClient, taskId);
}

int WebDownloadIpmiClient::Resume(int32_t taskId)
{
	return DlIpmiRpcResume(ipmiClient, taskId);
}

int WebDownloadIpmiClient::Pause(int32_t taskId)
{
	return DlIpmiRpcPause(ipmiClient, taskId);
}

int WebDownloadIpmiClient::QueryInfo(const void *req, const void *auth, void *outInfo)
{
	return DlIpmiRpcQueryInfo(ipmiClient, req, auth, outInfo);
}

int WebDownloadIpmiClient::StartTask(const void *req, const void *auth, const void *meta,
				     int32_t *outTaskId)
{
	return DlIpmiRpcStartTask(ipmiClient, req, auth, meta, outTaskId);
}

int WebDlIpmiInitialize(const void *connectParam)
{
	if (connectParam == NULL)
		return WEB_DL_SVC_ERR_INVALID_ARG;

	uint32_t prev = __sync_fetch_and_add(&s_dlIpmiRefCount, 1);
	if (prev != 0) {
		if (s_dlIpmiClient != NULL)
			return 0;
		__sync_lock_test_and_set(&s_dlIpmiRefCount, 0);
		return WEB_DL_SVC_ERR_ALREADY_INIT;
	}

	WebDownloadIpmiClient *client = new WebDownloadIpmiClient;
	if (client != NULL) {
		client->ipmiClient = NULL;
		client->ipmiBuffer = NULL;
		client->workBuffer = NULL;
	}
	s_dlIpmiClient = client;
	if (client == NULL) {
		__sync_lock_test_and_set(&s_dlIpmiRefCount, 0);
		return WEB_DL_SVC_ERR_NO_MEM;
	}

	int ret = client->Connect(connectParam);
	if (ret != 0) {
		if (s_dlIpmiClient != NULL)
			delete s_dlIpmiClient;
		s_dlIpmiClient = NULL;
		__sync_lock_test_and_set(&s_dlIpmiRefCount, 0);
	}
	return ret;
}

int WebDlIpmiTerminate(int32_t unused)
{
	(void)unused;
	if (s_dlIpmiClient == NULL)
		return WEB_DL_SVC_ERR_NOT_INIT;

	__sync_sub_and_fetch(&s_dlIpmiRefCount, 1);
	if (s_dlIpmiRefCount != 0)
		return 0;

	int ret = s_dlIpmiClient->Disconnect();
	if (ret == 0) {
		if (s_dlIpmiClient != NULL)
			delete s_dlIpmiClient;
		s_dlIpmiClient = NULL;
		return 0;
	}
	return ret;
}

int WebDlIpmiCancel(int32_t taskId)
{
	if (s_dlIpmiClient != NULL)
		return s_dlIpmiClient->Cancel(taskId);
	return WEB_DL_SVC_ERR_NOT_INIT;
}

int WebDlIpmiResume(int32_t taskId)
{
	if (s_dlIpmiClient != NULL)
		return s_dlIpmiClient->Resume(taskId);
	return WEB_DL_SVC_ERR_NOT_INIT;
}

int WebDlIpmiPause(int32_t taskId)
{
	if (s_dlIpmiClient != NULL)
		return s_dlIpmiClient->Pause(taskId);
	return WEB_DL_SVC_ERR_NOT_INIT;
}

int WebDlIpmiQueryInfo(const void *req, const void *auth, void *outInfo)
{
	if (s_dlIpmiClient == NULL)
		return WEB_DL_SVC_ERR_NOT_INIT;
	if (req != NULL && outInfo != NULL)
		return s_dlIpmiClient->QueryInfo(req, auth, outInfo);
	return WEB_DL_SVC_ERR_INVALID_ARG;
}

int WebDlIpmiStartTask(const void *req, const void *auth, const void *meta, int32_t *outTaskId)
{
	if (s_dlIpmiClient == NULL)
		return WEB_DL_SVC_ERR_NOT_INIT;
	if (req != NULL && auth != NULL && meta != NULL)
		return s_dlIpmiClient->StartTask(req, auth, meta, outTaskId);
	return WEB_DL_SVC_ERR_INVALID_ARG;
}
