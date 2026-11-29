/*
 * near_util.h: the "near" Utility, under Sony's names and with Sony's definitions
 * (the "near" Utility Reference; SDK Release 03.570.011 does not ship the header).
 */
#ifndef _SCE_NEAR_UTIL_H_
#define _SCE_NEAR_UTIL_H_

#include <scetypes.h>
#include <rtc.h>
#include <apputil.h>
#include <np/np_common.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCE_NEAR_UTIL_DEFAULT_WORKMEMORY_SIZE		262144
#define SCE_NEAR_GIFT_NAME_MAX_LENGTH			135
#define SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH		270
#define SCE_NEAR_GIFT_IMAGE_MAX_SIZE			(8 * 1024)
#define SCE_NEAR_GIFT_DATA_MAX_SIZE			(100 * 1024)
#define SCE_NEAR_GIFT_DATA_PARAM_MAX_SIZE		256
#define SCE_NEAR_GIFT_MAX_COUNT				2147483647
#define SCE_NEAR_GIFT_DISCOVERED_GIFT_MAX_NUM		100
#define SCE_NEAR_GIFT_NEIGHBORS_MAX_NUM			100
#define SCE_NEAR_GIFT_LANG_MAX_NUM			20

#define SCE_NEAR_PLAYER_RELATION_FRIEND			(1)
#define SCE_NEAR_PLAYER_RELATION_PLAYER			(2)

#define SCE_NEAR_GIFT_STATUS_NOT_REGISTERED		(0)
#define SCE_NEAR_GIFT_STATUS_REGISTERED			(1)
#define SCE_NEAR_GIFT_STATUS_POSTED			(2)

#define SCE_NEAR_GIFT_STATUS_DISCOVERED			(0)
#define SCE_NEAR_GIFT_STATUS_RECEIVED			(1)
#define SCE_NEAR_GIFT_STATUS_EXPIRED			(2)

#define SCE_NEAR_APP_ACTION_UNKNOWN			(0)
#define SCE_NEAR_APP_ACTION_UPDATE			(1)
#define SCE_NEAR_APP_ACTION_TAKE_GIFT			(2)

#define SCE_NEAR_ERROR_INVALID_ARGUMENT			-2146416383	/* 0x80104901 */
#define SCE_NEAR_ERROR_INVALID_COMMUNICATION_ID		-2146416382	/* 0x80104902 */
#define SCE_NEAR_ERROR_ALREADY_INITIALIZED		-2146416381	/* 0x80104903 */
#define SCE_NEAR_ERROR_NO_MEMORY			-2146416380	/* 0x80104904 */
#define SCE_NEAR_ERROR_NOT_INITIALIZED			-2146416379	/* 0x80104905 */
#define SCE_NEAR_ERROR_INVALID_GIFT_INFO		-2146416378	/* 0x80104906 */
#define SCE_NEAR_ERROR_IMAGE_SIZE_OVER			-2146416377	/* 0x80104907 */
#define SCE_NEAR_ERROR_DATA_SIZE_OVER			-2146416376	/* 0x80104908 */
#define SCE_NEAR_ERROR_GIFT_COUNT			-2146416375	/* 0x80104909 */
#define SCE_NEAR_ERROR_INVALID_CONDITION		-2146416374	/* 0x8010490A */
#define SCE_NEAR_ERROR_RETRIEVE_FAILED			-2146416366	/* 0x80104912 */
#define SCE_NEAR_ERROR_IMAGE_RETRIEVE_FAILED		-2146416365	/* 0x80104913 */
#define SCE_NEAR_ERROR_DATA_RETRIEVE_FAILED		-2146416364	/* 0x80104914 */
#define SCE_NEAR_ERROR_FILE_OPEN_NUM			-2146416362	/* 0x80104916 */
#define SCE_NEAR_ERROR_DELETION_FAILED			-2146416360	/* 0x80104918 */
#define SCE_NEAR_ERROR_NOT_RECEIVED			-2146416359	/* 0x80104919 */
#define SCE_NEAR_ERROR_EXPIRED				-2146416358	/* 0x8010491A */
#define SCE_NEAR_ERROR_FILE_NOT_OPENED			-2146416357	/* 0x8010491B */
#define SCE_NEAR_ERROR_FILE_BAD_OFFSET			-2146416355	/* 0x8010491D */
#define SCE_NEAR_ERROR_NOT_RETRIEVED			-2146416354	/* 0x8010491E */
#define SCE_NEAR_ERROR_INVALID_VERSION			-2146416352	/* 0x80104920 */
#define SCE_NEAR_ERROR_NETWORK_TIME_NOT_INITIALIZED	-2146416351	/* 0x80104921 */
#define SCE_NEAR_ERROR_INVALID_IMAGE			-2146416349	/* 0x80104923 */
#define SCE_NEAR_ERROR_TIME_RETRIEVE_FAILED		-2146416348	/* 0x80104924 */
#define SCE_NEAR_ERROR_INVALID_GIFT_ID			-2146416347	/* 0x80104925 */
#define SCE_NEAR_ERROR_INVALID_GIFT_INFO2		-2146416346	/* 0x80104926 */

typedef SceUInt32 SceNearGiftId;
typedef SceUInt32 SceNearGiftDiscoveringId;
typedef SceUInt32 SceNearGiftStatus;
typedef SceUInt32 SceNearDiscoveredGiftStatus;
typedef SceUInt32 SceNearAppAction;

typedef struct SceNearGiftInfo {
	SceUInt32 giftNameLength;
	char giftName[SCE_NEAR_GIFT_NAME_MAX_LENGTH];
	char namePad[1];
	SceUInt32 giftDescriptionLength;
	char giftDescription[SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH];
	char descriptionPad[2];
} SceNearGiftInfo;

typedef struct SceNearGiftInfo2 {
	SceUInt32 lang;
	SceUInt32 giftNameLength;
	char giftName[SCE_NEAR_GIFT_NAME_MAX_LENGTH];
	char namePad[1];
	SceUInt32 giftDescriptionLength;
	char giftDescription[SCE_NEAR_GIFT_DESCRIPTION_MAX_LENGTH];
	char descriptionPad[2];
} SceNearGiftInfo2;

typedef struct SceNearInitParam {
	ScePVoid workMemory;
	SceUInt32 workMemorySize;
} SceNearInitParam;

typedef struct SceNearPlayerAttrs {
	SceUInt32 playerRelation;
} SceNearPlayerAttrs;

typedef struct SceNearGiftCondition {
	SceUInt16 radius;
	SceUInt16 duration;
	char reservedArea[16];
	SceDateTime toTime;
	SceNearPlayerAttrs receiverAttrs;
	SceUInt8 probability;
	char tailPad[3];
} SceNearGiftCondition;

typedef struct SceNearMyStatus {
	SceInt64 discoveredItemNum;
	SceInt64 discoveredTitleNum;
	SceInt64 encounterNum;
	SceDouble64 travelDistance;
} SceNearMyStatus;

SceInt32 sceNearInitialize(const SceNpCommunicationId *pCommId,
			   const SceNearInitParam *pParam, SceUInt32 version);
SceInt32 sceNearFinalize(const SceNpCommunicationId *pCommId);
SceInt32 sceNearSetGift(SceNearGiftId giftId, const SceNearGiftInfo *pGiftInfo,
			SceUInt32 giftImageSize, const void *pGiftImage,
			SceUInt32 giftDataSize, const void *pGiftData,
			SceUInt32 units, const SceNearGiftCondition *pGiftCondition);
SceInt32 sceNearSetGift2(SceNearGiftId giftId, SceUInt32 giftInfoNum,
			 const SceNearGiftInfo2 *pGiftInfoArray,
			 SceUInt32 giftImageSize, const void *pGiftImage,
			 SceUInt32 giftDataSize, const void *pGiftData,
			 SceUInt32 units, const SceNearGiftCondition *pGiftCondition);
SceInt32 sceNearGetGift(SceNearGiftId *pGiftId, SceNearGiftInfo *pGiftInfo,
			SceUInt32 *pGiftImageSize, void *pGiftImage,
			SceUInt32 *pGiftDataSize, void *pGiftData,
			SceUInt32 *pUnits, SceNearGiftCondition *pGiftCondition);
SceInt32 sceNearGetGiftStatus(SceNearGiftId giftId, SceNearGiftStatus *pGiftStatus);
SceInt32 sceNearDeleteGift(SceNearGiftId giftId);
SceInt32 sceNearGetDiscoveredGifts(SceUInt32 *pArraySize,
				   SceNearGiftDiscoveringId **ppGiftDiscoveringIdArray);
SceInt32 sceNearDeleteDiscoveredGift(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 sceNearIgnoreDiscoveredGift(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 sceNearGetDiscoveredGiftSender(SceNearGiftDiscoveringId giftDiscoveringId,
					SceNpId *pNpId);
SceInt32 sceNearGetDiscoveredGiftInfo(SceNearGiftDiscoveringId giftDiscoveringId,
				      SceNearGiftInfo *pGiftInfo);
SceInt32 sceNearGetDiscoveredGiftStatus(SceNearGiftDiscoveringId giftDiscoveringId,
					SceNearDiscoveredGiftStatus *pGiftStatus);
SceInt32 sceNearOpenDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 sceNearReadDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId,
					void *pBuf, SceSize length, SceOff offset);
SceInt32 sceNearCloseDiscoveredGiftImage(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 sceNearOpenReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 sceNearReadReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId,
				     void *pBuf, SceSize length, SceOff offset);
SceInt32 sceNearCloseReceivedGiftData(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 sceNearFinalizeAndLaunchNearApp(SceNearAppAction nextAction,
					 SceUInt32 argSize, void *args);
SceInt32 sceNearLaunchNearAppForUpdate(void);
SceInt32 sceNearLaunchNearAppForDownload(SceNearGiftDiscoveringId giftDiscoveringId);
SceInt32 sceNearGetNeighbors(SceUInt32 *pArraySize, SceNpId **ppNpIdArray);
SceInt32 sceNearGetRecentNeighbors(const SceRtcTick *pTime, SceUInt32 *pArraySize,
				   SceNpId **ppNpIdArray);
SceInt32 sceNearGetNewNeighbors(const SceRtcTick *pTime, SceUInt32 *pArraySize,
				SceNpId **ppNpIdArray);
SceInt32 sceNearGetLastNeighborFoundDateTime(SceRtcTick *pLastFoundTime);
SceInt32 sceNearConvertDiscoveredGiftParam(SceAppUtilNearGiftParam *pGiftParam,
					   SceNearGiftDiscoveringId *pGiftDiscoveringId);
SceInt32 sceNearGetMyStatus(SceNearMyStatus *myStatus);
SceInt32 sceNearRefresh(const SceNpCommunicationId *pCommId);

#ifdef __cplusplus
}
#endif

#endif /* _SCE_NEAR_UTIL_H_ */
