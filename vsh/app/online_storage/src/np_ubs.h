/*
 * np_ubs.h: NP User Backup Storage (SceNpUbs) client API and internal structures.
 * Shared by online_storage_plugin.suprx and gamedata_plugin.suprx.
 */
#ifndef ONLINE_STORAGE_NP_UBS_H
#define ONLINE_STORAGE_NP_UBS_H

#include <scetypes.h>
#include <rtc.h>
#include <np/np_common.h>
#include <vsh/app/shell/src/np/community/np_community_backend.h>

#define NP_UBS_SERVICE_TYPE			37
#define NP_UBS_ERR_ICON_PENDING			-2141911273	/* 0x80550717 */
#define NP_UBS_ERR_BAD_UTF8			-2141911544	/* 0x80550608 */

/* UBS HTTP endpoint identifiers (used by npUbsHttpOpen) */
enum NpUbsEndpointId {
	NP_UBS_EP_GET_SELF_PROFILE		= 1,
	NP_UBS_EP_SERVER_LIST			= 58,
	NP_UBS_EP_SET_SAVE_DATA			= 59,
	NP_UBS_EP_GET_SAVE_DATA			= 60,
	NP_UBS_EP_GET_SAVE_DATA_INFO_LIST	= 61,
	NP_UBS_EP_DELETE_SAVE_DATA		= 62,
	NP_UBS_EP_IS_SUPPORTED_TITLE		= 63,
	NP_UBS_EP_NOTIFY_DOWNLOADED		= 64
};

/* UBS folder platform types */
enum NpUbsFolderType {
	NP_UBS_FOLDER_PS1			= 0,
	NP_UBS_FOLDER_PS2			= 1,
	NP_UBS_FOLDER_PS3			= 2,
	NP_UBS_FOLDER_PSP			= 10000,
	NP_UBS_FOLDER_PSP2			= 10001,
	NP_UBS_FOLDER_MINIS			= 100000
};

/* Storage quota & total usage (16 bytes) */
struct SceNpUbsStorageInfo {
	SceUInt64 quotaSize;			/* +0x00 */
	SceUInt64 totalSize;			/* +0x08 */
};

/* Folder summary metadata (24 bytes = 0x18) */
struct SceNpUbsFolderInfo {
	SceUInt32 type;				/* +0x00 */
	SceUInt32 total;			/* +0x04 */
	SceUInt32 seq;				/* +0x08 */
	SceUInt32 reserved;			/* +0x0C */
	SceUInt64 totalSize;			/* +0x10 */
};

/* Save data metadata (1344 bytes = 0x540) */
struct SceNpUbsSaveDataInfo {
	char name[32];				/* +0x000 */
	char title[128];			/* +0x020 */
	char subtitle[128];			/* +0x0A0 */
	char details[1024];			/* +0x120 */
	SceUInt64 size;				/* +0x520 (1312) */
	SceUInt64 length;			/* +0x528 (1320) */
	SceUInt32 lock;				/* +0x530 (1328) */
	SceUInt32 ownerInfo;			/* +0x534 (1332) */
	SceRtcTick updated;			/* +0x538 (1336) */
};

/* Full save data list / download entry (1584 bytes = 0x630) */
struct SceNpUbsSaveDataEntry {
	SceNpUbsSaveDataInfo info;		/* +0x000 (1344 bytes) */
	char iconUrl[224];			/* +0x540 (1344) */
	SceRtcTick date;			/* +0x620 (1568) */
	SceRtcTick downloadableDate;		/* +0x628 (1576) */
};

/* Public SceNpUbs lifecycle & request API */
int sceNpUbsInitCache(void);
int sceNpUbsTermCache(void);
int sceNpUbsInitialize(SceSize memSize);
void sceNpUbsTerminate(void);
int sceNpUbsCreateContext(const SceNpId *npId);
int sceNpUbsDeleteContext(const SceNpOnlineId *onlineId);
int sceNpUbsCreateRequest(const SceNpId *npId, int serviceType, const char *param);
int sceNpUbsDeleteRequest(SceInt32 reqId);
int sceNpUbsAbortRequest(SceInt32 reqId);

/* SceNpUbs operations */
int sceNpUbsStartUpload(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
			int folderType, const SceUInt32 *seqPtr, int padArg,
			SceUInt64 iconSize, const SceUInt8 *iconMd5, const SceUInt8 *dataMd5,
			const SceNpUbsSaveDataInfo *saveInfo, SceNpUbsStorageInfo *outStorage,
			SceNpUbsFolderInfo *outFolder, SceNpUbsSaveDataEntry *outEntry,
			int option);
int sceNpUbsUploadIcon(SceInt32 reqId, const void *data, SceSize size, int option);
int sceNpUbsUploadData(SceInt32 reqId, const void *data, SceSize size, int option);
int sceNpUbsStartDownload(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
			  int folderType, const SceUInt32 *seqPtr, const char *name,
			  SceNpUbsStorageInfo *outStorage, SceNpUbsFolderInfo *outFolder,
			  SceNpUbsSaveDataEntry *outEntry, int option);
int sceNpUbsDownloadData(SceInt32 reqId, void *buf, SceSize size, int option);
int sceNpUbsNotifyDownloaded(SceInt32 reqId, SceNpUbsFolderInfo *outFolder,
			     SceRtcTick *outDownloadableDate, int option);
int sceNpUbsGetSaveDataInfoList(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
				int folderType, const SceUInt32 *seqPtr, SceUInt32 startIndex,
				SceNpUbsStorageInfo *outStorage, SceNpUbsFolderInfo *outFolder,
				SceNpUbsSaveDataEntry *outEntries, SceUInt32 maxEntries,
				int option);
int sceNpUbsIsSupportedTitle(SceInt32 reqId, int reserved, const char *titleId, int option);
#ifdef PLUS_GAMEDATA_EXTRA
int sceNpUbsDeleteSaveData(SceInt32 reqId, const void *ticketBuf, SceSize ticketSize,
			   int folderType, const SceUInt32 *seqPtr, const char *name,
			   SceNpUbsStorageInfo *outStorage, SceNpUbsFolderInfo *outFolder,
			   int option);
#endif

/* Internal UBS client / memory / HTTP / signature helpers */
int npUbsMemoryCreate(SceSize size);
int npUbsMemoryInit(void);
int npUbsMemoryTerm(void);
void npUbsMemoryDestroy(void);
int npUbsBackendInit(void);
int npUbsBackendTerm(void);
int npUbsBackendIsInitialized(void);
int npUbsClientCreate(const SceNpOnlineId *onlineId);
int npUbsClientAcquire(const char *onlineIdName, NpCommunityBackendClient **outClient);
int npUbsClientRelease(NpCommunityBackendClient *client);
int npUbsClientDestroy(const char *onlineIdName);
int npUbsCreateTx(const SceNpId *npId, int serviceType, const char *param);
int npUbsAbortTx(SceInt32 txId);
int npUbsDestroyTx(SceInt32 txId);
int npUbsHttpOpen(NpCommunityBackendTx *tx, SceUInt32 endpointId, const char *hostParam,
		  SceSize contentLength);
void npUbsAddSignatureHeader(SceInt32 httpReqId, const void *body, SceSize bodyLen);

#endif /* ONLINE_STORAGE_NP_UBS_H */
