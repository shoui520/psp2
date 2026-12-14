/*
 * SceNearUtil public API and internal state.
 * Shared by libSceNearUtil (sceNear*) and libSceNearDialogUtil (sceNearUtility*,
 * compiled with -DNEAR_DIALOG_UTIL).
 */
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <system_param.h>
#include <rtc.h>
#include <apputil.h>
#include <appmgr.h>
#include <kernel/iofilemgr.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include <libkernel/libkernel.h>
#include "near_util_internal.h"

#ifdef NEAR_DIALOG_UTIL
#define NEAR_API(name) nearUtil##name
#define NEAR_LAUNCH_CMD_UPDATE_DIALOG 13
#else
#define NEAR_API(name) sceNear##name
#endif

static SceUInt8 g_initialized;
static void *g_mspace;
static SceUInt32 g_discoveredGiftCapacity;
static SceUInt32 g_discoveredGiftCount;
static NearGiftRecord *g_discoveredGifts;
static NearRegisteredGift *g_registeredGift;
static SceInt32 g_neighborCount;
static NearNeighborEntry *g_neighbors;
static SceNearMyStatus *g_myStatus;
static SceNpCommunicationId g_commId;
static SceAppMgrAppStatus g_appStatus;
static SceUInt32 g_version;
static SceRtcTick g_lastNeighborFoundTime;
static ScePfsRndDriveId g_mountPoint;
static NearOpenFile g_imageFiles[NEAR_MAX_OPEN_FILES];
static NearOpenFile g_dataFiles[NEAR_MAX_OPEN_FILES];
static SceNearGiftInfo2 *g_localizedGiftInfos;

static const SceInt32 kLanguageFallbackTable[SCE_NEAR_GIFT_LANG_MAX_NUM][NEAR_LOCALIZED_GIFT_INFO_COUNT] = {
	{ 0, 1, 9, 11, 10, 17 },
	{ 1, 3, 17, 2, 4, 5 },
	{ 2, 18, 4, 3, 5, 7 },
	{ 3, 1, 7, 2, 4, 5 },
	{ 4, 18, 2, 3, 5, 7 },
	{ 5, 18, 2, 4, 3, 7 },
	{ 6, 18, 2, 4, 3, 7 },
	{ 7, 18, 3, 2, 4, 5 },
	{ 8, 18, 2, 4, 3, 7 },
	{ 9, 1, 0, 11, 10, 7 },
	{ 10, 11, 1, 0, 9, 7 },
	{ 11, 10, 1, 0, 9, 7 },
	{ 12, 18, 2, 4, 3, 7 },
	{ 13, 18, 2, 4, 3, 7 },
	{ 14, 18, 2, 4, 3, 7 },
	{ 15, 18, 2, 4, 3, 7 },
	{ 16, 18, 2, 4, 3, 7 },
	{ 17, 1, 3, 2, 4, 5 },
	{ 18, 2, 4, 3, 5, 7 },
	{ 19, 18, 2, 4, 3, 7 },
};

static bool nearUtilIsIpmiDisconnectError(SceInt32 err)
{
	switch (err) {
	case IPMI_ERROR_CONNECTION_REFUSED:
	case IPMI_ERROR_NO_RESPONSE:
	case IPMI_ERROR_SERVER_NOT_FOUND:
	case IPMI_ERROR_NOT_CONNECTED:
	case IPMI_ERROR_TERMINATED:
		return true;
	default:
		return false;
	}
}

static bool nearUtilShouldRetryIpc(SceInt32 err)
{
	return nearUtilIsIpmiDisconnectError(err) || err == NEAR_ERROR_IPC_RETRY;
}

static SceInt32 nearUtilAcquireClient(NearUtilClient **outClient)
{
	NearUtilClient *client = (NearUtilClient *)sceClibMspaceMalloc(g_mspace, sizeof(NearUtilClient));
	if (client == NULL) {
		*outClient = NULL;
		return SCE_NEAR_ERROR_NO_MEMORY;
	}

	SceInt32 ret = sceAppMgrLaunchAppByUri(0, "nearutil:");
	if (ret != 0) {
		sceClibMspaceFree(g_mspace, client);
		*outClient = NULL;
		return ret;
	}

	new (client) NearUtilClient();
	ret = client->initialize(g_mspace);
	if (ret != 0) {
		sceClibMspaceFree(g_mspace, client);
		*outClient = NULL;
		return ret;
	}

	*outClient = client;
	return 0;
}

static void nearUtilReleaseClient(NearUtilClient *client)
{
	if (client != NULL) {
		client->finalize();
		sceClibMspaceFree(g_mspace, client);
	}
}

static SceInt32 nearUtilFindDiscoveredGift(SceNearGiftDiscoveringId discoveringId,
					   NearGiftRecord **outRecord)
{
	if (discoveringId == 0)
		return SCE_NEAR_ERROR_RETRIEVE_FAILED;
	if (g_discoveredGiftCount == 0 || g_discoveredGifts == NULL)
		return SCE_NEAR_ERROR_NOT_RETRIEVED;

	for (SceUInt32 i = 0; i < g_discoveredGiftCapacity; i++) {
		if (g_discoveredGifts[i].discoveringId == discoveringId) {
			*outRecord = &g_discoveredGifts[i];
			return 0;
		}
	}
	return SCE_NEAR_ERROR_RETRIEVE_FAILED;
}

static void nearUtilUnmountIfNoOpenFiles()
{
	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_imageFiles[i].isOpen == 1)
			return;
	}
	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_dataFiles[i].isOpen == 1)
			return;
	}

	if (g_mountPoint.drive_id[0] != '\0')
		sceAppMgrUmount(g_mountPoint.drive_id);
	sceClibMemset(&g_mountPoint, 0, sizeof(g_mountPoint));
}

static void nearUtilCloseFileSlot(NearOpenFile *fileSlot)
{
	sceIoClose(fileSlot->fd);
	fileSlot->discoveringId = 0;
	fileSlot->isOpen = 0;
	fileSlot->fileSize = 0;
	nearUtilUnmountIfNoOpenFiles();
}

static void nearUtilCloseAllFiles()
{
	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_imageFiles[i].isOpen == 1)
			nearUtilCloseFileSlot(&g_imageFiles[i]);
	}
	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_dataFiles[i].isOpen == 1)
			nearUtilCloseFileSlot(&g_dataFiles[i]);
	}

	sceClibMemset(g_imageFiles, 0, sizeof(g_imageFiles));
	sceClibMemset(g_dataFiles, 0, sizeof(g_dataFiles));
	if (g_mountPoint.drive_id[0] != '\0')
		sceAppMgrUmount(g_mountPoint.drive_id);
	sceClibMemset(&g_mountPoint, 0, sizeof(g_mountPoint));
}

static void nearUtilFreeResources()
{
	if (g_discoveredGifts != NULL) {
		sceClibMspaceFree(g_mspace, g_discoveredGifts);
		g_discoveredGifts = NULL;
	}
	if (g_registeredGift != NULL) {
		sceClibMspaceFree(g_mspace, g_registeredGift);
		g_registeredGift = NULL;
	}
	if (g_neighbors != NULL) {
		sceClibMspaceFree(g_mspace, g_neighbors);
		g_neighbors = NULL;
	}
	if (g_myStatus != NULL) {
		sceClibMspaceFree(g_mspace, g_myStatus);
		g_myStatus = NULL;
	}
	if (g_localizedGiftInfos != NULL) {
		sceClibMspaceFree(g_mspace, g_localizedGiftInfos);
		g_localizedGiftInfos = NULL;
	}
	if (g_mspace != NULL) {
		sceClibMspaceDestroy(g_mspace);
		g_mspace = NULL;
	}
}

static inline SceInt32 nearUtilValidateCommId(const SceNpCommunicationId *commId)
{
	char text[14];

	sceClibMemset(text, 0, sizeof(text));
	if (SceNpCommon_E426FEE8(commId, text, sizeof(text)) != 0)
		return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;

	for (int i = 0; i < 4; i++) {
		if (text[i] < 'A' || text[i] > 'Z')
			return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;
	}
	for (int i = 4; i < 9; i++) {
		if (text[i] < '0' || text[i] > '9')
			return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;
	}
	if (text[9] != '_')
		return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;
	for (int i = 10; i < 12; i++) {
		if (text[i] < '0' || text[i] > '9')
			return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;
	}
	if (text[12] != '\0')
		return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;

	return 0;
}

static SceInt32 nearUtilValidateCondition(const SceNearGiftCondition *condition)
{
	if (condition->probability > 100)
		return SCE_NEAR_ERROR_INVALID_CONDITION;

	for (int i = 0; i < 16; i++) {
		if (condition->reservedArea[i] != 0)
			return SCE_NEAR_ERROR_INVALID_CONDITION;
	}

	const SceUInt8 *timeBytes = (const SceUInt8 *)&condition->toTime;
	bool hasToTime = false;
	for (int i = 0; i < (int)sizeof(SceDateTime); i++) {
		if (timeBytes[i] != 0) {
			hasToTime = true;
			break;
		}
	}
	if (hasToTime && sceRtcCheckValid(&condition->toTime) != 0)
		return SCE_NEAR_ERROR_INVALID_CONDITION;

	return 0;
}

static void nearUtilFillLaunchOption(AppmgrLaunchAppByNameOption *option)
{
	sceClibMemset(option, 0, sizeof(*option));
	option->size = sizeof(*option);
	option->launchMode = 0x20000;
	option->reserved = (SceUInt32)-1;
	option->launchCallbackId = -1;
	option->paramCallbackId = -1;
	option->evictionThresholdClass = 0;
	option->resumeCreatorOnLaunchFailure = 1;
}

static SceInt32 nearUtilOpenGiftFile(NearOpenFile *fileSlot, const char *relPath,
				     SceNearGiftDiscoveringId discoveringId)
{
	char commIdStr[14];
	char fullPath[128];

	if (g_mountPoint.drive_id[0] == '\0') {
		sceClibMemset(commIdStr, 0, sizeof(commIdStr));
		SceInt32 ret = SceNpCommon_E426FEE8(&g_commId, commIdStr, sizeof(commIdStr));
		if (ret == 0)
			ret = sceAppMgrAppDataMountById(NEAR_APPMGR_MOUNT_ID, commIdStr, &g_mountPoint);
		if (ret != 0)
			return ret;
	}

	sceClibMemset(fullPath, 0, sizeof(fullPath));
	sceClibSnprintf(fullPath, sizeof(fullPath), "%s%s", g_mountPoint.drive_id, relPath);

	sceClibMemset(fileSlot, 0, sizeof(*fileSlot));
	SceUID fd = sceIoOpen(fullPath, SCE_O_RDONLY, 0);
	if (fd == SCE_ERROR_ERRNO_ENOENT) {
		nearUtilCloseFileSlot(fileSlot);
		return SCE_NEAR_ERROR_RETRIEVE_FAILED;
	}

	fileSlot->fd = fd;
	SceInt32 fileSize = (SceInt32)sceIoLseek32(fd, 0, SCE_SEEK_END);
	if (fileSize < 0) {
		nearUtilCloseFileSlot(fileSlot);
		return fileSize;
	}

	fileSlot->fileSize = fileSize;
	sceIoLseek32(fileSlot->fd, 0, SCE_SEEK_SET);
	fileSlot->discoveringId = discoveringId;
	fileSlot->isOpen = 1;
	return 0;
}

static __attribute__((noinline)) SceInt32 nearUtilCheckLang(SceUInt32 lang)
{
	switch (lang) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
		return 0;
	default:
		return NEAR_ERROR_INVALID_LANG;
	}
}

static SceInt32 nearUtilSelectLocalizedGiftInfo(SceNearGiftInfo2 *outList, SceInt32 baseLang,
						SceUInt32 giftInfoNum,
						const SceNearGiftInfo2 *giftInfoArray)
{
	sceClibMemset(outList, 0, sizeof(SceNearGiftInfo2) * NEAR_LOCALIZED_GIFT_INFO_COUNT);

	const SceInt32 *fallbackOrder = kLanguageFallbackTable[baseLang];
	SceInt32 firstFound = -1;

	for (int i = 0; i < NEAR_LOCALIZED_GIFT_INFO_COUNT; i++) {
		SceUInt32 targetLang = (SceUInt32)fallbackOrder[i];
		bool found = false;

		for (SceUInt32 j = 0; j < giftInfoNum; j++) {
			if (giftInfoArray[j].lang == targetLang) {
				sceClibMemcpy_safe(&outList[i], &giftInfoArray[j], sizeof(SceNearGiftInfo2));
				if (firstFound < 0)
					firstFound = i;
				found = true;
				break;
			}
		}

		if (!found) {
			SceUInt32 altLang;

			switch (targetLang) {
			case 1:
				altLang = 18;
				break;
			case 18:
				altLang = 1;
				break;
			case 7:
				altLang = 17;
				break;
			case 17:
				altLang = 7;
				break;
			default:
				outList[i].lang = (SceUInt32)-1;
				continue;
			}

			for (SceUInt32 j = 0; j < giftInfoNum; j++) {
				if (giftInfoArray[j].lang == altLang) {
					sceClibMemcpy_safe(&outList[i], &giftInfoArray[j],
							   sizeof(SceNearGiftInfo2));
					if (firstFound < 0)
						firstFound = i;
					found = true;
					break;
				}
			}
			if (!found)
				outList[i].lang = (SceUInt32)-1;
		}
	}

	return firstFound;
}

SceInt32 nearUtilBuildDownloadUri(char *uriBuf, SceNearGiftDiscoveringId discoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	char *jidStr = (char *)sceClibMspaceMalloc(g_mspace, 60);
	char *commIdStr = (char *)sceClibMspaceMalloc(g_mspace, 13);
	SceInt32 ret;

	if (jidStr == NULL || commIdStr == NULL) {
		ret = SCE_NEAR_ERROR_NO_MEMORY;
	} else {
		sceClibMemset(uriBuf, 0, 128);
		sceClibMemset(jidStr, 0, 60);
		sceClibMemset(commIdStr, 0, 13);

		NearGiftRecord *record = NULL;
		ret = nearUtilFindDiscoveredGift(discoveringId, &record);
		if (ret >= 0) {
			ret = SceNpCommon_E426FEE8(&g_commId, commIdStr, 13);
			if (ret == 0) {
				SceSize requiredSize = 0;
				ret = SceNpCommon_40CC4D15(NULL, &record->senderNpId,
							   NULL, 0, &requiredSize);
				if (ret >= 0) {
					if (requiredSize == 0) {
						ret = SCE_NEAR_ERROR_NO_MEMORY;
					} else {
						char *jidWork = (char *)sceClibMspaceMalloc(
							g_mspace, requiredSize);
						if (jidWork == NULL) {
							ret = SCE_NEAR_ERROR_NO_MEMORY;
						} else {
							NpJid jid;
							ret = SceNpCommon_40CC4D15(
								&jid, &record->senderNpId,
								jidWork, requiredSize, NULL);
							if (ret >= 0) {
								jid.resource = NULL;
								ret = SceNpCommon_85699AE2(
									&jid, NULL, 0,
									&requiredSize);
								if (ret >= 0) {
									if (requiredSize <= 60) {
										ret = SceNpCommon_85699AE2(
											&jid, jidStr,
											requiredSize, NULL);
										if (ret >= 0)
											ret = 0;
									} else {
										ret = SCE_NEAR_ERROR_NO_MEMORY;
									}
								}
							}
							sceClibMspaceFree(g_mspace, jidWork);
						}
					}
				}

				if (ret == 0) {
					sceClibSnprintf(uriBuf, 128, "near:%03d,%08x,%.12s,%s",
							NEAR_LAUNCH_CMD_DOWNLOAD, record->giftId,
							commIdStr, jidStr);
				}
			}
		}
	}

	if (jidStr != NULL)
		sceClibMspaceFree(g_mspace, jidStr);
	if (commIdStr != NULL)
		sceClibMspaceFree(g_mspace, commIdStr);
	return ret;
}

#ifdef NEAR_DIALOG_UTIL
SceInt32 nearUtilBuildUpdateUri(char *uriBuf)
{
	sceClibMemset(uriBuf, 0, 128);
	sceClibSnprintf(uriBuf, 128, "near:%03d", NEAR_LAUNCH_CMD_UPDATE_DIALOG);
	return 0;
}
#endif

static SceInt32 nearUtilFetchAllState(NearUtilClient *client, SceUInt32 *outDiscoveredCount,
				      SceUInt8 *outHasGift, SceInt32 *outNeighborCount)
{
	*outDiscoveredCount = SCE_NEAR_GIFT_DISCOVERED_GIFT_MAX_NUM;
	sceClibMemset(g_discoveredGifts, 0,
		      sizeof(NearGiftRecord) * SCE_NEAR_GIFT_DISCOVERED_GIFT_MAX_NUM);
	SceInt32 ret = client->getDiscoveredGifts(&g_commId, g_version,
						  SCE_NEAR_GIFT_DISCOVERED_GIFT_MAX_NUM,
						  outDiscoveredCount, g_discoveredGifts);
	if (ret != 0)
		return ret;

	sceClibMemset(g_registeredGift, 0, sizeof(NearRegisteredGift));
	ret = client->getGift(&g_commId, &g_appStatus, g_version,
			      &g_registeredGift->record, &g_registeredGift->payload);
	if (ret < 0)
		return ret;
	*outHasGift = (ret > 0) ? 1 : 0;

	*outNeighborCount = SCE_NEAR_GIFT_NEIGHBORS_MAX_NUM;
	sceClibMemset(g_neighbors, 0,
		      sizeof(NearNeighborEntry) * SCE_NEAR_GIFT_NEIGHBORS_MAX_NUM);
	ret = client->getNeighbors(SCE_NEAR_GIFT_NEIGHBORS_MAX_NUM, outNeighborCount,
				   g_neighbors, &g_lastNeighborFoundTime);
	if (ret != 0)
		return ret;

	sceClibMemset(g_myStatus, 0, sizeof(SceNearMyStatus));
	return client->getMyStatus(g_myStatus);
}

static void nearUtilCacheRegisteredGift(const NearGiftRecord *record,
					SceUInt32 imageSize, const void *image,
					SceUInt32 dataSize, const void *data)
{
	sceClibMemset(g_registeredGift, 0, sizeof(NearRegisteredGift));
	g_registeredGift->hasGift = 1;
	sceClibMemcpy_safe(&g_registeredGift->record, record, sizeof(NearGiftRecord));
	g_registeredGift->record.giftStatus = SCE_NEAR_GIFT_STATUS_REGISTERED;
	g_registeredGift->payload.imageSize = imageSize;
	sceClibMemcpy_safe(g_registeredGift->payload.image, image, imageSize);
	g_registeredGift->payload.dataSize = dataSize;
	sceClibMemcpy_safe(g_registeredGift->payload.data, data, dataSize);
}

extern "C" {

SceInt32 NEAR_API(Initialize)(const SceNpCommunicationId *pCommId,
			      const SceNearInitParam *pParam, SceUInt32 version)
{
	if (g_initialized)
		return SCE_NEAR_ERROR_ALREADY_INITIALIZED;

	g_initialized = 0;
	sceClibMemset(&g_mountPoint, 0, sizeof(g_mountPoint));
	sceClibMemset(g_imageFiles, 0, sizeof(g_imageFiles));
	sceClibMemset(g_dataFiles, 0, sizeof(g_dataFiles));
	sceClibMemset(&g_commId, 0, sizeof(g_commId));
	sceClibMemset(&g_appStatus, 0, sizeof(g_appStatus));
	g_version = 0;
	g_discoveredGifts = NULL;
	g_discoveredGiftCapacity = 0;
	g_discoveredGiftCount = 0;
	g_registeredGift = NULL;
	g_neighbors = NULL;
	g_neighborCount = 0;
	sceClibMemset(&g_lastNeighborFoundTime, 0, sizeof(g_lastNeighborFoundTime));
	g_myStatus = NULL;
	g_mspace = NULL;
	g_localizedGiftInfos = NULL;

	if (pCommId == NULL || pParam == NULL || pParam->workMemory == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (pParam->workMemorySize < SCE_NEAR_UTIL_DEFAULT_WORKMEMORY_SIZE)
		return SCE_NEAR_ERROR_NO_MEMORY;

	SceInt32 ret = nearUtilValidateCommId(pCommId);
	if (ret != 0)
		return ret;

	sceClibMemcpy_safe(&g_commId, pCommId, sizeof(g_commId));
	g_version = version;

	sceClibMemset(&g_appStatus, 0, sizeof(g_appStatus));
	ret = sceAppMgrGetStatusByName(NULL, &g_appStatus);
	if (ret != 0)
		return ret;

	g_mspace = sceClibMspaceCreate(pParam->workMemory, pParam->workMemorySize);
	if (g_mspace == NULL ||
	    (g_discoveredGifts = (NearGiftRecord *)sceClibMspaceMalloc(
		     g_mspace, sizeof(NearGiftRecord) * SCE_NEAR_GIFT_DISCOVERED_GIFT_MAX_NUM)) == NULL ||
	    (g_registeredGift = (NearRegisteredGift *)sceClibMspaceMalloc(
		     g_mspace, sizeof(NearRegisteredGift))) == NULL ||
	    (g_neighbors = (NearNeighborEntry *)sceClibMspaceMalloc(
		     g_mspace, sizeof(NearNeighborEntry) * SCE_NEAR_GIFT_NEIGHBORS_MAX_NUM)) == NULL ||
	    (g_myStatus = (SceNearMyStatus *)sceClibMspaceMalloc(
		     g_mspace, sizeof(SceNearMyStatus))) == NULL ||
	    (g_localizedGiftInfos = (SceNearGiftInfo2 *)sceClibMspaceMalloc(
		     g_mspace, sizeof(SceNearGiftInfo2) * NEAR_LOCALIZED_GIFT_INFO_COUNT)) == NULL) {
		nearUtilFreeResources();
		return SCE_NEAR_ERROR_NO_MEMORY;
	}

	SceUInt32 discoveredCount = 0;
	SceInt32 neighborCount = 0;
	SceUInt8 hasGift = 0;
	NearUtilClient *client = NULL;

	while (true) {
		ret = nearUtilAcquireClient(&client);
		if (ret != 0)
			break;

		ret = client->registerApp(&g_commId, &g_appStatus, g_version);
		if (ret == 0)
			ret = nearUtilFetchAllState(client, &discoveredCount, &hasGift,
						    &neighborCount);

		if (ret == 0 || !nearUtilShouldRetryIpc(ret))
			break;
		nearUtilReleaseClient(client);
	}
	nearUtilReleaseClient(client);

	if (ret != 0) {
		nearUtilFreeResources();
		return ret;
	}

	g_discoveredGiftCount = discoveredCount;
	g_registeredGift->hasGift = hasGift;
	g_discoveredGiftCapacity = discoveredCount;
	g_neighborCount = neighborCount;
	g_initialized = 1;
	return 0;
}

SceInt32 NEAR_API(Finalize)(const SceNpCommunicationId *pCommId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pCommId == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (sceClibMemcmp(&g_commId, pCommId, sizeof(g_commId)) != 0)
		return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;

	sceClibMemset(&g_commId, 0, sizeof(g_commId));
	sceClibMemset(&g_appStatus, 0, sizeof(g_appStatus));
	nearUtilCloseAllFiles();
	nearUtilFreeResources();
	g_initialized = 0;
	return 0;
}

SceInt32 NEAR_API(SetGift)(SceNearGiftId giftId, const SceNearGiftInfo *pGiftInfo,
			   SceUInt32 giftImageSize, const void *pGiftImage,
			   SceUInt32 giftDataSize, const void *pGiftData,
			   SceUInt32 units, const SceNearGiftCondition *pGiftCondition)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pGiftInfo == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (pGiftInfo->giftNameLength == 0 ||
	    pGiftInfo->giftNameLength >= SCE_NEAR_GIFT_NAME_MAX_LENGTH)
		return SCE_NEAR_ERROR_INVALID_GIFT_INFO;
	if (pGiftInfo->giftDescriptionLength == 0 ||
	    pGiftInfo->giftDescriptionLength >= SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH)
		return SCE_NEAR_ERROR_INVALID_GIFT_INFO;
	if (pGiftInfo->giftName[0] == '\0' || pGiftInfo->giftDescription[0] == '\0')
		return SCE_NEAR_ERROR_INVALID_GIFT_INFO;
	if (giftImageSize != 0 && pGiftImage == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftImageSize == 0)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftImageSize > SCE_NEAR_GIFT_IMAGE_MAX_SIZE)
		return SCE_NEAR_ERROR_IMAGE_SIZE_OVER;
	if (giftDataSize != 0 && pGiftData == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftDataSize == 0)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftDataSize > SCE_NEAR_GIFT_DATA_MAX_SIZE)
		return SCE_NEAR_ERROR_DATA_SIZE_OVER;
	if (units > SCE_NEAR_GIFT_MAX_COUNT && units != (SceUInt32)-1)
		return SCE_NEAR_ERROR_GIFT_COUNT;
	if (pGiftCondition == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	SceInt32 ret = nearUtilValidateCondition(pGiftCondition);
	if (ret != 0)
		return ret;

	SceUInt32 sdkVersion = SceLibKernel_9F793F84();
	if (sdkVersion >= NEAR_SDK_GIFT_ID_CHECK_VERSION &&
	    (giftId & NEAR_GIFT_ID_RESERVED_MASK) != 0)
		return SCE_NEAR_ERROR_INVALID_GIFT_ID;

	NearGiftRecord record;
	sceClibMemset(&record, 0, sizeof(record));
	record.giftId = giftId;
	record.giftInfo.giftNameLength = pGiftInfo->giftNameLength;
	sceClibMemcpy_safe(record.giftInfo.giftName, pGiftInfo->giftName, pGiftInfo->giftNameLength);
	record.giftInfo.giftName[record.giftInfo.giftNameLength] = '\0';
	record.giftInfo.giftDescriptionLength = pGiftInfo->giftDescriptionLength;
	sceClibMemcpy_safe(record.giftInfo.giftDescription, pGiftInfo->giftDescription,
		      pGiftInfo->giftDescriptionLength);
	record.giftInfo.giftDescription[record.giftInfo.giftDescriptionLength] = '\0';
	record.units = units;
	sceClibMemcpy_safe(&record.condition, pGiftCondition, sizeof(record.condition));
	record.version = g_version;

	NearUtilClient *client = NULL;
	while (true) {
		ret = nearUtilAcquireClient(&client);
		if (ret != 0)
			return ret;

		ret = client->setGift(giftId, &g_commId, &g_appStatus, &record,
				      giftImageSize, pGiftImage, giftDataSize, pGiftData);
		if (ret == 0 || !nearUtilShouldRetryIpc(ret))
			break;
		nearUtilReleaseClient(client);
	}
	nearUtilReleaseClient(client);

	if (ret != 0)
		return ret;

	nearUtilCacheRegisteredGift(&record, giftImageSize, pGiftImage, giftDataSize, pGiftData);
	return 0;
}

SceInt32 NEAR_API(GetGift)(SceNearGiftId *pGiftId, SceNearGiftInfo *pGiftInfo,
			   SceUInt32 *pGiftImageSize, void *pGiftImage,
			   SceUInt32 *pGiftDataSize, void *pGiftData,
			   SceUInt32 *pUnits, SceNearGiftCondition *pGiftCondition)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pGiftId == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_registeredGift == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;
	if (!g_registeredGift->hasGift)
		return 0;

	*pGiftId = g_registeredGift->record.giftId;
	if (pGiftInfo != NULL)
		sceClibMemcpy_safe(pGiftInfo, &g_registeredGift->record.giftInfo,
			      sizeof(SceNearGiftInfo));

	if (pGiftImageSize != NULL) {
		if (*pGiftImageSize != 0) {
			if (pGiftImage == NULL)
				return SCE_NEAR_ERROR_INVALID_ARGUMENT;
			if (*pGiftImageSize < g_registeredGift->payload.imageSize)
				return SCE_NEAR_ERROR_IMAGE_RETRIEVE_FAILED;
			*pGiftImageSize = g_registeredGift->payload.imageSize;
			sceClibMemcpy_safe(pGiftImage, g_registeredGift->payload.image,
				      g_registeredGift->payload.imageSize);
		} else {
			*pGiftImageSize = g_registeredGift->payload.imageSize;
		}
	}

	if (pGiftDataSize != NULL) {
		if (*pGiftDataSize != 0) {
			if (pGiftData == NULL)
				return SCE_NEAR_ERROR_INVALID_ARGUMENT;
			if (*pGiftDataSize < g_registeredGift->payload.dataSize)
				return SCE_NEAR_ERROR_DATA_RETRIEVE_FAILED;
			*pGiftDataSize = g_registeredGift->payload.dataSize;
			sceClibMemcpy_safe(pGiftData, g_registeredGift->payload.data,
				      g_registeredGift->payload.dataSize);
		} else {
			*pGiftDataSize = g_registeredGift->payload.dataSize;
		}
	}

	if (pUnits != NULL)
		*pUnits = g_registeredGift->record.units;
	if (pGiftCondition != NULL)
		sceClibMemcpy_safe(pGiftCondition, &g_registeredGift->record.condition,
			      sizeof(SceNearGiftCondition));
	return 1;
}

SceInt32 NEAR_API(DeleteGift)(SceNearGiftId giftId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (!g_registeredGift->hasGift || g_registeredGift->record.giftId != giftId)
		return SCE_NEAR_ERROR_DELETION_FAILED;

	SceInt32 ret;
	NearUtilClient *client = NULL;
	while (true) {
		ret = nearUtilAcquireClient(&client);
		if (ret != 0)
			return ret;

		ret = client->deleteGift(&g_commId, &g_appStatus, giftId);
		if (ret == 0 || !nearUtilShouldRetryIpc(ret))
			break;
		nearUtilReleaseClient(client);
	}
	nearUtilReleaseClient(client);

	if (ret != 0)
		return ret;

	sceClibMemset(g_registeredGift, 0, sizeof(NearRegisteredGift));
	return 0;
}

__attribute__((noinline)) SceInt32 NEAR_API(GetDiscoveredGifts)(SceUInt32 *pArraySize,
				      SceNearGiftDiscoveringId **ppGiftDiscoveringIdArray)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pArraySize == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_discoveredGifts == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;
	if (*pArraySize == 0)
		return (SceInt32)g_discoveredGiftCount;
	if (ppGiftDiscoveringIdArray == NULL || *ppGiftDiscoveringIdArray == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	if (*pArraySize > g_discoveredGiftCount)
		*pArraySize = g_discoveredGiftCount;

	SceUInt32 written = 0;
	for (SceUInt32 i = 0; written < *pArraySize; i++) {
		SceNearGiftDiscoveringId id = g_discoveredGifts[i].discoveringId;
		if (id != 0) {
			(*ppGiftDiscoveringIdArray)[written] = id;
			written++;
		}
	}
	return (SceInt32)g_discoveredGiftCount;
}

SceInt32 NEAR_API(DeleteDiscoveredGift)(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	NearGiftRecord *record = NULL;
	SceInt32 ret = nearUtilFindDiscoveredGift(giftDiscoveringId, &record);
	if (ret < 0)
		return (ret == SCE_NEAR_ERROR_RETRIEVE_FAILED) ? SCE_NEAR_ERROR_DELETION_FAILED
							       : ret;

	NearUtilClient *client = NULL;
	while (true) {
		ret = nearUtilAcquireClient(&client);
		if (ret != 0)
			return ret;

		ret = client->deleteDiscoveredGift(&g_commId, &record->senderNpId, record->giftId);
		if (ret == 0 || !nearUtilShouldRetryIpc(ret))
			break;
		nearUtilReleaseClient(client);
	}
	nearUtilReleaseClient(client);

	if (ret != 0)
		return nearUtilIsIpmiDisconnectError(ret) ? NEAR_ERROR_IPC_RETRY : ret;

	g_discoveredGiftCount--;
	sceClibMemset(record, 0, sizeof(NearGiftRecord));
	return 0;
}

SceInt32 NEAR_API(IgnoreDiscoveredGift)(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	NearGiftRecord *record = NULL;
	SceInt32 ret = nearUtilFindDiscoveredGift(giftDiscoveringId, &record);
	if (ret < 0)
		return (ret == SCE_NEAR_ERROR_RETRIEVE_FAILED) ? SCE_NEAR_ERROR_DELETION_FAILED
							       : ret;

	NearUtilClient *client = NULL;
	while (true) {
		ret = nearUtilAcquireClient(&client);
		if (ret != 0)
			return ret;

		ret = client->ignoreDiscoveredGift(&g_commId, &record->senderNpId, record->giftId);
		if (ret == 0 || !nearUtilShouldRetryIpc(ret))
			break;
		nearUtilReleaseClient(client);
	}
	nearUtilReleaseClient(client);

	if (ret != 0)
		return nearUtilIsIpmiDisconnectError(ret) ? NEAR_ERROR_IPC_RETRY : ret;

	g_discoveredGiftCount--;
	sceClibMemset(record, 0, sizeof(NearGiftRecord));
	return 0;
}

SceInt32 NEAR_API(GetDiscoveredGiftSender)(SceNearGiftDiscoveringId giftDiscoveringId,
					   SceNpId *pNpId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pNpId == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	NearGiftRecord *record = NULL;
	SceInt32 ret = nearUtilFindDiscoveredGift(giftDiscoveringId, &record);
	if (ret < 0)
		return ret;

	sceClibMemcpy_safe(pNpId, &record->senderNpId, sizeof(SceNpId));
	return 0;
}

SceInt32 NEAR_API(GetDiscoveredGiftInfo)(SceNearGiftDiscoveringId giftDiscoveringId,
					 SceNearGiftInfo *pGiftInfo)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pGiftInfo == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	NearGiftRecord *record = NULL;
	SceInt32 ret = nearUtilFindDiscoveredGift(giftDiscoveringId, &record);
	if (ret < 0)
		return ret;

	sceClibMemcpy_safe(pGiftInfo, &record->giftInfo, sizeof(SceNearGiftInfo));
	return 0;
}

SceInt32 NEAR_API(GetDiscoveredGiftStatus)(SceNearGiftDiscoveringId giftDiscoveringId,
					   SceNearDiscoveredGiftStatus *pGiftStatus)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pGiftStatus == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	NearGiftRecord *record = NULL;
	SceInt32 ret = nearUtilFindDiscoveredGift(giftDiscoveringId, &record);
	if (ret < 0)
		return ret;

	*pGiftStatus = record->discoveredStatus;
	return 0;
}

SceInt32 NEAR_API(OpenDiscoveredGiftImage)(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_imageFiles[i].isOpen == 0) {
			NearGiftRecord *record = NULL;
			SceInt32 ret = nearUtilFindDiscoveredGift(giftDiscoveringId, &record);
			if (ret < 0)
				return ret;

			return nearUtilOpenGiftFile(&g_imageFiles[i], record->imagePath,
						    giftDiscoveringId);
		}
	}
	return SCE_NEAR_ERROR_FILE_OPEN_NUM;
}

__attribute__((noinline)) SceInt32 NEAR_API(ReadDiscoveredGiftImage)(SceNearGiftDiscoveringId giftDiscoveringId,
					   void *pBuf, SceSize length, SceOff offset)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (length != 0 && pBuf == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_imageFiles[i].isOpen == 1 &&
		    g_imageFiles[i].discoveringId == giftDiscoveringId) {
			if (length == 0)
				return (SceInt32)g_imageFiles[i].fileSize;
			if (g_imageFiles[i].fileSize < offset || offset < 0)
				return SCE_NEAR_ERROR_FILE_BAD_OFFSET;
			if (offset + (SceOff)length > SCE_NEAR_GIFT_IMAGE_MAX_SIZE)
				length = SCE_NEAR_GIFT_IMAGE_MAX_SIZE;

			return (SceInt32)sceIoPread(g_imageFiles[i].fd, pBuf, length, offset);
		}
	}
	return SCE_NEAR_ERROR_FILE_NOT_OPENED;
}

SceInt32 NEAR_API(CloseDiscoveredGiftImage)(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_imageFiles[i].isOpen == 1 &&
		    g_imageFiles[i].discoveringId == giftDiscoveringId) {
			nearUtilCloseFileSlot(&g_imageFiles[i]);
			return 0;
		}
	}
	return SCE_NEAR_ERROR_FILE_NOT_OPENED;
}

SceInt32 NEAR_API(OpenReceivedGiftData)(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_dataFiles[i].isOpen == 0) {
			NearGiftRecord *record = NULL;
			SceInt32 ret = nearUtilFindDiscoveredGift(giftDiscoveringId, &record);
			if (ret < 0)
				return ret;

			if (record->discoveredStatus == SCE_NEAR_GIFT_STATUS_DISCOVERED)
				return SCE_NEAR_ERROR_NOT_RECEIVED;
			if (record->discoveredStatus == SCE_NEAR_GIFT_STATUS_EXPIRED)
				return SCE_NEAR_ERROR_EXPIRED;

			return nearUtilOpenGiftFile(&g_dataFiles[i], record->dataPath,
						    giftDiscoveringId);
		}
	}
	return SCE_NEAR_ERROR_FILE_OPEN_NUM;
}

__attribute__((noinline)) SceInt32 NEAR_API(ReadReceivedGiftData)(SceNearGiftDiscoveringId giftDiscoveringId,
					void *pBuf, SceSize length, SceOff offset)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (length != 0 && pBuf == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_dataFiles[i].isOpen == 1 &&
		    g_dataFiles[i].discoveringId == giftDiscoveringId) {
			if (length == 0)
				return (SceInt32)g_dataFiles[i].fileSize;
			if (g_dataFiles[i].fileSize < offset || offset < 0)
				return SCE_NEAR_ERROR_FILE_BAD_OFFSET;
			if (offset + (SceOff)length > SCE_NEAR_GIFT_DATA_MAX_SIZE)
				length = SCE_NEAR_GIFT_DATA_MAX_SIZE;

			return (SceInt32)sceIoPread(g_dataFiles[i].fd, pBuf, length, offset);
		}
	}
	return SCE_NEAR_ERROR_FILE_NOT_OPENED;
}

SceInt32 NEAR_API(CloseReceivedGiftData)(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	for (int i = 0; i < NEAR_MAX_OPEN_FILES; i++) {
		if (g_dataFiles[i].isOpen == 1 &&
		    g_dataFiles[i].discoveringId == giftDiscoveringId) {
			nearUtilCloseFileSlot(&g_dataFiles[i]);
			return 0;
		}
	}
	return SCE_NEAR_ERROR_FILE_NOT_OPENED;
}

SceInt32 NEAR_API(GetNeighbors)(SceUInt32 *pArraySize, SceNpId **ppNpIdArray)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pArraySize == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_neighbors == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;
	if (*pArraySize == 0)
		return g_neighborCount;
	if (ppNpIdArray == NULL || *ppNpIdArray == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	if (*pArraySize > (SceUInt32)g_neighborCount)
		*pArraySize = (SceUInt32)g_neighborCount;

	for (SceUInt32 i = 0; i < *pArraySize; i++)
		sceClibMemcpy_safe(&(*ppNpIdArray)[i], &g_neighbors[i].npId, sizeof(SceNpId));
	return g_neighborCount;
}

SceInt32 NEAR_API(ConvertDiscoveredGiftParam)(SceAppUtilNearGiftParam *pGiftParam,
					      SceNearGiftDiscoveringId *pGiftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pGiftParam == NULL || pGiftDiscoveringId == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (sceClibMemcmp(&g_commId, &pGiftParam->commId, sizeof(g_commId)) != 0)
		return SCE_NEAR_ERROR_RETRIEVE_FAILED;
	if (pGiftParam->version > g_version)
		return SCE_NEAR_ERROR_INVALID_VERSION;
	if (g_discoveredGiftCount == 0 || g_discoveredGifts == NULL)
		return SCE_NEAR_ERROR_NOT_RETRIEVED;

	for (SceUInt32 i = 0; i < g_discoveredGiftCapacity; i++) {
		NearGiftRecord *record = &g_discoveredGifts[i];
		if (record->discoveringId != 0 &&
		    record->giftId == pGiftParam->giftId &&
		    sceClibMemcmp(&record->senderNpId, &pGiftParam->npId,
				  sizeof(SceNpId)) == 0) {
			*pGiftDiscoveringId = record->discoveringId;
			return 0;
		}
	}
	return SCE_NEAR_ERROR_RETRIEVE_FAILED;
}

#ifndef NEAR_DIALOG_UTIL
SceInt32 sceNearFinalizeAndLaunchNearApp(SceNearAppAction nextAction,
					 SceUInt32 argSize, void *args)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	char uri[128];
	if (nextAction == SCE_NEAR_APP_ACTION_UPDATE) {
		if (argSize != 0)
			return SCE_NEAR_ERROR_INVALID_ARGUMENT;
		sceClibMemset(uri, 0, sizeof(uri));
		sceClibSnprintf(uri, sizeof(uri), "near:%03d", NEAR_LAUNCH_CMD_UPDATE);
	} else if (nextAction == SCE_NEAR_APP_ACTION_TAKE_GIFT) {
		if (argSize != sizeof(SceNearGiftDiscoveringId) || args == NULL)
			return SCE_NEAR_ERROR_INVALID_ARGUMENT;
		SceInt32 ret = nearUtilBuildDownloadUri(
			uri, *(const SceNearGiftDiscoveringId *)args);
		if (ret != 0)
			return ret;
	} else {
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	}

	if (sceNearFinalize(&g_commId) != 0)
		return NEAR_ERROR_LAUNCH_FINALIZE;

	AppmgrLaunchAppByNameOption option;
	nearUtilFillLaunchOption(&option);
	return sceAppMgrLaunchAppByUri2(uri, &option);
}
#endif

SceInt32 NEAR_API(GetMyStatus)(SceNearMyStatus *myStatus)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (myStatus == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_myStatus == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;

	sceClibMemcpy_safe(myStatus, g_myStatus, sizeof(SceNearMyStatus));
	return 0;
}

SceInt32 NEAR_API(GetGiftStatus)(SceNearGiftId giftId, SceNearGiftStatus *pGiftStatus)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pGiftStatus == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_registeredGift == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;

	if (g_registeredGift->hasGift && g_registeredGift->record.giftId == giftId)
		*pGiftStatus = g_registeredGift->record.giftStatus;
	else
		*pGiftStatus = SCE_NEAR_GIFT_STATUS_NOT_REGISTERED;
	return 0;
}

SceInt32 NEAR_API(GetLastNeighborFoundDateTime)(SceRtcTick *pLastFoundTime)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pLastFoundTime == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_neighborCount == 0)
		return SCE_NEAR_ERROR_TIME_RETRIEVE_FAILED;

	sceClibMemcpy_safe(pLastFoundTime, &g_lastNeighborFoundTime, sizeof(SceRtcTick));
	return 0;
}

SceInt32 NEAR_API(GetNewNeighbors)(const SceRtcTick *pTime, SceUInt32 *pArraySize,
				   SceNpId **ppNpIdArray)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pTime == NULL || pArraySize == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_neighbors == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;

	SceInt32 *matches = (SceInt32 *)sceClibMspaceMalloc(
		g_mspace, sizeof(SceInt32) * SCE_NEAR_GIFT_NEIGHBORS_MAX_NUM);
	if (matches == NULL)
		return SCE_NEAR_ERROR_NO_MEMORY;

	SceUInt32 matchCount = 0;
	for (SceInt32 i = 0; i < g_neighborCount; i++) {
		const NearNeighborEntry *neighbor = &g_neighbors[i];
		if (sceRtcCompareTick(&neighbor->foundTime, pTime) >= 0 &&
		    neighbor->encounterType == 1) {
			matches[matchCount] = i;
			matchCount++;
		}
	}

	if (*pArraySize != 0) {
		if (ppNpIdArray == NULL || *ppNpIdArray == NULL) {
			sceClibMspaceFree(g_mspace, matches);
			return SCE_NEAR_ERROR_INVALID_ARGUMENT;
		}
		if (*pArraySize > matchCount)
			*pArraySize = matchCount;
		for (SceUInt32 i = 0; i < *pArraySize; i++)
			sceClibMemcpy_safe(&(*ppNpIdArray)[i], &g_neighbors[matches[i]].npId,
				      sizeof(SceNpId));
	}

	sceClibMspaceFree(g_mspace, matches);
	return (SceInt32)matchCount;
}

SceInt32 NEAR_API(GetRecentNeighbors)(const SceRtcTick *pTime, SceUInt32 *pArraySize,
				      SceNpId **ppNpIdArray)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pTime == NULL || pArraySize == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (g_neighbors == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;

	SceInt32 *matches = (SceInt32 *)sceClibMspaceMalloc(
		g_mspace, sizeof(SceInt32) * SCE_NEAR_GIFT_NEIGHBORS_MAX_NUM);
	if (matches == NULL)
		return SCE_NEAR_ERROR_NO_MEMORY;

	SceUInt32 matchCount = 0;
	for (SceInt32 i = 0; i < g_neighborCount; i++) {
		const NearNeighborEntry *neighbor = &g_neighbors[i];
		if (sceRtcCompareTick(&neighbor->foundTime, pTime) >= 0 &&
		    neighbor->encounterType != 0) {
			matches[matchCount] = i;
			matchCount++;
		}
	}

	if (*pArraySize != 0) {
		if (ppNpIdArray == NULL || *ppNpIdArray == NULL) {
			sceClibMspaceFree(g_mspace, matches);
			return SCE_NEAR_ERROR_INVALID_ARGUMENT;
		}
		if (*pArraySize > matchCount)
			*pArraySize = matchCount;
		for (SceUInt32 i = 0; i < *pArraySize; i++)
			sceClibMemcpy_safe(&(*ppNpIdArray)[i], &g_neighbors[matches[i]].npId,
				      sizeof(SceNpId));
	}

	sceClibMspaceFree(g_mspace, matches);
	return (SceInt32)matchCount;
}

SceInt32 NEAR_API(Refresh)(const SceNpCommunicationId *pCommId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (pCommId == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (sceClibMemcmp(&g_commId, pCommId, sizeof(g_commId)) != 0)
		return SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID;

	nearUtilCloseAllFiles();

	SceUInt32 discoveredCount = 0;
	SceInt32 neighborCount = 0;
	SceUInt8 hasGift = 0;
	SceInt32 ret;
	NearUtilClient *client = NULL;

	while (true) {
		ret = nearUtilAcquireClient(&client);
		if (ret != 0)
			break;

		ret = nearUtilFetchAllState(client, &discoveredCount, &hasGift, &neighborCount);
		if (ret == 0 || !nearUtilShouldRetryIpc(ret))
			break;
		nearUtilReleaseClient(client);
	}
	nearUtilReleaseClient(client);

	if (ret != 0)
		return ret;

	g_discoveredGiftCount = discoveredCount;
	g_registeredGift->hasGift = hasGift;
	g_discoveredGiftCapacity = discoveredCount;
	g_neighborCount = neighborCount;
	return 0;
}

#ifndef NEAR_DIALOG_UTIL
SceInt32 NEAR_API(LaunchNearAppForUpdate)(void)
{
	char uri[128];
	AppmgrLaunchAppByNameOption option;

	sceClibMemset(uri, 0, sizeof(uri));
	sceClibSnprintf(uri, sizeof(uri), "near:%03d", NEAR_LAUNCH_CMD_UPDATE);
	nearUtilFillLaunchOption(&option);
	return sceAppMgrLaunchAppByUri2(uri, &option);
}

SceInt32 NEAR_API(LaunchNearAppForDownload)(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	char uri[128];
	SceInt32 ret = nearUtilBuildDownloadUri(uri, giftDiscoveringId);
	if (ret != 0)
		return ret;

	AppmgrLaunchAppByNameOption option;
	nearUtilFillLaunchOption(&option);
	return sceAppMgrLaunchAppByUri2(uri, &option);
}
#endif

SceInt32 NEAR_API(SetGift2)(SceNearGiftId giftId, SceUInt32 giftInfoNum,
			    const SceNearGiftInfo2 *pGiftInfoArray,
			    SceUInt32 giftImageSize, const void *pGiftImage,
			    SceUInt32 giftDataSize, const void *pGiftData,
			    SceUInt32 units, const SceNearGiftCondition *pGiftCondition)
{
	if (!g_initialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;
	if (giftInfoNum == 0 || giftInfoNum > SCE_NEAR_GIFT_LANG_MAX_NUM)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (pGiftInfoArray == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftImageSize != 0 && pGiftImage == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftImageSize == 0)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftImageSize > SCE_NEAR_GIFT_IMAGE_MAX_SIZE)
		return SCE_NEAR_ERROR_IMAGE_SIZE_OVER;
	if (giftDataSize != 0 && pGiftData == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftDataSize == 0)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;
	if (giftDataSize > SCE_NEAR_GIFT_DATA_MAX_SIZE)
		return SCE_NEAR_ERROR_DATA_SIZE_OVER;
	if (units > SCE_NEAR_GIFT_MAX_COUNT && units != (SceUInt32)-1)
		return SCE_NEAR_ERROR_GIFT_COUNT;
	if (pGiftCondition == NULL)
		return SCE_NEAR_ERROR_INVALID_ARGUMENT;

	SceInt32 ret = nearUtilValidateCondition(pGiftCondition);
	if (ret != 0)
		return ret;

	SceUInt32 sdkVersion = SceLibKernel_9F793F84();
	if (sdkVersion >= NEAR_SDK_GIFT_ID_CHECK_VERSION &&
	    (giftId & NEAR_GIFT_ID_RESERVED_MASK) != 0)
		return SCE_NEAR_ERROR_INVALID_GIFT_ID;

	for (SceUInt32 i = 0; i < giftInfoNum; i++) {
		const SceNearGiftInfo2 *info = &pGiftInfoArray[i];
		if (info->giftNameLength == 0 ||
		    info->giftNameLength >= SCE_NEAR_GIFT_NAME_MAX_LENGTH)
			return SCE_NEAR_ERROR_INVALID_GIFT_INFO2;
		if (info->giftDescriptionLength == 0 ||
		    info->giftDescriptionLength >= SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH)
			return SCE_NEAR_ERROR_INVALID_GIFT_INFO2;
		if (info->giftName[0] == '\0' || info->giftDescription[0] == '\0')
			return SCE_NEAR_ERROR_INVALID_GIFT_INFO2;
		if (nearUtilCheckLang(info->lang) != 0)
			return SCE_NEAR_ERROR_INVALID_GIFT_INFO2;
	}

	SceInt32 sysLang = 0;
	ret = sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &sysLang);
	if (ret != 0)
		return ret;

	if (g_localizedGiftInfos == NULL)
		return NEAR_ERROR_NOT_ALLOCATED;

	SceInt32 selected = nearUtilSelectLocalizedGiftInfo(
		g_localizedGiftInfos, sysLang, giftInfoNum, pGiftInfoArray);
	if (selected < 0) {
		selected = nearUtilSelectLocalizedGiftInfo(
			g_localizedGiftInfos, (SceInt32)pGiftInfoArray[0].lang,
			giftInfoNum, pGiftInfoArray);
	}

	const SceNearGiftInfo2 *chosenInfo = &g_localizedGiftInfos[selected];
	NearGiftRecord record;
	sceClibMemset(&record, 0, sizeof(record));
	record.giftId = giftId;
	record.giftInfo.giftNameLength = chosenInfo->giftNameLength;
	sceClibMemcpy_safe(record.giftInfo.giftName, chosenInfo->giftName,
		      chosenInfo->giftNameLength);
	record.giftInfo.giftName[record.giftInfo.giftNameLength] = '\0';
	record.giftInfo.giftDescriptionLength = chosenInfo->giftDescriptionLength;
	sceClibMemcpy_safe(record.giftInfo.giftDescription, chosenInfo->giftDescription,
		      chosenInfo->giftDescriptionLength);
	record.giftInfo.giftDescription[record.giftInfo.giftDescriptionLength] = '\0';
	record.units = units;
	sceClibMemcpy_safe(&record.condition, pGiftCondition, sizeof(record.condition));
	record.version = g_version;

	NearUtilClient *client = NULL;
	while (true) {
		ret = nearUtilAcquireClient(&client);
		if (ret != 0)
			return ret;

		ret = client->setGift2(giftId, &g_commId, &g_appStatus, &record,
				       g_localizedGiftInfos, giftImageSize, pGiftImage,
				       giftDataSize, pGiftData);
		if (ret == 0 || !nearUtilShouldRetryIpc(ret))
			break;
		nearUtilReleaseClient(client);
	}
	nearUtilReleaseClient(client);

	if (ret != 0)
		return ret;

	nearUtilCacheRegisteredGift(&record, giftImageSize, pGiftImage, giftDataSize, pGiftData);
	return 0;
}

#ifndef NEAR_DIALOG_UTIL
/* Legacy pre-1.80 SceNearUtil NID aliases forwarding to the current API */

SceInt32 SceNearUtil_A412E9CA(const SceNpCommunicationId *pCommId,
			      const SceNearInitParam *pParam, SceUInt32 version)
{
	return sceNearInitialize(pCommId, pParam, version);
}

SceInt32 SceNearUtil_E608000B(const SceNpCommunicationId *pCommId)
{
	return sceNearFinalize(pCommId);
}

SceInt32 SceNearUtil_88540CEC(SceNearGiftId giftId, const SceNearGiftInfo *pGiftInfo,
			      SceUInt32 giftImageSize, const void *pGiftImage,
			      SceUInt32 giftDataSize, const void *pGiftData,
			      SceUInt32 units, const SceNearGiftCondition *pGiftCondition)
{
	return sceNearSetGift(giftId, pGiftInfo, giftImageSize, pGiftImage,
			      giftDataSize, pGiftData, units, pGiftCondition);
}

SceInt32 SceNearUtil_49A97D5F(SceNearGiftId *pGiftId, SceNearGiftInfo *pGiftInfo,
			      SceUInt32 *pGiftImageSize, void *pGiftImage,
			      SceUInt32 *pGiftDataSize, void *pGiftData,
			      SceUInt32 *pUnits, SceNearGiftCondition *pGiftCondition)
{
	return sceNearGetGift(pGiftId, pGiftInfo, pGiftImageSize, pGiftImage,
			      pGiftDataSize, pGiftData, pUnits, pGiftCondition);
}

SceInt32 SceNearUtil_D22CB2DE(SceNearGiftId giftId)
{
	return sceNearDeleteGift(giftId);
}

SceInt32 SceNearUtil_69EE6FB3(SceUInt32 *pArraySize,
			      SceNearGiftDiscoveringId **ppGiftDiscoveringIdArray)
{
	return sceNearGetDiscoveredGifts(pArraySize, ppGiftDiscoveringIdArray);
}

SceInt32 SceNearUtil_CA742B97(SceNearGiftDiscoveringId giftDiscoveringId)
{
	return sceNearDeleteDiscoveredGift(giftDiscoveringId);
}

SceInt32 SceNearUtil_BF2BBE1F(SceNearGiftDiscoveringId giftDiscoveringId, SceNpId *pNpId)
{
	return sceNearGetDiscoveredGiftSender(giftDiscoveringId, pNpId);
}

SceInt32 SceNearUtil_76C4807C(SceNearGiftDiscoveringId giftDiscoveringId,
			      SceNearGiftInfo *pGiftInfo)
{
	return sceNearGetDiscoveredGiftInfo(giftDiscoveringId, pGiftInfo);
}

SceInt32 SceNearUtil_1AA394BA(SceNearGiftDiscoveringId giftDiscoveringId,
			      SceNearDiscoveredGiftStatus *pGiftStatus)
{
	return sceNearGetDiscoveredGiftStatus(giftDiscoveringId, pGiftStatus);
}

SceInt32 SceNearUtil_CCC99AF1(SceNearGiftDiscoveringId giftDiscoveringId)
{
	return sceNearOpenDiscoveredGiftImage(giftDiscoveringId);
}

SceInt32 SceNearUtil_79A4283C(SceNearGiftDiscoveringId giftDiscoveringId,
			      void *pBuf, SceSize length, SceOff offset)
{
	return sceNearReadDiscoveredGiftImage(giftDiscoveringId, pBuf, length, offset);
}

SceInt32 SceNearUtil_46604AA3(SceNearGiftDiscoveringId giftDiscoveringId)
{
	return sceNearCloseDiscoveredGiftImage(giftDiscoveringId);
}

SceInt32 SceNearUtil_1AE3EC1C(SceNearGiftDiscoveringId giftDiscoveringId)
{
	return sceNearOpenReceivedGiftData(giftDiscoveringId);
}

SceInt32 SceNearUtil_8095FDEF(SceNearGiftDiscoveringId giftDiscoveringId,
			      void *pBuf, SceSize length, SceOff offset)
{
	return sceNearReadReceivedGiftData(giftDiscoveringId, pBuf, length, offset);
}

SceInt32 SceNearUtil_9FB9277B(SceNearGiftDiscoveringId giftDiscoveringId)
{
	return sceNearCloseReceivedGiftData(giftDiscoveringId);
}

SceInt32 SceNearUtil_9B3F2DCE(SceNearAppAction nextAction, SceUInt32 argSize, void *args)
{
	return sceNearFinalizeAndLaunchNearApp(nextAction, argSize, args);
}

SceInt32 SceNearUtil_9044B509(SceUInt32 *pArraySize, SceNpId **ppNpIdArray)
{
	return sceNearGetNeighbors(pArraySize, ppNpIdArray);
}

SceInt32 SceNearUtil_DDEB6C8C(SceAppUtilNearGiftParam *pGiftParam,
			      SceNearGiftDiscoveringId *pGiftDiscoveringId)
{
	return sceNearConvertDiscoveredGiftParam(pGiftParam, pGiftDiscoveringId);
}

SceInt32 SceNearUtil_8E47CFDC(SceNearMyStatus *myStatus)
{
	return sceNearGetMyStatus(myStatus);
}
#endif

} /* extern "C" */
