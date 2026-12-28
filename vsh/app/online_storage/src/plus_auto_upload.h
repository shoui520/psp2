#ifndef ONLINE_STORAGE_PLUS_AUTO_UPLOAD_H
#define ONLINE_STORAGE_PLUS_AUTO_UPLOAD_H

#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PlusSdutHeader {
	char magic[4];
	SceUInt32 version;
	SceInt32 currentAccount;
	SceUInt32 entryCount;
	SceUInt64 accountId;
	SceUInt8 openPsId[16];
	SceUInt8 extra[16];
} PlusSdutHeader;

typedef struct PlusSdutEntry {
	char titleId[16];
	SceUInt8 enabled;
	SceUInt64 tick;
	SceUInt8 extra[32];
} PlusSdutEntry;

typedef struct PlusSdusHeader {
	char magic[4];
	SceUInt32 version;
	SceUInt32 entryCount;
	SceInt32 currentAccount;
	SceUInt8 openPsId[16];
	SceUInt64 accountId;
	SceUInt8 extra[16];
} PlusSdusHeader;

typedef struct PlusSdusEntry {
	char titleId[16];
	char dirName[16];
	char subTitle[64];
	SceUInt32 param;
	SceUInt8 extra[64];
} PlusSdusEntry;

SceInt32 plusInitSdutHeader(PlusSdutHeader *header);
SceInt32 plusSetAutoUploadAppSetting(const char *titleId, SceInt32 enabled, SceUInt8 *outCorrupted);
SceInt32 plusGetAutoUploadAppSetting(const char *titleId, SceUInt8 *outEnabled, SceUInt8 *outCorrupted);
SceInt32 plusResetAutoUploadAppList(SceUInt8 *outCorrupted);

SceInt32 plusCalcDirSize(const char *devPath, const char *dirPath, SceUInt64 *outSize, SceUInt64 defaultClusterSize);
SceInt32 plusCheckSavedataSlotBroken(const char *saveDirPath, char *workBuf);

SceInt32 plusInitSdusHeader(PlusSdusHeader *header);
SceInt32 plusCreateAutoUploadSavedataList(SceUInt8 *outCorrupted);
SceInt32 plusResetAutoUploadSavedataList(SceUInt8 *outCorrupted);
SceInt32 plusAddAutoUploadSavedataEntry(const char *titleId, const char *dirName, const char *subTitle, SceUInt32 param);
SceInt32 plusRemoveAutoUploadSavedataByDirName(const char *dirName, SceUInt8 *outCorrupted);
SceInt32 plusRemoveAutoUploadSavedataEntry(const char *dirName, SceUInt8 *outCorrupted);

#ifdef PLUS_AUTO_UPLOAD_ENABLE_READ
SceInt32 plusCompactAutoUploadSavedataList(void);
SceInt32 plusListAutoUploadSavedata(SceUInt32 index, char *outDirName, SceSize bufSize);
SceInt32 plusGetAutoUploadSavedata(const char *dirName, PlusSdusEntry *outEntry);
#endif

#ifdef PLUS_AUTO_UPLOAD_ENABLE_ERROR_LOG
SceInt32 plusInitUpErrorLog(SceUInt8 *outIoError);
SceInt32 plusCommitUpErrorLog(SceUInt8 *outIoError);
SceInt32 plusAppendWorkErrorLog(const void *record, SceUInt8 *outIoError);
SceInt32 plusUpdateUpErrorLog(const void *record, SceUInt8 *outIoError);
#endif

#ifdef __cplusplus
}
#endif

#endif /* ONLINE_STORAGE_PLUS_AUTO_UPLOAD_H */
