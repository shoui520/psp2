/*
 * SceVideoExportData (vs0:sys/external/libSceVideoExport.suprx): exports a video in pieces. The
 * first call mounts the application's work directory and starts a file there, the second writes the
 * data into it, the third gives the file to the media service (sceVideoExportFromFile) and ends the
 * export. The state between the calls is the library's own. No Sony record names the library's
 * files or the calls; the names are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <ces/libces_ucs.h>
#include "video_export_internal.h"

extern "C" int sceAppMgrGetDevInfo(const char *dev, SceUInt64 *pMaxSize, SceUInt64 *pFreeSize);
extern "C" int sceAppMgrAppParamGetString(SceUID pid, int param, char *string, SceSize length);
extern "C" int sceAppMgrWorkDirMountById(int id, const char *titleId, char *mountPoint);
extern "C" int sceAppMgrUmount(const char *mountPoint);
extern "C" int sceRegMgrSystemParamGetInt(int id, int *pValue);
extern "C" SceUID sceKernelGetProcessId(void);

/* the registry setting that tells the media is full */
#define VIDEO_EXPORT_PARAM_MEDIA_FULL		1395244

/* the application's work directory the data goes into (SceAppMgr's id) */
#define VIDEO_EXPORT_WORK_DIR_ID		207

/* the free space the export needs on ux0: */
#define VIDEO_EXPORT_MIN_FREE_SIZE		0x3200000

/* the file the data goes into before it is renamed */
#define VIDEO_EXPORT_DATA_FILE			"videoexport.dat"

/* the file open flags and mode the library uses (SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC, 0600) */
#define VIDEO_EXPORT_OPEN_CREATE		1539
#define VIDEO_EXPORT_OPEN_WRITE			3
#define VIDEO_EXPORT_FILE_MODE			384

/* the parameter of the first call */
typedef struct VideoExportStartParam {
	SceUInt32 reserved[2];		/* kept for the next calls, not read */
	const char *path;		/* the file's name, UTF-8, ends in .mp4 or .m4v */
	SceUInt32 pathLength;
	VideoExportCancelFunc cancelFunc;
	VideoExportProgressFunc progressFunc;
	void *userdata;
	void *workMemory;
	SceSize workMemorySize;
	char reservedTail[0x60];	/* must be zero */
} VideoExportStartParam;

/* what the first call keeps for the next two */
typedef struct VideoExportState {
	SceUInt32 reserved[3];		/* the first two words of the parameter */
	SceUInt32 pathLength;
	VideoExportCancelFunc cancelFunc;
	VideoExportProgressFunc progressFunc;
	void *userdata;
	void *workMemory;
	SceUInt8 reservedTail[0x68];
	char path[0x100];		/* the file's name */
	char mountPoint[0x10];		/* where the work directory is mounted */
	char titleId[10];
	char dataPath[0x106];		/* the file the data is written to */
} VideoExportState;

static SceUInt8 videoExportStarted;
static VideoExportState videoExportState;

/* whether a file of that name can be created in the work directory */
static inline bool videoExportCanCreate(const char *path, SceUInt32 length)
{
	char file[0x400];
	SceIoStat stat;
	SceUID fd;

	sceClibMemset(file, 0, sizeof(file));
	sceClibStrncat(file, videoExportState.mountPoint, sizeof(videoExportState.mountPoint));
	sceClibStrncat(file, path, length + 1);
	if (sceIoGetstat(file, &stat) == 0 && sceIoRemove(file) < 0)
		return false;
	fd = sceIoOpen(file, VIDEO_EXPORT_OPEN_CREATE, VIDEO_EXPORT_FILE_MODE);
	if (fd < 0)
		return false;
	sceIoClose(fd);
	sceIoRemove(file);
	return true;
}

/* whether the file name ends in .mp4 or .m4v and names no directory */
static inline bool videoExportNameIsValid(const char *path, SceUInt32 length)
{
	const char *extension;
	SceUInt32 i;

	extension = sceClibStrrchr(path, '.');
	if (extension == NULL ||
	    (sceClibStrncasecmp(".mp4", extension, length - (extension - path)) != 0 &&
	     sceClibStrncasecmp(".m4v", extension, length - (extension - path)) != 0))
		return false;
	for (i = 0; i < length; i++) {
		if (path[i] == '\\' || path[i] == '/')
			return false;
	}
	return true;
}

/* the parameter's file name, its mount point, the data file and the registry */
extern "C" SceInt32 SceVideoExportData_3488EA69(const VideoExportStartParam *param)
{
	int value;
	SceUInt32 convSize;
	SceUInt32 ucs2Len;
	SceUInt32 utf32;
	SceUInt64 maxSize;
	SceUInt64 freeSize;
	SceIoStat dataStat;
	SceCesUcsContext ucs;
	char title[16];
	char mount[16];
	char unmount[16];
	const char *path;
	SceUInt32 length;
	SceUInt32 i;
	int ret;

	if (param == NULL)
		return VIDEO_EXPORT_ERROR_PARAM;
	path = param->path;
	if (path == NULL || param->workMemory == NULL)
		return VIDEO_EXPORT_ERROR_PARAM;
	for (i = 0; i < sizeof(param->reservedTail); i++) {
		if (param->reservedTail[i] != 0)
			return VIDEO_EXPORT_ERROR_PARAM;
	}
	ret = 0;
	value = 0;
	if (param->workMemorySize < VIDEO_EXPORT_HEAP_SIZE) {
		ret = VIDEO_EXPORT_ERROR_PARAM;
	} else if ((length = param->pathLength,
		    sceCesUtf8ToUtf32((const uint8_t *)path, length, &convSize, &utf32) != 0) ||
		   (convSize == 3 && utf32 == 0xFEFF) ||
		   (sceClibMemset(&ucs, 0, sizeof(ucs)), sceCesUcsContextInit(&ucs) != 0) ||
		   sceCesUtf8StrGetUcs2Len(&ucs, (const uint8_t *)path, length, &convSize,
					   &ucs2Len) != 0) {
		ret = VIDEO_EXPORT_ERROR_NOT_SUPPORTED_FORMAT;
	} else if (!videoExportNameIsValid(param->path, param->pathLength)) {
		ret = VIDEO_EXPORT_ERROR_INVALID_PATH;
	} else {
		sceAppMgrGetDevInfo("ux0:", &maxSize, &freeSize);
		if (freeSize < VIDEO_EXPORT_MIN_FREE_SIZE) {
			ret = VIDEO_EXPORT_ERROR_NO_SPACE;
		} else if (sceRegMgrSystemParamGetInt(VIDEO_EXPORT_PARAM_MEDIA_FULL, &value) == 0 &&
			   value == 1) {
			ret = VIDEO_EXPORT_ERROR_NO_SPACE;
		} else {
			sceClibMemset(title, 0, sizeof(title));
			if (sceAppMgrAppParamGetString(sceKernelGetProcessId(), 12, title, 10) < 0 ||
			    (sceClibStrncpy(videoExportState.titleId, title, 10),
			     sceClibMemset(mount, 0, sizeof(mount)),
			     sceAppMgrWorkDirMountById(VIDEO_EXPORT_WORK_DIR_ID, title, mount) < 0)) {
				ret = VIDEO_EXPORT_ERROR_INTERNAL;
			} else {
				sceClibStrncpy(videoExportState.mountPoint, mount, sizeof(mount));
				if (videoExportCanCreate(param->path, param->pathLength)) {
					sceClibStrncpy(videoExportState.path, param->path, param->pathLength);
					videoExportState.cancelFunc = param->cancelFunc;
					videoExportState.progressFunc = param->progressFunc;
					videoExportState.reserved[0] = param->reserved[0];
					videoExportState.reserved[1] = param->reserved[1];
					videoExportState.userdata = param->userdata;
					videoExportState.pathLength = param->pathLength;
					videoExportState.workMemory = param->workMemory;
					sceClibStrncat(videoExportState.dataPath, videoExportState.mountPoint,
						       sizeof(mount));
					sceClibStrncat(videoExportState.dataPath, VIDEO_EXPORT_DATA_FILE, 0x20);
					if (sceIoGetstat(videoExportState.dataPath, &dataStat) != 0 ||
					    sceIoRemove(videoExportState.dataPath) >= 0)
						videoExportStarted = 1;
					else
						ret = VIDEO_EXPORT_ERROR_CREATE_FILE;
				} else {
					ret = VIDEO_EXPORT_ERROR_INVALID_PATH;
				}
			}
		}
	}
	if (videoExportStarted == 0 && videoExportState.mountPoint[0] != '\0') {
		sceClibMemset(unmount, 0, sizeof(unmount));
		sceClibStrncpy(unmount, videoExportState.mountPoint, sizeof(unmount));
		sceAppMgrUmount(unmount);
	}
	return ret;
}

/* appends the data to the file */
extern "C" SceInt32 SceVideoExportData_8DDE620F(const void *pData, SceSize size)
{
	SceIoStat stat;
	SceSSize written;
	SceUID fd;
	SceInt32 ret;
	int value;

	if (videoExportStarted == 0) {
		ret = VIDEO_EXPORT_ERROR_NOT_STARTED;
	} else if (pData == NULL) {
		ret = VIDEO_EXPORT_ERROR_PARAM;
	} else {
		value = 0;
		if (sceRegMgrSystemParamGetInt(VIDEO_EXPORT_PARAM_MEDIA_FULL, &value) == 0 &&
		    value == 1) {
			ret = VIDEO_EXPORT_ERROR_MEDIA_FULL;
		} else {
			if (sceIoGetstat(videoExportState.dataPath, &stat) != 0)
				fd = sceIoOpen(videoExportState.dataPath, VIDEO_EXPORT_OPEN_CREATE,
					       VIDEO_EXPORT_FILE_MODE);
			else
				fd = sceIoOpen(videoExportState.dataPath, VIDEO_EXPORT_OPEN_WRITE,
					       VIDEO_EXPORT_FILE_MODE);
			if (fd < 0) {
				ret = VIDEO_EXPORT_ERROR_WRITE_OPEN;
			} else {
				sceIoLseek(fd, 0, SCE_SEEK_END);
				written = sceIoWrite(fd, pData, size);
				sceIoSyncByFd(fd, 0);
				if (written == (SceSSize)size) {
					if (written >= 0) {
						sceIoClose(fd);
						ret = 0;
					} else {
						ret = VIDEO_EXPORT_ERROR_INTERNAL;
					}
				} else {
					sceIoClose(fd);
					ret = VIDEO_EXPORT_ERROR_MEDIA_FULL;
				}
			}
		}
	}
	return ret;
}

/* renames the data file, unmounts the work directory and hands the file to the media service */
extern "C" SceInt32 SceVideoExportData_34953CC0(const char *reserved)
{
	VideoExportInputParam inParam;
	VideoExportOutputParam outParam;
	char unmount[16];
	char dataFile[0x100];
	char newName[0x200];
	SceUInt32 result;
	SceInt32 ret;
	SceUInt32 i;

	if (videoExportStarted == 0)
		return VIDEO_EXPORT_ERROR_NOT_STARTED;
	for (i = 0; i < 0x40; i++) {
		if (*reserved != 0)
			return VIDEO_EXPORT_ERROR_PARAM;
		reserved++;
	}
	sceClibMemset(newName, 0, sizeof(newName));
	sceClibMemset(dataFile, 0, sizeof(dataFile));
	sceClibStrncat(dataFile, videoExportState.mountPoint, 0x10);
	sceClibStrncat(dataFile, VIDEO_EXPORT_DATA_FILE, 0x20);
	sceClibStrncat(newName, videoExportState.mountPoint, 0x10);
	sceClibStrncat(newName, videoExportState.path, 0x100);
	if (sceIoRename(dataFile, newName) < 0)
		return VIDEO_EXPORT_ERROR_CREATE_FILE;
	sceClibMemset(&inParam, 0, sizeof(inParam));
	sceClibMemset(&outParam, 0, sizeof(outParam));
	sceClibStrncat(inParam.path, "rec0:", 5);
	sceClibStrncat(inParam.path, videoExportState.titleId, 10);
	sceClibStrncat(inParam.path, "/", 1);
	sceClibStrncat(inParam.path, videoExportState.path, 0x100);
	sceClibMemset(unmount, 0, sizeof(unmount));
	sceClibStrncpy(unmount, videoExportState.mountPoint, sizeof(unmount));
	if (sceAppMgrUmount(unmount) < 0) {
		ret = VIDEO_EXPORT_ERROR_INTERNAL;
	} else {
		result = sceVideoExportFromFile(&inParam, 1, videoExportState.workMemory,
						videoExportState.cancelFunc,
						videoExportState.progressFunc,
						videoExportState.userdata, 0, &outParam);
		sceClibMemset(&videoExportState, 0, sizeof(videoExportState));
		videoExportStarted = 0;
		if ((result > 0x8010540F || result < 0x80105400) && result != 0)
			ret = VIDEO_EXPORT_ERROR_INTERNAL;
		else
			ret = 0;
	}
	return ret;
}
