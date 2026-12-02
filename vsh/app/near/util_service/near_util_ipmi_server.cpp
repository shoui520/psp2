/*
 * SceNearUtilService IPMI server ("NearUtilService") lifecycle and dispatch.
 */
#include "near_util_service.h"

#include <std/stdlib.h>
#include <std/string.h>

namespace {

enum {
	NEAR_UTIL_SERVER_MEM_SIZE = 0x100,
	NEAR_UTIL_MAX_MSG_SIZE = 263168
};

} /* namespace */

int NearUtilServiceServer::Start()
{
	if (m_server != NULL)
		return -2;

	int err = nearUtilInitService();
	if (err != 0)
		return err;

	IPMI::Server::Config cfg;
	sce_paf_strncpy(cfg.serviceName, "NearUtilService", sizeof(cfg.serviceName));
	cfg.maxMessageSize = NEAR_UTIL_MAX_MSG_SIZE;
	cfg.pEventHandler = this;
	cfg.budget = IPMI::USER_BUDGET;

	m_workBufferSize = IPMI::Server::getWorkBufferSize(&cfg);
	void *srvMem = sce_paf_malloc(NEAR_UTIL_SERVER_MEM_SIZE);
	m_workBuffer = sce_paf_memalign(16, m_workBufferSize);
	if (srvMem == NULL || m_workBuffer == NULL) {
		sce_paf_free(srvMem);
		sce_paf_free(m_workBuffer);
		return -100;
	}

	err = IPMI::Server::create(&m_server, &cfg, this, srvMem);
	if (err != 0) {
		sce_paf_free(srvMem);
		sce_paf_free(m_workBuffer);
	}
	return err;
}

int NearUtilServiceServer::Stop()
{
	if (m_server == NULL)
		return -4;
	if (nearUtilGetSessionCount() > 0)
		return -2;

	int err = m_server->destroy();
	if (err == 0) {
		sce_paf_free(m_server);
		m_server = NULL;
		sce_paf_free(m_workBuffer);
		nearUtilTermService();
		return 0;
	}
	return err;
}

int NearUtilServiceServer::TryDispatch()
{
	if (m_server == NULL)
		return -106;
	return m_server->tryDispatch(m_workBuffer, m_workBufferSize);
}

void NearUtilServiceServer::onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
						 const IPMI::DataInfo *pInList, SceUInt32 inCount,
						 IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	nearUtilDispatchSync(pSession, methodId, pInList, inCount, pOutList, outCount);
}

void NearUtilServiceServer::onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
						  SceUInt32 methodId, const IPMI::DataInfo *pInList,
						  SceUInt32 inCount)
{
	nearUtilDispatchAsync(pSession, requestId, methodId, pInList, inCount);
}

int NearUtilServiceServer::onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
				       const void *pParam, SceSize paramSize)
{
	(void)pParam;
	(void)paramSize;

	if (pServer != m_server || m_closing)
		return -999;

	NearUtilSession *entry = NULL;
	int err = nearUtilCreateSession(&entry);
	if (err != 0)
		return err;

	void *mem = sce_paf_malloc(pConfig->bufferSize);
	if (mem == NULL) {
		nearUtilDestroySession(entry);
		return -7;
	}

	if (pServer->createSession(&entry->session, this, mem) == IPMI_ERROR_NO_CLIENT) {
		sce_paf_free(mem);
		nearUtilDestroySession(entry);
		return -3;
	}
	return 0;
}

void NearUtilServiceServer::onSessionClosedByClient(IPMI::Session *pSession)
{
	m_closing = true;
	NearUtilSession *entry = nearUtilFindSession(pSession);
	if (entry != NULL) {
		pSession->destroy();
		nearUtilDestroySession(entry);
	}
	nearUtilDestroySelfIfNeeded();
}

void NearUtilServiceServer::onSessionKilled(IPMI::Session *pSession)
{
	m_closing = true;
	NearUtilSession *entry = nearUtilFindSession(pSession);
	if (entry != NULL) {
		pSession->destroy();
		nearUtilDestroySession(entry);
	}
	nearUtilDestroySelfIfNeeded();
}

int nearUtilDispatchSync(IPMI::Session *pSession, SceUInt32 methodId,
			 const IPMI::DataInfo *pInList, SceUInt32 inCount,
			 IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	(void)inCount;

	switch (methodId) {
	case NEAR_IPC_METHOD_REGISTER_APP: {
		const SceUInt32 *version = static_cast<const SceUInt32 *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		const SceAppMgrAppStatus *appStatus =
			static_cast<const SceAppMgrAppStatus *>(pInList[2].pData);
		int ret = nearUtilRegisterApp(pSession, commId, appStatus, *version);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_SET_GIFT: {
		const SceUInt32 *header = static_cast<const SceUInt32 *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		const SceAppMgrAppStatus *appStatus =
			static_cast<const SceAppMgrAppStatus *>(pInList[2].pData);
		const NearGiftRecord *record =
			static_cast<const NearGiftRecord *>(pInList[3].pData);
		int ret = nearUtilSetGift(pSession, header[0], commId, appStatus, record,
					  header[1], pInList[4].pData,
					  header[2], pInList[5].pData);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_GET_GIFT: {
		const SceUInt32 *version = static_cast<const SceUInt32 *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		const SceAppMgrAppStatus *appStatus =
			static_cast<const SceAppMgrAppStatus *>(pInList[2].pData);
		NearGiftRecord *outRecord = static_cast<NearGiftRecord *>(pOutList[0].pBuffer);
		NearGiftPayload *outPayload = static_cast<NearGiftPayload *>(pOutList[1].pBuffer);
		int ret = nearUtilGetGift(pSession, commId, appStatus, *version,
					  outRecord, outPayload);
		pOutList[0].outSize = sizeof(NearGiftRecord);
		pOutList[1].outSize = sizeof(NearGiftPayload);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_DELETE_GIFT: {
		const SceNearGiftId *giftId = static_cast<const SceNearGiftId *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		const SceAppMgrAppStatus *appStatus =
			static_cast<const SceAppMgrAppStatus *>(pInList[2].pData);
		int ret = nearUtilDeleteGift(pSession, commId, appStatus, *giftId);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_GET_DISCOVERED_GIFTS: {
		const SceUInt32 *header = static_cast<const SceUInt32 *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		SceUInt32 maxCount = header[1];
		SceUInt32 *outCountPtr = static_cast<SceUInt32 *>(pOutList[0].pBuffer);
		NearGiftRecord *outRecords = static_cast<NearGiftRecord *>(pOutList[1].pBuffer);
		int ret = nearUtilGetDiscoveredGifts(pSession, commId, header[0], maxCount,
						     outCountPtr, outRecords);
		pOutList[0].outSize = sizeof(SceUInt32);
		pOutList[1].outSize = sizeof(NearGiftRecord) * maxCount;
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_DELETE_DISCOVERED_GIFT: {
		const SceNearGiftId *giftId = static_cast<const SceNearGiftId *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		const SceNpId *senderNpId = static_cast<const SceNpId *>(pInList[2].pData);
		int ret = nearUtilDeleteDiscoveredGift(pSession, commId, senderNpId, *giftId);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_IGNORE_DISCOVERED_GIFT: {
		const SceNearGiftId *giftId = static_cast<const SceNearGiftId *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		const SceNpId *senderNpId = static_cast<const SceNpId *>(pInList[2].pData);
		int ret = nearUtilIgnoreDiscoveredGift(pSession, commId, senderNpId, *giftId);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_GET_NEIGHBORS: {
		const SceUInt32 *maxCountPtr = static_cast<const SceUInt32 *>(pInList[0].pData);
		SceUInt32 maxCount = *maxCountPtr;
		SceInt32 *outCountPtr = static_cast<SceInt32 *>(pOutList[0].pBuffer);
		NearNeighborEntry *outEntries =
			static_cast<NearNeighborEntry *>(pOutList[1].pBuffer);
		SceRtcTick *outLastFoundTime = static_cast<SceRtcTick *>(pOutList[2].pBuffer);
		int ret = nearUtilGetNeighbors(pSession, maxCount, outCountPtr,
					       outEntries, outLastFoundTime);
		pOutList[0].outSize = sizeof(SceInt32);
		pOutList[1].outSize = sizeof(NearNeighborEntry) * maxCount;
		pOutList[2].outSize = sizeof(SceRtcTick);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_GET_MY_STATUS: {
		SceNearMyStatus *outStatus = static_cast<SceNearMyStatus *>(pOutList[0].pBuffer);
		int ret = nearUtilGetMyStatus(pSession, outStatus);
		pOutList[0].outSize = sizeof(SceNearMyStatus);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_SET_GIFT2: {
		const SceUInt32 *header = static_cast<const SceUInt32 *>(pInList[0].pData);
		const SceNpCommunicationId *commId =
			static_cast<const SceNpCommunicationId *>(pInList[1].pData);
		const SceAppMgrAppStatus *appStatus =
			static_cast<const SceAppMgrAppStatus *>(pInList[2].pData);
		const NearGiftRecord *record =
			static_cast<const NearGiftRecord *>(pInList[3].pData);
		const SceNearGiftInfo2 *localizedInfos =
			static_cast<const SceNearGiftInfo2 *>(pInList[4].pData);
		int ret = nearUtilSetGift2(pSession, header[0], commId, appStatus, record,
					   localizedInfos, header[1], pInList[5].pData,
					   header[2], pInList[6].pData);
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	case NEAR_IPC_METHOD_NOOP: {
		int ret = nearUtilNoop();
		return pSession->respondToSyncMethodRequest(ret, pOutList, outCount);
	}
	default:
		return IPMI_ERROR_UNKNOWN_METHOD;
	}
}

int nearUtilDispatchAsync(IPMI::Session *pSession, SceUInt32 requestId, SceUInt32 methodId,
			  const IPMI::DataInfo *pInList, SceUInt32 inCount)
{
	(void)pSession;
	(void)requestId;
	(void)methodId;
	(void)pInList;
	(void)inCount;
	return IPMI_ERROR_UNKNOWN_METHOD;
}
