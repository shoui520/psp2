/*
 * np/np_tss.h: NP TitleSmallStorage library public definitions, under Sony's names and
 * definitions (SDK Release 03.570.011, target/include/np/np_tss.h).
 */
#ifndef _SCE_NP_TSS_H
#define _SCE_NP_TSS_H

#include <scetypes.h>
#include <np/np_tus.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCE_NP_TSS_MAX_SIZE		(64 * 1024U)
#define SCE_NET_NP_TSS_MAX_SIZE		SCE_NP_TSS_MAX_SIZE
#define SCE_NP_TSS_EXTRA_SLOT_MAX_SIZE	(4 * 1024 * 1024U)

#define sceNpTssCreateTitleCtx(_commId, _passphrase, _selfNpId) \
	sceNpTusCreateTitleCtx(_commId, _passphrase, _selfNpId)
#define sceNpTssCreateRequest(_titleCtxId) sceNpTusCreateRequest(_titleCtxId)
#define sceNpTssDeleteTitleCtx(_titleCtxId) sceNpTusDeleteTitleCtx(_titleCtxId)
#define sceNpTssDeleteRequest(_reqId) sceNpTusDeleteRequest(_reqId)

typedef SceInt32 SceNpTssSlotId;

typedef enum {
	SCE_NP_TSS_IFTYPE_IF_MODIFIED_SINCE,
	SCE_NP_TSS_IFTYPE_IF_RANGE
} SceNpTssIfType;

typedef enum {
	SCE_NP_TSS_STATUS_TYPE_OK,
	SCE_NP_TSS_STATUS_TYPE_PARTIAL,
	SCE_NP_TSS_STATUS_TYPE_NOT_MODIFIED
} SceNpTssStatusCodeType;

typedef struct SceNpTssIfModifiedSinceParam {
	SceInt32 ifType;
	SceUInt8 padding[4];
	SceRtcTick lastModified;
} SceNpTssIfModifiedSinceParam;

typedef struct SceNpTssGetDataOptParam {
	SceSize size;
	SceOff *offset;
	SceOff *lastByte;
	SceNpTssIfModifiedSinceParam *ifParam;
} SceNpTssGetDataOptParam;

typedef struct SceNpTssDataStatus {
	SceRtcTick lastModified;
	SceInt32 statusCodeType;
	SceSize contentLength;
} SceNpTssDataStatus;

SceInt32 sceNpTssGetSmallStorage(SceInt32 reqId, void *data, SceSize maxSize,
				 SceSize *contentLength, void *option);
SceInt32 sceNpTssGetSmallStorageAsync(SceInt32 reqId, void *data, SceSize maxSize,
				      SceSize *contentLength, void *option);
SceInt32 sceNpTssGetStorage(SceInt32 reqId, SceNpTssSlotId slotId, void *data, SceSize maxSize,
			    SceSize *contentLength, void *option);
SceInt32 sceNpTssGetStorageAsync(SceInt32 reqId, SceNpTssSlotId slotId, void *data, SceSize maxSize,
				 SceSize *contentLength, void *option);

SceInt32 sceNpTssGetData(SceInt32 reqId, SceNpTssSlotId slotId, SceNpTssDataStatus *dataStatus,
			 SceSize dataStatusSize, void *data, SceSize recvSize,
			 SceNpTssGetDataOptParam *option);
SceInt32 sceNpTssGetDataAsync(SceInt32 reqId, SceNpTssSlotId slotId, SceNpTssDataStatus *dataStatus,
			      SceSize dataStatusSize, void *data, SceSize recvSize,
			      SceNpTssGetDataOptParam *option);
SceInt32 sceNpTssGetDataNoLimit(SceInt32 reqId, SceNpTssSlotId slotId,
				SceNpTssDataStatus *dataStatus, SceSize dataStatusSize, void *data,
				SceSize recvSize, SceNpTssGetDataOptParam *option);
SceInt32 sceNpTssGetDataNoLimitAsync(SceInt32 reqId, SceNpTssSlotId slotId,
				     SceNpTssDataStatus *dataStatus, SceSize dataStatusSize,
				     void *data, SceSize recvSize, SceNpTssGetDataOptParam *option);

#ifdef __cplusplus
}
#endif

#endif /* _SCE_NP_TSS_H */
