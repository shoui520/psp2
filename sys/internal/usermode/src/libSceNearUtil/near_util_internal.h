/*
 * SceNearUtil's internal structures, IPMI client wrapper and service methods.
 * Shared by libSceNearUtil and libSceNearDialogUtil. No debug record names the
 * internal files or classes; internal names are ours.
 */
#ifndef LIBSCENEARUTIL_NEAR_UTIL_INTERNAL_H
#define LIBSCENEARUTIL_NEAR_UTIL_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <near_util.h>
#include <appmgr/appmgr.h>
#include <pfsmgr/pfsmgr.h>
#include <libkernel/libkernel.h>
#include "../../../../../vsh/lowlayer/src/ipmi/client.h"
#include "../../../../../vsh/lowlayer/src/ipmi/ipmi_error.h"

/* Internal error codes not documented in the SDK reference */
#define NEAR_ERROR_CONNECT_FAILED	-2146416372	/* 0x8010490C */
#define NEAR_ERROR_IPC_RETRY		-2146416350	/* 0x80104922 */
#define NEAR_ERROR_NOT_ALLOCATED	-2146416327	/* 0x80104939 */
#define NEAR_ERROR_LAUNCH_FINALIZE	-2146416325	/* 0x8010493B */
#define NEAR_ERROR_INVALID_LANG		-2146416324	/* 0x8010493C */

/* NearUtilService (NPXS10032) IPMI synchronous method IDs */
#define NEAR_IPC_METHOD_REGISTER_APP		0x12340000u
#define NEAR_IPC_METHOD_SET_GIFT		0x12340001u
#define NEAR_IPC_METHOD_GET_GIFT		0x12340002u
#define NEAR_IPC_METHOD_DELETE_GIFT		0x12340003u
#define NEAR_IPC_METHOD_GET_DISCOVERED_GIFTS	0x12340004u
#define NEAR_IPC_METHOD_DELETE_DISCOVERED_GIFT	0x12340005u
#define NEAR_IPC_METHOD_IGNORE_DISCOVERED_GIFT	0x12340006u
#define NEAR_IPC_METHOD_GET_NEIGHBORS		0x12340007u
#define NEAR_IPC_METHOD_GET_MY_STATUS		0x12340008u
#define NEAR_IPC_METHOD_SET_GIFT2		0x12340009u

#define NEAR_MAX_OPEN_FILES		3
#define NEAR_LOCALIZED_GIFT_INFO_COUNT	6
#define NEAR_IPC_MAX_SYNC_SIZE		0x40400u
#define NEAR_IPC_WORK_BUFFER_SIZE	0x400u
#define NEAR_IPC_CONNECT_RETRIES	450
#define NEAR_IPC_CONNECT_DELAY_US	100000
#define NEAR_APPMGR_MOUNT_ID		104u
#define NEAR_SDK_GIFT_ID_CHECK_VERSION	0x02100000u
#define NEAR_GIFT_ID_RESERVED_MASK	0x1F000000u
#define NEAR_LAUNCH_CMD_UPDATE		10
#define NEAR_LAUNCH_CMD_DOWNLOAD	11

/* One discovered or registered gift record exchanged with NearUtilService (776 bytes) */
typedef struct NearGiftRecord {
	SceNpId senderNpId;			/* 0x000 */
	SceNearGiftDiscoveringId discoveringId;	/* 0x024 */
	SceNearGiftId giftId;			/* 0x028 */
	SceNearGiftInfo giftInfo;		/* 0x02C */
	SceUInt32 units;			/* 0x1CC */
	SceUInt32 version;			/* 0x1D0 */
	SceNearDiscoveredGiftStatus discoveredStatus;	/* 0x1D4 */
	SceNearGiftCondition condition;		/* 0x1D8 */
	SceNearGiftStatus giftStatus;		/* 0x204 */
	char imagePath[128];			/* 0x208 */
	char dataPath[128];			/* 0x288 */
} NearGiftRecord;

/* Registered gift binary payload exchanged with NearUtilService (110600 bytes) */
typedef struct NearGiftPayload {
	SceUInt32 imageSize;
	SceUInt32 dataSize;
	SceUInt8 image[SCE_NEAR_GIFT_IMAGE_MAX_SIZE];
	SceUInt8 data[SCE_NEAR_GIFT_DATA_MAX_SIZE];
} NearGiftPayload;

/* Cached registered gift state in work memory (111380 = 0x1B314 bytes) */
typedef struct NearRegisteredGift {
	SceUInt8 hasGift;
	SceUInt8 pad[3];
	NearGiftRecord record;
	NearGiftPayload payload;
} NearRegisteredGift;

/* One neighbor record returned by NearUtilService (56 bytes) */
typedef struct NearNeighborEntry {
	SceNpId npId;				/* 0x00 */
	SceUInt32 alignPad;			/* 0x24 */
	SceRtcTick foundTime;			/* 0x28 */
	SceUInt32 encounterType;		/* 0x30 */
	SceUInt32 tailPad;			/* 0x34 */
} NearNeighborEntry;

/* Open gift image / received gift data file descriptor slot (24 bytes) */
typedef struct NearOpenFile {
	SceUInt8 isOpen;			/* 0x00 */
	SceUInt8 pad[3];			/* 0x01 */
	SceNearGiftDiscoveringId discoveringId;	/* 0x04 */
	SceUID fd;				/* 0x08 */
	SceUInt32 alignPad;			/* 0x0C */
	SceOff fileSize;			/* 0x10 */
} NearOpenFile;

/* IPMI connection holder allocated per operation (20 bytes) */
class NearUtilClient {
public:
	static void *operator new(size_t, void *addr) { return addr; }

	NearUtilClient();

	SceInt32 __attribute__((noinline)) connect();
	SceInt32 initialize(void *mspace);
	SceInt32 finalize();

	SceInt32 registerApp(const SceNpCommunicationId *commId,
			     const SceAppMgrAppStatus *appStatus, SceUInt32 version);
	SceInt32 setGift(SceNearGiftId giftId, const SceNpCommunicationId *commId,
			 const SceAppMgrAppStatus *appStatus, const NearGiftRecord *record,
			 SceUInt32 imageSize, const void *image,
			 SceUInt32 dataSize, const void *data);
	SceInt32 getGift(const SceNpCommunicationId *commId,
			 const SceAppMgrAppStatus *appStatus, SceUInt32 version,
			 NearGiftRecord *outRecord, NearGiftPayload *outPayload);
	SceInt32 deleteGift(const SceNpCommunicationId *commId,
			    const SceAppMgrAppStatus *appStatus, SceNearGiftId giftId);
	SceInt32 getDiscoveredGifts(const SceNpCommunicationId *commId, SceUInt32 version,
				    SceUInt32 maxCount, SceUInt32 *outCount,
				    NearGiftRecord *outRecords);
	SceInt32 deleteDiscoveredGift(const SceNpCommunicationId *commId,
				      const SceNpId *senderNpId, SceNearGiftId giftId);
	SceInt32 ignoreDiscoveredGift(const SceNpCommunicationId *commId,
				      const SceNpId *senderNpId, SceNearGiftId giftId);
	SceInt32 getNeighbors(SceUInt32 maxCount, SceInt32 *outCount,
			      NearNeighborEntry *outEntries, SceRtcTick *outLastFoundTime);
	SceInt32 getMyStatus(SceNearMyStatus *outStatus);
	SceInt32 setGift2(SceNearGiftId giftId, const SceNpCommunicationId *commId,
			  const SceAppMgrAppStatus *appStatus, const NearGiftRecord *record,
			  const SceNearGiftInfo2 *localizedInfos,
			  SceUInt32 imageSize, const void *image,
			  SceUInt32 dataSize, const void *data);

private:
	IPMI::Client *m_client;
	void *m_mspace;
	SceUInt32 m_unused;
	void *m_workBuffer;
	SceUInt32 m_tailUnused;
};

/* near_util_ipc_client.cpp */
SceInt32 nearUtilIpcRegisterApp(IPMI::Client *client, const SceNpCommunicationId *commId,
				const SceAppMgrAppStatus *appStatus, SceUInt32 version);
SceInt32 nearUtilIpcSetGift(IPMI::Client *client, SceNearGiftId giftId,
			    const SceNpCommunicationId *commId,
			    const SceAppMgrAppStatus *appStatus, const NearGiftRecord *record,
			    SceUInt32 imageSize, const void *image,
			    SceUInt32 dataSize, const void *data);
SceInt32 nearUtilIpcGetGift(IPMI::Client *client, const SceNpCommunicationId *commId,
			    const SceAppMgrAppStatus *appStatus, SceUInt32 version,
			    NearGiftRecord *outRecord, NearGiftPayload *outPayload);
SceInt32 nearUtilIpcDeleteGift(IPMI::Client *client, const SceNpCommunicationId *commId,
			       const SceAppMgrAppStatus *appStatus, SceNearGiftId giftId);
SceInt32 nearUtilIpcGetDiscoveredGifts(IPMI::Client *client, const SceNpCommunicationId *commId,
				       SceUInt32 version, SceUInt32 maxCount,
				       SceUInt32 *outCount, NearGiftRecord *outRecords);
SceInt32 nearUtilIpcDeleteDiscoveredGift(IPMI::Client *client,
					 const SceNpCommunicationId *commId,
					 const SceNpId *senderNpId, SceNearGiftId giftId);
SceInt32 nearUtilIpcIgnoreDiscoveredGift(IPMI::Client *client,
					 const SceNpCommunicationId *commId,
					 const SceNpId *senderNpId, SceNearGiftId giftId);
SceInt32 nearUtilIpcGetNeighbors(IPMI::Client *client, SceUInt32 maxCount,
				 SceInt32 *outCount, NearNeighborEntry *outEntries,
				 SceRtcTick *outLastFoundTime);
SceInt32 nearUtilIpcGetMyStatus(IPMI::Client *client, SceNearMyStatus *outStatus);
SceInt32 nearUtilIpcSetGift2(IPMI::Client *client, SceNearGiftId giftId,
			     const SceNpCommunicationId *commId,
			     const SceAppMgrAppStatus *appStatus, const NearGiftRecord *record,
			     const SceNearGiftInfo2 *localizedInfos,
			     SceUInt32 imageSize, const void *image,
			     SceUInt32 dataSize, const void *data);

#ifdef NEAR_DIALOG_UTIL
SceInt32 nearUtilBuildDownloadUri(char *uriBuf, SceNearGiftDiscoveringId discoveringId);
#endif

#endif /* LIBSCENEARUTIL_NEAR_UTIL_INTERNAL_H */
