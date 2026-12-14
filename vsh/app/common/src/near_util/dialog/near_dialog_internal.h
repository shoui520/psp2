/*
 * SceNearDialogUtil's internal structures and cross-TU prototypes.
 * Function names moduleStart, moduleStop, dialogInit, dialogGetStatus, dialogAbort,
 * dialogGetResult, dialogTerm, GetSharedMemory, ReleaseSharedMemory, CheckVersion
 * and CheckSdkParam come from Sony's own sceClibPrintf strings in the binary.
 */
#ifndef LIBSCENEARDIALOGUTIL_NEAR_DIALOG_INTERNAL_H
#define LIBSCENEARDIALOGUTIL_NEAR_DIALOG_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <near_util.h>
#include <vsh/app/common/src/near_util/near_dialog_util.h>
#include "../near_util_internal.h"

/* Application-facing SceNearDialogParam (offset 84 holds SceNearGiftDiscoveringId) */
typedef struct NearDialogSdkParam {
	SceUInt32 sdkVersion;
	SceCommonDialogParam commonParam;
	SceNearDialogMode mode;
	SceNearGiftDiscoveringId giftDiscoveringId;
	SceChar8 reserved[32];
} NearDialogSdkParam;

typedef struct NearDialogSharedMemory {
	NearDialogSdkParam param;
	char giftParamUri[128];
} NearDialogSharedMemory;

/* SceCommonDialog internal near-dialog imports (vsh/cdlg/src/cdlg_mgr/near_dialog.cpp) */
#ifdef __cplusplus
extern "C" {
#endif
int SceCommonDialog_089FB01E(const SceNearDialogParam *param);
int SceCommonDialog_35387E0C(void);
int SceCommonDialog_47E7AD8E(SceNearDialogResult *result);
SceCommonDialogStatus SceCommonDialog_C36C7DD1(void);
int SceCommonDialog_F2F0049E(void);
#ifdef __cplusplus
}
#endif

/* near_dialog.cpp */
SceInt32 moduleStart(void);
SceInt32 moduleStop(void);
SceInt32 dialogInit(const NearDialogSdkParam *param, SceUInt8 isUtilityInitialized);
SceCommonDialogStatus dialogGetStatus(void);
SceInt32 dialogAbort(void);
SceInt32 dialogGetResult(SceNearDialogResult *result);
SceInt32 dialogTerm(void);

/* ../libSceNearUtil/near_util.cpp compiled with -DNEAR_DIALOG_UTIL */
SceInt32 nearUtilBuildDownloadUri(char *uriBuf, SceNearGiftDiscoveringId discoveringId);
SceInt32 nearUtilBuildUpdateUri(char *uriBuf);

#ifdef __cplusplus
extern "C" {
#endif
SceInt32 nearUtilInitialize(const SceNpCommunicationId *pCommId,
			    const SceNearInitParam *pParam, SceUInt32 version);
SceInt32 nearUtilFinalize(const SceNpCommunicationId *pCommId);
SceInt32 nearUtilSetGift(SceNearGiftId giftId, const SceNearGiftInfo *pGiftInfo,
			 SceUInt32 giftImageSize, const void *pGiftImage,
			 SceUInt32 giftDataSize, const void *pGiftData,
			 SceUInt32 units, const SceNearGiftCondition *pGiftCondition);
SceInt32 nearUtilSetGift2(SceNearGiftId giftId, SceUInt32 giftInfoNum,
			  const SceNearGiftInfo2 *pGiftInfoArray,
			  SceUInt32 giftImageSize, const void *pGiftImage,
			  SceUInt32 giftDataSize, const void *pGiftData,
			  SceUInt32 units, const SceNearGiftCondition *pGiftCondition);
SceInt32 nearUtilGetGift(SceNearGiftId *pGiftId, SceNearGiftInfo *pGiftInfo,
			 SceUInt32 *pGiftImageSize, void *pGiftImage,
			 SceUInt32 *pGiftDataSize, void *pGiftData,
			 SceUInt32 *pUnits, SceNearGiftCondition *pGiftCondition);
SceInt32 nearUtilDeleteGift(SceNearGiftId giftId);
SceInt32 nearUtilGetDiscoveredGifts(SceUInt32 *pArraySize,
				    SceNearGiftDiscoveringId **ppGiftDiscoveringIdArray);
SceInt32 nearUtilDeleteDiscoveredGift(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 nearUtilIgnoreDiscoveredGift(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 nearUtilGetDiscoveredGiftSender(SceNearGiftDiscoveringId giftDiscoveringId,
					 SceNpId *pNpId);
SceInt32 nearUtilGetDiscoveredGiftInfo(SceNearGiftDiscoveringId giftDiscoveringId,
				       SceNearGiftInfo *pGiftInfo);
SceInt32 nearUtilGetDiscoveredGiftStatus(SceNearGiftDiscoveringId giftDiscoveringId,
					 SceNearDiscoveredGiftStatus *pGiftStatus);
SceInt32 nearUtilOpenDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 nearUtilReadDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId,
					 void *pBuf, SceSize length, SceOff offset);
SceInt32 nearUtilCloseDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 nearUtilOpenReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 nearUtilReadReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId,
				      void *pBuf, SceSize length, SceOff offset);
SceInt32 nearUtilCloseReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 nearUtilGetNeighbors(SceUInt32 *pArraySize, SceNpId **ppNpIdArray);
SceInt32 nearUtilConvertDiscoveredGiftParam(SceAppUtilNearGiftParam *pGiftParam,
					    SceNearGiftDiscoveringId *pGiftDiscoveringId);
SceInt32 nearUtilGetMyStatus(SceNearMyStatus *myStatus);
SceInt32 nearUtilGetGiftStatus(SceNearGiftId giftId, SceNearGiftStatus *pGiftStatus);
SceInt32 nearUtilGetLastNeighborFoundDateTime(SceRtcTick *pLastFoundTime);
SceInt32 nearUtilGetNewNeighbors(const SceRtcTick *pTime, SceUInt32 *pArraySize,
				 SceNpId **ppNpIdArray);
SceInt32 nearUtilGetRecentNeighbors(const SceRtcTick *pTime, SceUInt32 *pArraySize,
				    SceNpId **ppNpIdArray);
SceInt32 nearUtilRefresh(const SceNpCommunicationId *pCommId);
#ifdef __cplusplus
}
#endif

#endif /* LIBSCENEARDIALOGUTIL_NEAR_DIALOG_INTERNAL_H */
