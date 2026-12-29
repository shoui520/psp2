/*
 * NearBGService IPMI server and its dispatcher thread.
 */
#include "auto_checkin.h"

#include <std/stdlib.h>
#include <std/string.h>

static paf::common::SharedPtr<NearIPCServerThread> s_serverThread;

NearBGServiceServer::~NearBGServiceServer()
{
}

int NearBGServiceServer::Initialize()
{
	if (m_server != NULL)
		return NEAR_BG_SERVICE_ERR_BUSY;

	sce_paf_memset(m_sessions, 0, sizeof(m_sessions));
	m_sessionCount = 0;

	IPMI::Server::Config config;
	config.maxRequestSize = NEAR_BG_SERVICE_QUEUE_SIZE;
	config.maxMessageSize = NEAR_BG_SERVICE_QUEUE_SIZE;
	config.pEventHandler = this;
	config.serviceName[0] = '\0';
	sce_paf_strncpy(config.serviceName, NEAR_BG_SERVICE_NAME, sizeof(config.serviceName));
	config.reserved = 0;
	config.budget = 0;
	config.openLimit = -1;

	m_workBufferSize = IPMI::Server::getWorkBufferSize(&config);
	void *handlerBuf = sce_paf_malloc(NEAR_BG_SERVICE_EVENT_BUF_SIZE);
	m_workBuffer = sce_paf_memalign(0x10, m_workBufferSize);
	if (handlerBuf == NULL || m_workBuffer == NULL) {
		sce_paf_free(handlerBuf);
		sce_paf_free(m_workBuffer);
		return NEAR_BG_SERVICE_ERR_NO_MEMORY;
	}

	int ret = IPMI::Server::create(&m_server, &config, this, handlerBuf);
	if (ret != 0) {
		sce_paf_free(handlerBuf);
		sce_paf_free(m_workBuffer);
		return ret;
	}
	return 0;
}

int NearBGServiceServer::Finalize()
{
	if (m_server == NULL)
		return NEAR_BG_SERVICE_ERR_NOT_STARTED;
	if (m_sessionCount != 0)
		return NEAR_BG_SERVICE_ERR_BUSY;

	int ret = m_server->destroy();
	if (ret == 0) {
		sce_paf_free(m_server);
		m_server = NULL;
		sce_paf_free(m_workBuffer);
		m_workBuffer = NULL;
		return 0;
	}
	return ret;
}

int NearBGServiceServer::Run()
{
	if (m_server == NULL)
		return NEAR_BG_SERVICE_ERR_NOT_STARTED;
	m_server->runDispatcher(m_workBuffer, m_workBufferSize);
	return 0;
}

int NearBGServiceServer::Shutdown()
{
	if (m_server != NULL)
		return m_server->shutdownDispatcher();
	return NEAR_BG_SERVICE_ERR_NOT_STARTED;
}

void NearBGServiceServer::onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					       const IPMI::DataInfo *pInList, SceUInt32 inCount,
					       IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	DispatchSync(pSession, methodId, pInList, inCount, pOutList, outCount);
}

void NearBGServiceServer::onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
						SceUInt32 methodId, const IPMI::DataInfo *pInList,
						SceUInt32 inCount)
{
	(void)pSession;
	(void)requestId;
	(void)methodId;
	(void)pInList;
	(void)inCount;
	DispatchAsync();
}

int NearBGServiceServer::onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
				     const void *pParam, SceSize paramSize)
{
	(void)pParam;
	if (paramSize != 1)
		return NEAR_BG_SERVICE_ERR_BAD_PARAM;
	if (m_sessionCount == NEAR_BG_SERVICE_MAX_SESSIONS)
		return NEAR_BG_SERVICE_ERR_MAX_SESSIONS;

	m_sessionCount++;
	IPMI::Session **slot = NULL;
	for (int i = 0; i < NEAR_BG_SERVICE_MAX_SESSIONS; ++i) {
		if (m_sessions[i] == NULL) {
			slot = &m_sessions[i];
			break;
		}
	}

	void *mem = sce_paf_malloc(pConfig->bufferSize);
	if (mem == NULL) {
		m_sessionCount--;
		return NEAR_BG_SERVICE_ERR_NO_MEMORY;
	}

	if (pServer->createSession(slot, this, mem) == IPMI_ERROR_NO_CLIENT) {
		sce_paf_free(mem);
		m_sessionCount--;
		return NEAR_BG_SERVICE_ERR_REJECTED;
	}
	return 0;
}

void NearBGServiceServer::onSessionClosedByClient(IPMI::Session *pSession)
{
	IPMI::Session **slot = NULL;
	for (int i = 0; i < NEAR_BG_SERVICE_MAX_SESSIONS; ++i) {
		if (m_sessions[i] == pSession) {
			slot = &m_sessions[i];
			break;
		}
	}

	pSession->destroy();
	sce_paf_free(pSession);
	*slot = NULL;
	m_sessionCount--;
	if (m_server != NULL)
		m_server->shutdownDispatcher();
}

void NearBGServiceServer::onSessionKilled(IPMI::Session *pSession)
{
	onSessionClosedByClient(pSession);
}

int NearBGServiceServer::DispatchAsync()
{
	return IPMI_ERROR_UNKNOWN_METHOD;
}

int NearBGServiceServer::DispatchSync(IPMI::Session *pSession, SceUInt32 methodId,
				      const IPMI::DataInfo *pInList, SceUInt32 inCount,
				      IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	(void)pInList;
	(void)inCount;

	switch (methodId) {
	case NEAR_BG_SERVICE_METHOD_GET_ITEM_DOWNLOAD_STATUS: {
		int res = HandleGetItemDownloadStatus(pSession, (NearItemDownloadStatus *)pOutList->pBuffer);
		pOutList->outSize = sizeof(NearItemDownloadStatus);
		return pSession->respondToSyncMethodRequest(res, pOutList, outCount);
	}
	case NEAR_BG_SERVICE_METHOD_CANCEL_ITEM_DOWNLOAD: {
		int res = HandleCancelItemDownload(pSession);
		return pSession->respondToSyncMethodRequest(res, pOutList, outCount);
	}
	case NEAR_BG_SERVICE_METHOD_GET_CHECKIN_STATUS: {
		int res = HandleGetCheckinStatus(pSession, (NearCheckinStatus *)pOutList->pBuffer);
		pOutList->outSize = sizeof(NearCheckinStatus);
		return pSession->respondToSyncMethodRequest(res, pOutList, outCount);
	}
	case NEAR_BG_SERVICE_METHOD_CANCEL_CHECKIN: {
		int res = HandleCancelCheckin(pSession);
		return pSession->respondToSyncMethodRequest(res, pOutList, outCount);
	}
	case NEAR_BG_SERVICE_METHOD_GET_MODE: {
		int res = HandleGetMode(pSession, (SceInt32 *)pOutList->pBuffer);
		pOutList->outSize = sizeof(SceInt32);
		return pSession->respondToSyncMethodRequest(res, pOutList, outCount);
	}
	case NEAR_BG_SERVICE_METHOD_IS_BUSY: {
		int res = HandleIsBusy(pSession, (bool *)pOutList->pBuffer);
		pOutList->outSize = sizeof(bool);
		return pSession->respondToSyncMethodRequest(res, pOutList, outCount);
	}
	case NEAR_BG_SERVICE_METHOD_GET_READY: {
		int res = HandleGetReady(pSession, (NearBGServiceReady *)pOutList->pBuffer);
		pOutList->outSize = sizeof(NearBGServiceReady);
		return pSession->respondToSyncMethodRequest(res, pOutList, outCount);
	}
	default:
		return IPMI_ERROR_UNKNOWN_METHOD;
	}
}

int NearBGServiceServer::HandleGetItemDownloadStatus(IPMI::Session *pSession,
						     NearItemDownloadStatus *outStatus)
{
	(void)pSession;
	if (outStatus == NULL)
		return NEAR_BG_SERVICE_ERR_NULL_OUT;
	if (nearGetItemDownloadStatus(outStatus) != 0)
		return NEAR_BG_SERVICE_ERR_UNKNOWN;
	return 0;
}

int NearBGServiceServer::HandleCancelItemDownload(IPMI::Session *pSession)
{
	(void)pSession;
	nearCancelItemDownload();
	return 0;
}

int NearBGServiceServer::HandleGetCheckinStatus(IPMI::Session *pSession,
						NearCheckinStatus *outStatus)
{
	(void)pSession;
	if (outStatus == NULL)
		return NEAR_BG_SERVICE_ERR_NULL_OUT;
	nearGetCheckinStatus(outStatus);
	return 0;
}

int NearBGServiceServer::HandleCancelCheckin(IPMI::Session *pSession)
{
	(void)pSession;
	nearRequestCancelCheckin();
	return 0;
}

int NearBGServiceServer::HandleGetMode(IPMI::Session *pSession, SceInt32 *outMode)
{
	(void)pSession;
	if (outMode == NULL)
		return NEAR_BG_SERVICE_ERR_NULL_OUT;
	*outMode = nearGetMode();
	return 0;
}

int NearBGServiceServer::HandleIsBusy(IPMI::Session *pSession, bool *outBusy)
{
	(void)pSession;
	if (outBusy == NULL)
		return NEAR_BG_SERVICE_ERR_NULL_OUT;
	*outBusy = nearIsBusy();
	return 0;
}

int NearBGServiceServer::HandleGetReady(IPMI::Session *pSession, NearBGServiceReady *outReady)
{
	(void)pSession;
	if (outReady == NULL)
		return NEAR_BG_SERVICE_ERR_NULL_OUT;
	nearGetReady(&outReady->initialized, &outReady->permitted);
	return 0;
}

NearIPCServerThread::NearIPCServerThread()
	: paf::thread::Thread(0x10000114, 0x1000, "SceNearIPCServerThread", NULL)
	, m_ipcServer(NULL)
{
	m_ipcServer = new NearBGServiceServer();
}

NearIPCServerThread::~NearIPCServerThread()
{
	if (m_ipcServer != NULL)
		delete m_ipcServer;
	m_ipcServer = NULL;
}

void NearIPCServerThread::EntryFunction()
{
	if (m_ipcServer != NULL) {
		m_ipcServer->Initialize();
		m_ipcServer->Run();
		m_ipcServer->Finalize();
	}
}

int nearBGServiceStart()
{
	if (s_serverThread.get() != NULL)
		return NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;

	s_serverThread = paf::common::SharedPtr<NearIPCServerThread>(new NearIPCServerThread());
	if (s_serverThread.get() == NULL)
		return NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;

	int ret = s_serverThread->Start();
	if (ret == 0)
		return 0;
	return ret;
}

void nearBGServiceWait(int timeoutMs, int intervalMs)
{
	for (int elapsed = 0; ; elapsed += intervalMs) {
		bool alive = false;
		if (s_serverThread.get() != NULL)
			alive = s_serverThread->IsAlive();
		if (!alive || elapsed > timeoutMs)
			break;
		paf::thread::Sleep(intervalMs);
	}
}

void nearBGServiceStop()
{
	if (s_serverThread.get() != NULL) {
		if (s_serverThread->m_ipcServer != NULL) {
			s_serverThread->m_ipcServer->Shutdown();
			s_serverThread->Cancel();
		}
		while (s_serverThread->IsAlive())
			paf::thread::Sleep(1);
		s_serverThread.reset();
	}
}
