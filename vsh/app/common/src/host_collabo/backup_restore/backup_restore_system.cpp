/*
 * backup_restore_system.cpp: the system backup and restore (0x81002840-0x81003284): the image of
 * ur0: and ux0: on the host's folder 6 (0.995's BRSystemBackup and BRSystemRestore) and the free
 * space. getUsedSpaceUr0Ux0 is Sony's name (0.995's messages).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <regmgr/regmgr.h>
#include <vshbridge/vshbridge.h>
#include <shell_svc/shell_util.h>
#include <format_partition.h>
extern "C" {
#include <fsutil/fs_util.h>
}
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <dir/dir.h>
#include <file/localfile.h>

#include "backup_restore_internal.h"

#define SYSTEM_BACKUP_PARENT_ID		6	/* the host's system backup folder */
#define UX0_RESERVED_SIZE		0x2000000
#define RESTORE_ERROR_TEST_SIZE_MAX	0x100000
#define SHELL_EVENT_PENDING		((int)0xCAFEBABE)
#define SHELL_EVENT_LOCK		1
#define SHELL_LOCK_MC			0x60	/* memory card insertion and removal */
#define SHELL_POLL_INTERVAL		100000
#define MOUNT_EVENT_TIMEOUT		4000000
#define SDSTOR_DEVCTL_DETACH		4
#define SDSTOR_DEVCTL_ATTACH		5
#define NVS_SYSTEM_FLAGS		5
#define NVS_SYSTEM_FLAG_MC_LP		0x1
#define PARTITION_UR0			7
#define PARTITION_UX0			8
#define MOUNT_ID_UR0			0x600
#define MOUNT_ID_UX0			0x800
#define SCE_ERROR_ENOENT		0x80010002
#define SCE_SHELL_UTIL_ERROR_ALREADY	0x80101802
#define SCE_PAF_ERROR_DIR_END		0x80AF5902

extern BackupWhiteList g_whiteList;
extern BackupWhiteList g_whiteListIdu;

/* what ur0: and ux0: use (ux0:'s reserved space counted out) */
static int getUsedSpaceUr0Ux0(SceUInt64 *usedSize, SceUInt64 *ux0UsedSize, SceUInt64 *ur0UsedSize)
{
	SceUInt64 maxSize;
	SceUInt64 freeSize;
	SceUInt64 ur0Used;
	SceUInt64 ux0Used;
	int ret;

	BACKUP_RESTORE_ASSERT(usedSize != NULL);
	*usedSize = 0;
	ret = sceFsUtilGetDevInfo("ur0:", &maxSize, &freeSize);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ur0Used = maxSize - freeSize;
	if (ur0UsedSize != NULL)
		*ur0UsedSize = ur0Used;
	ret = sceFsUtilGetDevInfo("ux0:", &maxSize, &freeSize);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (freeSize > UX0_RESERVED_SIZE)
		freeSize += UX0_RESERVED_SIZE;
	ux0Used = maxSize - freeSize;
	if (ux0UsedSize != NULL)
		*ux0UsedSize = ux0Used;
	*usedSize = ur0Used + ux0Used;
	return 0;
}

/* BRSystemBackup */
extern "C" int SceBackupRestore_ABEA73FF(const char *name, bool *hasIoError, const char *additionalInf)
{
	SceUInt64 usedSize;
	SceUInt64 storageInfo[4] = {0};
	BackupWhiteList *whiteList;
	int ret;

	g_backupRestoreState = BACKUP_RESTORE_STATE_INVALID;
	ret = getUsedSpaceUr0Ux0(&usedSize, &storageInfo[0], &storageInfo[1]);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	whiteList = &g_whiteList;
	if (vshSysconIsIduMode() != 0)
		whiteList = &g_whiteListIdu;
	ret = SceBackupRestore_977D47A2(whiteList, SYSTEM_BACKUP_PARENT_ID, name, 1, usedSize, storageInfo,
		hasIoError, additionalInf, true, false);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* the restore error test file, from the host or ux0: */
void readRestoreErrorTest(paf::string *text)
{
	SceIoStat stat;
	const char *path;
	SceUID fd;
	char *buf;

	path = "host0:mtp/restore_err_test.txt";
	if (sceIoGetstat(path, &stat) < 0) {
		path = "ux0:data/mtp/restore_err_test.txt";
		if (sceIoGetstat(path, &stat) < 0)
			return;
	}
	fd = sceIoOpen(path, SCE_O_RDONLY, 4);
	if (fd < 0)
		return;
	if (stat.st_size <= RESTORE_ERROR_TEST_SIZE_MAX) {
		SceSize size = (SceSize)stat.st_size;

		buf = (char *)sce_paf_malloc(size + 1);
		if (buf != NULL) {
			sce_paf_memset(buf, 0, size + 1);
			if (sceIoRead(fd, buf, size) >= 0)
				*text = buf;
			sce_paf_free(buf);
		}
	}
	sceIoClose(fd);
}

static void shellEventHandler(int result, int event, int param, void *userData)
{
	(void)param;
	if (event == SHELL_EVENT_LOCK) {
		*(int *)userData = result;
		sceShellUtilRegisterEventHandler(NULL, NULL);
	} else {
		BACKUP_RESTORE_PRINT_ERROR();
	}
}

/* formats ux0: with the memory card locked, then re-attaches a memory card in LP mode */
int formatUx0(void)
{
	int result;
	unsigned char nvsFlags;
	SceUInt32 timeout;
	SceUInt32 pattern;
	SceUID event;
	const char *device;
	int ret;

	ret = sceShellUtilInitEvents(0);
	if (ret == (int)SCE_SHELL_UTIL_ERROR_ALREADY) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			result = SHELL_EVENT_PENDING;
			sceShellUtilRegisterEventHandler(shellEventHandler, &result);
			ret = sceShellUtilLock(SHELL_LOCK_MC);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
			} else {
				while (result == SHELL_EVENT_PENDING)
					sceKernelDelayThread(SHELL_POLL_INTERVAL);
				if (result != 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					ret = result;
				}
			}
		}
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
	}
	if (vshSysconIsIduMode() != 0)
		ret = vshFormatPartition(PARTITION_UX0, 3);
	else
		ret = vshFormatPartition(PARTITION_UX0, 0);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = vshSblSsGetNvsData(NVS_SYSTEM_FLAGS, &nvsFlags, sizeof(nvsFlags));
	if (ret < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (!(nvsFlags & NVS_SYSTEM_FLAG_MC_LP))
		return 0;
	timeout = MOUNT_EVENT_TIMEOUT;
	event = vshIoCreateMountEvent(0x800, 0x301);
	if (event < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = event;
	} else {
		device = sce_paf_strchr("sdstor0:xmc-lp-ign-entire", ':') + 1;
		ret = sceIoDevctl("sdstor0:", SDSTOR_DEVCTL_DETACH, device, sce_paf_strlen(device) + 1, NULL, 0);
		if (ret < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			ret = sceKernelWaitEvent(event, 0x200, &pattern, NULL, &timeout);
			if (ret < 0) {
				BACKUP_RESTORE_PRINT_ERROR();
			} else {
				ret = sceIoDevctl("sdstor0:", SDSTOR_DEVCTL_ATTACH, device, sce_paf_strlen(device) + 1, NULL, 0);
				if (ret < 0) {
					BACKUP_RESTORE_PRINT_ERROR();
				} else {
					ret = sceKernelWaitEvent(event, 0x100, &pattern, NULL, &timeout);
					if (ret < 0)
						BACKUP_RESTORE_PRINT_ERROR();
				}
			}
		}
		vshIoDeleteMountEvent(event);
	}
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

__attribute__((noinline))
int umountUr0Ux0(void)
{
	int ret;

	ret = vshIoUmount(MOUNT_ID_UR0, 0, 0, 0);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = vshIoUmount(MOUNT_ID_UR0, 1, 0, 0);
		if (ret < 0)
			goto error;
	}
	ret = vshIoUmount(MOUNT_ID_UX0, 0, 0, 0);
	if (ret == 0)
		return 0;
	BACKUP_RESTORE_PRINT_ERROR();
	ret = vshIoUmount(MOUNT_ID_UX0, 1, 0, 0);
	if (ret >= 0)
		return 0;
error:
	BACKUP_RESTORE_PRINT_ERROR();
	BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

/* formats ur0: and ux0: and mounts them again */
static int format(void)
{
	int ret;

	ret = umountUr0Ux0();
	if (ret == 0) {
		ret = vshFormatPartition(PARTITION_UR0, 0);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			if (ret == (int)SCE_ERROR_ENOENT)
				BACKUP_RESTORE_PRINT_ERROR();
		} else {
			ret = formatUx0();
			if (ret != 0)
				BACKUP_RESTORE_PRINT_ERROR();
		}
		if (ret == 0) {
			ret = vshIoMount(MOUNT_ID_UR0, NULL, 0, 0, 0, 0);
			if (ret >= 0) {
				ret = vshIoMount(MOUNT_ID_UX0, NULL, 0, 0, 0, 0);
				if (ret >= 0)
					return 0;
			}
			BACKUP_RESTORE_PRINT_ERROR();
			BACKUP_RESTORE_PRINT_ERROR();
			if (ret == 0)
				return 0;
		}
	}
	BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

/* BRSystemRestore */
extern "C" int SceBackupRestore_5FFEA932(const char *name)
{
	BackupWhiteList *whiteList;
	int ret;

	g_backupRestoreState = BACKUP_RESTORE_STATE_INVALID;
	ret = checkBackupImage(SYSTEM_BACKUP_PARENT_ID, name, true);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	paf::string errorTest;

	readRestoreErrorTest(&errorTest);
	g_restoreErrorTest = errorTest.size() != 0 ? errorTest.c_str() : NULL;
	ret = format();
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	whiteList = &g_whiteList;
	if (vshSysconIsIduMode() != 0)
		whiteList = &g_whiteListIdu;
	ret = SceBackupRestore_8952E4A4(SYSTEM_BACKUP_PARENT_ID, name, whiteList, NULL, NULL, true);
	if (ret != 0 && format() != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

/* BRGetSystemBackupImageList */
extern "C" int SceBackupRestore_480CCE41(BackupImageEntry **entries, int *num)
{
	return SceBackupRestore_1E7AC3F7(SYSTEM_BACKUP_PARENT_ID, entries, num, true);
}

extern "C" int SceBackupRestore_C6B3E0A0(char *name)
{
	return SceBackupRestore_264B7CA1(SYSTEM_BACKUP_PARENT_ID, name);
}

/* what the USB mass storage images in ux0:/umass/ take: they are not backed up */
static int getUmassImageSize(SceUInt64 *size)
{
	paf::Dir dir;
	paf::DirEnt entry;
	paf::string dirPath("ux0:/umass/");
	paf::string ext(".img");
	SceUInt64 total;
	int ret;

	BACKUP_RESTORE_ASSERT(size != NULL);
	*size = 0;
	ret = dir.Open(dirPath.c_str());
	if (ret != 0) {
		if (ret == (int)SCE_ERROR_ENOENT)
			return 0;
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	total = 0;
	for (;;) {
		ret = dir.Read(&entry);
		if (ret == (int)SCE_PAF_ERROR_DIR_END) {
			ret = 0;
			break;
		}
		if (ret < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			break;
		}
		if (entry.type == paf::DirEnt::Type_File) {
			paf::string::size_type pos = entry.name.rfind(ext.c_str(), paf::string::npos, ext.size());

			if (pos != paf::string::npos && pos != 0 && entry.name.substr(pos, paf::string::npos) == ext) {
				paf::string path;

				path = dirPath + entry.name;

				total += paf::LocalFile::GetFileSize(path.c_str());
			}
		}
	}
	dir.Close();
	*size = total;
	return ret;
}

/* BREstimateSizeOfSystemBackupImage */
extern "C" int SceBackupRestore_FA62A9BB(SceUInt64 *size)
{
	SceUInt64 umassSize;
	int ret;

	if (size == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	*size = 0;
	ret = getUsedSpaceUr0Ux0(size, NULL, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = getUmassImageSize(&umassSize);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	*size -= umassSize;
	return 0;
}

extern "C" int SceBackupRestore_9FDDEAFD(void)
{
	return SceBackupRestore_156A9E66();
}

extern "C" int SceBackupRestore_AFCD0DF5(void)
{
	return SceBackupRestore_28A22272();
}

extern "C" int SceBackupRestore_EEA2571C(float *progress)
{
	return SceBackupRestore_89E6220D(progress);
}

extern "C" int SceBackupRestore_76F062D2(float *progress)
{
	return SceBackupRestore_FAE75E6C(progress);
}

extern "C" int SceBackupRestore_1FE3E3FF(BackupRestoreStatus *status)
{
	return getStatus(status);
}

extern "C" int SceBackupRestore_4CFA46BB(void)
{
	return resetCancel();
}
