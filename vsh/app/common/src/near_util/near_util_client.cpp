/*
 * NearUtilClient: per-operation IPMI connection wrapper to NearUtilService (NPXS10032).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <appmgr.h>
#include <libkernel/libkernel.h>
#include "near_util_internal.h"

NearUtilClient::NearUtilClient()
	: m_client(NULL), m_mspace(NULL), m_workBuffer(NULL)
{
}

SceInt32 NearUtilClient::connect()
{
	int retryCount = 0;
	int connectResult;

	while (m_client->connect(NULL, 0, &connectResult) != 0) {
		if (retryCount >= NEAR_IPC_CONNECT_RETRIES)
			return NEAR_ERROR_CONNECT_FAILED;
		sceAppMgrLaunchAppByUri(0, "nearutil:");
		retryCount++;
		sceKernelDelayThread(NEAR_IPC_CONNECT_DELAY_US);
	}
	return 0;
}

SceInt32 NearUtilClient::initialize(void *mspace)
{
	if (m_client != NULL)
		return 0;

	m_mspace = mspace;

	IPMI::Client::Config config;
	sceClibStrncpy(config.serviceName, "NearUtilService", sizeof(config.serviceName));
	config.budget = 2;
	config.maxSyncCallInSize = NEAR_IPC_MAX_SYNC_SIZE;
	config.maxSyncCallOutSize = NEAR_IPC_MAX_SYNC_SIZE;

	SceSize clientBufSize = IPMI::Client::getBufferSize(&config);
	void *clientMem = sceClibMspaceMalloc(m_mspace, clientBufSize);
	if (clientMem == NULL)
		return SCE_NEAR_ERROR_NO_MEMORY;

	m_workBuffer = sceClibMspaceMalloc(m_mspace, NEAR_IPC_WORK_BUFFER_SIZE);
	if (m_workBuffer == NULL) {
		sceClibMspaceFree(m_mspace, clientMem);
		return SCE_NEAR_ERROR_NO_MEMORY;
	}

	if (IPMI::Client::create(&m_client, &config, this, clientMem) != 0) {
		sceClibMspaceFree(m_mspace, clientMem);
		sceClibMspaceFree(m_mspace, m_workBuffer);
		m_workBuffer = NULL;
		m_client = NULL;
		return SCE_NEAR_ERROR_NO_MEMORY;
	}

	if (connect() != 0) {
		m_client->destroy();
		sceClibMspaceFree(m_mspace, clientMem);
		sceClibMspaceFree(m_mspace, m_workBuffer);
		m_workBuffer = NULL;
		m_client = NULL;
		return NEAR_ERROR_CONNECT_FAILED;
	}

	return 0;
}

SceInt32 NearUtilClient::finalize()
{
	if (m_client == NULL)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	if (m_client->disconnect() != 0)
		m_client->terminateConnection();

	m_client->destroy();
	sceClibMspaceFree(m_mspace, m_client);
	m_client = NULL;

	if (m_workBuffer != NULL) {
		sceClibMspaceFree(m_mspace, m_workBuffer);
		m_workBuffer = NULL;
	}
	return 0;
}

SceInt32 NearUtilClient::registerApp(const SceNpCommunicationId *commId,
				     const SceAppMgrAppStatus *appStatus, SceUInt32 version)
{
	return nearUtilIpcRegisterApp(m_client, commId, appStatus, version);
}

SceInt32 NearUtilClient::setGift(SceNearGiftId giftId, const SceNpCommunicationId *commId,
				 const SceAppMgrAppStatus *appStatus,
				 const NearGiftRecord *record,
				 SceUInt32 imageSize, const void *image,
				 SceUInt32 dataSize, const void *data)
{
	return nearUtilIpcSetGift(m_client, giftId, commId, appStatus, record,
				  imageSize, image, dataSize, data);
}

SceInt32 NearUtilClient::getGift(const SceNpCommunicationId *commId,
				 const SceAppMgrAppStatus *appStatus, SceUInt32 version,
				 NearGiftRecord *outRecord, NearGiftPayload *outPayload)
{
	return nearUtilIpcGetGift(m_client, commId, appStatus, version, outRecord, outPayload);
}

SceInt32 NearUtilClient::deleteGift(const SceNpCommunicationId *commId,
				    const SceAppMgrAppStatus *appStatus, SceNearGiftId giftId)
{
	return nearUtilIpcDeleteGift(m_client, commId, appStatus, giftId);
}

SceInt32 NearUtilClient::getDiscoveredGifts(const SceNpCommunicationId *commId, SceUInt32 version,
					    SceUInt32 maxCount, SceUInt32 *outCount,
					    NearGiftRecord *outRecords)
{
	return nearUtilIpcGetDiscoveredGifts(m_client, commId, version, maxCount,
					     outCount, outRecords);
}

SceInt32 NearUtilClient::deleteDiscoveredGift(const SceNpCommunicationId *commId,
					      const SceNpId *senderNpId, SceNearGiftId giftId)
{
	return nearUtilIpcDeleteDiscoveredGift(m_client, commId, senderNpId, giftId);
}

SceInt32 NearUtilClient::ignoreDiscoveredGift(const SceNpCommunicationId *commId,
					      const SceNpId *senderNpId, SceNearGiftId giftId)
{
	return nearUtilIpcIgnoreDiscoveredGift(m_client, commId, senderNpId, giftId);
}

SceInt32 NearUtilClient::getNeighbors(SceUInt32 maxCount, SceInt32 *outCount,
				      NearNeighborEntry *outEntries, SceRtcTick *outLastFoundTime)
{
	return nearUtilIpcGetNeighbors(m_client, maxCount, outCount, outEntries, outLastFoundTime);
}

SceInt32 NearUtilClient::getMyStatus(SceNearMyStatus *outStatus)
{
	return nearUtilIpcGetMyStatus(m_client, outStatus);
}

SceInt32 NearUtilClient::setGift2(SceNearGiftId giftId, const SceNpCommunicationId *commId,
				  const SceAppMgrAppStatus *appStatus,
				  const NearGiftRecord *record,
				  const SceNearGiftInfo2 *localizedInfos,
				  SceUInt32 imageSize, const void *image,
				  SceUInt32 dataSize, const void *data)
{
	return nearUtilIpcSetGift2(m_client, giftId, commId, appStatus, record, localizedInfos,
				   imageSize, image, dataSize, data);
}
