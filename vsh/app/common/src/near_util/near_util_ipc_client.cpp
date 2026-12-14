/*
 * Synchronous IPMI method calls to NearUtilService (NPXS10032, methods 0x12340000..0x12340009).
 */
#include <stddef.h>
#include <scetypes.h>
#include "near_util_internal.h"

SceInt32 nearUtilIpcRegisterApp(IPMI::Client *client, const SceNpCommunicationId *commId,
				const SceAppMgrAppStatus *appStatus, SceUInt32 version)
{
	int result = 0;
	SceUInt32 versionWord = version;
	IPMI::DataInfo inList[3];
	int ret;

	inList[0].pData = &versionWord;
	inList[0].dataSize = sizeof(versionWord);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	inList[2].pData = appStatus;
	inList[2].dataSize = sizeof(*appStatus);
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_REGISTER_APP, inList, 3, &result, NULL, 0);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcSetGift(IPMI::Client *client, SceNearGiftId giftId,
			    const SceNpCommunicationId *commId,
			    const SceAppMgrAppStatus *appStatus, const NearGiftRecord *record,
			    SceUInt32 imageSize, const void *image,
			    SceUInt32 dataSize, const void *data)
{
	int result = 0;
	SceUInt32 header[3];
	IPMI::DataInfo inList[6];
	int ret;

	header[0] = giftId;
	header[1] = imageSize;
	header[2] = dataSize;
	inList[0].pData = header;
	inList[0].dataSize = sizeof(header);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	inList[2].pData = appStatus;
	inList[2].dataSize = sizeof(*appStatus);
	inList[3].pData = record;
	inList[3].dataSize = sizeof(*record);
	inList[4].pData = image;
	inList[4].dataSize = imageSize;
	inList[5].pData = data;
	inList[5].dataSize = dataSize;
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_SET_GIFT, inList, 6, &result, NULL, 0);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcGetGift(IPMI::Client *client, const SceNpCommunicationId *commId,
			    const SceAppMgrAppStatus *appStatus, SceUInt32 version,
			    NearGiftRecord *outRecord, NearGiftPayload *outPayload)
{
	int result = 0;
	SceUInt32 versionWord = version;
	IPMI::DataInfo inList[3];
	IPMI::BufferInfo outList[2];
	int ret;

	inList[0].pData = &versionWord;
	inList[0].dataSize = sizeof(versionWord);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	inList[2].pData = appStatus;
	inList[2].dataSize = sizeof(*appStatus);
	outList[0].pBuffer = outRecord;
	outList[0].bufferSize = sizeof(*outRecord);
	outList[1].pBuffer = outPayload;
	outList[1].bufferSize = sizeof(*outPayload);
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_GET_GIFT, inList, 3, &result, outList, 2);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcDeleteGift(IPMI::Client *client, const SceNpCommunicationId *commId,
			       const SceAppMgrAppStatus *appStatus, SceNearGiftId giftId)
{
	int result = 0;
	SceNearGiftId giftIdWord = giftId;
	IPMI::DataInfo inList[3];
	int ret;

	inList[0].pData = &giftIdWord;
	inList[0].dataSize = sizeof(giftIdWord);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	inList[2].pData = appStatus;
	inList[2].dataSize = sizeof(*appStatus);
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_DELETE_GIFT, inList, 3, &result, NULL, 0);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcGetDiscoveredGifts(IPMI::Client *client, const SceNpCommunicationId *commId,
				       SceUInt32 version, SceUInt32 maxCount,
				       SceUInt32 *outCount, NearGiftRecord *outRecords)
{
	int result = 0;
	SceUInt32 header[2];
	IPMI::DataInfo inList[2];
	IPMI::BufferInfo outList[2];
	int ret;

	header[0] = version;
	header[1] = maxCount;
	inList[0].pData = header;
	inList[0].dataSize = sizeof(header);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	outList[0].pBuffer = outCount;
	outList[0].bufferSize = sizeof(*outCount);
	outList[1].pBuffer = outRecords;
	outList[1].bufferSize = sizeof(NearGiftRecord) * maxCount;
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_GET_DISCOVERED_GIFTS,
				       inList, 2, &result, outList, 2);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcDeleteDiscoveredGift(IPMI::Client *client,
					 const SceNpCommunicationId *commId,
					 const SceNpId *senderNpId, SceNearGiftId giftId)
{
	int result = 0;
	SceNearGiftId giftIdWord = giftId;
	IPMI::DataInfo inList[3];
	int ret;

	inList[0].pData = &giftIdWord;
	inList[0].dataSize = sizeof(giftIdWord);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	inList[2].pData = senderNpId;
	inList[2].dataSize = sizeof(*senderNpId);
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_DELETE_DISCOVERED_GIFT,
				       inList, 3, &result, NULL, 0);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcIgnoreDiscoveredGift(IPMI::Client *client,
					 const SceNpCommunicationId *commId,
					 const SceNpId *senderNpId, SceNearGiftId giftId)
{
	int result = 0;
	SceNearGiftId giftIdWord = giftId;
	IPMI::DataInfo inList[3];
	int ret;

	inList[0].pData = &giftIdWord;
	inList[0].dataSize = sizeof(giftIdWord);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	inList[2].pData = senderNpId;
	inList[2].dataSize = sizeof(*senderNpId);
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_IGNORE_DISCOVERED_GIFT,
				       inList, 3, &result, NULL, 0);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcGetNeighbors(IPMI::Client *client, SceUInt32 maxCount,
				 SceInt32 *outCount, NearNeighborEntry *outEntries,
				 SceRtcTick *outLastFoundTime)
{
	int result = 0;
	SceUInt32 maxCountWord = maxCount;
	IPMI::DataInfo inList[1];
	IPMI::BufferInfo outList[3];
	int ret;

	inList[0].pData = &maxCountWord;
	inList[0].dataSize = sizeof(maxCountWord);
	outList[0].pBuffer = outCount;
	outList[0].bufferSize = sizeof(*outCount);
	outList[1].pBuffer = outEntries;
	outList[1].bufferSize = sizeof(NearNeighborEntry) * maxCount;
	outList[2].pBuffer = outLastFoundTime;
	outList[2].bufferSize = sizeof(*outLastFoundTime);
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_GET_NEIGHBORS,
				       inList, 1, &result, outList, 3);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcGetMyStatus(IPMI::Client *client, SceNearMyStatus *outStatus)
{
	int result = 0;
	IPMI::BufferInfo outList[1];
	int ret;

	outList[0].pBuffer = outStatus;
	outList[0].bufferSize = sizeof(*outStatus);
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_GET_MY_STATUS,
				       NULL, 0, &result, outList, 1);
	if (ret != 0)
		return ret;
	return result;
}

SceInt32 nearUtilIpcSetGift2(IPMI::Client *client, SceNearGiftId giftId,
			     const SceNpCommunicationId *commId,
			     const SceAppMgrAppStatus *appStatus, const NearGiftRecord *record,
			     const SceNearGiftInfo2 *localizedInfos,
			     SceUInt32 imageSize, const void *image,
			     SceUInt32 dataSize, const void *data)
{
	int result = 0;
	SceUInt32 header[3];
	IPMI::DataInfo inList[7];
	int ret;

	header[0] = giftId;
	header[1] = imageSize;
	header[2] = dataSize;
	inList[0].pData = header;
	inList[0].dataSize = sizeof(header);
	inList[1].pData = commId;
	inList[1].dataSize = sizeof(*commId);
	inList[2].pData = appStatus;
	inList[2].dataSize = sizeof(*appStatus);
	inList[3].pData = record;
	inList[3].dataSize = sizeof(*record);
	inList[4].pData = localizedInfos;
	inList[4].dataSize = sizeof(SceNearGiftInfo2) * NEAR_LOCALIZED_GIFT_INFO_COUNT;
	inList[5].pData = image;
	inList[5].dataSize = imageSize;
	inList[6].pData = data;
	inList[6].dataSize = dataSize;
	ret = client->invokeSyncMethod(NEAR_IPC_METHOD_SET_GIFT2, inList, 7, &result, NULL, 0);
	if (ret != 0)
		return ret;
	return result;
}
