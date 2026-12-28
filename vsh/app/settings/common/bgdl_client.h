/*
 * SceSettings "SceDownload" (BGDL) IPMI client (0x8116f6fc..0x8117002c CEX).
 */
#ifndef SETTINGS_COMMON_BGDL_CLIENT_H
#define SETTINGS_COMMON_BGDL_CLIENT_H

#include <stdint.h>
#include <scetypes.h>

struct BgdlConnectParam {
	SceUInt32 reserved[4];
	int budgetMode;
};

struct BgdlTaskListItem {
	SceInt32 taskId;
	SceInt32 state;
};

struct BgdlDownloadReq {
	SceUInt32 type;
	SceUInt32 flags;
	SceUInt32 attributes[6];
	SceInt64 offset;
	SceInt64 size;
	SceInt64 times[8];
	char url[2048];
	char iconPath[256];
	char titleName[257];
	char fileName[193];
	char dir[256];
	char contentType[13];
	char options[107];
	char sigPath[128];
	char trailer[150];
};

typedef char BgdlDownloadReqSizeCheck[sizeof(BgdlDownloadReq) == 0xDC0 ? 1 : -1];

struct BgdlUrlResolveReq {
	SceUInt32 header[6];
	char url[2048];
};

typedef char BgdlUrlResolveReqSizeCheck[sizeof(BgdlUrlResolveReq) == 0x818 ? 1 : -1];

struct BgdlUrlResolveExtra {
	uint8_t data[0x441];
};

typedef char BgdlUrlResolveExtraSizeCheck[sizeof(BgdlUrlResolveExtra) == 0x441 ? 1 : -1];

struct BgdlContentInfo {
	SceUInt32 contentHeader[2];
	SceInt32 httpStatusCode;
	SceUInt32 contentMeta[5];
	SceUInt64 freeSpace;
	SceUInt64 requiredFreeSpace;
	SceUInt64 reservedSpace;
	SceUInt64 totalSize;
	uint8_t tail[672];
};

typedef char BgdlContentInfoSizeCheck[sizeof(BgdlContentInfo) == 0x2E0 ? 1 : -1];

int bgdlClientInit(const BgdlConnectParam *param);
int bgdlClientTerm(void);
int bgdlClientRegisterTask(SceUInt32 type, const BgdlDownloadReq *req, SceInt32 *outTaskId);
int bgdlClientDeleteTask(SceInt32 taskId);
int bgdlClientCommitBatch(void);
int bgdlClientRollbackBatch(void);
int bgdlClientListTasksByState(SceUInt32 maxCount, SceInt32 state, SceUInt32 *outCount,
			       BgdlTaskListItem *outItems);
int bgdlClientListTasksByCategory(SceUInt32 category, SceUInt32 maxCount, SceUInt32 *outCount,
				  BgdlTaskListItem *outItems);
int bgdlClientResolveUrl(const BgdlUrlResolveReq *req, const BgdlUrlResolveExtra *extra,
			 BgdlContentInfo *outInfo);
int bgdlClientRequestDownload(const BgdlDownloadReq *req, BgdlContentInfo *outInfo,
			      SceInt32 *outTaskId);
int bgdlClientGetSpaceInfo(SceUInt32 type, void *outInfo);
int bgdlClientCheckTitle(const void *req, void *outInfo);
#ifdef BGDL_CLIENT_ENABLE_TASK_DETAIL
int bgdlClientGetTaskDetail(SceUInt32 type, SceInt32 taskId, BgdlDownloadReq *outReq);
int bgdlClientAllocParamPath(const SceUInt32 *flagBits, char *outPath);
int bgdlClientRegisterPatchTask(const void *req, void *outResp);
int bgdlClientCheckFreeSlots(SceUInt32 *outVal);
int bgdlClientCheckPsmTitle(const void *req);
int bgdlClientCheckTitleEx(const void *req);
#endif

#endif /* SETTINGS_COMMON_BGDL_CLIENT_H */
