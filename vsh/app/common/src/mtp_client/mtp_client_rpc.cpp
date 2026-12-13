/*
 * Low-level SceMtpService IPMI sync/async RPC stubs (0x810085AC..0x8100B44F).
 */
#include "mtp_client_internal.h"

static inline SceSize mtpStrlenPlusOne(const char *s)
{
	SceSize len = 0;
	while (s[len] != '\0')
		++len;
	return len + 1;
}

/* 0x810085AC */
int mtpRpcGetSessionId(IPMI::Client *client, int *outSessionId)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outSessionId;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_SESSION_ID, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x810085FC */
int mtpRpcDisableNotify(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_DISABLE_NOTIFY, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008642 */
int mtpRpcBeginGetNumOfObject(IPMI::Client *client, int *reqId,
			      const IPMI::EventFlagInfo *ev, int parentOhfi, int sortType)
{
	int inParam[2] = { parentOhfi, sortType };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_NUM_OF_OBJECT,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008692 */
int mtpRpcEndGetNumOfObject(IPMI::Client *client, int reqId, int *outCount)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outCount;
	outBuf.bufferSize = sizeof(int);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_NUM_OF_OBJECT, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x810086E0 */
int mtpRpcBeginGetObjectMetadata(IPMI::Client *client, int *reqId,
				 const IPMI::EventFlagInfo *ev,
				 int parentOhfi, int index, int count, int sortType)
{
	int inParam[4] = { parentOhfi, index, count, sortType };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_OBJECT_METADATA,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100873C */
int mtpRpcEndGetObjectMetadata(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_OBJECT_METADATA, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100877E */
int mtpRpcBeginImportObject(IPMI::Client *client, int *reqId,
			    const IPMI::EventFlagInfo *ev,
			    int ohfi, const char *path, int pathSize, const char *name, int resume)
{
	int inParam[3] = { ohfi, pathSize, resume };
	IPMI::DataInfo inBufs[3];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = path;
	inBufs[1].dataSize = mtpStrlenPlusOne(path);
	inBufs[2].pData = name;
	inBufs[2].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_IMPORT_OBJECT,
					    inBufs, 3, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100881C */
int mtpRpcEndImportObject(IPMI::Client *client, int reqId, void *out8)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out8;
	outBuf.bufferSize = 8;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_IMPORT_OBJECT, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100886A */
int mtpRpcBeginExportObjectWithCheck(IPMI::Client *client, int *reqId,
				     const IPMI::EventFlagInfo *ev,
				     SceUInt64 ohfi, int destination, int option, int check)
{
	struct {
		SceUInt64 ohfi;
		int destination;
		int option;
		int check;
		int pad;
	} inParam;
	inParam.ohfi = ohfi;
	inParam.destination = destination;
	inParam.option = option;
	inParam.check = check;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_EXPORT_OBJECT_WITH_CHECK,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810088D6 */
int mtpRpcEndExportObject(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_EXPORT_OBJECT, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008918 */
int mtpRpcBeginCreateHostDir(IPMI::Client *client, int *reqId,
			     const IPMI::EventFlagInfo *ev,
			     const char *name, int nameSize, int parentOhfi)
{
	int inParam[2] = { nameSize, parentOhfi };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = name;
	inBufs[1].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_CREATE_HOST_DIR,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008994 */
int mtpRpcEndCreateHostDir(IPMI::Client *client, int reqId, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_CREATE_HOST_DIR, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x810089E2 */
int mtpRpcBeginRenameHostDir(IPMI::Client *client, int *reqId,
			     const IPMI::EventFlagInfo *ev,
			     const char *name, int nameSize, int ohfi)
{
	int inParam[2] = { nameSize, ohfi };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = name;
	inBufs[1].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_RENAME_HOST_DIR,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008A5E */
int mtpRpcEndRenameHostDir(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_RENAME_HOST_DIR, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008AA0 */
int mtpRpcBeginMoveHostDir(IPMI::Client *client, int *reqId,
			   const IPMI::EventFlagInfo *ev, int ohfi, int parentOhfi)
{
	int inParam[2] = { ohfi, parentOhfi };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_MOVE_HOST_DIR,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008AF0 */
int mtpRpcEndMoveHostDir(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_MOVE_HOST_DIR, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008B32 */
int mtpRpcBeginCreateHostFile(IPMI::Client *client, int *reqId,
			      const IPMI::EventFlagInfo *ev,
			      const char *name, int nameSize, int parentOhfi)
{
	int inParam[2] = { nameSize, parentOhfi };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = name;
	inBufs[1].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_CREATE_HOST_FILE,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008BAE */
int mtpRpcEndCreateHostFile(IPMI::Client *client, int reqId, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_CREATE_HOST_FILE, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81008BFC */
int mtpRpcBeginGetObjectThumbnail(IPMI::Client *client, int *reqId,
				  const IPMI::EventFlagInfo *ev, int ohfi, int thumbnailType)
{
	int inParam[2] = { ohfi, thumbnailType };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_OBJECT_THUMBNAIL,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008C4C */
int mtpRpcEndGetObjectThumbnail(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_OBJECT_THUMBNAIL, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008C8E */
int mtpRpcBeginGetObjectStatus2(IPMI::Client *client, int *reqId,
				const IPMI::EventFlagInfo *ev,
				int parentOhfi, const char *name, int nameSize)
{
	int inParam[2] = { parentOhfi, nameSize };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = name;
	inBufs[1].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_OBJECT_STATUS2,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008D06 */
int mtpRpcEndGetObjectStatus(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_OBJECT_STATUS, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008D48 */
int mtpRpcBeginDeleteObject(IPMI::Client *client, int *reqId,
			    const IPMI::EventFlagInfo *ev, int ohfi)
{
	int inParam = ohfi;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_DELETE_OBJECT,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008D92 */
int mtpRpcEndDeleteObject(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_DELETE_OBJECT, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008DD4 */
int mtpRpcBeginHttpGetDataWithUrl(IPMI::Client *client, int *reqId,
				  const IPMI::EventFlagInfo *ev,
				  const char *url, SceSize size, SceInt64 offset)
{
	struct {
		SceSize size;
		int pad;
		SceInt64 offset;
	} inParam;
	inParam.size = size;
	inParam.offset = offset;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = url;
	inBufs[1].dataSize = mtpStrlenPlusOne(url);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_HTTP_GET_DATA_WITH_URL,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008E5C */
int mtpRpcEndHttpGetDataWithUrl(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_HTTP_GET_DATA_WITH_URL, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008E9E */
int mtpRpcBeginHttpGetPropertyWithUrl(IPMI::Client *client, int *reqId,
				      const IPMI::EventFlagInfo *ev,
				      const char *url, int urlSize)
{
	int inParam = urlSize;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = url;
	inBufs[1].dataSize = mtpStrlenPlusOne(url);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_HTTP_GET_PROPERTY_WITH_URL,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008F10 */
int mtpRpcEndHttpGetPropertyWithUrl(IPMI::Client *client, int reqId,
				    void *out8, void *out16)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = out8;
	outBufs[0].bufferSize = 8;
	outBufs[1].pBuffer = out16;
	outBufs[1].bufferSize = 16;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_HTTP_GET_PROPERTY_WITH_URL, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81008F64 */
int mtpRpcBeginGetSystemSetting(IPMI::Client *client, int *reqId,
				const IPMI::EventFlagInfo *ev, int settingType)
{
	int inParam = settingType;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_SYSTEM_SETTING,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81008FAE */
int mtpRpcEndGetSystemSetting(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_SYSTEM_SETTING, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81008FF0 */
int mtpRpcBeginSetSystemSetting(IPMI::Client *client, int *reqId,
				const IPMI::EventFlagInfo *ev, int settingType, int size)
{
	int inParam[2] = { settingType, size };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_SET_SYSTEM_SETTING,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81009040 */
int mtpRpcEndSetSystemSetting(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_SET_SYSTEM_SETTING, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81009082 */
int mtpRpcBeginGetNpAccountInfo(IPMI::Client *client, int *reqId,
				const IPMI::EventFlagInfo *ev, int size)
{
	int inParam = size;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_NP_ACCOUNT_INFO,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810090CC */
int mtpRpcEndGetNpAccountInfo(IPMI::Client *client, int reqId, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_NP_ACCOUNT_INFO, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100911A */
int mtpRpcBeginReadObjectWithOffset(IPMI::Client *client, int *reqId,
				    const IPMI::EventFlagInfo *ev,
				    int ohfi, SceUInt64 offset, SceUInt64 size)
{
	struct {
		int ohfi;
		int pad;
		SceUInt64 offset;
		SceUInt64 size;
	} inParam;
	inParam.ohfi = ohfi;
	inParam.offset = offset;
	inParam.size = size;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_READ_OBJECT_WITH_OFFSET,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81009186 */
int mtpRpcEndReadObjectWithOffset(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_READ_OBJECT_WITH_OFFSET, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x810091C8 */
int mtpRpcBeginWriteObjectWithOffset(IPMI::Client *client, int *reqId,
				     const IPMI::EventFlagInfo *ev,
				     int ohfi, SceUInt64 offset, SceUInt64 size)
{
	struct {
		int ohfi;
		int pad;
		SceUInt64 offset;
		SceUInt64 size;
	} inParam;
	inParam.ohfi = ohfi;
	inParam.offset = offset;
	inParam.size = size;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_WRITE_OBJECT_WITH_OFFSET,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81009234 */
int mtpRpcEndWriteObjectWithOffset(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_WRITE_OBJECT_WITH_OFFSET, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81009276 */
int mtpRpcBeginGetHostStorageSize(IPMI::Client *client, int *reqId,
				  const IPMI::EventFlagInfo *ev, int storageId)
{
	int inParam = storageId;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_HOST_STORAGE_SIZE,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810092C0 */
int mtpRpcEndGetHostStorageSize(IPMI::Client *client, int reqId, void *out28)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out28;
	outBuf.bufferSize = 28;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_HOST_STORAGE_SIZE, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100930E */
int mtpRpcBeginCheckSameObjectExist(IPMI::Client *client, int *reqId,
				    const IPMI::EventFlagInfo *ev, SceUInt64 ohfi)
{
	SceUInt64 inParam = ohfi;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_CHECK_SAME_OBJECT_EXIST,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81009360 */
int mtpRpcEndCheckSameObjectExist(IPMI::Client *client, int reqId, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_CHECK_SAME_OBJECT_EXIST, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x810093AE */
int mtpRpcBeginGetTotalObjectSize(IPMI::Client *client, int *reqId,
				  const IPMI::EventFlagInfo *ev, int count)
{
	int inParam = count;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_TOTAL_OBJECT_SIZE,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810093F8 */
int mtpRpcEndGetTotalObjectSize(IPMI::Client *client, int reqId,
				int *out4, void *out8)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = out4;
	outBufs[0].bufferSize = 4;
	outBufs[1].pBuffer = out8;
	outBufs[1].bufferSize = 8;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_TOTAL_OBJECT_SIZE, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100944C */
int mtpRpcBeginGetSpecifiedMetadata(IPMI::Client *client, int *reqId,
				    const IPMI::EventFlagInfo *ev,
				    int ohfi, const void *list, SceSize count)
{
	int inParam[2] = { ohfi, static_cast<int>(count) };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = list;
	inBufs[1].dataSize = count * 4U;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_GET_SPECIFIED_METADATA,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810094A6 */
int mtpRpcEndGetSpecifiedMetadata(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_GET_SPECIFIED_METADATA, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x810094E8 */
int mtpRpcBeginNpDrmGetRtc(IPMI::Client *client, int *reqId,
			   const IPMI::EventFlagInfo *ev,
			   const void *inBuf, SceSize inSize)
{
	SceSize szParam = inSize;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &szParam;
	inBufs[0].dataSize = sizeof(szParam);
	inBufs[1].pData = inBuf;
	inBufs[1].dataSize = inSize;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_NPDRM_GET_RTC,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100953C */
int mtpRpcEndNpDrmGetRtc(IPMI::Client *client, int reqId,
			 void *out304, SceSize *outSize)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = out304;
	outBufs[0].bufferSize = 304;
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceSize);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_NPDRM_GET_RTC, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81009592 */
int mtpRpcBeginNpDrmActivate(IPMI::Client *client, int *reqId,
			     const IPMI::EventFlagInfo *ev,
			     int retry, const void *inBuf, SceSize inSize)
{
	int inParam[2] = { retry, static_cast<int>(inSize) };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = inBuf;
	inBufs[1].dataSize = inSize;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_NPDRM_ACTIVATE,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810095EA */
int mtpRpcEndNpDrmActivate(IPMI::Client *client, int reqId,
			   void *out4240, SceSize *outSize, int *out2, int *out3)
{
	int res = 0;
	IPMI::BufferInfo outBufs[4];
	outBufs[0].pBuffer = out4240;
	outBufs[0].bufferSize = 4240;
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = 4;
	outBufs[2].pBuffer = out2;
	outBufs[2].bufferSize = 4;
	outBufs[3].pBuffer = out3;
	outBufs[3].bufferSize = 4;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_NPDRM_ACTIVATE, reqId,
				       &res, outBufs, 4);
	return (ret == 0) ? res : ret;
}

/* 0x81009658 */
int mtpRpcBeginNpDrmDeactivate(IPMI::Client *client, int *reqId,
			       const IPMI::EventFlagInfo *ev,
			       int retry, const void *inBuf, SceSize inSize)
{
	int inParam[2] = { retry, static_cast<int>(inSize) };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = inBuf;
	inBufs[1].dataSize = inSize;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_NPDRM_DEACTIVATE,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810096B0 */
int mtpRpcEndNpDrmDeactivate(IPMI::Client *client, int reqId,
			     int *out0, int *out1, int *out2)
{
	int res = 0;
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = out0;
	outBufs[0].bufferSize = 4;
	outBufs[1].pBuffer = out1;
	outBufs[1].bufferSize = 4;
	outBufs[2].pBuffer = out2;
	outBufs[2].bufferSize = 4;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_NPDRM_DEACTIVATE, reqId,
				       &res, outBufs, 3);
	return (ret == 0) ? res : ret;
}

/* 0x81009712 */
int mtpRpcBeginNpDrmGetLicense(IPMI::Client *client, int *reqId,
			       const IPMI::EventFlagInfo *ev,
			       const void *in48, const void *inBuf, SceSize inSize)
{
	SceSize szParam = inSize;
	IPMI::DataInfo inBufs[3];
	inBufs[0].pData = &szParam;
	inBufs[0].dataSize = sizeof(szParam);
	inBufs[1].pData = in48;
	inBufs[1].dataSize = 48;
	inBufs[2].pData = inBuf;
	inBufs[2].dataSize = inSize;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_NPDRM_GET_LICENSE,
					    inBufs, 3, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81009770 */
int mtpRpcEndNpDrmGetLicense(IPMI::Client *client, int reqId,
			     void *out516, SceSize *outSize)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = out516;
	outBufs[0].bufferSize = 516;
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceSize);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_NPDRM_GET_LICENSE, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x810097C6 */
int mtpRpcBeginRecvData(IPMI::Client *client, int *reqId,
			const IPMI::EventFlagInfo *ev, int id, SceSize size)
{
	int inParam[2] = { id, static_cast<int>(size) };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_RECV_DATA,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x81009816 */
int mtpRpcEndRecvData(IPMI::Client *client, int reqId,
		      void *buf, SceSize *ioSize, SceUInt64 *outRemaining)
{
	int res = 0;
	IPMI::BufferInfo outBufs[3];
	outBufs[0].pBuffer = buf;
	outBufs[0].bufferSize = *ioSize;
	outBufs[1].pBuffer = ioSize;
	outBufs[1].bufferSize = sizeof(SceSize);
	outBufs[2].pBuffer = outRemaining;
	outBufs[2].bufferSize = sizeof(SceUInt64);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_RECV_DATA, reqId,
				       &res, outBufs, 3);
	return (ret == 0) ? res : ret;
}

/* 0x81009876 */
int mtpRpcBeginSendData(IPMI::Client *client, int *reqId,
			const IPMI::EventFlagInfo *ev,
			int id, const void *buf, SceSize size)
{
	int inParam[2] = { id, static_cast<int>(size) };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = buf;
	inBufs[1].dataSize = size;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_SEND_DATA,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x810098CE */
int mtpRpcEndSendData(IPMI::Client *client, int reqId,
		      SceSize *outSent, SceUInt64 *outRemaining)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outSent;
	outBufs[0].bufferSize = sizeof(SceSize);
	outBufs[1].pBuffer = outRemaining;
	outBufs[1].bufferSize = sizeof(SceUInt64);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_SEND_DATA, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81009922 */
int mtpRpcSendDataSync(IPMI::Client *client, int id, const void *buf,
		       SceSize size, SceSize *outSent, SceUInt64 *outRemaining)
{
	int res = 0;
	int inParam[2] = { id, static_cast<int>(size) };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = buf;
	inBufs[1].dataSize = size;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outSent;
	outBufs[0].bufferSize = sizeof(SceSize);
	outBufs[1].pBuffer = outRemaining;
	outBufs[1].bufferSize = sizeof(SceUInt64);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_SEND_DATA_SYNC, inBufs, 2,
					   &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81009998 */
int mtpRpcSetDataPhaseResult(IPMI::Client *client, int id, int result)
{
	int res = 0;
	int inParam[2] = { id, result };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_SET_DATA_PHASE_RESULT, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x810099EA */
int mtpRpcGetContextProgress(IPMI::Client *client, int id, void *out24)
{
	int res = 0;
	int inParam = id;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out24;
	outBuf.bufferSize = 24;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_CONTEXT_PROGRESS, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009A44 */
int mtpRpcGetHostStatus(IPMI::Client *client, void *out104)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out104;
	outBuf.bufferSize = 104;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_HOST_STATUS, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009A94 */
int mtpRpcGetHostVersion(IPMI::Client *client, void *out36)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out36;
	outBuf.bufferSize = 36;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_HOST_VERSION, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009AE4 */
int mtpRpcCancelExecution(IPMI::Client *client, int id, int session)
{
	int res = 0;
	int inParam[2] = { id, session };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_CANCEL_EXECUTION, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81009B36 */
int mtpRpcCheckHostReset(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_CHECK_HOST_RESET, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009B86 */
int mtpRpcMarlinActivate(IPMI::Client *client, int request, int *result, int *status)
{
	int res = 0;
	int inParam = request;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = result;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = status;
	outBufs[1].bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_MARLIN_ACTIVATE, &inBuf, 1,
					   &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81009BEA */
int mtpRpcMarlinDeactivate(IPMI::Client *client, int request, int *result, int *status)
{
	int res = 0;
	int inParam = request;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = result;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = status;
	outBufs[1].bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_MARLIN_DEACTIVATE, &inBuf, 1,
					   &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x81009C4E */
int mtpRpcMarlinLicenseMove(IPMI::Client *client, const char *path,
			    int option, int flags, int *result)
{
	int res = 0;
	int inParam[2] = { option, flags };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = result;
	outBuf.bufferSize = sizeof(int);
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = path;
	inBufs[1].dataSize = mtpStrlenPlusOne(path);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_MARLIN_LICENSE_MOVE, inBufs, 2,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009CC8 */
int mtpRpcMarlinLicenseCopy(IPMI::Client *client, const char *path,
			    int option, int flags, int *result)
{
	int res = 0;
	int inParam[2] = { option, flags };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = result;
	outBuf.bufferSize = sizeof(int);
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = path;
	inBufs[1].dataSize = mtpStrlenPlusOne(path);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_MARLIN_LICENSE_COPY, inBufs, 2,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009D42 */
int mtpRpcMarlinLicenseCheck(IPMI::Client *client, const char *path,
			     int option, int flags, int *result)
{
	int res = 0;
	int inParam[2] = { option, flags };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = result;
	outBuf.bufferSize = sizeof(int);
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = path;
	inBufs[1].dataSize = mtpStrlenPlusOne(path);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_MARLIN_LICENSE_CHECK, inBufs, 2,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009DBC */
int mtpRpcMarlinSharedInfoAcq(IPMI::Client *client, const char *path,
			      int option, int *result)
{
	int res = 0;
	int inParam = option;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = result;
	outBuf.bufferSize = sizeof(int);
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = path;
	inBufs[1].dataSize = mtpStrlenPlusOne(path);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_MARLIN_SHARED_INFO_ACQ, inBufs, 2,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009E30 */
int mtpRpcAddObjectData(IPMI::Client *client, const void *in1329, void *out8)
{
	int res = 0;
	IPMI::DataInfo inBuf = { in1329, 1329 };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out8;
	outBuf.bufferSize = 8;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_ADD_OBJECT_DATA, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009E88 */
int mtpRpcRemoveObjectData(IPMI::Client *client, SceUInt64 ohfi)
{
	int res = 0;
	SceUInt64 inParam = ohfi;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_REMOVE_OBJECT_DATA, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x81009EDA */
int mtpRpcGetObjectData(IPMI::Client *client, SceUInt64 ohfi, void *out1329)
{
	int res = 0;
	SceUInt64 inParam = ohfi;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out1329;
	outBuf.bufferSize = 1329;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_OBJECT_DATA, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009F3C */
int mtpRpcFindObjectByPath(IPMI::Client *client, const char *path, void *out8)
{
	int res = 0;
	IPMI::DataInfo inBuf;
	inBuf.pData = path;
	inBuf.dataSize = mtpStrlenPlusOne(path);
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out8;
	outBuf.bufferSize = 8;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_FIND_OBJECT_BY_PATH, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x81009FA8 */
int mtpRpcUpdateObjectData(IPMI::Client *client, SceUInt64 ohfi, const void *in306)
{
	int res = 0;
	SceUInt64 inParam = ohfi;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = in306;
	inBufs[1].dataSize = 306;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_UPDATE_OBJECT_DATA, inBufs, 2,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A006 */
int mtpRpcResetStorage(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_RESET_STORAGE, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A04C */
int mtpRpcStartHostDiscovery(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_START_HOST_DISCOVERY, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A092 */
int mtpRpcStopHostDiscovery(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_STOP_HOST_DISCOVERY, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A0D8 */
int mtpRpcGetHostDiscoveryState(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_HOST_DISCOVERY_STATE, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A128 */
int mtpRpcGetNumDiscoveredHosts(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_NUM_DISCOVERED_HOSTS, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A178 */
int mtpRpcGetDiscoveredHost(IPMI::Client *client, int idx, void *out200)
{
	int res = 0;
	int inParam = idx;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out200;
	outBuf.bufferSize = 200;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_DISCOVERED_HOST, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A1D2 */
int mtpRpcStartNetRegister(IPMI::Client *client, const void *in200)
{
	int res = 0;
	IPMI::DataInfo inBuf = { in200, 200 };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_START_NET_REGISTER, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A21E */
int mtpRpcSendNetRegisterPin(IPMI::Client *client, const void *in8)
{
	int res = 0;
	IPMI::DataInfo inBuf = { in8, 8 };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_SEND_NET_REGISTER_PIN, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A26A */
int mtpRpcStopNetRegister(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_STOP_NET_REGISTER, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A2B0 */
int mtpRpcGetNumRegisteredHosts(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_NUM_REGISTERED_HOSTS, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A300 */
int mtpRpcGetRegisteredHost(IPMI::Client *client, int idx, void *out200)
{
	int res = 0;
	int inParam = idx;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out200;
	outBuf.bufferSize = 200;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_REGISTERED_HOST, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A35A */
int mtpRpcUnregisterHost(IPMI::Client *client, const void *in200)
{
	int res = 0;
	IPMI::DataInfo inBuf = { in200, 200 };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_UNREGISTER_HOST, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A3A6 */
int mtpRpcIsHostOnline(IPMI::Client *client, const void *in200, int *out4)
{
	int res = 0;
	IPMI::DataInfo inBuf = { in200, 200 };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_IS_HOST_ONLINE, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A3FC */
int mtpRpcIsHostRegistered(IPMI::Client *client, const void *in200, int *out4)
{
	int res = 0;
	IPMI::DataInfo inBuf = { in200, 200 };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_IS_HOST_REGISTERED, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A452 */
int mtpRpcAssignHost(IPMI::Client *client, const void *in200)
{
	int res = 0;
	IPMI::DataInfo inBuf = { in200, 200 };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_ASSIGN_HOST, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A49E */
int mtpRpcUnassignHost(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_UNASSIGN_HOST, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A4E4 */
int mtpRpcIsHostAssigned(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_IS_HOST_ASSIGNED, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A534 */
int mtpRpcGetAssignedHost(IPMI::Client *client, void *out200)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out200;
	outBuf.bufferSize = 200;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_ASSIGNED_HOST, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A584 */
int mtpRpcGetCurrentInterface(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_CURRENT_INTERFACE, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A5D4 */
int mtpRpcStartInterface(IPMI::Client *client, int mode)
{
	int res = 0;
	int inParam = mode;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_START_INTERFACE, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A624 */
int mtpRpcStopInterface(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_STOP_INTERFACE, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A66A */
int mtpRpcIsStarted(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_IS_STARTED, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A6BA */
int mtpRpcSwitchUsbMode(IPMI::Client *client, int mode)
{
	int res = 0;
	int inParam = mode;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_SWITCH_USB_MODE, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A70A (exported directly as SceMtpClient_2D784D2F) */
extern "C" int SceMtpClient_2D784D2F(IPMI::Client *client, int *outState)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outState;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_USB_MODE_STATE, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A75A */
int mtpRpcGetPublicStatus(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_PUBLIC_STATUS, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A7AA */
int mtpRpcGetCapability(IPMI::Client *client, int capId, void *out32)
{
	int res = 0;
	int inParam = capId;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out32;
	outBuf.bufferSize = 32;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_CAPABILITY, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A804 */
int mtpRpcSetCmaActive(IPMI::Client *client, int active)
{
	int res = 0;
	int inParam = active;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_SET_CMA_ACTIVE, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A854 */
int mtpRpcStartConsoleInfo(IPMI::Client *client, int *out4)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out4;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_START_CONSOLE_INFO, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100A8A4 */
int mtpRpcBeginSendConsoleInfoData(IPMI::Client *client, void *outBuf,
				   SceSize bufSize, SceSize *outSize)
{
	int res = 0;
	SceSize inParam = bufSize;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outBuf;
	outBufs[0].bufferSize = bufSize;
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceSize);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BEGIN_SEND_CONSOLE_INFO_DATA,
					   &inBuf, 1, &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100A90A */
int mtpRpcEndSendConsoleInfoData(IPMI::Client *client, int result)
{
	int res = 0;
	int inParam = result;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_END_SEND_CONSOLE_INFO_DATA,
					   &inBuf, 1, &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A95A */
int mtpRpcCancelConsoleInfo(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_CANCEL_CONSOLE_INFO, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100A9A0 */
int mtpRpcBeginRpcNetOperation(IPMI::Client *client, int *reqId,
			       const IPMI::EventFlagInfo *ev,
			       const void *inBuf, SceSize inSize)
{
	SceSize szParam = inSize;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &szParam;
	inBufs[0].dataSize = sizeof(szParam);
	inBufs[1].pData = inBuf;
	inBufs[1].dataSize = inSize;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_RPC_NET_OPERATION,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100A9F4 */
int mtpRpcEndRpcNetOperation(IPMI::Client *client, int reqId,
			     void *out1024, SceSize *outSize)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = out1024;
	outBufs[0].bufferSize = 1024;
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceSize);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_RPC_NET_OPERATION, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100AA4A */
int mtpRpcBeginRpcNetOperationSend(IPMI::Client *client, int *reqId,
				   const IPMI::EventFlagInfo *ev, int dataSize)
{
	int inParam = dataSize;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_RPC_NET_OPERATION_SEND,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100AA94 */
int mtpRpcEndRpcNetOperationSend(IPMI::Client *client, int reqId,
				 void *out1024, SceSize *outSize)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = out1024;
	outBufs[0].bufferSize = 1024;
	outBufs[1].pBuffer = outSize;
	outBufs[1].bufferSize = sizeof(SceSize);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_RPC_NET_OPERATION_SEND, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100AAEA */
int mtpRpcBeginRpcNetOperationRecv(IPMI::Client *client, int *reqId,
				   const IPMI::EventFlagInfo *ev,
				   const void *inBuf, SceSize inSize)
{
	SceSize szParam = inSize;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &szParam;
	inBufs[0].dataSize = sizeof(szParam);
	inBufs[1].pData = inBuf;
	inBufs[1].dataSize = inSize;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_RPC_NET_OPERATION_RECV,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100AB3E */
int mtpRpcEndRpcNetOperationRecv(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_RPC_NET_OPERATION_RECV, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100AB80 */
int mtpRpcCheckAborted(IPMI::Client *client, int funcId, int id, int flags, int *outResult)
{
	int res = 0;
	int inParam[3] = { funcId, id, flags };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = outResult;
	outBuf.bufferSize = sizeof(int);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_CHECK_ABORTED, &inBuf, 1,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100ABE2 */
int mtpRpcBeginSearchObject(IPMI::Client *client, int *reqId,
			    const IPMI::EventFlagInfo *ev,
			    int ohfi, const char *name, int searchFlags)
{
	int inParam[2] = { ohfi, searchFlags };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = name;
	inBufs[1].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_SEARCH_OBJECT,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100AC5A */
int mtpRpcEndSearchObject(IPMI::Client *client, int reqId, int *result, int *status)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = result;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = status;
	outBufs[1].bufferSize = sizeof(int);
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_SEARCH_OBJECT, reqId,
				       &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100ACAC */
int mtpRpcBeginConnectToHost(IPMI::Client *client, int *reqId,
			     const IPMI::EventFlagInfo *ev,
			     const void *host, int mode)
{
	int inParam = mode;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = host;
	inBufs[1].dataSize = 200;
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_CONNECT_TO_HOST,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100AD02 */
int mtpRpcEndConnectToHost(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_CONNECT_TO_HOST, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100AD44 */
int mtpRpcStopInterfaceAlt(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_STOP_INTERFACE_ALT, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100AD8A */
int mtpRpcBeginHandover(IPMI::Client *client, int *reqId,
			const IPMI::EventFlagInfo *ev, const void *in16)
{
	IPMI::DataInfo inBuf = { in16, 16 };
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_HANDOVER,
					    &inBuf, 1, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100ADD0 */
int mtpRpcEndHandover(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_HANDOVER, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100AE12 */
int mtpRpcGetDeviceId(IPMI::Client *client, void *out16)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out16;
	outBuf.bufferSize = 16;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_GET_DEVICE_ID, NULL, 0,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100AE62 */
int mtpRpcPauseExportObject(IPMI::Client *client, int requestId, int session)
{
	int res = 0;
	int inParam[2] = { requestId, session };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_PAUSE_EXPORT_OBJECT, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100AEB4 */
int mtpRpcBeginResumeExportObject(IPMI::Client *client, int *reqId,
				  const IPMI::EventFlagInfo *ev)
{
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_RESUME_EXPORT_OBJECT,
					    static_cast<const IPMI::DataInfo *>(NULL), 0, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100AEDA */
int mtpRpcEndResumeExportObject(IPMI::Client *client, int reqId)
{
	int res = 0;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_RESUME_EXPORT_OBJECT, reqId,
				       &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100AF1C */
int mtpRpcBeginResumeImportObject(IPMI::Client *client, int *reqId,
				  const IPMI::EventFlagInfo *ev,
				  int ohfi, SceUInt64 offset, SceUInt64 size, const char *path)
{
	struct {
		int ohfi;
		int pad;
		SceUInt64 offset;
		SceUInt64 size;
	} inParam;
	inParam.ohfi = ohfi;
	inParam.offset = offset;
	inParam.size = size;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = path;
	inBufs[1].dataSize = mtpStrlenPlusOne(path);
	int ret = client->invokeAsyncMethod(MTP_CLI_METHOD_BEGIN_RESUME_IMPORT_OBJECT,
					    inBufs, 2, reqId, ev);
	return (ret == 0) ? 0 : ret;
}

/* 0x8100AFA8 */
int mtpRpcEndResumeImportObject(IPMI::Client *client, int reqId, void *out8)
{
	int res = 0;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out8;
	outBuf.bufferSize = 8;
	int ret = client->tryGetResult(MTP_CLI_METHOD_END_RESUME_IMPORT_OBJECT, reqId,
				       &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100AFF8 */
int mtpRpcBeginLargeBuffer(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BEGIN_LARGE_BUFFER, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100B03E */
int mtpRpcEndLargeBuffer(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_END_LARGE_BUFFER, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100B084 */
int mtpRpcSetBgCopyFlag(IPMI::Client *client, int flag)
{
	int res = 0;
	int inParam = flag;
	IPMI::DataInfo inBuf = { &inParam, sizeof(inParam) };
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_SET_BG_COPY_FLAG, &inBuf, 1,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100B0D4 */
int mtpRpcSendSessionInfo(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_SEND_SESSION_INFO, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100B11A */
int mtpRpcBgCopyRequestTask(IPMI::Client *client, int type, SceUInt64 size,
			    const char *name, void *out1024)
{
	int res = 0;
	struct {
		int type;
		int pad;
		SceUInt64 size;
	} inParam;
	inParam.type = type;
	inParam.size = size;
	IPMI::BufferInfo outBuf;
	outBuf.pBuffer = out1024;
	outBuf.bufferSize = 1024;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = name;
	inBufs[1].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BGCOPY_REQUEST_TASK, inBufs, 2,
					   &res, &outBuf, 1);
	return (ret == 0) ? res : ret;
}

/* 0x8100B1A8 */
int mtpRpcBgCopyEndTask(IPMI::Client *client)
{
	int res = 0;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BGCOPY_END_TASK, NULL, 0,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100B1EE */
int mtpRpcBgCopySetTaskInfo(IPMI::Client *client, int status, const char *path,
			    int progress, int copiedCount, int totalCount, int remainingTime)
{
	int res = 0;
	int inParam[5] = { status, progress, copiedCount, totalCount, remainingTime };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = path;
	inBufs[1].dataSize = mtpStrlenPlusOne(path);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BGCOPY_SET_TASK_INFO, inBufs, 2,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100B27E */
int mtpRpcBgCopyWriteData(IPMI::Client *client, const void *buf, SceSize size, int option)
{
	int res = 0;
	int inParam[2] = { static_cast<int>(size), option };
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = buf;
	inBufs[1].dataSize = size;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BGCOPY_WRITE_DATA, inBufs, 2,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}

/* 0x8100B2D4 */
int mtpRpcBgCopyReadData(IPMI::Client *client, void *outBuf, int request,
			 SceSize size, int option, SceSize *outRead)
{
	int res = 0;
	int inParam[3] = { request, static_cast<int>(size), option };
	IPMI::DataInfo inBuf = { inParam, sizeof(inParam) };
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = outBuf;
	outBufs[0].bufferSize = size;
	outBufs[1].pBuffer = outRead;
	outBufs[1].bufferSize = sizeof(SceSize);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BGCOPY_READ_DATA, &inBuf, 1,
					   &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100B348 */
int mtpRpcBgCopyGetTaskInfo(IPMI::Client *client, int *out4, void *out1024)
{
	int res = 0;
	IPMI::BufferInfo outBufs[2];
	outBufs[0].pBuffer = out4;
	outBufs[0].bufferSize = sizeof(int);
	outBufs[1].pBuffer = out1024;
	outBufs[1].bufferSize = 1024;
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BGCOPY_GET_TASK_INFO, NULL, 0,
					   &res, outBufs, 2);
	return (ret == 0) ? res : ret;
}

/* 0x8100B3A0 */
int mtpRpcBgCopyNotifyTask(IPMI::Client *client, int notification, int type, SceUInt64 size,
			   const char *name, int status, int progress, int doneCount, int totalCount, int remainingTime)
{
	int res = 0;
	struct {
		int notification;
		int type;
		SceUInt64 size;
		int status;
		int progress;
		int doneCount;
		int totalCount;
		int remainingTime;
		int pad;
	} inParam;
	inParam.notification = notification;
	inParam.type = type;
	inParam.size = size;
	inParam.status = status;
	inParam.progress = progress;
	inParam.doneCount = doneCount;
	inParam.totalCount = totalCount;
	inParam.remainingTime = remainingTime;
	IPMI::DataInfo inBufs[2];
	inBufs[0].pData = &inParam;
	inBufs[0].dataSize = sizeof(inParam);
	inBufs[1].pData = name;
	inBufs[1].dataSize = mtpStrlenPlusOne(name);
	int ret = client->invokeSyncMethod(MTP_CLI_METHOD_BGCOPY_NOTIFY_TASK, inBufs, 2,
					   &res, NULL, 0);
	return (ret == 0) ? res : ret;
}
