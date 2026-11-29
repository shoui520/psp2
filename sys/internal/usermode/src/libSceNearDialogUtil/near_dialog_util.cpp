/*
 * SceNearDialogUtil public exports: sceNearUtility* (dialog-guarded wrappers over
 * near_util.cpp), sceNearDialog*, module_start, and module_stop.
 */
#include <stddef.h>
#include <scetypes.h>
#include <appmgr/appmgr.h>
#include <libkernel/libkernel.h>
#include "near_dialog_internal.h"

static SceUInt8 g_nearUtilityInitialized;

static void fillNearAppLaunchOption(AppmgrLaunchAppByNameOption *option)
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

extern "C" {

SceInt32 sceNearUtilityInitialize(const SceNpCommunicationId *pCommId,
				  const SceNearInitParam *pParam, SceUInt32 version)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	SceInt32 ret = nearUtilInitialize(pCommId, pParam, version);
	if (ret == 0)
		g_nearUtilityInitialized = 1;
	return ret;
}

SceInt32 sceNearUtilityFinalize(const SceNpCommunicationId *pCommId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	SceInt32 ret = nearUtilFinalize(pCommId);
	if (ret == 0)
		g_nearUtilityInitialized = 0;
	return ret;
}

SceInt32 sceNearUtilitySetGift(SceNearGiftId giftId, const SceNearGiftInfo *pGiftInfo,
			       SceUInt32 giftImageSize, const void *pGiftImage,
			       SceUInt32 giftDataSize, const void *pGiftData,
			       SceUInt32 units, const SceNearGiftCondition *pGiftCondition)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilSetGift(giftId, pGiftInfo, giftImageSize, pGiftImage,
			       giftDataSize, pGiftData, units, pGiftCondition);
}

SceInt32 sceNearUtilitySetGift2(SceNearGiftId giftId, SceUInt32 giftInfoNum,
				const SceNearGiftInfo2 *pGiftInfoArray,
				SceUInt32 giftImageSize, const void *pGiftImage,
				SceUInt32 giftDataSize, const void *pGiftData,
				SceUInt32 units, const SceNearGiftCondition *pGiftCondition)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilSetGift2(giftId, giftInfoNum, pGiftInfoArray, giftImageSize, pGiftImage,
				giftDataSize, pGiftData, units, pGiftCondition);
}

SceInt32 sceNearUtilityGetGift(SceNearGiftId *pGiftId, SceNearGiftInfo *pGiftInfo,
			       SceUInt32 *pGiftImageSize, void *pGiftImage,
			       SceUInt32 *pGiftDataSize, void *pGiftData,
			       SceUInt32 *pUnits, SceNearGiftCondition *pGiftCondition)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetGift(pGiftId, pGiftInfo, pGiftImageSize, pGiftImage,
			       pGiftDataSize, pGiftData, pUnits, pGiftCondition);
}

SceInt32 sceNearUtilityDeleteGift(SceNearGiftId giftId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilDeleteGift(giftId);
}

SceInt32 sceNearUtilityGetDiscoveredGifts(SceUInt32 *pArraySize,
					  SceNearGiftDiscoveringId **ppGiftDiscoveringIdArray)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetDiscoveredGifts(pArraySize, ppGiftDiscoveringIdArray);
}

SceInt32 sceNearUtilityDeleteDiscoveredGift(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilDeleteDiscoveredGift(giftDiscoveringId);
}

SceInt32 sceNearUtilityIgnoreDiscoveredGift(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilIgnoreDiscoveredGift(giftDiscoveringId);
}

SceInt32 sceNearUtilityGetDiscoveredGiftSender(SceNearGiftDiscoveringId giftDiscoveringId,
					       SceNpId *pNpId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetDiscoveredGiftSender(giftDiscoveringId, pNpId);
}

SceInt32 sceNearUtilityGetDiscoveredGiftInfo(SceNearGiftDiscoveringId giftDiscoveringId,
					     SceNearGiftInfo *pGiftInfo)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetDiscoveredGiftInfo(giftDiscoveringId, pGiftInfo);
}

SceInt32 sceNearUtilityGetDiscoveredGiftStatus(SceNearGiftDiscoveringId giftDiscoveringId,
					       SceNearDiscoveredGiftStatus *pGiftStatus)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetDiscoveredGiftStatus(giftDiscoveringId, pGiftStatus);
}

SceInt32 sceNearUtilityOpenDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilOpenDiscoveredGiftImage(giftDiscoveringId);
}

SceInt32 sceNearUtilityReadDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId,
					       void *pBuf, SceSize length, SceOff offset)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilReadDiscoveredGiftImage(giftDiscoveringId, pBuf, length, offset);
}

SceInt32 sceNearUtilityCloseDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilCloseDiscoveredGiftImage(giftDiscoveringId);
}

SceInt32 sceNearUtilityOpenReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilOpenReceivedGiftData(giftDiscoveringId);
}

SceInt32 sceNearUtilityReadReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId,
					    void *pBuf, SceSize length, SceOff offset)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilReadReceivedGiftData(giftDiscoveringId, pBuf, length, offset);
}

SceInt32 sceNearUtilityCloseReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilCloseReceivedGiftData(giftDiscoveringId);
}

SceInt32 sceNearUtilityGetNeighbors(SceUInt32 *pArraySize, SceNpId **ppNpIdArray)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetNeighbors(pArraySize, ppNpIdArray);
}

SceInt32 sceNearUtilityConvertDiscoveredGiftParam(SceAppUtilNearGiftParam *pGiftParam,
						  SceNearGiftDiscoveringId *pGiftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilConvertDiscoveredGiftParam(pGiftParam, pGiftDiscoveringId);
}

SceInt32 sceNearUtilityGetMyStatus(SceNearMyStatus *myStatus)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetMyStatus(myStatus);
}

SceInt32 sceNearUtilityGetGiftStatus(SceNearGiftId giftId, SceNearGiftStatus *pGiftStatus)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetGiftStatus(giftId, pGiftStatus);
}

SceInt32 sceNearUtilityGetLastNeighborFoundDateTime(SceRtcTick *pLastFoundTime)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetLastNeighborFoundDateTime(pLastFoundTime);
}

SceInt32 sceNearUtilityGetNewNeighbors(const SceRtcTick *pTime, SceUInt32 *pArraySize,
				       SceNpId **ppNpIdArray)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetNewNeighbors(pTime, pArraySize, ppNpIdArray);
}

SceInt32 sceNearUtilityGetRecentNeighbors(const SceRtcTick *pTime, SceUInt32 *pArraySize,
					  SceNpId **ppNpIdArray)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilGetRecentNeighbors(pTime, pArraySize, ppNpIdArray);
}

SceInt32 sceNearUtilityRefresh(const SceNpCommunicationId *pCommId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	return nearUtilRefresh(pCommId);
}

SceInt32 sceNearUtilityLaunchNearAppForUpdate(void)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;

	char uri[128];
	SceInt32 ret = nearUtilBuildUpdateUri(uri);
	if (ret == 0) {
		AppmgrLaunchAppByNameOption option;
		fillNearAppLaunchOption(&option);
		ret = sceAppMgrLaunchAppByUri2(uri, &option);
	}
	return ret;
}

SceInt32 sceNearUtilityLaunchNearAppForDownload(SceNearGiftDiscoveringId giftDiscoveringId)
{
	if (dialogGetStatus() != SCE_COMMON_DIALOG_STATUS_NONE)
		return SCE_NEAR_DIALOG_ERROR_IN_USE;
	if (!g_nearUtilityInitialized)
		return SCE_NEAR_ERROR_NOT_INITIALIZED;

	char uri[128];
	SceInt32 ret = nearUtilBuildDownloadUri(uri, giftDiscoveringId);
	if (ret == 0) {
		AppmgrLaunchAppByNameOption option;
		fillNearAppLaunchOption(&option);
		ret = sceAppMgrLaunchAppByUri2(uri, &option);
	}
	return ret;
}

SceInt32 sceNearDialogInit(const NearDialogSdkParam *param)
{
	return dialogInit(param, g_nearUtilityInitialized);
}

SceCommonDialogStatus sceNearDialogGetStatus(void)
{
	return dialogGetStatus();
}

SceInt32 sceNearDialogAbort(void)
{
	return dialogAbort();
}

SceInt32 sceNearDialogGetResult(SceNearDialogResult *result)
{
	return dialogGetResult(result);
}

SceInt32 sceNearDialogTerm(void)
{
	return dialogTerm();
}

int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	g_nearUtilityInitialized = 0;
	return moduleStart();
}

int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	return moduleStop();
}

} /* extern "C" */
