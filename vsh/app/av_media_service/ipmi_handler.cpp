/*
 * ipmi_handler.cpp: IPMI request/response marshaling for SceAvMediaSrv.
 */
#include "av_media_service.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

#define SCE_IPMI_ERROR_UNSUPPORTED	((int)0x800205C1)

/* Wire header for AV_IPMI_PHOTO_SAVE_CHUNK (32 bytes) */
struct PhotoSaveChunkWireHeader {
	SceSize dataSize;		/* +0x00 */
	SceUInt32 chunkIndex;		/* +0x04 */
	bool isLast;			/* +0x08 */
	uint8_t pad[7];			/* +0x09 */
	SceInt64 totalSize;		/* +0x10 */
	int targetFolder;		/* +0x18 */
	int overwriteMode;		/* +0x1C */
};

/* Wire header for AV_IPMI_MUSIC_SAVE_CHUNK (32 bytes) */
struct MusicSaveChunkWireHeader {
	SceSize dataSize;		/* +0x00 */
	SceUInt32 chunkIndex;		/* +0x04 */
	bool isLast;			/* +0x08 */
	uint8_t pad[7];			/* +0x09 */
	SceInt64 totalSize;		/* +0x10 */
	int overwriteMode;		/* +0x18 */
};

static __attribute__((noinline)) int avMediaHandlePhotoSaveChunk(IPMI::Session *session,
				       const IPMI::DataInfo *inList, SceUInt32 inCount,
				       IPMI::BufferInfo *outList, SceUInt32 outCount)
{
	(void)inCount;
	const PhotoSaveChunkWireHeader *hdr =
		static_cast<const PhotoSaveChunkWireHeader *>(inList[0].pData);

	int ret = avMediaPhotoSaveChunk(session,
					inList[1].pData,
					hdr->dataSize,
					hdr->chunkIndex,
					hdr->isLast,
					hdr->totalSize,
					hdr->targetFolder,
					static_cast<const char *>(inList[2].pData),
					hdr->overwriteMode,
					static_cast<const char *>(inList[3].pData),
					static_cast<const char *>(inList[4].pData),
					static_cast<const char *>(inList[5].pData),
					static_cast<const char *>(inList[6].pData));
	return session->respondToSyncMethodRequest(ret, outList, outCount);
}

int avMediaRespondPhotoPromote(IPMI::Session *session, SceUInt32 reqId, int result,
			       int *count, AvMediaPromoteResultItem *items)
{
	IPMI::DataInfo out[2];
	out[0].pData = count;
	out[0].dataSize = sizeof(int);
	out[1].pData = items;
	out[1].dataSize = (SceSize)(*count) * sizeof(AvMediaPromoteResultItem);
	return session->respondToAsyncMethodRequest(AV_IPMI_PHOTO_PROMOTE_RESP,
						    reqId, result, out, 2);
}

int avMediaRespondVideoPromote(IPMI::Session *session, SceUInt32 reqId, int result,
			       int *count, AvMediaPromoteResultItem *items)
{
	IPMI::DataInfo out[2];
	out[0].pData = count;
	out[0].dataSize = sizeof(int);
	out[1].pData = items;
	out[1].dataSize = (SceSize)(*count) * sizeof(AvMediaPromoteResultItem);
	return session->respondToAsyncMethodRequest(AV_IPMI_VIDEO_PROMOTE_RESP,
						    reqId, result, out, 2);
}

int avMediaRespondMusicPromote(IPMI::Session *session, SceUInt32 reqId, int result,
			       int *count, AvMediaPromoteResultItem *items)
{
	IPMI::DataInfo out[2];
	out[0].pData = count;
	out[0].dataSize = sizeof(int);
	out[1].pData = items;
	out[1].dataSize = (SceSize)(*count) * sizeof(AvMediaPromoteResultItem);
	return session->respondToAsyncMethodRequest(AV_IPMI_MUSIC_PROMOTE_RESP,
						    reqId, result, out, 2);
}

int avMediaRespondCommonPromote(IPMI::Session *session, SceUInt32 reqId, int result,
				int *count, SceInt64 *mrids)
{
	IPMI::DataInfo out[2];
	out[0].pData = count;
	out[0].dataSize = sizeof(int);
	out[1].pData = mrids;
	out[1].dataSize = (SceSize)(*count) * sizeof(SceInt64);
	return session->respondToAsyncMethodRequest(AV_IPMI_COMMON_PROMOTE_RESP,
						    reqId, result, out, 2);
}

int avMediaDispatchSync(IPMI::Session *session, SceUInt32 methodId,
			const IPMI::DataInfo *inList, SceUInt32 inCount,
			IPMI::BufferInfo *outList, SceUInt32 outCount)
{
	int ret;

	switch (methodId) {
	case AV_IPMI_PHOTO_SAVE_CHUNK:
		return avMediaHandlePhotoSaveChunk(session, inList, inCount, outList, outCount);

	case AV_IPMI_PHOTO_CANCEL:
		ret = avMediaPhotoCancel(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_KEEP_ALIVE:
		ret = avMediaKeepAlive(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_PHOTO_GET_PROGRESS:
		ret = avMediaPhotoGetProgress(session, static_cast<int *>(outList[0].pBuffer));
		outList[0].outSize = sizeof(int);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_PHOTO_SET_META_PATH:
		ret = avMediaPhotoSetMetadataPath(session,
						  *static_cast<const SceUInt32 *>(inList[0].pData),
						  static_cast<const char *>(inList[1].pData));
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_VIDEO_CANCEL:
		ret = avMediaVideoCancel(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_VIDEO_GET_PROGRESS:
		ret = avMediaVideoGetProgress(session, static_cast<int *>(outList[0].pBuffer));
		outList[0].outSize = sizeof(int);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_MUSIC_CANCEL:
		ret = avMediaMusicCancel(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_MUSIC_GET_PROGRESS:
		ret = avMediaMusicGetProgress(session, static_cast<int *>(outList[0].pBuffer));
		outList[0].outSize = sizeof(int);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_COMMON_CANCEL:
		ret = avMediaCommonCancel(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_COMMON_GET_PROGRESS:
		ret = avMediaCommonGetProgress(session, static_cast<int *>(outList[0].pBuffer));
		outList[0].outSize = sizeof(int);
		return session->respondToSyncMethodRequest(ret, outList, outCount);

	case AV_IPMI_MUSIC_SAVE_CHUNK: {
		const MusicSaveChunkWireHeader *hdr =
			static_cast<const MusicSaveChunkWireHeader *>(inList[0].pData);
		ret = avMediaMusicSaveChunk(session,
					    inList[1].pData,
					    hdr->dataSize,
					    hdr->chunkIndex,
					    hdr->isLast,
					    hdr->totalSize,
					    static_cast<const char *>(inList[2].pData),
					    hdr->overwriteMode,
					    static_cast<const char *>(inList[3].pData));
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	}

	default:
		return SCE_IPMI_ERROR_UNSUPPORTED;
	}
}

int avMediaDispatchAsync(IPMI::Session *session, SceUInt32 reqId, SceUInt32 methodId,
			 const IPMI::DataInfo *inList, SceUInt32 inCount)
{
	(void)inCount;

	switch (methodId) {
	case AV_IPMI_PHOTO_PROMOTE: {
		const SceUInt32 *hdr = static_cast<const SceUInt32 *>(inList[0].pData);
		return avMediaPhotoPromote(session, reqId, hdr[0],
					   static_cast<const AvMediaPhotoPromoteItem *>(inList[1].pData));
	}

	case AV_IPMI_VIDEO_PROMOTE: {
		const int *hdr = static_cast<const int *>(inList[0].pData);
		return avMediaVideoPromote(session, reqId, hdr[0],
					   static_cast<const AvMediaVideoPromoteItem *>(inList[1].pData),
					   hdr[1]);
	}

	case AV_IPMI_MUSIC_PROMOTE: {
		const int *hdr = static_cast<const int *>(inList[0].pData);
		return avMediaMusicPromote(session, reqId, hdr[0],
					   static_cast<const AvMediaMusicPromoteItem *>(inList[1].pData),
					   hdr[1]);
	}

	case AV_IPMI_COMMON_PROMOTE: {
		const SceUInt32 *hdr = static_cast<const SceUInt32 *>(inList[0].pData);
		return avMediaCommonPromote(session, reqId, (int)hdr[0], hdr[1],
					    static_cast<const AvMediaCommonPromoteItem *>(inList[1].pData));
	}

	default:
		return SCE_IPMI_ERROR_UNSUPPORTED;
	}
}
