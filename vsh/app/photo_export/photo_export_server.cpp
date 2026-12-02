/*
 * ScePhotoExport IPMI server ("PhotoExportSrv") lifecycle and event handler.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "photo_export.h"

namespace {

enum {
	PHOTO_EXPORT_SERVER_MEM_SIZE = 0x100,
	PHOTO_EXPORT_MAX_MSG_SIZE = 17408
};

} /* namespace */

int32_t PhotoExportServer::Start()
{
	if (m_server != NULL)
		return PHOTO_EXPORT_ERR_BUSY;

	int32_t err = photoExportInitAppUtil();
	if (err != 0)
		return err;

	IPMI::Server::Config cfg;
	sce_paf_strncpy(cfg.serviceName, "PhotoExportSrv", sizeof(cfg.serviceName));
	cfg.maxMessageSize = PHOTO_EXPORT_MAX_MSG_SIZE;
	cfg.pEventHandler = this;
	cfg.budget = IPMI::USER_BUDGET;

	m_workBufferSize = IPMI::Server::getWorkBufferSize(&cfg);
	void *srvMem = sce_paf_malloc(PHOTO_EXPORT_SERVER_MEM_SIZE);
	m_workBuffer = sce_paf_memalign(16, m_workBufferSize);
	if (srvMem == NULL || m_workBuffer == NULL) {
		sce_paf_free(srvMem);
		sce_paf_free(m_workBuffer);
		return PHOTO_EXPORT_ERR_NOMEM;
	}

	err = IPMI::Server::create(&m_server, &cfg, this, srvMem);
	if (err != 0) {
		sce_paf_free(srvMem);
		sce_paf_free(m_workBuffer);
	}
	return err;
}

int32_t PhotoExportServer::Stop()
{
	if (m_server == NULL)
		return PHOTO_EXPORT_ERR_NOT_INIT;
	if (photoExportGetSessionCount() > 0)
		return PHOTO_EXPORT_ERR_BUSY;

	int32_t err = m_server->destroy();
	if (err == 0) {
		sce_paf_free(m_server);
		m_server = NULL;
		sce_paf_free(m_workBuffer);
		photoExportTermAppUtil();
		return 0;
	}
	return err;
}

int32_t PhotoExportServer::TryDispatch()
{
	if (m_server == NULL)
		return PHOTO_EXPORT_ERR_NOT_INIT;
	return m_server->tryDispatch(m_workBuffer, m_workBufferSize);
}

void PhotoExportServer::onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					     const IPMI::DataInfo *pInList, SceUInt32 inCount,
					     IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	photoExportDispatchSync(pSession, methodId, pInList, inCount, pOutList, outCount);
}

void PhotoExportServer::onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
					      SceUInt32 methodId, const IPMI::DataInfo *pInList,
					      SceUInt32 inCount)
{
	photoExportDispatchAsync(pSession, requestId, methodId, pInList, inCount);
}

int PhotoExportServer::onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
				   const void *pParam, SceSize paramSize)
{
	(void)pParam;
	(void)paramSize;

	if (pServer != m_server)
		return PHOTO_EXPORT_ERR_INTERNAL;

	PhotoExportSession *entry = NULL;
	int32_t err = photoExportCreateSession(&entry);
	if (err != 0)
		return err;

	void *mem = sce_paf_malloc(pConfig->bufferSize);
	if (mem == NULL) {
		photoExportDestroySession(entry);
		return PHOTO_EXPORT_ERR_NOMEM;
	}

	if (pServer->createSession(&entry->session, this, mem) == IPMI_ERR_NO_MEMORY) {
		sce_paf_free(mem);
		photoExportDestroySession(entry);
		return PHOTO_EXPORT_ERR_REFUSED;
	}
	return 0;
}

void PhotoExportServer::onSessionClosedByClient(IPMI::Session *pSession)
{
	PhotoExportSession *entry = photoExportFindSession(pSession);
	if (entry != NULL) {
		pSession->destroy();
		photoExportDestroySession(entry);
	}
}

void PhotoExportServer::onSessionKilled(IPMI::Session *pSession)
{
	PhotoExportSession *entry = photoExportFindSession(pSession);
	if (entry != NULL) {
		if (entry->job.get() != NULL)
			entry->job->Cancel();
		pSession->destroy();
		photoExportDestroySession(entry);
	}
}
