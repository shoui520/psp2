/*
 * backup_restore_path.cpp: the image's key (the NP account ID) and file names (0x81002518-
 * 0x81002840), and on the devkit the restore from a host file system path (3.650.011-TOOL
 * 0x81002714-0x81003978). getNpAccountId is Sony's name (0.995's messages).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <kernel/regmgr.h>
#include <vshbridge.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

#include "backup_restore_internal.h"

/* the key: the NP account ID (zero in IDU mode, and always on the devkit) */
__attribute__((noinline)) int getNpAccountId(void *accountId)
{
	unsigned char *id = (unsigned char *)accountId;
#if !FW_TYPE_TOOL
	int ret;
	int i;
#endif

	BACKUP_RESTORE_ASSERT(accountId != NULL);
#if !FW_TYPE_TOOL
	if (vshSysconIsIduMode() != 0)
#endif
	{
		id[0] = 0;
		id[1] = 0;
		id[2] = 0;
		id[3] = 0;
		id[4] = 0;
		id[5] = 0;
		id[6] = 0;
		id[7] = 0;
		return 0;
	}
#if !FW_TYPE_TOOL
	ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", accountId, BACKUP_KEY_SIZE);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	for (i = 0; i < BACKUP_KEY_SIZE; i++) {
		if (id[i] != 0)
			return 0;
	}
	BACKUP_RESTORE_PRINT_ERROR();
	return 0;
#endif
}

#if FW_TYPE_TOOL
/* the savedata image's .psvinf */
void makeSavedataInfPath(char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, SAVEDATA_NAME, size - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", size - sce_paf_strlen(path));
	sce_paf_strncat(path, SAVEDATA_NAME ".psvinf", size - sce_paf_strlen(path));
}
#endif

void makeTmpMetadataPath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, "tmp", size - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", size - sce_paf_strlen(path));
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvmd", size - sce_paf_strlen(path));
}

void makeTmpImagePath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, "tmp", size - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", size - sce_paf_strlen(path));
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvimg", size - sce_paf_strlen(path));
}

void makeTmpInfPath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, "tmp", size - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", size - sce_paf_strlen(path));
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvinf", size - sce_paf_strlen(path));
}

void makeDirPath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
}

void makeMetadataPath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", size - sce_paf_strlen(path));
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvmd", size - sce_paf_strlen(path));
}

void makeImagePath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", size - sce_paf_strlen(path));
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvimg", size - sce_paf_strlen(path));
}

void makeInfPath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", size - sce_paf_strlen(path));
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvinf", size - sce_paf_strlen(path));
}

#if FW_TYPE_TOOL

/* the devkit's restore from a host file system path: <root>/<name>.psvmd and .psvimg */
static unsigned char s_hostKey[BACKUP_KEY_SIZE];
static float s_hostProgress;
static RestoreErrorList s_hostRestoreErrorList;

static void makeHostMetadataPath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvmd", size - sce_paf_strlen(path));
}

static void makeHostImagePath(const char *name, char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, name, size - sce_paf_strlen(path));
	sce_paf_strncat(path, ".psvimg", size - sce_paf_strlen(path));
}

static void makeHostSavedataInfPath(char *path, SceSize size)
{
	sce_paf_strncpy(path, "/", size);
	sce_paf_strncat(path, SAVEDATA_NAME ".psvinf", size - sce_paf_strlen(path));
}

/* the 8 bytes of root+path: the key */
static __attribute__((noinline)) int receiveKeyFromHostFs(void *key, const char *root, const char *path)
{
	int ret = 0;
	int stat = 0;
	SceUID receiveThread = 0;
	int status = 0;
	SceSize readSize;
	ReceiveHostFsArg receiveArg;
	Pipe *pipe;

	pipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (pipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	receiveArg.out = pipe;
	receiveArg.root = root;
	receiveArg.path = path;
	ret = launchThread("BackupRestoreReceiveHostFs", ReceiveHostFs, &receiveThread, &receiveArg, 0, 0);
	if (ret == 0) {
		stat = sceKernelWaitThreadEnd(receiveThread, &stat, NULL);
		if (stat != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			pipe->getStatus(&status, &ret);
			if (ret != 0)
				BACKUP_RESTORE_PRINT_ERROR();
			else
				pipe->read(key, BACKUP_KEY_SIZE, &readSize);
		}
	}
	if (receiveThread > 0) {
		stat = sceKernelDeleteThread(receiveThread);
		if (stat < 0)
			BACKUP_RESTORE_PRINT_ERROR();
		receiveThread = 0;
	}
	delete pipe;
	return ret;
}

/* the key of a savedata image on the host (zero when it has no .psvinf) */
static int readHostSavedataKey(void *key, const char *root)
{
	int ret;

	BACKUP_RESTORE_ASSERT(key != NULL);
	char path[sce_paf_strlen(".psvinf") + sce_paf_strlen(SAVEDATA_NAME) + sce_paf_strlen(SAVEDATA_NAME) + 3];

	makeHostSavedataInfPath(path, sizeof(path));
	ret = receiveKeyFromHostFs(key, root, path);
	if (ret != 0) {
		if (ret != SCE_BACKUP_RESTORE_ERROR_NOT_FOUND)
			return ret;
		getNpAccountId(key);
	}
	return 0;
}

/* the image: read, decrypt, decompress (unless it was not compressed) and restore the tree */
static int restoreImageFromHostFs(const char *root, char *path, BackupWhiteList *whiteList,
	BackupMetadata *metadata, const char *from, const char *to)
{
	SceInt64 maxFileSize;
	SceUID receiveThread = 0;
	SceUID decryptThread = 0;
	SceUID decompressThread = 0;
	SceUID restoreThread = 0;
	int ret;
	Pipe *receivePipe;
	Pipe *decryptPipe;
	Pipe *decompressPipe;
	Pipe *restoreIn;
	ReceiveHostFsArg receiveArg;
	CodecArg codecArg;
	CipherArg cipherArg;
	RestoreTreeArg restoreArg;

	maxFileSize = 0;
	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_RESTORE_IMAGE);
	g_backupRestoreState = BACKUP_RESTORE_STATE_RESTORE;
	ret = checkWhiteList(whiteList);
	if (ret != 0) {
		return ret;
	}
	ret = readHostSavedataKey(s_hostKey, root);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = sceIoDevctl("ux0:", 0x80000001, NULL, 0, &maxFileSize, sizeof(maxFileSize));
	if (ret != 0)
		maxFileSize = -1;
	receivePipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (receivePipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	decryptPipe = new Pipe(PIPE_SIZE, "pipe1", &ret);
	if (decryptPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	decompressPipe = new Pipe(PIPE_SIZE, "pipe2", &ret);
	if (decompressPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	receiveArg.out = receivePipe;
	receiveArg.root = root;
	receiveArg.path = path;
	ret = launchThread("BackupRestoreReceiveHostFs", ReceiveHostFs, &receiveThread, &receiveArg, 0, 0);
	if (ret == 0) {
		cipherArg.in = receivePipe;
		cipherArg.out = decryptPipe;
		cipherArg.key = s_hostKey;
		cipherArg.keySize = BACKUP_KEY_SIZE;
		cipherArg.iv = metadata->iv;
		ret = launchThread("BackupRestoreDecrypt", Decrypt, &decryptThread, &cipherArg, 0, 0);
		if (ret == 0) {
			codecArg.mode = metadata->getAdditionalValue();
			if (codecArg.mode == CODEC_MODE_NONE) {
				restoreIn = decryptPipe;
			} else {
				codecArg.in = decryptPipe;
				codecArg.out = decompressPipe;
				ret = launchThread("BackupRestoreDecomrepss", Decompress, &decompressThread, &codecArg, 0, 0);
				restoreIn = decompressPipe;
			}
			if (ret == 0) {
				restoreArg.whiteList = whiteList;
				restoreArg.psid = &metadata->psid;
				restoreArg.version = metadata->version;
				restoreArg.in = restoreIn;
				restoreArg.errorList = &s_hostRestoreErrorList;
				restoreArg.maxFileSize = maxFileSize;
				restoreArg.from = from;
				restoreArg.to = to;
				ret = launchThread("BackupRestoreRestoreTree", RestoreTree, &restoreThread, &restoreArg, 0, 0);
				if (ret == 0) {
					if (sceKernelWaitThreadEnd(receiveThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(decryptThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (decompressThread != 0 && sceKernelWaitThreadEnd(decompressThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(restoreThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
				}
			}
		}
	}
	DELETE_STAGE_THREAD(receiveThread);
	DELETE_STAGE_THREAD(decryptThread);
	DELETE_STAGE_THREAD(decompressThread);
	DELETE_STAGE_THREAD(restoreThread);
	delete receivePipe;
	delete decryptPipe;
	delete decompressPipe;
	g_backupRestoreState = BACKUP_RESTORE_STATE_RESTORE_DONE;
	return ret;
}

/* the .psvmd: read, decrypt, decompress and read the metadata */
static int restoreMetadataFromHostFs(const char *root, char *path, BackupMetadata *metadata,
	const char *metadataPath)
{
	SceUID receiveThread = 0;
	SceUID decryptThread = 0;
	SceUID decompressThread = 0;
	SceUID readThread = 0;
	int ret;
	Pipe *receivePipe;
	Pipe *decryptPipe;
	Pipe *decompressPipe;
	ReceiveHostFsArg receiveArg;
	CodecArg codecArg;
	BackupMetadataArg metadataArg;
	CipherArg cipherArg;

	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_RESTORE_METADATA);
	ret = readHostSavedataKey(s_hostKey, root);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	receivePipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (receivePipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	decryptPipe = new Pipe(PIPE_SIZE, "pipe1", &ret);
	if (decryptPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	decompressPipe = new Pipe(PIPE_SIZE, "pipe2", &ret);
	if (decompressPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	receiveArg.out = receivePipe;
	receiveArg.root = root;
	receiveArg.path = path;
	ret = launchThread("BackupRestoreReceiveHostFs", ReceiveHostFs, &receiveThread, &receiveArg, 0, 0);
	if (ret == 0) {
		cipherArg.in = receivePipe;
		cipherArg.out = decryptPipe;
		cipherArg.key = s_hostKey;
		cipherArg.keySize = BACKUP_KEY_SIZE;
		cipherArg.iv = NULL;
		ret = launchThread("BackupRestoreDecomrepss", Decrypt, &decryptThread, &cipherArg, 0, 0);
		if (ret == 0) {
			codecArg.mode = CODEC_MODE_ZLIB;
			codecArg.in = decryptPipe;
			codecArg.out = decompressPipe;
			ret = launchThread("BackupRestoreDecomrepss", Decompress, &decompressThread, &codecArg, 0, 0);
			if (ret == 0) {
				metadataArg.path = metadataPath;
				metadataArg.metadata = metadata;
				metadataArg.pipe = decompressPipe;
				ret = launchThread("BackupRestoreReadMetadata", backupRestoreReadMetadata, &readThread,
					&metadataArg, 0, 0);
				if (ret == 0) {
					if (sceKernelWaitThreadEnd(receiveThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(decryptThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(decompressThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(readThread, &ret, NULL) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
				}
			}
		}
	}
	DELETE_STAGE_THREAD(receiveThread);
	DELETE_STAGE_THREAD(decryptThread);
	DELETE_STAGE_THREAD(decompressThread);
	DELETE_STAGE_THREAD(readThread);
	delete receivePipe;
	delete decryptPipe;
	delete decompressPipe;
	return ret;
}

/* restores <name> from root (a host file system path) */
extern "C" int SceBackupRestore_9DD405DE(const char *root, const char *name, BackupWhiteList *whiteList,
	const char *from, const char *to, bool checkModel)
{
	BackupMetadata metadata(checkModel);
	SceIoStat stat;
	char path[BACKUP_PATH_MAX];
	char *fullPath;
	int ret;

	s_hostRestoreErrorList.clear();
	s_hostProgress = 0.0f;
	g_receivedSize = 0;
	g_backupRestoreFlags = 0;

	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_RESTORE);
	BackupRestoreCancelReset cancelReset;

	if (whiteList == NULL || name == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	if (sce_paf_strlen(name) > BACKUP_NAME_LEN_MAX) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
	makeHostMetadataPath(name, path, sizeof(path));
	ret = restoreMetadataFromHostFs(root, path, &metadata, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (metadata.magic == metadata.defaultMagic
	    && sce_paf_strncmp(name, metadata.name, sce_paf_strlen(metadata.name)) != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	makeHostImagePath(name, path, sizeof(path));
	fullPath = new char[HOST_FS_PATH_SIZE];
	if (fullPath != NULL)
		sce_paf_snprintf(fullPath, HOST_FS_PATH_SIZE, "%s%s", root, path);
	else
		BACKUP_RESTORE_PRINT_ERROR();
	ret = sceIoGetstat(fullPath, &stat);
	if (fullPath != NULL)
		delete[] fullPath;
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (stat.st_size != (SceOff)metadata.imageSize) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	g_receivedSize = 0;
	makeHostImagePath(name, path, sizeof(path));
	ret = restoreImageFromHostFs(root, path, whiteList, &metadata, from, to);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* cancels a restore from the host file system */
extern "C" int SceBackupRestore_FFA84AEE(void)
{
	g_cancelFlags |= BACKUP_RESTORE_CANCEL_MTP;
	BACKUP_RESTORE_PRINT_ERROR();
	return 0;
}

/* the image size <root>/<name>.psvmd records */
extern "C" int SceBackupRestore_341A830A(const char *root, const char *name, SceUInt64 *imageSize,
	bool checkModel)
{
	BackupMetadata metadata(checkModel);
	char path[BACKUP_PATH_MAX];
	int ret;

	s_hostRestoreErrorList.clear();
	g_backupRestoreFlags = 0;
	s_hostProgress = 0.0f;

	BackupRestoreFlag stage(0);	/* no stage of its own */
	g_receivedSize = 0;
	BackupRestoreCancelReset cancelReset;

	if (name == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	if (sce_paf_strlen(name) > BACKUP_NAME_LEN_MAX) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
	makeHostMetadataPath(name, path, sizeof(path));
	ret = restoreMetadataFromHostFs(root, path, &metadata, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (metadata.magic == metadata.defaultMagic
	    && sce_paf_strncmp(name, metadata.name, sce_paf_strlen(metadata.name)) != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	if (imageSize != NULL)
		*imageSize = metadata.imageSize;
	return 0;
}

/* the progress of a restore from the host file system */
extern "C" int SceBackupRestore_1D5DF024(float *progress)
{
	float value;

	if (!(g_backupRestoreFlags & BACKUP_RESTORE_FLAG_RESTORE)) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
	}
	if (g_backupRestoreFlags & BACKUP_RESTORE_FLAG_RESTORE_METADATA) {
		value = RESTORE_PROGRESS_START;
		sce_paf_printf_dummy();
	} else if ((g_backupRestoreFlags & BACKUP_RESTORE_FLAG_RESTORE_IMAGE) && g_receivedSize != 0
		   && g_totalSize != 0) {
		value = (float)g_receivedSize / (float)g_totalSize * (float)BACKUP_PROGRESS_MAX
			+ RESTORE_PROGRESS_START;
		sce_paf_printf_dummy();
	} else {
		value = s_hostProgress;
		sce_paf_printf_dummy();
	}
	if (progress != NULL)
		*progress = value;
	s_hostProgress = *progress;
	return 0;
}

#endif /* FW_TYPE_TOOL */
