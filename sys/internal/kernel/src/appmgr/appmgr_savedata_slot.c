/*
 * Save data slots, the application parameter strings and the "app" PFS mounts: the code
 * between debug_setting.c and savedata.c, a file of its own in Sony's build (its strings are
 * separate copies of savedata.c's); no record names it.
 */
#include "appmgr_savedata_slot.h"
#include "appmgr_event.h"

#include <appmgr.h>
#include <kernel/iofilemgr_driver.h>
#include <kernel/sysmem/sysmem.h>
#include <driver/rtc.h>
#include <kernel/syscall.h>
#include <kernel/threadmgr_driver.h>
#include <kernel/sysmem/suspend.h>
#include <kernel/regmgr.h>
#include <sbl/sblaimgr.h>
#include <stdio.h>
#include <string.h>
#include <kernel/sysmem/sysclib.h>
#include <kernel/processmgr_driver.h>
#include <kernel/acmgr.h>
#include <kernel/pfsmgr.h>
#include <kernel/appmgr_rdrfp.h>
#include "mount.h"
#include "debug_setting.h"
#include "app_state_internal.h"
#include "appmgr_device.h"
#include <kernel/sysmem/debug.h>
#include <sbl/sblgcauthmgrmssavebb.h>
#include "param_sfo.h"
#include <sbl/ss_mgr.h>
#include <kernel/appmgr.h>
#include <sceerror.h>

extern SceUID g_appmgrSaveDataHeap;
extern SceUID g_appmgrCoreHeap;
extern SceUID g_appmgrAppMutex;
extern SceUID g_appmgrSaveDataMutex;
extern SceUID g_appmgrMountMutex;
extern int g_appmgrSafeMemoryKey;
extern int appmgrWriteSaveDataSlot(unsigned int slotId,
				 const SceAppMgrSaveDataSlotParam *param,
				 int status, const char *mountPoint);
extern int appmgrDeleteSaveDataSlot(unsigned int slotId, const char *mountPoint);
extern int appmgrCheckSaveDataMount(const char *titleId, const char *mountPoint,
				    const AppmgrSaveDataMount *list);
extern int appmgrFindSaveDataMount(const char *mountPoint, const AppmgrSaveDataMount *list);
extern int appmgrValidateSaveDataRemoveItem(const SceAppUtilSaveDataDataRemoveItem *item,
					    const char *path);
extern int appmgrRemoveSaveDataPath(const char *path, unsigned int missingPolicy,
				    unsigned int *entryCount);
extern int appmgrOverwriteSaveDataSlot(unsigned int slotId,
				     const SceAppMgrSaveDataSlotParam *param,
				     int status, const char *mountPoint);
extern int appmgrSetSaveDataSlotStatus(unsigned int slotId, int status,
				     const char *mountPoint);
extern int appmgrValidateSaveDataMountPoint(const char *mountPoint,
					  int requirePrimary);
extern int appmgrCheckSaveDataSlot(unsigned int slotId, const char *mountPoint,
				  int status);

extern int appmgrValidateSaveDataFile(const SceAppUtilSaveDataDataSaveItem *file,
				     const char *path);
extern int appmgrAccumulateSaveDataWriteSize(SceUInt32 writtenKiB);
extern void appmgrNotifySaveDataSpaceError(int error, SceUInt32 requiredKiB);
extern void appmgrFreeSaveDataDirectories(char **directories);
extern int appmgrSetRequiredSaveDataSize(SceUInt32 requiredKiB);
extern int appmgrCalculateSaveDataFileSpace(const SceAppUtilSaveDataDataSaveItem *userFile,
					  char **directories,
					  SceUInt64 *requiredBytes,
					  SceUInt64 allocationUnit,
					  const char *mountPoint);
extern int appmgrGetSaveDataDeviceSpace(const char *mountPoint,
				      SceUInt64 *allocationUnit,
				      SceOff *totalBytes,
				      SceUInt64 *availableQuota,
				      SceOff *freeBytes);
extern int appmgrGetSaveDataParentPath(const char *path, char *parentPath);
extern int appmgrCreateSaveDataDirectories(const char *path, SceMode mode);
extern int appmgrRollbackSaveDataOperation(const SceAppMgrSaveDataData *operation,
		const char *const *directories, const SceOff *originalSizes,
		const int *createdFiles, SceUInt64 allocationUnit,
		int slotCreated, SceUInt32 *requiredSizeKiB);

int g_appmgrAppInfoCacheKey;

/* A PFS "app" mount a process made with SceAppMgrForDriver_EF0C9533. */
typedef struct AppmgrAppMount {
	char path[128];
	SceUID processId;
	char mountPoint[8];
	struct AppmgrAppMount *next;
} AppmgrAppMount;

_Static_assert(sizeof(AppmgrAppMount) == 144, "app mount");

typedef struct AppmgrAppMountParam {
	SceSize size;
	char path[128];
	char mountPoint[8];
} AppmgrAppMountParam;

_Static_assert(sizeof(AppmgrAppMountParam) == 140, "app mount parameter");

typedef struct AppmgrAppUmountParam {
	SceSize size;
	char mountPoint[8];
} AppmgrAppUmountParam;

_Static_assert(sizeof(AppmgrAppUmountParam) == 12, "app unmount parameter");

AppmgrAppMount *g_appmgrAppMounts;

static __attribute__((noinline)) int appmgrCheckAppMount(const char *path, const char *mountPoint,
			       const AppmgrAppMount *mount);
static __attribute__((noinline)) int appmgrFindAppMount(const char *mountPoint, const AppmgrAppMount *mount);

/* A string of a process's cached application information (100: PSM content ID, 101: PSM title). */
static __attribute__((noinline)) int appmgrGetAppInfoCacheString(int pid, int param, char *string,
								 SceSize length)
{
	SceAppMgrAppInfoCache *info;
	void *storage = NULL;
	int result;

	if (pid != 0 && SceSblACMgrForDriver_8A54DF3A(0) != 0 &&
	    pid != sceKernelGetProcessId())
		return APPMGR_ERROR_NO_PERMISSION;
	if (string == NULL) {
		result = APPMGR_ERROR_OUT_OF_RANGE;
		goto unlock;
	}
	if (length >= 1024)
		length = 1024;
	memset(string, 0, length);
	result = sceKernelLockMutex(g_appmgrAppMutex, 1, NULL);
	if (result < 0)
		return result;
	result = sceKernelGetRemoteKPLS(pid, g_appmgrAppInfoCacheKey, &storage, 0);
	if (result < 0)
		goto unlock;
	if (storage == NULL) {
		result = APPMGR_ERROR_APP_NOT_FOUND;
		goto unlock;
	}
	info = storage;
	if (param == 100) {
		if (length <= 47) {
			result = APPMGR_ERROR_OUT_OF_RANGE;
			goto unlock;
		}
		result = 0;
		strncpy(string, info->psmContentId, 47);
	} else if (param == 101) {
		if (length <= 127) {
			result = APPMGR_ERROR_OUT_OF_RANGE;
			goto unlock;
		}
		result = 0;
		strncpy(string, info->psmTitle, 127);
	} else {
		result = APPMGR_ERROR_NO_PERMISSION;
	}
unlock:
	sceKernelUnlockMutex(g_appmgrAppMutex, 1);
	return result;
}

/* Mount a PFS image as the calling process's "app" drive. */
int SceAppMgrForDriver_EF0C9533(const AppmgrAppMountParam *param)
{
	SceUInt32 syscallState;
	char klicensee[16];
	AppmgrAppMount *mount, *entry;
	SceAllocOpt opt;
	int result;

	syscallState = sceSyscallEnter();
	__builtin_memset(klicensee, 0, sizeof(klicensee));
	if (param == NULL || param->size != sizeof(*param)) {
		sceSyscallLeave(syscallState);
		return APPMGR_ERROR_INVALID_ARGUMENT;
	}
	result = sceKernelLockMutex(g_appmgrAppMutex, 1, NULL);
	if (result < 0) {
		sceSyscallLeave(syscallState);
		return result;
	}
	result = appmgrCheckAppMount(param->path, param->mountPoint, g_appmgrAppMounts);
	if (result != 0) {
		sceKernelUnlockMutex(g_appmgrAppMutex, 1);
		sceSyscallLeave(syscallState);
		return result;
	}
	result = scePfsMount(param->path, "app", 0, klicensee, 0);
	if (result != 0) {
		sceKernelUnlockMutex(g_appmgrAppMutex, 1);
		sceSyscallLeave(syscallState);
		return result;
	}
	opt.size = sizeof(opt);
	opt.align = 32;
	mount = sceKernelAllocHeapMemoryWithOption(g_appmgrCoreHeap, sizeof(*mount), &opt);
	if (mount == NULL) {
		scePfsUnmount("app");
		sceKernelUnlockMutex(g_appmgrAppMutex, 1);
		sceSyscallLeave(syscallState);
		return APPMGR_ERROR_NO_MEMORY;
	}
	memset(mount, 0, sizeof(*mount));
	strncpy(mount->path, param->path, sizeof(mount->path) - 1);
	mount->processId = sceKernelGetProcessId();
	strncpy(mount->mountPoint, param->mountPoint, sizeof(mount->mountPoint) - 1);
	mount->next = g_appmgrAppMounts;
	g_appmgrAppMounts = mount;
	for (entry = g_appmgrAppMounts; entry != NULL; entry = entry->next)
		;
	sceKernelUnlockMutex(g_appmgrAppMutex, 1);
	sceSyscallLeave(syscallState);
	return 0;
}

/* Unmount the calling process's "app" drive. */
int SceAppMgrForDriver_1DE3B7C4(const AppmgrAppUmountParam *param)
{
	SceUInt32 syscallState;
	AppmgrAppMount *mount, *previous;
	SceUID pid;
	int result;

	syscallState = sceSyscallEnter();
	if (param == NULL || param->size != sizeof(*param)) {
		sceSyscallLeave(syscallState);
		return APPMGR_ERROR_INVALID_ARGUMENT;
	}
	result = sceKernelLockMutex(g_appmgrAppMutex, 1, NULL);
	if (result < 0) {
		sceSyscallLeave(syscallState);
		return result;
	}
	result = appmgrFindAppMount(param->mountPoint, g_appmgrAppMounts);
	if (result != 0 || (result = scePfsUnmount("app")) != 0) {
		sceKernelUnlockMutex(g_appmgrAppMutex, 1);
		sceSyscallLeave(syscallState);
		return result;
	}
	pid = sceKernelGetProcessId();
	previous = NULL;
	for (mount = g_appmgrAppMounts; mount != NULL; mount = mount->next) {
		if (mount->processId == pid &&
		    strncmp(param->mountPoint, mount->mountPoint, 7) == 0) {
			if (previous != NULL)
				previous->next = mount->next;
			else
				g_appmgrAppMounts = mount->next;
			sceKernelFreeHeapMemory(g_appmgrCoreHeap, mount);
			break;
		}
		previous = mount;
	}
	for (mount = g_appmgrAppMounts; mount != NULL; mount = mount->next)
		;
	sceKernelUnlockMutex(g_appmgrAppMutex, 1);
	sceSyscallLeave(syscallState);
	return 0;
}

/* An integer parameter of a process's application. */
int SceAppMgrForDriver_12CE29F7(int pid, int param, int *value)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct AppState *app;
	AppmgrProcessContent *content;
	int setting;
	int result;

	if ((pid != 0 && SceSblACMgrForDriver_8A54DF3A(0) != 0 &&
	     pid != sceKernelGetProcessId()) ||
	    ((param == 15 || param == 17) && SceSblACMgrForDriver_991FDC15(0) == 0)) {
		result = APPMGR_ERROR_NO_PERMISSION;
		goto out;
	}
	if (value == NULL) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto out;
	}
	app = appmgrFindAppByProcessId(g_appmgrAppStates,
				       pid != 0 ? pid : sceKernelGetProcessId());
	if (app == NULL) {
		result = APPMGR_ERROR_NOT_FOUND;
		goto out;
	}
	content = &app->process.content;
	result = 0;
	switch (param) {
	case 1:
		if (strncmp(content->category, "gdb", 4) == 0) {
			*value = content->license.flags & ~1;
			break;
		}
		setting = appmgrGetDebugUpgradable();
		if (setting == 0)
			*value = content->license.flags;
		else if (setting == 1)
			*value = content->license.flags | 1;
		else
			*value = content->license.flags & ~1;
		break;
	case 2:
		setting = appmgrGetDebugUpgradable();
		if (setting == 0)
			setting = content->license.skuFlags;
		*value = setting;
		break;
	case 3:
		*value = content->appVersion;
		break;
	case 4:
		*value = content->savedataVersion;
		break;
	case 5:
		*value = content->savedataOwnershipFlags;
		break;
	case 11:
		*value = content->savedataMaxSize;
		break;
	case 13:
		*value = content->savedataEnvironmentFlags;
		break;
	case 15:
		*value = content->attribute;
		break;
	case 16:
		if (content->attributeMinorMode == 1)
			*value = 0;
		else if (content->attributeMinorMode != 0)
			*value = 1;
		else
			*value = appmgrGetButtonAssign() == 1;
		break;
	case 17:
		*value = content->attribute2;
		break;
	default:
		result = APPMGR_ERROR_UNKNOWN_APP_PARAM;
		break;
	}
out:
	sceSyscallLeave(syscallState);
	return result;
}

/* A string parameter of a process's application. */
int sceAppMgrAppParamGetString(int pid, int param, char *string, SceSize length)
{
	SceUInt32 syscallState = sceSyscallEnter();
	struct AppState *app;
	AppmgrProcessContent *content;
	int result;

	if ((param == 14 && SceThreadmgrForDriver_332E127C() != 128) ||
	    (pid != 0 && SceSblACMgrForDriver_8A54DF3A(0) != 0 &&
	     pid != sceKernelGetProcessId())) {
		result = APPMGR_ERROR_NO_PERMISSION;
		goto out;
	}
	if (string == NULL) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto out;
	}
	if (param == 100) {
		result = appmgrGetAppInfoCacheString(pid, 100, string, length);
		if (result != APPMGR_ERROR_APP_NOT_FOUND) {
			if (result < 0)
				goto out;
			if (string[0] != '\0') {
				sceSyscallLeave(syscallState);
				return 0;
			}
		}
		param = 6;
	} else if (param == 101) {
		result = appmgrGetAppInfoCacheString(pid, 101, string, length);
		if (result != APPMGR_ERROR_APP_NOT_FOUND) {
			if (result < 0)
				goto out;
			if (string[0] != '\0') {
				sceSyscallLeave(syscallState);
				return 0;
			}
		}
		param = 9;
	}
	app = appmgrFindAppByProcessId(g_appmgrAppStates,
				       pid != 0 ? pid : sceKernelGetProcessId());
	if (app == NULL) {
		result = APPMGR_ERROR_NOT_FOUND;
		goto out;
	}
	if (length >= 1024)
		length = 1024;
	memset(string, 0, length);
	content = &app->process.content;
	switch (param) {
	case 6:
		if (length < sizeof(content->contentId))
			goto tooSmall;
		strncpy(string, content->contentId, length - 1);
		break;
	case 7:
		if (length < sizeof(content->npCommunicationId))
			goto tooSmall;
		strncpy(string, content->npCommunicationId, length - 1);
		break;
	case 8:
		if (length < sizeof(content->category))
			goto tooSmall;
		strncpy(string, content->category, length - 1);
		break;
	case 9:
		if (length < sizeof(content->title))
			goto tooSmall;
		strncpy(string, content->title, length - 1);
		break;
	case 10:
		if (length < sizeof(content->shortTitle))
			goto tooSmall;
		strncpy(string, content->shortTitle, length - 1);
		break;
	case 12:
		if (length < 10)
			goto tooSmall;
		strncpy(string, content->titleId, length - 1);
		break;
	case 14:
		if (length < sizeof(content->appDirectory))
			goto tooSmall;
		strncpy(string, content->appDirectory, length - 1);
		break;
	default:
	tooSmall:
		sceSyscallLeave(syscallState);
		return APPMGR_ERROR_OUT_OF_RANGE;
	}
	result = 0;
out:
	sceSyscallLeave(syscallState);
	return result;
}

/* A PSM content ID: XXYYYY-XXXXNNNNN_NN-ZZZZZZZZZZZZZZZZ (X upper case, N digit, Y and Z either). */
static inline int appmgrIsPsmContentId(const unsigned char *id)
{
	int i;

	if (!APPMGR_IS_UPPER(id[0]) || !APPMGR_IS_UPPER(id[1]))
		return 0;
	for (i = 2; i < 6; i++)
		if (!APPMGR_IS_UPPER(id[i]) && !APPMGR_IS_DIGIT(id[i]))
			return 0;
	if (id[6] != '-')
		return 0;
	for (i = 7; i < 11; i++)
		if (!APPMGR_IS_UPPER(id[i]))
			return 0;
	for (i = 11; i < 16; i++)
		if (!APPMGR_IS_DIGIT(id[i]))
			return 0;
	if (id[16] != '_' || !APPMGR_IS_DIGIT(id[17]) || !APPMGR_IS_DIGIT(id[18]) ||
	    id[19] != '-')
		return 0;
	for (i = 20; i < 36; i++)
		if (!APPMGR_IS_DIGIT(id[i]) && !APPMGR_IS_UPPER(id[i]))
			return 0;
	return id[36] == '\0';
}

/* Set a string of the calling PSM process's cached application information. */
int sceAppMgrAppParamSetString(int param, const char *string)
{
	SceUInt32 syscallState = sceSyscallEnter();
	SceAppMgrAppInfoCache *info;
	void *storage;
	int result;

	if ((unsigned int)(param - 100) > 1) {
		result = APPMGR_ERROR_NO_PERMISSION;
		goto out;
	}
	storage = NULL;
	if (SceSblACMgrForDriver_091F7247(0) == 0) {
		result = APPMGR_ERROR_NO_PERMISSION;
		goto out;
	}
	result = sceKernelLockMutex(g_appmgrAppMutex, 1, NULL);
	if (result < 0)
		goto out;
	result = sceKernelGetRemoteKPLS(0, g_appmgrAppInfoCacheKey, &storage, 0);
	if (result < 0)
		goto unlock;
	if (storage == NULL) {
		result = APPMGR_ERROR_APP_NOT_FOUND;
		goto unlock;
	}
	info = storage;
	if (param == 101) {
		if (string != NULL && strnlen(string, 128) != 128) {
			result = 0;
			memset(info->psmTitle, 0, sizeof(info->psmTitle));
			strncpy(info->psmTitle, string, sizeof(info->psmTitle) - 1);
			goto unlock;
		}
	} else if (string != NULL && appmgrIsPsmContentId((const unsigned char *)string)) {
		result = 0;
		memset(info->psmContentId, 0, sizeof(info->psmContentId));
		strncpy(info->psmContentId, string, sizeof(info->psmContentId) - 1);
		goto unlock;
	}
	result = APPMGR_ERROR_OUT_OF_RANGE;
unlock:
	sceKernelUnlockMutex(g_appmgrAppMutex, 1);
out:
	sceSyscallLeave(syscallState);
	return result;
}

/* 0 when the path exists and neither it nor the mount point is mounted yet. */
static __attribute__((noinline)) int appmgrCheckAppMount(const char *path, const char *mountPoint,
			       const AppmgrAppMount *mount)
{
	SceIoStat stat;
	SceUID pid;

	if (sceIoGetstat(path, &stat) < 0)
		return APPMGR_ERROR_DIR_NOT_FOUND;
	pid = sceKernelGetProcessId();
	for (; mount != NULL; mount = mount->next) {
		if (strncmp(path, mount->path, 127) == 0)
			return APPMGR_ERROR_APPDATA_ALREADY_MOUNTED;
		if (mount->processId == pid &&
		    strncmp(mountPoint, mount->mountPoint, 7) == 0)
			return APPMGR_ERROR_APPDATA_ALREADY_MOUNTED;
	}
	return 0;
}

/* 0 when the calling process has an app mount at this mount point. */
static __attribute__((noinline)) int appmgrFindAppMount(const char *mountPoint, const AppmgrAppMount *mount)
{
	SceUID pid = sceKernelGetProcessId();

	for (; mount != NULL; mount = mount->next) {
		if (mount->processId == pid &&
		    strncmp(mountPoint, mount->mountPoint, 7) == 0)
			return 0;
	}
	return APPMGR_ERROR_APPDATA_NOT_MOUNTED;
}

AppmgrSaveDataMount *g_appmgrSaveDataMountList;
AppmgrSaveDataSlotCache g_appmgrSaveDataSlotCache;

int appmgrSetRequiredSaveDataSize(SceUInt32 requiredKiB)
{
	SceAppMgrAppInfoCache *info;
	void *storage = NULL;
	int result;

	result = sceKernelGetRemoteKPLS(0,
			g_appmgrAppInfoCacheKey, &storage, 0);
	if (result < 0)
		return result;
	if (!storage)
		return APPMGR_ERROR_APP_NOT_FOUND;
	info = storage;
	info->neededSaveDataKiB = requiredKiB;
	return 0;
}

int appmgrLoadSaveDataSlotCache(const char *mountPoint)
{
	char path[32] = {0};
	char resolvedPath[292];
	SceUID fd;
	int result;
	int bytes;

	snprintf(path, sizeof(path), "%s%s/%s", mountPoint,
		 "sce_sys", "sdslot.dat");
	memset(resolvedPath, 0, sizeof(resolvedPath));
	result = appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
	if (result < 0)
		return result;
	fd = sceIoOpen(resolvedPath, 1, 6);
	if (fd < 0)
		return fd == SCE_ERROR_ERRNO_ENODEV ? fd : APPMGR_ERROR_SAVEDATA_SLOT_FILE;
	bytes = sceIoRead(fd, g_appmgrSaveDataSlotCache.readWindow, 32768);
	if (bytes != 32768) {
		sceIoClose(fd);
		return APPMGR_ERROR_SAVEDATA_SLOT_READ;
	}
	g_appmgrSaveDataSlotCache.windowIndex = 0;
	g_appmgrSaveDataSlotCache.windowLength = bytes;
	g_appmgrSaveDataSlotCache.fd = fd;
	result = 0;
	memcpy(g_appmgrSaveDataSlotCache.header,
	       g_appmgrSaveDataSlotCache.readWindow, 1024);
	return result;
}

int sceAppMgrSaveDataGetCachedRequiredSizeKiB(void)
{
	SceUInt32 syscallState;
	SceAppMgrAppInfoCache *info;
	void *storage = NULL;
	int result;

	syscallState = sceSyscallEnter();
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto out;
	result = sceKernelGetRemoteKPLS(0, g_appmgrAppInfoCacheKey, &storage, 0);
	if (result >= 0) {
		if (storage != NULL) {
			info = storage;
			result = info->neededSaveDataKiB;
			if (result < 0)
				result = 0x7fffffff;
		} else {
			result = APPMGR_ERROR_APP_NOT_FOUND;
		}
	}
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
out:
	sceSyscallLeave(syscallState);
	return result;
}

int appmgrInitializeSaveDataSlotCache(void)
{
	SceAllocOpt option;

	g_appmgrSaveDataSlotCache = (AppmgrSaveDataSlotCache){0};
	option.mmapKind = 0;
	option.mmapBase = NULL;
	option.mmapSize = 0;
	g_appmgrSaveDataSlotCache.fd = -1;
	option.size = sizeof(option);
	option.align = 32;
	g_appmgrSaveDataSlotCache.header = sceKernelAllocHeapMemoryWithOption(
		g_appmgrSaveDataHeap, 1024, &option);
	if (!g_appmgrSaveDataSlotCache.header)
		return APPMGR_ERROR_NO_MEMORY;
	g_appmgrSaveDataSlotCache.readWindow = sceKernelAllocHeapMemoryWithOption(
		g_appmgrSaveDataHeap, 32768, &option);
	if (!g_appmgrSaveDataSlotCache.readWindow) {
		sceKernelFreeHeapMemory(g_appmgrSaveDataHeap,
					g_appmgrSaveDataSlotCache.header);
		g_appmgrSaveDataSlotCache.header = NULL;
		return APPMGR_ERROR_NO_MEMORY;
	}
	memset(g_appmgrSaveDataSlotCache.header, 0, 1024);
	memset(g_appmgrSaveDataSlotCache.readWindow, 0, 32768);
	return 0;
}

int appmgrResetSaveDataSlotCache(SceUID pid)
{
	if (g_appmgrSaveDataSlotCache.processId != pid)
		return 0;
	if (g_appmgrSaveDataSlotCache.fd != -1) {
		sceIoClose(g_appmgrSaveDataSlotCache.fd);
		g_appmgrSaveDataSlotCache.fd = -1;
	}
	g_appmgrSaveDataSlotCache.windowIndex = 0;
	g_appmgrSaveDataSlotCache.windowLength = 0;
	memset(g_appmgrSaveDataSlotCache.header, 0, 1024);
	memset(g_appmgrSaveDataSlotCache.readWindow, 0, 32768);
	g_appmgrSaveDataSlotCache.processId = 0;
	return 0;
}

int appmgrCreateSaveDataSlotFile(SceUID pid, const char *path,
				SceUInt32 slotCount)
{
	void *buffer = NULL;
	AppmgrSaveDataSlotFileHeader *header;
	SceAllocOpt option;
	SceIoStat stat;
	char *filePath;
	SceUID fd;
	SceUInt32 total;
	SceUInt32 remaining;
	SceUInt32 chunk;
	int bytes;
	int result;

	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	option.mmapKind = 0;
	option.mmapBase = NULL;
	option.mmapSize = 0;
	option.size = sizeof(option);
	option.align = 32;
	filePath = sceKernelAllocHeapMemoryWithOption(g_appmgrSaveDataHeap,
						     292, &option);
	if (!filePath) {
		result = APPMGR_ERROR_NO_MEMORY;
		goto unlockMutex;
	}
	memset(filePath, 0, 292);
	snprintf(filePath, 292, "%s/%s/%s", path, "sce_sys", "sdslot.dat");
	result = sceIoGetstat(filePath, &stat);
	if (result == 0)
		goto freePath;
	result = sceKernelGetRemoteKPLS(
		pid, g_appmgrSafeMemoryKey, &buffer, 1);
	if (result < 0)
		goto freePath;
	if (!buffer) {
		result = APPMGR_ERROR_NO_MEMORY;
		goto freePath;
	}
	memset(buffer, 0, 65536);
	header = buffer;
	header->version = 0;
	header->slotCount = slotCount;
	*(SceUInt32 *)header->magic = *(const SceUInt32 *)"SDSL";
	fd = sceIoOpen(filePath, 1538, 390);
	if (fd < 0) {
		result = fd;
		goto freePath;
	}
	total = (slotCount + 1) << 10;
	chunk = total < 65536 ? total : 65536;
	bytes = sceIoWrite(fd, buffer, chunk);
	if (bytes < 0) {
		result = bytes;
		goto closeFile;
	}
	if (bytes != chunk) {
		result = APPMGR_ERROR_SAVEDATA_SLOT_WRITE;
		goto closeFile;
	}
	remaining = total - chunk;
	memset(buffer, 0, 65536);
	while (remaining) {
		chunk = remaining < 65536 ? remaining : 65536;
		bytes = sceIoWrite(fd, buffer, chunk);
		if (bytes < 0) {
			result = bytes;
			goto closeFile;
		}
		if (bytes != chunk) {
			result = APPMGR_ERROR_SAVEDATA_SLOT_WRITE;
			goto closeFile;
		}
		remaining -= chunk;
	}
	result = 0;
closeFile:
	sceIoClose(fd);
freePath:
	sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, filePath);
unlockMutex:
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
	return result;
}

int SceAppMgrForDriver_2277F736(void *parameters)
{
	AppmgrSaveDataSlotInitParam *param = parameters;
	AppmgrSaveDataSlotFileHeader *header;
	SceAllocOpt option;
	SceIoStat stat;
	char directory[128];
	char resolvedDirectory[292];
	char path[292];
	const char *mountPoint;
	void *zeroSlots;
	SceUInt32 syscallState;
	SceUInt32 block;
	SceUID fd;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	if (!param || param->size != sizeof(*param)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leave;
	}
	mountPoint = (const char *)param->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 1);
	if (result < 0)
		goto leave;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	memset(directory, 0, sizeof(directory));
	snprintf(directory, sizeof(directory), "%s%s", mountPoint, "sce_sys");
	appmgrResolvePath(directory, 0, resolvedDirectory,
			  sizeof(resolvedDirectory));
	permission = sceKernelSetThreadAccessLevel(128);
	if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId() &&
	    g_appmgrSaveDataSlotCache.fd != -1 &&
	    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
		result = sceIoClose(g_appmgrSaveDataSlotCache.fd);
		if (result < 0)
			goto restorePermission;
		g_appmgrSaveDataSlotCache.fd = -1;
	}
	if (sceIoGetstat(resolvedDirectory, &stat) < 0) {
		result = sceIoMkdir(resolvedDirectory, 6);
		if (result < 0)
			goto restorePermission;
	}
	snprintf(path, sizeof(path), "%s/%s", resolvedDirectory, "sdslot.dat");
	if (sceIoGetstat(path, &stat) >= 0) {
		if (!(param->flags & 1)) {
			fd = sceIoOpen(path, 1, 390);
			if (fd < 0) {
				result = fd == SCE_ERROR_ERRNO_ENODEV ? fd : APPMGR_ERROR_SAVEDATA_SLOT_FILE;
				goto restorePermission;
			}
			option.size = sizeof(option);
			option.align = 32;
			header = sceKernelAllocHeapMemoryWithOption(
				g_appmgrSaveDataHeap, sizeof(*header), &option);
			if (!header) {
				sceIoClose(fd);
				result = APPMGR_ERROR_NO_MEMORY;
				goto restorePermission;
			}
			memset(header, 0, sizeof(*header));
			if (sceIoRead(fd, header, sizeof(*header)) == sizeof(*header)) {
				sceIoClose(fd);
				result = header->slotCount == param->slotCount ?
					0 : APPMGR_ERROR_SAVEDATA_SLOT_COUNT_MISMATCH;
				sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, header);
			} else {
				sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, header);
				sceIoClose(fd);
				result = APPMGR_ERROR_SAVEDATA_SLOT_READ;
			}
			goto restorePermission;
		}
		result = sceIoRemove(path);
		if (result < 0)
			goto restorePermission;
	}
	option.size = sizeof(option);
	option.align = 32;
	header = sceKernelAllocHeapMemoryWithOption(g_appmgrSaveDataHeap,
						   sizeof(*header), &option);
	if (!header) {
		result = APPMGR_ERROR_NO_MEMORY;
		goto restorePermission;
	}
	memset(header, 0, sizeof(*header));
	header->version = 0;
	header->magic[0] = 'S';
	header->magic[1] = 'D';
	header->magic[2] = 'S';
	header->magic[3] = 'L';
	header->slotCount = param->slotCount;
	fd = sceIoOpen(path, 1538, 390);
	if (fd < 0) {
		sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, header);
		result = fd == SCE_ERROR_ERRNO_ENODEV ? fd : APPMGR_ERROR_SAVEDATA_SLOT_FILE;
		goto restorePermission;
	}
	if (sceIoWrite(fd, header, sizeof(*header)) != sizeof(*header)) {
		sceIoClose(fd);
		sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, header);
		result = APPMGR_ERROR_SAVEDATA_SLOT_WRITE;
		goto restorePermission;
	}
	sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, header);
	option.size = sizeof(option);
	option.align = 32;
	zeroSlots = sceKernelAllocHeapMemoryWithOption(g_appmgrSaveDataHeap,
						      4096, &option);
	if (!zeroSlots) {
		sceIoClose(fd);
		result = APPMGR_ERROR_NO_MEMORY;
		goto restorePermission;
	}
	memset(zeroSlots, 0, 4096);
	if ((param->slotCount >> 2) != 0) {
		block = 0;
		do {
			if (sceIoWrite(fd, zeroSlots, 4096) != 4096) {
				sceIoClose(fd);
				sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, zeroSlots);
				result = APPMGR_ERROR_SAVEDATA_SLOT_WRITE;
				goto restorePermission;
			}
			++block;
		} while (block < (param->slotCount >> 2));
	}
	sceIoClose(fd);
	sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, zeroSlots);
	result = 0;
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leave:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_E6F389B8(void *parameters)
{
	const SceAppMgrSaveDataSlot *slot = parameters;
	SceAppMgrAppInfoCache *info;
	SceIoStat stat;
	char path[64];
	void *storage;
	SceUInt32 syscallState;
	const char *mountPoint;
	SceUID fd;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	if (!slot || slot->size != sizeof(*slot)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)slot->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 1);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
		fd = g_appmgrSaveDataSlotCache.fd;
		if (fd != -1 &&
		    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
			result = sceIoClose(fd);
			if (result < 0)
				goto restorePermission;
			g_appmgrSaveDataSlotCache.fd = -1;
		}
	}
	result = appmgrCheckSaveDataSlot(slot->slotId, mountPoint, 0);
	if (result != 0)
		goto restorePermission;
	result = appmgrWriteSaveDataSlot(slot->slotId, &slot->slotParam, -1,
					mountPoint);
	if (result != 0)
		goto restorePermission;
	storage = NULL;
	if (sceKernelGetRemoteKPLS(0, g_appmgrAppInfoCacheKey,
						    &storage, 0) >= 0 && storage) {
		info = storage;
		info->saveDataFlags |= 2;
		if (sceRtcGetCurrentClock(&stat.st_mtime, 0) >= 0 &&
		    appmgrResolvePath(mountPoint, 0, path, sizeof(path)) >= 0)
			sceIoChstat(path, &stat, 32);
	}
	result = 0;
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_B544F2A0(SceAppMgrSaveDataSlotDelete *parameters)
{
	const SceAppMgrSaveDataSlotDelete *slot = parameters;
	SceAppMgrAppInfoCache *info;
	SceIoStat stat;
	char path[64];
	void *storage;
	SceUInt32 syscallState;
	const char *mountPoint;
	SceUID fd;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	if (!slot || slot->size != sizeof(*slot)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)slot->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 1);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
		fd = g_appmgrSaveDataSlotCache.fd;
		if (fd != -1 &&
		    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
			result = sceIoClose(fd);
			if (result < 0)
				goto restorePermission;
			g_appmgrSaveDataSlotCache.fd = -1;
		}
	}
	result = appmgrCheckSaveDataSlot(slot->slotId, mountPoint, 1);
	if (result != 0)
		goto restorePermission;
	result = appmgrDeleteSaveDataSlot(slot->slotId, mountPoint);
	if (result != 0)
		goto restorePermission;
	storage = NULL;
	if (sceKernelGetRemoteKPLS(0, g_appmgrAppInfoCacheKey,
						    &storage, 0) >= 0 && storage) {
		info = storage;
		info->saveDataFlags |= 2;
		if (sceRtcGetCurrentClock(&stat.st_mtime, 0) >= 0 &&
		    appmgrResolvePath(mountPoint, 0, path, sizeof(path)) >= 0)
			sceIoChstat(path, &stat, 32);
	}
	result = 0;
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_7E247E47(void *parameters)
{
	const SceAppMgrSaveDataSlot *slot = parameters;
	SceAppMgrAppInfoCache *info;
	SceIoStat stat;
	char path[64];
	void *storage;
	SceUInt32 syscallState;
	const char *mountPoint;
	SceUID fd;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	if (!slot || slot->size != sizeof(*slot)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)slot->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 1);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
		fd = g_appmgrSaveDataSlotCache.fd;
		if (fd != -1 &&
		    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
			result = sceIoClose(fd);
			if (result < 0)
				goto restorePermission;
			g_appmgrSaveDataSlotCache.fd = -1;
		}
	}
	result = appmgrCheckSaveDataSlot(slot->slotId, mountPoint, 1);
	if (result != 0)
		goto restorePermission;
	result = appmgrOverwriteSaveDataSlot(slot->slotId, &slot->slotParam, -1,
					    mountPoint);
	if (result != 0)
		goto restorePermission;
	storage = NULL;
	if (sceKernelGetRemoteKPLS(0, g_appmgrAppInfoCacheKey,
						    &storage, 0) >= 0 && storage) {
		info = storage;
		info->saveDataFlags |= 2;
		if (sceRtcGetCurrentClock(&stat.st_mtime, 0) >= 0 &&
		    appmgrResolvePath(mountPoint, 0, path, sizeof(path)) >= 0)
			sceIoChstat(path, &stat, 32);
	}
	result = 0;
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_D137D486(SceAppMgrSaveDataSlot *slot)
{
	SceUInt32 syscallState;
	const char *mountPoint;
	char *path, *resolvedPath;
	SceUID fd;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	if (!slot || slot->size != sizeof(*slot)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)slot->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 0);
	if (result < 0)
		goto leaveSyscall;
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	permission = sceKernelSetThreadAccessLevel(128);
	path = appmgrAllocSaveDataHeapMemory(128);
	if (!path) {
		result = APPMGR_ERROR_NO_MEMORY;
		goto restorePermission;
	}
	resolvedPath = appmgrAllocSaveDataHeapMemory(292);
	if (!resolvedPath) {
		result = APPMGR_ERROR_NO_MEMORY;
		appmgrFreeSaveDataHeapMemory(path);
		goto restorePermission;
	}
	if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
		fd = g_appmgrSaveDataSlotCache.fd;
		if (fd != -1 &&
		    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
			result = sceIoClose(fd);
			if (result < 0)
				goto freePaths;
			g_appmgrSaveDataSlotCache.fd = -1;
		}
	}
	result = appmgrCheckSaveDataSlot(slot->slotId, mountPoint, 1);
	if (result != 0)
		goto freePaths;
	appmgrNotifySaveDataSlotRead(slot->slotId);
	memset(path, 0, 128);
	memset(resolvedPath, 0, 292);
	snprintf(path, 128, "%s%s/%s", mountPoint, "sce_sys", "sdslot.dat");
	appmgrResolvePath(path, 0, resolvedPath, 292);
	fd = sceIoOpen(resolvedPath, 1, 390);
	if (fd < 0) {
		result = fd == SCE_ERROR_ERRNO_ENODEV ? fd : APPMGR_ERROR_SAVEDATA_SLOT_FILE;
		goto freePaths;
	}
	if (sceIoLseek(fd, (SceOff)((slot->slotId + 1) << 10), 0) < 0 ||
	    sceIoRead(fd, &slot->slotParam, sizeof(slot->slotParam)) != sizeof(slot->slotParam)) {
		result = APPMGR_ERROR_SAVEDATA_SLOT_READ;
		sceIoClose(fd);
		goto freePaths;
	}
	sceIoClose(fd);
	if (slot->slotId == (SceUInt32)appmgrGetFakeSdSlotBroken())
		slot->slotParam.status = 1;
freePaths:
	appmgrFreeSaveDataHeapMemory(path);
	appmgrFreeSaveDataHeapMemory(resolvedPath);
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	SceKernelSuspendForDriver_2BB92967(0);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_9ADB00FA(void *parameters)
{
	const AppmgrSaveDataSlotStatusParam *slot = parameters;
	SceAppMgrAppInfoCache *info;
	SceIoStat stat;
	char path[64];
	void *storage;
	SceUInt32 syscallState;
	const char *mountPoint;
	SceUID fd;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	if (!slot || slot->size != sizeof(*slot)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)slot->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 1);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
		fd = g_appmgrSaveDataSlotCache.fd;
		if (fd != -1 &&
		    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
			result = sceIoClose(fd);
			if (result < 0)
				goto restorePermission;
			g_appmgrSaveDataSlotCache.fd = -1;
		}
	}
	result = appmgrCheckSaveDataSlot(slot->slotId, mountPoint, 1);
	if (result != 0)
		goto restorePermission;
	result = appmgrSetSaveDataSlotStatus(slot->slotId, slot->status, mountPoint);
	if (result != 0)
		goto restorePermission;
	storage = NULL;
	if (sceKernelGetRemoteKPLS(0, g_appmgrAppInfoCacheKey,
						    &storage, 0) >= 0 && storage) {
		info = storage;
		info->saveDataFlags |= 2;
		if (sceRtcGetCurrentClock(&stat.st_mtime, 0) >= 0 &&
		    appmgrResolvePath(mountPoint, 0, path, sizeof(path)) >= 0)
			sceIoChstat(path, &stat, 32);
	}
	result = 0;
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_EC9D5A35(void *parameters)
{
	AppmgrSaveDataSlotStatusParam *slot = parameters;
	char path[128];
	char resolvedPath[292];
	SceUInt32 syscallState;
	const char *mountPoint;
	SceUID fd;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	if (!slot || slot->size != sizeof(*slot)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)slot->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 0);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
		fd = g_appmgrSaveDataSlotCache.fd;
		if (fd != -1 &&
		    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
			result = sceIoClose(fd);
			if (result < 0)
				goto restorePermission;
			g_appmgrSaveDataSlotCache.fd = -1;
		}
	}
	result = appmgrCheckSaveDataSlot(slot->slotId, mountPoint, 1);
	if (result != 0)
		goto restorePermission;
	appmgrNotifySaveDataSlotRead(slot->slotId);
	memset(path, 0, sizeof(path));
	snprintf(path, sizeof(path), "%s%s/%s", mountPoint, "sce_sys", "sdslot.dat");
	appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
	fd = sceIoOpen(resolvedPath, 1, 390);
	if (fd < 0) {
		result = fd == SCE_ERROR_ERRNO_ENODEV ? fd : APPMGR_ERROR_SAVEDATA_SLOT_FILE;
		goto restorePermission;
	}
	if (sceIoLseek(fd, (SceOff)((slot->slotId + 1) << 10), 0) < 0 ||
	    sceIoRead(fd, &slot->status, sizeof(slot->status)) != sizeof(slot->status)) {
		sceIoClose(fd);
		result = APPMGR_ERROR_SAVEDATA_SLOT_READ;
		goto restorePermission;
	}
	sceIoClose(fd);
	if (slot->slotId == (SceUInt32)appmgrGetFakeSdSlotBroken())
		slot->status = 1;
	result = 0;
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int appmgrOpenSaveDataSlotFile(const char *mountPoint,
			      AppmgrSaveDataSlotFileInfo *info)
{
	SceUInt32 syscallState;
	SceUInt32 version;
	SceUInt32 slotCount;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	SceKernelSuspendForDriver_4DF40893(0);
	if (!mountPoint) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto unlockPower;
	}
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	result = APPMGR_ERROR_SAVEDATA_SLOT_BUSY;
	permission = sceKernelSetThreadAccessLevel(128);
	if (g_appmgrSaveDataSlotCache.processId != 0)
		goto restorePermission;
	if (sceKernelGetProcessId() == 0 &&
	    g_appmgrSaveDataSlotCache.fd != -1 &&
	    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
		result = sceIoClose(g_appmgrSaveDataSlotCache.fd);
		if (result < 0)
			goto restorePermission;
		g_appmgrSaveDataSlotCache.fd = -1;
	}
	result = appmgrLoadSaveDataSlotCache(mountPoint);
	if (result >= 0) {
		g_appmgrSaveDataSlotCache.processId = sceKernelGetProcessId();
		memset(g_appmgrSaveDataSlotCache.mountPoint, 0, 16);
		strncpy(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 15);
		if (info) {
			memset(info, 0, sizeof(*info));
			version = g_appmgrSaveDataSlotCache.header->version;
			slotCount = g_appmgrSaveDataSlotCache.header->slotCount;
			info->version = version;
			info->slotCount = slotCount;
			memcpy(info->occupied,
			       g_appmgrSaveDataSlotCache.header->occupied,
			       sizeof(info->occupied));
		}
	}
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
	sceSyscallLeave(syscallState);
	return result;
}

int appmgrSaveDataSlotFileGetParam(unsigned int slotId, void *param)
{
	SceAppMgrSaveDataSlotParam *slot = param;
	SceUInt32 syscallState;
	SceUInt32 windowIndex;
	SceSize windowLength;
	SceSize end;
	SceOff offset;
	int permission;
	int result;
	SceUID fd;

	syscallState = sceSyscallEnter();
	if (slotId > 255 || !slot) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto leaveSyscall;
	if (g_appmgrSaveDataSlotCache.processId != sceKernelGetProcessId()) {
		result = APPMGR_ERROR_SAVEDATA_SLOT_NOT_OPEN;
		goto unlockMutex;
	}
	if (!g_appmgrSaveDataSlotCache.header->occupied[slotId]) {
		result = APPMGR_ERROR_SAVEDATA_SLOT_NOT_FOUND;
		goto unlockMutex;
	}
	windowIndex = (slotId + 1) >> 5;
	if (g_appmgrSaveDataSlotCache.windowIndex == windowIndex) {
		windowLength = g_appmgrSaveDataSlotCache.windowLength;
	} else {
		if (g_appmgrSaveDataSlotCache.fd == -1) {
			permission = sceKernelSetThreadAccessLevel(128);
			if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
				fd = g_appmgrSaveDataSlotCache.fd;
				if (fd != -1 &&
				    strncmp(g_appmgrSaveDataSlotCache.mountPoint,
					    g_appmgrSaveDataSlotCache.mountPoint, 16) == 0) {
					result = sceIoClose(fd);
					if (result < 0) {
						sceKernelSetThreadAccessLevel(permission);
						goto unlockMutex;
					}
					g_appmgrSaveDataSlotCache.fd = -1;
				}
			}
			result = appmgrLoadSaveDataSlotCache(
				g_appmgrSaveDataSlotCache.mountPoint);
			sceKernelSetThreadAccessLevel(permission);
			if (result < 0)
				goto unlockMutex;
		}
		permission = sceKernelSetThreadAccessLevel(128);
		offset = sceIoLseek(g_appmgrSaveDataSlotCache.fd,
				     (SceOff)(windowIndex << 15), 0);
		sceKernelSetThreadAccessLevel(permission);
		if (offset < 0)
			goto readError;
		permission = sceKernelSetThreadAccessLevel(128);
		result = sceIoRead(g_appmgrSaveDataSlotCache.fd,
				    g_appmgrSaveDataSlotCache.readWindow, 32768);
		sceKernelSetThreadAccessLevel(permission);
		if (result < 0)
			goto readError;
		windowLength = result;
		g_appmgrSaveDataSlotCache.windowIndex = windowIndex;
		g_appmgrSaveDataSlotCache.windowLength = result;
	}
	end = (((slotId + 1) & 31) + 1) << 10;
	if (end > windowLength)
		goto readError;
	memcpy(slot, (const char *)g_appmgrSaveDataSlotCache.readWindow +
	       end - sizeof(*slot), sizeof(*slot));
	if (appmgrGetFakeSdSlotBroken() == slotId)
		slot->status = 1;
	result = 0;
	goto unlockMutex;
readError:
	result = APPMGR_ERROR_SAVEDATA_SLOT_READ;
unlockMutex:
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int appmgrCloseSaveDataSlotFile(const char *mountPoint)
{
	SceUInt32 syscallState;
	int permission;
	int result;

	syscallState = sceSyscallEnter();
	SceKernelSuspendForDriver_4DF40893(0);
	if (!mountPoint) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto unlockPower;
	}
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	if (g_appmgrSaveDataSlotCache.processId != sceKernelGetProcessId() ||
	    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) != 0) {
		result = APPMGR_ERROR_SAVEDATA_SLOT_NOT_OPEN;
		goto unlockMutex;
	}
	if (g_appmgrSaveDataSlotCache.fd != -1) {
		permission = sceKernelSetThreadAccessLevel(128);
		result = sceIoClose(g_appmgrSaveDataSlotCache.fd);
		sceKernelSetThreadAccessLevel(permission);
		if (result < 0)
			goto unlockMutex;
	}
	g_appmgrSaveDataSlotCache.windowIndex = 0;
	g_appmgrSaveDataSlotCache.windowLength = 0;
	g_appmgrSaveDataSlotCache.processId = 0;
	g_appmgrSaveDataSlotCache.fd = -1;
	memset(g_appmgrSaveDataSlotCache.header, 0, 1024);
	memset(g_appmgrSaveDataSlotCache.readWindow, 0, 32768);
unlockMutex:
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
	sceSyscallLeave(syscallState);
	return result;
}

int appmgrSaveDataDataSave(SceAppMgrSaveDataData *operation, int normalApplication)
{
	SceAppUtilSaveDataDataSaveItem file;
	SceAppMgrAppInfoCache *info;
	SceAllocOpt option;
	SceIoStat stat;
	SceIoStat clockStat;
	char path[210];
	char resolvedPath[292];
	char mountDevice[32];
	char mountPath[64];
	char *directories[20];
	int createdFiles[5];
	SceOff originalSizes[5];
	const char *mountPoint;
	char *filePath;
	char *parentPath;
	void *storage;
	void *mappedPage;
	unsigned char *buffer;
	SceUInt64 allocationUnit;
	SceOff totalBytes;
	SceUInt64 quotaBytes;
	SceOff freeBytes;
	SceUInt64 requiredBytes;
	SceUInt64 totalRequiredBytes;
	SceOff quotaRemaining;
	SceUInt64 writtenBytes;
	SceUInt64 growth;
	SceOff fileEnd;
	SceSize mappedSize;
	SceUInt32 mappedOffset;
	SceUInt32 syscallState;
	SceUID mapping;
	SceUID fd;
	unsigned int index;
	unsigned int directoryIndex;
	unsigned int missingFilesystemKiB;
	int permission;
	int allFilesEmpty;
	int quotaExceeded;
	int slotCreated;
	int changed;
	int setting;
	int value;
	int result;
	int bytes;

	syscallState = sceSyscallEnter();
	if (normalApplication) {
		if (SceSblACMgrForDriver_0924896F(0)) {
			result = APPMGR_ERROR_NO_PERMISSION;
			goto leaveSyscall;
		}
	} else if (!SceSblACMgrForDriver_0924896F(0)) {
		result = APPMGR_ERROR_NO_PERMISSION;
		goto leaveSyscall;
	}
	if (!operation || operation->size != sizeof(*operation)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)operation->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 1);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	memset(path, 0, sizeof(path));
	memset(resolvedPath, 0, sizeof(resolvedPath));
	memset(mountDevice, 0, sizeof(mountDevice));
	allocationUnit = 0;
	totalBytes = 0;
	quotaBytes = 0;
	freeBytes = 0;
	snprintf(path, sizeof(path), "%s%s", mountPoint, "sce_sys");
	appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
	appmgrExtractSaveDataDeviceName(resolvedPath, mountDevice, sizeof(mountDevice));
	operation->requiredSizeKiB = 0;
	if (strncmp(mountDevice, "host0:", 6) != 0) {
		result = appmgrGetSaveDataDeviceSpace(mountDevice, &allocationUnit,
						     &totalBytes, &quotaBytes, &freeBytes);
		if (result != 0)
			goto restorePermission;
	} else {
		allocationUnit = 32768;
		totalBytes = 0;
		quotaBytes = 0xFFFFFFFFULL;
		freeBytes = 0xFFFFFFFFLL;
	}
	value = SceSblAIMgrForDriver_D78B04A2();
	if (!value) {
		if (sceRegMgrSystemParamGetInt(0x154A2C, &setting) == 0 && setting == 1) {
			missingFilesystemKiB = 2048;
			freeBytes = 0;
			goto checkQuota;
		}
		value = SceSblAIMgrForDriver_D78B04A2();
	}
	if (freeBytes <= 0x200000) {
		missingFilesystemKiB = (0x200000 - freeBytes) >> 10;
checkQuota:
		value = SceSblAIMgrForDriver_D78B04A2();
	} else {
		missingFilesystemKiB = 0;
	}
	if (!value &&
	    sceRegMgrSystemParamGetInt(0x25CE9A, &value) == 0 && value == 1)
		quotaBytes = 0;
	quotaRemaining = quotaBytes;
	totalRequiredBytes = 0;
	quotaExceeded = 0;
	allFilesEmpty = 1;
	memset(directories, 0, sizeof(directories));
	for (index = 0; index < 5 && operation->itemNum > index; index++) {
		requiredBytes = 0;
		result = appmgrCalculateSaveDataFileSpace(operation->items + index,
			directories, &requiredBytes, 32768, mountPoint);
		if (result != 0)
			goto freeDirectories;
		if (quotaRemaining < (SceOff)requiredBytes)
			quotaExceeded = 1;
		if ((SceOff)requiredBytes >= 1)
			allFilesEmpty = 0;
		if ((SceOff)requiredBytes < quotaRemaining)
			quotaRemaining -= requiredBytes;
		else
			quotaRemaining = 0;
		totalRequiredBytes += requiredBytes;
	}
	if (quotaExceeded) {
		operation->requiredSizeKiB = (totalRequiredBytes - quotaBytes) >> 10;
		storage = NULL;
		if (sceKernelGetRemoteKPLS(0,
			g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
			info = storage;
			info->neededSaveDataKiB = operation->requiredSizeKiB;
		}
		appmgrNotifySaveDataSpaceError(APPMGR_ERROR_SAVEDATA_NO_SPACE_QUOTA,
					      operation->requiredSizeKiB);
		result = APPMGR_ERROR_SAVEDATA_NO_SPACE_QUOTA;
		goto freeDirectories;
	}
	if (missingFilesystemKiB && !allFilesEmpty) {
		operation->requiredSizeKiB = missingFilesystemKiB;
		storage = NULL;
		if (sceKernelGetRemoteKPLS(0,
			g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
			info = storage;
			info->neededSaveDataKiB = missingFilesystemKiB;
		}
		appmgrNotifySaveDataSpaceError(APPMGR_ERROR_SAVEDATA_NO_SPACE_FS,
					      operation->requiredSizeKiB);
		result = APPMGR_ERROR_SAVEDATA_NO_SPACE_FS;
		goto freeDirectories;
	}
	slotCreated = 0;
	changed = 0;
	if (operation->slotId != (unsigned int)-1) {
		if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
			fd = g_appmgrSaveDataSlotCache.fd;
			if (fd != -1 &&
			    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
				result = sceIoClose(fd);
				if (result < 0)
					goto freeDirectories;
				g_appmgrSaveDataSlotCache.fd = -1;
			}
		}
		result = appmgrCheckSaveDataSlot(operation->slotId, mountPoint, 1);
		if (result != 0) {
			if (result != APPMGR_ERROR_SAVEDATA_SLOT_NOT_FOUND)
				goto freeDirectories;
			if (!operation->slotParam) {
				result = APPMGR_ERROR_SAVEDATA_PARAMETER;
				goto freeDirectories;
			}
			mappedPage = NULL;
			mappedSize = 0;
			mappedOffset = 0;
			mapping = sceKernelUserMap("SceAppMgrSaveDataSlotParam", 1,
				operation->slotParam, 1024, &mappedPage, &mappedSize,
				&mappedOffset);
			if (mapping < 0) {
				result = mapping;
				goto freeDirectories;
			}
			result = appmgrWriteSaveDataSlot(operation->slotId,
				(SceAppMgrSaveDataSlotParam *)((char *)mappedPage + mappedOffset),
				1, mountPoint);
			sceKernelUserUnmap(mapping, operation->slotParam, 1024);
			if (result != 0)
				goto freeDirectories;
			slotCreated = 1;
		} else {
			result = appmgrSetSaveDataSlotStatus(operation->slotId, 1, mountPoint);
			if (result != 0)
				goto freeDirectories;
		}
		storage = NULL;
		if (sceKernelGetRemoteKPLS(0,
			g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
			info = storage;
			info->saveDataFlags |= 2;
			if (sceRtcGetCurrentClock(&clockStat.st_mtime, 0) >= 0 &&
			    appmgrResolvePath(mountPoint, 0, mountPath, sizeof(mountPath)) >= 0)
				sceIoChstat(mountPath, &clockStat, 32);
		}
		if (!(operation->flags & 1)) {
			result = sceIoSync(mountDevice, 0);
			if (result != 0)
				goto freeDirectories;
		}
		changed = 1;
	}
	for (index = 0; index < 5 && operation->itemNum > index; index++) {
		createdFiles[index] = 0;
		memset(&file, 0, sizeof(file));
		result = sceKernelCopyFromUser(&file, operation->items + index, sizeof(file));
		if (result != 0)
			goto freeDirectories;
		option.size = sizeof(option);
		option.align = 32;
		filePath = sceKernelAllocHeapMemoryWithOption(g_appmgrSaveDataHeap, 200, &option);
		if (!filePath) {
			result = APPMGR_ERROR_NO_MEMORY;
			goto freeDirectories;
		}
		memset(filePath, 0, 200);
		result = sceKernelStrncpyFromUser(filePath, (const char *)file.dataPath, 199);
		if (result < 0)
			goto freeFirstFilePath;
		result = appmgrValidateSaveDataFile(&file, filePath);
		if (result < 0)
			goto freeFirstFilePath;
		memset(path, 0, sizeof(path));
		memset(resolvedPath, 0, sizeof(resolvedPath));
		option.size = sizeof(option);
		option.align = 32;
		parentPath = sceKernelAllocHeapMemoryWithOption(g_appmgrSaveDataHeap, 292, &option);
		if (!parentPath) {
			result = APPMGR_ERROR_NO_MEMORY;
			goto freeFirstFilePath;
		}
		memset(parentPath, 0, 292);
		snprintf(path, sizeof(path), "%s%s", mountPoint, filePath);
		appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
		if (file.mode == 2) {
			strncpy(parentPath, resolvedPath, 292);
			value = 1;
		} else {
			value = appmgrGetSaveDataParentPath(resolvedPath, parentPath);
		}
		if (value != 0) {
			memset(&stat, 0, sizeof(stat));
			result = sceIoGetstat(parentPath, &stat);
			originalSizes[index] = stat.st_size;
			if (result < 0) {
				result = appmgrCreateSaveDataDirectories(parentPath, 390);
				if (result < 0)
					goto firstWriteError;
				if (!changed) {
					storage = NULL;
					if (sceKernelGetRemoteKPLS(0,
						g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
						info = storage;
						info->saveDataFlags |= 2;
						if (sceRtcGetCurrentClock(&clockStat.st_mtime, 0) >= 0 &&
						    appmgrResolvePath(mountPoint, 0, mountPath, sizeof(mountPath)) >= 0)
							sceIoChstat(mountPath, &clockStat, 32);
					}
				}
				changed = 1;
			}
		}
		if (file.mode != 2) {
			memset(&stat, 0, sizeof(stat));
			result = sceIoGetstat(resolvedPath, &stat);
			originalSizes[index] = stat.st_size;
			if (result < 0)
				createdFiles[index] = 1;
			fd = sceIoOpen(resolvedPath, 514, 390);
			if (fd < 0) {
				result = fd;
				goto firstWriteError;
			}
			if (file.bufSize) {
				if (file.buf) {
					mappedPage = NULL;
					mappedSize = 0;
					mappedOffset = 0;
					mapping = sceKernelUserMap("SceAppMgrSaveDataBuf", 1,
						file.buf, file.bufSize, &mappedPage, &mappedSize, &mappedOffset);
					if (mapping < 0) {
						result = mapping;
						sceIoClose(fd);
						goto freeFirstParentPath;
					}
					buffer = (unsigned char *)mappedPage + mappedOffset;
					fileEnd = file.offset + file.bufSize;
					bytes = file.bufSize;
					if (createdFiles[index] == 1 ||
					    originalSizes[index] <= file.offset) {
						bytes = sceIoPwrite(fd, buffer, file.bufSize, file.offset);
						value = file.bufSize;
					} else if (originalSizes[index] < fileEnd) {
						value = file.offset + file.bufSize - originalSizes[index];
						bytes = sceIoPwrite(fd,
							buffer + originalSizes[index] - file.offset,
							value, originalSizes[index]);
					} else {
						value = bytes;
					}
					sceKernelUserUnmap(mapping, file.buf, file.bufSize);
					if (bytes != value) {
						result = bytes;
						sceIoClose(fd);
						if (result != SCE_ERROR_ERRNO_ENOSPC)
							result = APPMGR_ERROR_SAVEDATA_IO;
						goto firstWriteError;
					}
				}
			} else if (createdFiles[index] == 1) {
				memset(&stat, 0, sizeof(stat));
				stat.st_size = file.offset;
				result = sceIoChstat(resolvedPath, &stat, 4);
				if (result < 0) {
					sceIoClose(fd);
					goto firstWriteError;
				}
			}
			sceIoClose(fd);
			if (!changed) {
				storage = NULL;
				if (sceKernelGetRemoteKPLS(0,
					g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
					info = storage;
					info->saveDataFlags |= 2;
					if (sceRtcGetCurrentClock(&clockStat.st_mtime, 0) >= 0 &&
					    appmgrResolvePath(mountPoint, 0, mountPath, sizeof(mountPath)) >= 0)
						sceIoChstat(mountPath, &clockStat, 32);
				}
			}
			changed = 1;
		}
		sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, parentPath);
		sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, filePath);
	}
	writtenBytes = 0;
	for (directoryIndex = 0; directoryIndex < 20; directoryIndex++) {
		if (directories[directoryIndex]) {
			sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, directories[directoryIndex]);
			directories[directoryIndex] = NULL;
			writtenBytes += allocationUnit;
		}
	}
	for (index = 0; index < 5 && operation->itemNum > index; index++) {
		memset(&file, 0, sizeof(file));
		result = sceKernelCopyFromUser(&file, operation->items + index, sizeof(file));
		if (result != 0)
			goto restorePermission;
		option.size = sizeof(option);
		option.align = 32;
		filePath = sceKernelAllocHeapMemoryWithOption(g_appmgrSaveDataHeap, 200, &option);
		if (!filePath) {
			result = APPMGR_ERROR_NO_MEMORY;
			goto restorePermission;
		}
		memset(filePath, 0, 200);
		result = sceKernelStrncpyFromUser(filePath, (const char *)file.dataPath, 199);
		if (result < 0)
			goto freeSecondFilePath;
		result = appmgrValidateSaveDataFile(&file, filePath);
		if (result < 0)
			goto freeSecondFilePath;
		memset(path, 0, sizeof(path));
		memset(resolvedPath, 0, sizeof(resolvedPath));
		snprintf(path, sizeof(path), "%s%s", mountPoint, filePath);
		appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
		if (file.mode != 2) {
			fd = sceIoOpen(resolvedPath, 2, 390);
			if (fd < 0) {
				result = fd;
				goto freeSecondFilePath;
			}
			if (file.buf && file.bufSize) {
				mappedPage = NULL;
				mappedSize = 0;
				mappedOffset = 0;
				mapping = sceKernelUserMap("SceAppMgrSaveDataBuf", 1,
					file.buf, file.bufSize, &mappedPage, &mappedSize, &mappedOffset);
				if (mapping < 0) {
					result = mapping;
					sceIoClose(fd);
					goto freeSecondFilePath;
				}
				if (!createdFiles[index]) {
					buffer = (unsigned char *)mappedPage + mappedOffset;
					fileEnd = file.offset + file.bufSize;
					bytes = file.bufSize;
					value = file.bufSize;
					if (originalSizes[index] >= fileEnd) {
						bytes = sceIoPwrite(fd, buffer, file.bufSize, file.offset);
					} else if (file.offset < originalSizes[index]) {
						value = originalSizes[index] - file.offset;
						bytes = sceIoPwrite(fd, buffer, value, file.offset);
					}
					if (bytes != value) {
						sceKernelUserUnmap(mapping, file.buf, file.bufSize);
						sceIoClose(fd);
						result = APPMGR_ERROR_SAVEDATA_IO;
						goto freeSecondFilePath;
					}
					if (!changed) {
						storage = NULL;
						if (sceKernelGetRemoteKPLS(0,
							g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
							info = storage;
							info->saveDataFlags |= 2;
							if (sceRtcGetCurrentClock(&clockStat.st_mtime, 0) >= 0 &&
							    appmgrResolvePath(mountPoint, 0, mountPath, sizeof(mountPath)) >= 0)
								sceIoChstat(mountPath, &clockStat, 32);
						}
					}
					changed = 1;
				}
				sceKernelUserUnmap(mapping, file.buf, file.bufSize);
			}
			sceIoClose(fd);
			if (file.mode == 1) {
				memset(&stat, 0, sizeof(stat));
				stat.st_size = file.offset + file.bufSize;
				result = sceIoChstat(resolvedPath, &stat, 4);
				if (result < 0)
					goto freeSecondFilePath;
			}
			if (originalSizes[index] < file.offset && file.bufSize) {
				growth = file.offset - originalSizes[index] + file.bufSize;
				if (growth % allocationUnit)
					growth = (SceUInt32)((growth / allocationUnit + 1) * allocationUnit);
				else
					growth = (SceUInt32)growth;
			} else if (file.bufSize) {
				growth = file.bufSize;
				if (growth % allocationUnit)
					growth = (SceUInt32)((growth / allocationUnit + 1) * allocationUnit);
			} else {
				growth = allocationUnit;
			}
			writtenBytes += growth;
		}
		sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, filePath);
		appmgrAccumulateSaveDataWriteSize(writtenBytes >> 10);
	}
	if (operation->slotId != (unsigned int)-1) {
		if (!slotCreated && operation->slotParam) {
			mappedPage = NULL;
			mappedSize = 0;
			mappedOffset = 0;
			mapping = sceKernelUserMap("SceAppMgrSaveDataSlotParam", 1,
				operation->slotParam, 1024, &mappedPage, &mappedSize, &mappedOffset);
			if (mapping < 0) {
				result = mapping;
				goto restorePermission;
			}
			result = appmgrOverwriteSaveDataSlot(operation->slotId,
				(SceAppMgrSaveDataSlotParam *)((char *)mappedPage + mappedOffset),
				0, mountPoint);
			sceKernelUserUnmap(mapping, operation->slotParam, 1024);
			if (result != 0)
				goto restorePermission;
		} else {
			result = appmgrSetSaveDataSlotStatus(operation->slotId, 0, mountPoint);
			if (result != 0)
				goto restorePermission;
		}
	}
	result = 0;
	if (!(operation->flags & 1))
		result = sceIoSync(mountDevice, 0);
	goto restorePermission;
firstWriteError:
	if (result == SCE_ERROR_ERRNO_ENOSPC) {
		appmgrRollbackSaveDataOperation(operation, (const char *const *)directories,
			originalSizes, createdFiles, allocationUnit, slotCreated,
			&operation->requiredSizeKiB);
		appmgrSetRequiredSaveDataSize(operation->requiredSizeKiB);
		appmgrNotifySaveDataSpaceError(APPMGR_ERROR_SAVEDATA_NO_SPACE_FS, operation->requiredSizeKiB);
		result = APPMGR_ERROR_SAVEDATA_NO_SPACE_FS;
	}
freeFirstParentPath:
	sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, parentPath);
freeFirstFilePath:
	sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, filePath);
freeDirectories:
	appmgrFreeSaveDataDirectories(directories);
	goto restorePermission;
freeSecondFilePath:
	sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, filePath);
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_30947DF4(SceAppMgrSaveDataData *operation)
{
	return appmgrSaveDataDataSave(operation, 0);
}

int appmgrSaveDataDataRemove(SceAppMgrSaveDataDataDelete *operation, int normalApplication)
{
	SceAppUtilSaveDataDataRemoveItem item;
	SceAppMgrAppInfoCache *info;
	SceIoDevInfo deviceInfo;
	SceIoStat clockStat;
	char filePath[200];
	char path[210];
	char resolvedPath[292];
	char mountDevice[32];
	char mountPath[64];
	const char *mountPoint;
	void *storage;
	void *mappedPage;
	SceSize mappedSize;
	SceUInt32 mappedOffset;
	SceUInt32 syscallState;
	SceUInt32 clusterSize;
	SceUInt32 removedBytes;
	unsigned int entryCount;
	unsigned int index;
	SceUID mapping;
	SceUID fd;
	int permission;
	int slotChanged;
	int keepSlot;
	int changed;
	int result;

	syscallState = sceSyscallEnter();
	if (normalApplication) {
		if (SceSblACMgrForDriver_0924896F(0)) {
			result = APPMGR_ERROR_NO_PERMISSION;
			goto leaveSyscall;
		}
	} else if (!SceSblACMgrForDriver_0924896F(0)) {
		result = APPMGR_ERROR_NO_PERMISSION;
		goto leaveSyscall;
	}
	if (!operation || operation->size != sizeof(*operation)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)operation->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 1);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	memset(path, 0, sizeof(path));
	memset(resolvedPath, 0, sizeof(resolvedPath));
	memset(mountDevice, 0, sizeof(mountDevice));
	snprintf(path, sizeof(path), "%s%s", mountPoint, "sce_sys");
	appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
	appmgrExtractSaveDataDeviceName(resolvedPath, mountDevice, sizeof(mountDevice));
	if (strncmp(mountDevice, "host0:", 6) != 0) {
		memset(&deviceInfo, 0, sizeof(deviceInfo));
		result = sceIoDevctl(mountDevice, 0x3001, NULL, 0, &deviceInfo, sizeof(deviceInfo));
		if (result != 0)
			goto restorePermission;
		clusterSize = deviceInfo.clusterSize;
	} else {
		clusterSize = 0x8000;
	}
	changed = 0;
	slotChanged = 0;
	if (operation->slotId != (unsigned int)-1) {
		if (g_appmgrSaveDataSlotCache.processId == sceKernelGetProcessId()) {
			fd = g_appmgrSaveDataSlotCache.fd;
			if (fd != -1 &&
			    strncmp(g_appmgrSaveDataSlotCache.mountPoint, mountPoint, 16) == 0) {
				result = sceIoClose(fd);
				if (result < 0)
					goto restorePermission;
				g_appmgrSaveDataSlotCache.fd = -1;
			}
		}
		result = appmgrCheckSaveDataSlot(operation->slotId, mountPoint, 1);
		if (result != 0) {
			if (result != APPMGR_ERROR_SAVEDATA_SLOT_NOT_FOUND)
				goto restorePermission;
		} else {
			result = appmgrSetSaveDataSlotStatus(operation->slotId, 1, mountPoint);
			if (result != 0)
				goto restorePermission;
			storage = NULL;
			if (sceKernelGetRemoteKPLS(0,
				g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
				info = storage;
				info->saveDataFlags |= 2;
				if (sceRtcGetCurrentClock(&clockStat.st_mtime, 0) >= 0 &&
				    appmgrResolvePath(mountPoint, 0, filePath, 64) >= 0)
					sceIoChstat(filePath, &clockStat, 32);
			}
			slotChanged = 1;
			changed = 1;
		}
	}
	keepSlot = 0;
	removedBytes = 0;
	for (index = 0; index < 5 && operation->itemNum > index; index++) {
		memset(&item, 0, sizeof(item));
		memset(filePath, 0, sizeof(filePath));
		entryCount = 0;
		result = sceKernelCopyFromUser(&item, operation->items + index, sizeof(item));
		if (result != 0)
			goto restorePermission;
		result = sceKernelStrncpyFromUser(filePath, (const char *)item.dataPath, 199);
		if (result < 0)
			goto restorePermission;
		result = appmgrValidateSaveDataRemoveItem(&item, filePath);
		if (result < 0)
			goto restorePermission;
		if (item.mode == 1)
			keepSlot = 1;
		memset(path, 0, sizeof(path));
		memset(resolvedPath, 0, sizeof(resolvedPath));
		snprintf(path, sizeof(path), "%s%s", mountPoint, filePath);
		appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
		result = appmgrRemoveSaveDataPath(resolvedPath, item.mode, &entryCount);
		if (result < 0)
			goto restorePermission;
		if (!changed) {
			storage = NULL;
			if (sceKernelGetRemoteKPLS(0,
				g_appmgrAppInfoCacheKey, &storage, 0) >= 0 && storage) {
				info = storage;
				info->saveDataFlags |= 2;
				if (sceRtcGetCurrentClock(&clockStat.st_mtime, 0) >= 0 &&
				    appmgrResolvePath(mountPoint, 0, mountPath, sizeof(mountPath)) >= 0)
					sceIoChstat(mountPath, &clockStat, 32);
			}
		}
		changed = 1;
		removedBytes += entryCount * clusterSize;
	}
	appmgrAccumulateSaveDataWriteSize(removedBytes >> 10);
	result = 0;
	if (!slotChanged)
		goto restorePermission;
	if (!keepSlot) {
		result = appmgrDeleteSaveDataSlot(operation->slotId, mountPoint);
	} else if (!operation->slotParam || operation->slotId == (unsigned int)-1) {
		result = appmgrSetSaveDataSlotStatus(operation->slotId, 0, mountPoint);
	} else {
		mappedPage = NULL;
		mappedSize = 0;
		mappedOffset = 0;
		mapping = sceKernelUserMap("SceAppMgrSaveDataSlotParam", 1,
			operation->slotParam, 1024, &mappedPage, &mappedSize, &mappedOffset);
		if (mapping < 0) {
			result = mapping;
			goto restorePermission;
		}
		result = appmgrOverwriteSaveDataSlot(operation->slotId,
			(SceAppMgrSaveDataSlotParam *)((char *)mappedPage + mappedOffset),
			0, mountPoint);
		sceKernelUserUnmap(mapping, operation->slotParam, 1024);
	}
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_EBFE1BE2(SceAppMgrSaveDataDataDelete *operation)
{
	return appmgrSaveDataDataRemove(operation, 0);
}

int SceAppMgrForDriver_E104C37E(SceAppMgrSaveDataQuota *quota)
{
	char path[128];
	char resolvedPath[292];
	char mountDevice[32] = {0};
	const char *mountPoint;
	SceUInt32 syscallState;
	SceUInt32 quotaBytes;
	SceUInt32 usedBytes;
	int permission;
	int setting;
	int result;

	syscallState = sceSyscallEnter();
	if (!quota || quota->size != sizeof(*quota)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	mountPoint = (const char *)quota->mountPoint.data;
	result = appmgrValidateSaveDataMountPoint(mountPoint, 0);
	if (result < 0)
		goto leaveSyscall;
	SceKernelSuspendForDriver_4DF40893(0);
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto unlockPower;
	permission = sceKernelSetThreadAccessLevel(128);
	memset(path, 0, sizeof(path));
	memset(resolvedPath, 0, sizeof(resolvedPath));
	snprintf(path, sizeof(path), "%s%s", mountPoint, "sce_sys");
	appmgrResolvePath(path, 0, resolvedPath, sizeof(resolvedPath));
	appmgrExtractSaveDataDeviceName(resolvedPath, mountDevice, sizeof(mountDevice));
	quota->quotaSizeKiB = 0;
	quota->usedSizeKiB = 0;
	quotaBytes = 0;
	usedBytes = 0;
	if (strncmp(mountDevice, "host0:", 6) != 0) {
		char partition[32] = {0};

#if FW_IS_400
		__memcpy_chk(partition, mountDevice, strnlen(mountDevice, sizeof(mountDevice)) - 2,
			     sizeof(partition));
#else
		memcpy(partition, mountDevice, strnlen(mountDevice, sizeof(mountDevice)) - 2);
#endif
		result = ScePfsMgrForKernel_27FB7618(partition, &quotaBytes, &usedBytes);
		if (result == 0) {
			quota->quotaSizeKiB = quotaBytes >> 10;
			quota->usedSizeKiB = usedBytes >> 10;
			goto checkFull;
		}
		if (result != SCE_ERROR_ERRNO_EUNSUP)
			goto restorePermission;
	}
	result = SceAppMgrForDriver_12CE29F7(0, 11, (int *)&quotaBytes);
	if (result != 0)
		goto restorePermission;
	quota->quotaSizeKiB = quotaBytes;
checkFull:
	if (!SceSblAIMgrForDriver_D78B04A2() &&
	    sceRegMgrSystemParamGetInt(0x25CE9A, &setting) == 0 && setting == 1)
		quota->usedSizeKiB = quota->quotaSizeKiB;
	result = 0;
restorePermission:
	sceKernelSetThreadAccessLevel(permission);
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
unlockPower:
	SceKernelSuspendForDriver_2BB92967(0);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_E73C9516(const SceAppMgrSaveDataMountParam *param)
{
	SceAllocOpt option;
	SceUInt8 klicensee[16];
	char path[128];
	AppmgrSaveDataMount *mount;
	AppmgrSaveDataMount *entry;
	const char *titleId;
	const char *mountPoint;
	SceUInt32 syscallState;
	int result;

	syscallState = sceSyscallEnter();
	if (!param || param->size != sizeof(*param)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto leaveSyscall;
	titleId = param->titleId;
	mountPoint = (const char *)param->mountPoint.data;
	result = appmgrCheckSaveDataMount(titleId, mountPoint, g_appmgrSaveDataMountList);
	if (result != 0)
		goto unlock;
	memset(path, 0, sizeof(path));
	if (strncmp(mountPoint, "savedata0", 10) == 0 ||
	    strncmp(mountPoint, "savedata0:", 11) == 0)
		strncpy(path, "host0:savedata", sizeof(path) - 1);
	result = scePfsMount(path, "savedata", 0, klicensee, 0);
	if (result != 0)
		goto unlock;
	option.size = sizeof(option);
	option.align = 32;
	mount = sceKernelAllocHeapMemoryWithOption(g_appmgrSaveDataHeap, sizeof(*mount), &option);
	if (!mount) {
		scePfsUnmount("savedata");
		result = APPMGR_ERROR_NO_MEMORY;
		goto unlock;
	}
	memset(mount, 0, sizeof(*mount));
	strncpy(mount->titleId, titleId, 9);
	mount->processId = sceKernelGetProcessId();
	strncpy(mount->mountPoint, mountPoint, 15);
	mount->next = g_appmgrSaveDataMountList;
	g_appmgrSaveDataMountList = mount;
	for (entry = mount->next; entry; entry = entry->next)
		;
	result = 0;
unlock:
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}

int SceAppMgrForDriver_2B080268(const SceAppMgrSaveDataUmountParam *param)
{
	AppmgrSaveDataMount *mount;
	AppmgrSaveDataMount *previous;
	AppmgrSaveDataMount *entry;
	const char *mountPoint;
	SceUInt32 syscallState;
	SceUID processId;
	int result;

	syscallState = sceSyscallEnter();
	if (!param || param->size != sizeof(*param)) {
		result = APPMGR_ERROR_INVALID_ARGUMENT;
		goto leaveSyscall;
	}
	result = sceKernelLockMutex(g_appmgrSaveDataMutex, 1, NULL);
	if (result < 0)
		goto leaveSyscall;
	mountPoint = (const char *)param->mountPoint.data;
	result = appmgrFindSaveDataMount(mountPoint, g_appmgrSaveDataMountList);
	if (result != 0)
		goto unlock;
	result = scePfsUnmount("savedata");
	if (result != 0)
		goto unlock;
	mount = g_appmgrSaveDataMountList;
	processId = sceKernelGetProcessId();
	previous = NULL;
	for (; mount; previous = mount, mount = mount->next) {
		if (mount->processId == processId &&
		    strncmp(mountPoint, mount->mountPoint, 15) == 0) {
			if (previous)
				previous->next = mount->next;
			else
				g_appmgrSaveDataMountList = mount->next;
			sceKernelFreeHeapMemory(g_appmgrSaveDataHeap, mount);
			break;
		}
	}
	for (entry = g_appmgrSaveDataMountList; entry; entry = entry->next)
		;
unlock:
	sceKernelUnlockMutex(g_appmgrSaveDataMutex, 1);
leaveSyscall:
	sceSyscallLeave(syscallState);
	return result;
}
