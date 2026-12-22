/*
 * backup_restore.cpp: SceBackupRestore's entry points and its backup and restore engine
 * (0x81000000-0x81002518). A backup runs four stage threads (tar, compress, encrypt, send over
 * MTP) joined by pipes; a restore runs them the other way. The exports have no known names:
 * 0.995's BRBackup, BRRestore, BRGetSystemBackupImageList and BRGetProgressOfBackup are what
 * their messages call them.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/iofilemgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>
#include <std/string>

#include <kernel/appmgr_savedata.h>

#include "backup_restore_internal.h"

extern "C" {
#include "../../../../../paf/src/std/stdc++/atexit.h"

void *__dso_handle;
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}

#define BACKUP_INF_MAX		192	/* a .psvinf's text */
#define BACKUP_INF_NAME_MAX	64	/* in UTF-8 characters, when the text is too long */

volatile SceUInt32 g_backupRestoreFlags;
volatile SceUInt32 g_cancelFlags;
volatile SceUInt64 g_sentSize;
SceUInt64 g_backupTotalSize;
volatile SceUInt64 g_receivedSize;
SceUInt64 g_totalSize;
int g_backupRestoreState;

static unsigned char s_key[BACKUP_KEY_SIZE];
static float s_progress;
static RestoreErrorList s_restoreErrorList;

__attribute__((noinline))
static void backupRestoreModuleInit(void)
{
	void (**ctor)(void);

	__dso_handle = &__dso_handle;
	for (ctor = __start__Zpreinit_array; ctor < __stop__Zpreinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
	for (ctor = __start__Zinit_array; ctor < __stop__Zinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
}

__attribute__((noinline))
static void backupRestoreModuleTerm(void)
{
	__cxa_finalize(&__dso_handle);
}

extern "C" int module_start(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	backupRestoreModuleInit();
	return 0;
}

extern "C" int module_stop(SceSize arglen, const void *argp)
{
	(void)arglen;
	(void)argp;
	backupRestoreModuleTerm();
	return 0;
}

/* the image: tar, compress (unless codecMode is CODEC_MODE_NONE), encrypt and send */
static int backupImage(BackupWhiteList *whiteList, int parentId, char *path, int reserved,
	SceUInt64 totalSize, const SceUInt64 *key, bool *hasIoError, SceUInt64 *sentSize, void *iv,
	int codecMode, bool checkPfs)
{
	SceUID tarThread = 0;
	SceUID compressThread = 0;
	SceUID encryptThread = 0;
	SceUID sendThread = 0;
	int ret;
	Pipe *tarPipe;
	Pipe *compressPipe;
	Pipe *encryptPipe;
	Pipe *encryptIn;
	Pipe *encryptOut;
	TarTreeArg tarArg;
	CodecArg codecArg;
	SendOverMtpArg sendArg;
	CipherArg cipherArg;

	(void)reserved;
	BACKUP_RESTORE_ASSERT(whiteList != NULL);
	g_backupTotalSize = totalSize;
	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_BACKUP_IMAGE);
	g_backupRestoreState = BACKUP_RESTORE_STATE_BACKUP;
	if (path == NULL || hasIoError == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	*hasIoError = false;
	ret = checkWhiteList(whiteList);
	if (ret != 0) {
		return ret;
	}
	ret = getNpAccountId(s_key);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (key != NULL && *key != 0 && *key != (SceUInt64)-1)
		sce_paf_memcpy(s_key, key, BACKUP_KEY_SIZE);
	tarPipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (tarPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	compressPipe = new Pipe(PIPE_SIZE, "pipe1", &ret);
	if (compressPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	encryptPipe = new Pipe(PIPE_SIZE, "pipe2", &ret);
	if (encryptPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	tarArg.whiteList = whiteList;
	tarArg.out = tarPipe;
	tarArg.checkPfs = checkPfs;
	ret = launchThread("BackupRestoreTarTree", TarTree, &tarThread, &tarArg, 0, 0);
	if (ret == 0) {
		encryptIn = tarPipe;
		encryptOut = compressPipe;
		if (codecMode != CODEC_MODE_NONE) {
			codecArg.mode = codecMode;
			codecArg.in = tarPipe;
			codecArg.out = compressPipe;
			ret = launchThread("BackupRestoreCompress", Compress, &compressThread, &codecArg, 0, 0);
			encryptIn = compressPipe;
			encryptOut = encryptPipe;
		}
		if (ret == 0) {
			cipherArg.in = encryptIn;
			cipherArg.out = encryptOut;
			cipherArg.key = s_key;
			cipherArg.keySize = BACKUP_KEY_SIZE;
			cipherArg.iv = iv;
			ret = launchThread("BackupRestoreEncrypt", Encrypt, &encryptThread, &cipherArg, 0, 0);
			if (ret == 0) {
				sendArg.in = encryptOut;
				sendArg.parentId = parentId;
				sendArg.path = path;
				sendArg.sentSize = sentSize;
				ret = launchThread("BackupRestoreSendOverMtp", SendOverMtp, &sendThread, &sendArg, 0, 0);
				if (ret == 0) {
					if (sceKernelWaitThreadEnd(tarThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (compressThread != 0 && sceKernelWaitThreadEnd(compressThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(encryptThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(sendThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
				}
			}
		}
	}
	DELETE_STAGE_THREAD(tarThread);
	DELETE_STAGE_THREAD(compressThread);
	DELETE_STAGE_THREAD(encryptThread);
	DELETE_STAGE_THREAD(sendThread);
	delete tarPipe;
	delete compressPipe;
	delete encryptPipe;
	g_backupRestoreState = BACKUP_RESTORE_STATE_BACKUP_DONE;
	return ret;
}

/* the .psvmd: write the metadata, compress, encrypt and send */
static int backupMetadata(BackupMetadata *metadata, const char *metadataPath, int parentId, char *path,
	const SceUInt64 *key, bool *hasIoError)
{
	SceUID writeThread = 0;
	SceUID encryptThread = 0;
	SceUID compressThread = 0;
	SceUID sendThread = 0;
	int ret;
	Pipe *writePipe;
	Pipe *compressPipe;
	Pipe *encryptPipe;
	BackupMetadataArg metadataArg;
	CodecArg codecArg;
	SendOverMtpArg sendArg;
	CipherArg cipherArg;

	BACKUP_RESTORE_ASSERT(metadata != NULL);
	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_BACKUP_METADATA);
	if (path == NULL || hasIoError == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	*hasIoError = false;
	ret = getNpAccountId(s_key);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (key != NULL && *key != 0 && *key != (SceUInt64)-1)
		sce_paf_memcpy(s_key, key, BACKUP_KEY_SIZE);
	writePipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (writePipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	compressPipe = new Pipe(PIPE_SIZE, "pipe1", &ret);
	if (compressPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	encryptPipe = new Pipe(PIPE_SIZE, "pipe2", &ret);
	if (encryptPipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	metadataArg.path = metadataPath;
	metadataArg.metadata = metadata;
	metadataArg.pipe = writePipe;
	ret = launchThread("BackupRestoreTarTree", backupRestoreWriteMetadata, &writeThread, &metadataArg, 0, 0);
	if (ret == 0) {
		codecArg.mode = CODEC_MODE_ZLIB;
		codecArg.in = writePipe;
		codecArg.out = compressPipe;
		ret = launchThread("BackupRestoreCompress", Compress, &compressThread, &codecArg, 0, 0);
		if (ret == 0) {
			cipherArg.in = compressPipe;
			cipherArg.out = encryptPipe;
			cipherArg.key = s_key;
			cipherArg.keySize = BACKUP_KEY_SIZE;
			cipherArg.iv = NULL;
			ret = launchThread("BackupRestoreEncrypt", Encrypt, &encryptThread, &cipherArg, 0, 0);
			if (ret == 0) {
				sendArg.in = encryptPipe;
				sendArg.parentId = parentId;
				sendArg.path = path;
				sendArg.sentSize = NULL;
				ret = launchThread("BackupRestoreSendOverMtp", SendOverMtp, &sendThread, &sendArg, 0, 0);
				if (ret == 0) {
					if (sceKernelWaitThreadEnd(writeThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(encryptThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(compressThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
					else if (sceKernelWaitThreadEnd(sendThread, &ret, NULL) < 0)
						BACKUP_RESTORE_PRINT_ERROR();
				}
			}
		}
	}
	DELETE_STAGE_THREAD(writeThread);
	DELETE_STAGE_THREAD(encryptThread);
	DELETE_STAGE_THREAD(compressThread);
	DELETE_STAGE_THREAD(sendThread);
	delete writePipe;
	delete compressPipe;
	delete encryptPipe;
	return ret;
}

/* the additional .psvinf: the caller's text, sent as it is */
int backupAdditionalInf(int parentId, char *path, const char *inf, bool *hasIoError)
{
	SceUID writeThread = 0;
	SceUID sendThread = 0;
	int ret;
	Pipe *pipe;
	BackupInfoArg infoArg;
	SendOverMtpArg sendArg;

	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_BACKUP_INF);
	if (path == NULL || hasIoError == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	*hasIoError = false;
	pipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (pipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	infoArg.out = pipe;
	infoArg.data = inf;
	infoArg.size = sce_paf_strlen(inf);
	ret = launchThread("BackupRestoreWriteAdditionalInf", backupRestoreWriteAdditionalInf, &writeThread,
		&infoArg, 0, 0);
	if (ret == 0) {
		sendArg.in = pipe;
		sendArg.parentId = parentId;
		sendArg.path = path;
		sendArg.sentSize = NULL;
		ret = launchThread("BackupRestoreSendOverMtp", SendOverMtp, &sendThread, &sendArg, 0, 0);
		if (ret == 0) {
			if (sceKernelWaitThreadEnd(writeThread, &ret, NULL) < 0)
				BACKUP_RESTORE_PRINT_ERROR();
			else if (sceKernelWaitThreadEnd(sendThread, &ret, NULL) < 0)
				BACKUP_RESTORE_PRINT_ERROR();
		}
	}
	DELETE_STAGE_THREAD(writeThread);
	DELETE_STAGE_THREAD(sendThread);
	delete pipe;
	return ret;
}

/* the .psvinf of a savedata backup: its key */
int backupInf(int parentId, char *path, const SceUInt64 *key, bool *hasIoError)
{
	SceUID writeThread = 0;
	SceUID sendThread = 0;
	int ret;
	Pipe *pipe;
	BackupKeyArg keyArg;
	SendOverMtpArg sendArg;

	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_BACKUP_INF);
	if (path == NULL || hasIoError == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	*hasIoError = false;
	ret = getNpAccountId(s_key);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (key != NULL && *key != 0 && *key != (SceUInt64)-1)
		sce_paf_memcpy(s_key, key, BACKUP_KEY_SIZE);
	pipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (pipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	keyArg.out = pipe;
	keyArg.key = s_key;
	ret = launchThread("BackupRestoreWriteInf", backupRestoreWriteInf, &writeThread, &keyArg, 0, 0);
	if (ret == 0) {
		sendArg.in = pipe;
		sendArg.parentId = parentId;
		sendArg.path = path;
		sendArg.sentSize = NULL;
		ret = launchThread("BackupRestoreSendOverMtp", SendOverMtp, &sendThread, &sendArg, 0, 0);
		if (ret == 0) {
			if (sceKernelWaitThreadEnd(writeThread, &ret, NULL) < 0)
				BACKUP_RESTORE_PRINT_ERROR();
			else if (sceKernelWaitThreadEnd(sendThread, &ret, NULL) < 0)
				BACKUP_RESTORE_PRINT_ERROR();
		}
	}
	DELETE_STAGE_THREAD(writeThread);
	DELETE_STAGE_THREAD(sendThread);
	delete pipe;
	return ret;
}

/* BRBackup: backs a white list up to <name> on the host, through tmp */
extern "C" int SceBackupRestore_977D47A2(BackupWhiteList *whiteList, int parentId, const char *name, int reserved,
	SceUInt64 totalSize, const SceUInt64 *storageInfo, bool *hasIoError, const char *additionalInf,
	bool checkModel, bool checkPfs)
{
	BackupMetadata metadata(checkModel);
	SceUInt64 sentSize;
	unsigned char key[BACKUP_KEY_SIZE];
	char path[BACKUP_PATH_MAX];
	bool isSavedata;
	int ret;

	(void)reserved;
	g_backupRestoreFlags = 0;
	s_progress = 0.0f;

	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_BACKUP);
	BackupRestoreCancelReset cancelReset;

	if (whiteList == NULL || name == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	if (sce_paf_strlen(name) > BACKUP_NAME_LEN_MAX) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
	isSavedata = sce_paf_strcmp(name, SAVEDATA_NAME) == 0;
	sce_paf_memset(key, 0, sizeof(key));
#if FW_TYPE_TOOL
	/* the devkit keys a savedata image with its owner's account */
	if (isSavedata) {
		BackupTarget *target = whiteList->items[0];

		if (target != NULL && sceAppMgrGetSaveDataInfoForSpecialExport(target->path, key) != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			sce_paf_memset(key, 0, sizeof(key));
		}
	}
#endif
	ret = metadata.init();
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	makeDirPath(name, path, sizeof(path));
	ret = DeleteBackupImageOverMtp(parentId, path);
	if (ret != 0 && ret != SCE_BACKUP_RESTORE_ERROR_NOT_FOUND) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = DeleteBackupImageOverMtp(parentId, "tmp");
	if (ret != 0 && ret != SCE_BACKUP_RESTORE_ERROR_NOT_FOUND) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = CreateDirOverMtp(parentId, "tmp");
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	g_sentSize = 0;
	makeTmpImagePath(name, path, sizeof(path));
	ret = backupImage(whiteList, parentId, path, 1, totalSize,
		isSavedata ? (const SceUInt64 *)key : NULL, hasIoError, &sentSize, metadata.iv,
		CODEC_MODE_NONE, checkPfs);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		metadata.imageSize = sentSize;
		metadata.setName(name);
		metadata.version = TAR_FORMAT_VERSION_2;
		metadata.totalSize = g_sentSize;
		if (storageInfo != NULL) {
			metadata.storageInfo[0] = storageInfo[0];
			metadata.storageInfo[1] = storageInfo[1];
			metadata.storageInfo[2] = storageInfo[2];
			metadata.storageInfo[3] = storageInfo[3];
		}
		metadata.setAdditionalValue(1);
		makeTmpMetadataPath(name, path, sizeof(path));
		ret = backupMetadata(&metadata, NULL, parentId, path,
			isSavedata ? (const SceUInt64 *)key : NULL, hasIoError);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			if (additionalInf != NULL) {
				makeTmpInfPath(name, path, sizeof(path));
				ret = backupAdditionalInf(parentId, path, additionalInf, hasIoError);
				if (ret != 0)
					BACKUP_RESTORE_PRINT_ERROR();
			}
			if (ret == 0 && isSavedata) {
				makeTmpInfPath(name, path, sizeof(path));
				ret = backupInf(parentId, path, (const SceUInt64 *)key, hasIoError);
				if (ret != 0)
					BACKUP_RESTORE_PRINT_ERROR();
			}
			if (ret == 0) {
				ret = RenameOverMtp(parentId, "tmp", name);
				if (ret != 0)
					BACKUP_RESTORE_PRINT_ERROR();
			}
		}
	}
	if (ret != 0 && DeleteBackupImageOverMtp(parentId, "tmp") != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

#if FW_TYPE_TOOL
/* the 8 bytes of path on the host: the key */
static __attribute__((noinline)) int receiveKeyOverMtp(void *key, int parentId, char *path)
{
	int ret = 0;
	int stat = 0;
	SceUID receiveThread = 0;
	int status = 0;
	SceSize readSize;
	ReceiveOverMtpArg receiveArg;
	Pipe *pipe;

	pipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (pipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	receiveArg.out = pipe;
	receiveArg.parentId = parentId;
	receiveArg.path = path;
	ret = launchThread("BackupRestoreReceiveOverMtp", ReceiveOverMtp, &receiveThread, &receiveArg, 0, 0);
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

/* the key of the savedata image (zero when it has no .psvinf) */
static int readSavedataKey(void *key, int parentId)
{
	int ret;

	BACKUP_RESTORE_ASSERT(key != NULL);
	char path[sce_paf_strlen(".psvinf") + sce_paf_strlen(SAVEDATA_NAME) + sce_paf_strlen(SAVEDATA_NAME) + 3];

	makeSavedataInfPath(path, sizeof(path));
	ret = receiveKeyOverMtp(key, parentId, path);
	if (ret != 0) {
		if (ret != SCE_BACKUP_RESTORE_ERROR_NOT_FOUND)
			return ret;
		getNpAccountId(key);
	}
	return 0;
}
#endif

/* the image: receive, decrypt, decompress (unless it was not compressed) and restore the tree */
static int restoreImage(int parentId, char *path, BackupWhiteList *whiteList, BackupMetadata *metadata,
	const char *from, const char *to)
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
	ReceiveOverMtpArg receiveArg;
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
#if FW_TYPE_TOOL
	ret = readSavedataKey(s_key, parentId);
#else
	ret = getNpAccountId(s_key);
#endif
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
	receiveArg.parentId = parentId;
	receiveArg.path = path;
	ret = launchThread("BackupRestoreReceiveOverMtp", ReceiveOverMtp, &receiveThread, &receiveArg, 0, 0);
	if (ret == 0) {
		cipherArg.in = receivePipe;
		cipherArg.out = decryptPipe;
		cipherArg.key = s_key;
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
				restoreArg.errorList = &s_restoreErrorList;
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

/* the .psvmd: receive, decrypt, decompress and read the metadata */
static int restoreMetadata(int parentId, char *path, BackupMetadata *metadata, const char *metadataPath)
{
	SceUID receiveThread = 0;
	SceUID decryptThread = 0;
	SceUID decompressThread = 0;
	SceUID readThread = 0;
	int ret;
	Pipe *receivePipe;
	Pipe *decryptPipe;
	Pipe *decompressPipe;
	ReceiveOverMtpArg receiveArg;
	CodecArg codecArg;
	BackupMetadataArg metadataArg;
	CipherArg cipherArg;

	BackupRestoreFlag stage(BACKUP_RESTORE_FLAG_RESTORE_METADATA);
#if FW_TYPE_TOOL
	ret = readSavedataKey(s_key, parentId);
#else
	ret = getNpAccountId(s_key);
#endif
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
	receiveArg.parentId = parentId;
	receiveArg.path = path;
	ret = launchThread("BackupRestoreReceiveOverMtp", ReceiveOverMtp, &receiveThread, &receiveArg, 0, 0);
	if (ret == 0) {
		cipherArg.in = receivePipe;
		cipherArg.out = decryptPipe;
		cipherArg.key = s_key;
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

/* a .psvinf's text: the image's title (defaultName when there is no .psvinf) */
int restoreInf(int parentId, char *path, char *title, const char *defaultName)
{
	int ret = 0;
	int stat = 0;
	SceUID receiveThread = 0;
	int status = 0;
	SceSize readSize;
	ReceiveOverMtpArg receiveArg;
	Pipe *pipe;

	pipe = new Pipe(PIPE_SIZE, "pipe0", &ret);
	if (pipe == NULL || ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret != 0 ? ret : SCE_ERROR_ENOMEM;
	}
	receiveArg.out = pipe;
	receiveArg.parentId = parentId;
	receiveArg.path = path;
	ret = launchThread("BackupRestoreReceiveOverMtp", ReceiveOverMtp, &receiveThread, &receiveArg, 0, 0);
	if (ret == 0) {
		stat = sceKernelWaitThreadEnd(receiveThread, &stat, NULL);
		if (stat != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			pipe->getStatus(&status, &ret);
			if (ret != 0) {
				if (ret != SCE_BACKUP_RESTORE_ERROR_NOT_FOUND) {
					BACKUP_RESTORE_PRINT_ERROR();
				} else {
					sce_paf_strncpy(title, defaultName, sce_paf_strlen(defaultName));
					ret = 0;
				}
			} else {
				char inf[BACKUP_INF_MAX + 1] = { 0 };

				pipe->read(inf, BACKUP_INF_MAX, &readSize);
				if (sce_paf_strlen(inf) >= BACKUP_INF_MAX) {
					ret = truncateUtf8(inf, title, BACKUP_INF_NAME_MAX);
					if (ret != 0) {
						BACKUP_RESTORE_PRINT_ERROR();
						sce_paf_strncpy(title, inf, BACKUP_INF_MAX);
					}
				} else {
					sce_paf_strncpy(title, inf, BACKUP_INF_MAX);
				}
				backupRestoreReplaceControlChars(title, sce_paf_strlen(title), ' ');
			}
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

/* the restore error test file: "path,error" lines the restore reports as its errors */
static void loadRestoreErrorTest(void)
{
	const char *line;
	const char *end;
	SceSize size;

	if (g_restoreErrorTest == NULL)
		return;
	size = sce_paf_strlen(g_restoreErrorTest);
	if (size == 0)
		return;
	line = g_restoreErrorTest;
	for (;;) {
		end = sce_paf_private_strtok(line, "\r");
		if (end == NULL) {
			end = g_restoreErrorTest + size;
			if (line >= end)
				break;
		}
		{
			paf::string text(line, end - line);

			if (text.size() != 0 && text.at(0) != '#') {
				paf::string path = text.substr(0, text.find(",", 0, sce_paf_strlen(",")));
				paf::string error = text.substr(text.find(",", 0, sce_paf_strlen(",")) + 1, paf::string::npos);
				int errorCode = sce_paf_strtol(error.c_str(), NULL, 0);

				if (path.size() != 0 && error.size() != 0)
					s_restoreErrorList.add(path.c_str(), errorCode);
			}
			line = end + 1;
			if (end[1] == '\n')
				line = end + 2;
		}
	}
}

/* BRRestore: restores <name> from the host */
extern "C" int SceBackupRestore_8952E4A4(int parentId, const char *name, BackupWhiteList *whiteList,
	const char *from, const char *to, bool checkModel)
{
	BackupImageAttr attr;
	BackupMetadata metadata(checkModel);
	char path[BACKUP_PATH_MAX];
	int ret;

	s_restoreErrorList.clear();
	g_backupRestoreFlags = 0;
	s_progress = 0.0f;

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
	makeMetadataPath(name, path, sizeof(path));
	ret = restoreMetadata(parentId, path, &metadata, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (metadata.magic == metadata.defaultMagic
	    && sce_paf_strncmp(name, metadata.name, sce_paf_strlen(metadata.name)) != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	makeImagePath(name, path, sizeof(path));
	ret = GetBackupImageAttrOverMtp(parentId, path, &attr);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (attr.size != metadata.imageSize) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	g_receivedSize = 0;
	makeImagePath(name, path, sizeof(path));
	ret = restoreImage(parentId, path, whiteList, &metadata, from, to);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (checkModel)
		loadRestoreErrorTest();
	return 0;
}

/* BRGetSystemBackupImageList: the images under the host's root, with their metadata */
extern "C" int SceBackupRestore_1E7AC3F7(int parentId, BackupImageEntry **entries, int *num, bool checkModel)
{
	int count;
	BackupImageInfo *infos;
	BackupMetadata metadata(checkModel);
	char path[BACKUP_PATH_MAX];
	char infPath[BACKUP_PATH_MAX];
	BackupImageEntry *list;
	int found;
	int ret;
	int i;

	if (entries == NULL || num == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	infos = NULL;
	ret = GetSystemBackupImageListOverMtp(parentId, "/", &infos, &count);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	list = (BackupImageEntry *)sce_paf_malloc(sizeof(BackupImageEntry) * count);
	if (list == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_ERROR_ENOMEM;
	}
	sce_paf_memset(list, 0, sizeof(BackupImageEntry) * count);
	found = 0;
	for (i = 0; i < count; i++) {
		makeMetadataPath(infos[i].name, path, sizeof(path));
		ret = GetBackupImageAttrOverMtp(parentId, path, NULL);
		if (ret == SCE_BACKUP_RESTORE_ERROR_NOT_FOUND) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = 0;
			continue;
		}
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			break;
		}
		makeMetadataPath(infos[i].name, path, sizeof(path));
		ret = restoreMetadata(parentId, path, &metadata, NULL);
		if (ret != 0) {
			if (ret == SCE_BACKUP_RESTORE_ERROR_NOT_FOUND || ret == SCE_BACKUP_RESTORE_ERROR_MISMATCH) {
				BACKUP_RESTORE_PRINT_ERROR();
				ret = 0;
				continue;
			}
			BACKUP_RESTORE_PRINT_ERROR();
			break;
		}
		makeInfPath(infos[i].name, infPath, sizeof(infPath));
		if (restoreInf(parentId, infPath, list[found].title, infos[i].name) != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			sce_paf_strncpy(list[found].title, infos[i].name, sizeof(list[found].title));
		}
		if (metadata.magic == metadata.defaultMagic
		    && sce_paf_strncmp(infos[i].name, metadata.name, sce_paf_strlen(metadata.name)) == 0) {
			sce_paf_strncpy(list[found].name, infos[i].name, sizeof(list[found].name));
			list[found].imageSize = metadata.imageSize;
			list[found].fwVersion = metadata.fwVersion;
			list[found].totalSize = metadata.totalSize;
			list[found].storageInfo[0] = metadata.storageInfo[0];
			list[found].storageInfo[1] = metadata.storageInfo[1];
			list[found].storageInfo[2] = metadata.storageInfo[2];
			list[found].storageInfo[3] = metadata.storageInfo[3];
			list[found].updated = infos[i].updated;
			found++;
		}
	}
	if (infos != NULL) {
		sce_paf_free(infos);
		infos = NULL;
	}
	if (list != NULL && (ret != 0 || found == 0)) {
		sce_paf_free(list);
		list = NULL;
	}
	*entries = list;
	*num = found;
	return ret;
}

/* BRDeleteBackupImage */
extern "C" int SceBackupRestore_264B7CA1(int parentId, char *name)
{
	if (name == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	return DeleteBackupImageOverMtp(parentId, name);
}

/* BRGetSystemFreeSpace: the host's */
extern "C" int SceBackupRestore_1050BE90(SceUInt64 *freeSpace, int *available)
{
	bool hostAvailable;
	int ret;

	if (freeSpace == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	ret = GetSystemFreeSpaceOverMtp(freeSpace, &hostAvailable);
	if (available != NULL)
		*available = hostAvailable;
	return ret;
}

/* BRCancelBackup */
extern "C" int SceBackupRestore_156A9E66(void)
{
	if (!(g_backupRestoreFlags & BACKUP_RESTORE_FLAG_BACKUP)) {
		BACKUP_RESTORE_PRINT_ERROR();
		g_cancelFlags |= BACKUP_RESTORE_CANCEL_MTP;
		return SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
	}
	g_cancelFlags |= BACKUP_RESTORE_CANCEL_MTP;
	BACKUP_RESTORE_PRINT_ERROR();
	return 0;
}

/* BRCancelRestore */
extern "C" int SceBackupRestore_28A22272(void)
{
	g_cancelFlags |= BACKUP_RESTORE_CANCEL_MTP;
	BACKUP_RESTORE_PRINT_ERROR();
	return 0;
}

extern "C" int SceBackupRestore_A5FFD987(void)
{
	return 0;
}

extern "C" int SceBackupRestore_B5A23A25(void)
{
	return 0;
}

/* BRGetProgressOfBackup */
extern "C" int SceBackupRestore_89E6220D(float *progress)
{
	if (progress == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	*progress = 0.0f;
	if (!(g_backupRestoreFlags & BACKUP_RESTORE_FLAG_BACKUP)) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
	}
	if ((g_backupRestoreFlags & BACKUP_RESTORE_FLAG_BACKUP_IMAGE) && g_sentSize != 0 && g_backupTotalSize != 0) {
		float ratio = (float)g_sentSize / (float)g_backupTotalSize;

		*progress = ratio * BACKUP_PROGRESS_MAX;
	} else if (g_backupRestoreFlags & BACKUP_RESTORE_FLAG_BACKUP_METADATA) {
		*progress = (float)BACKUP_PROGRESS_MAX;
	} else {
		*progress = s_progress;
	}
	s_progress = *progress;
	return 0;
}

/* BRGetProgressOfRestore */
extern "C" int SceBackupRestore_FAE75E6C(float *progress)
{
	if (progress == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	*progress = 0.0f;
	if (!(g_backupRestoreFlags & BACKUP_RESTORE_FLAG_RESTORE)) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
	}
	if (g_backupRestoreFlags & BACKUP_RESTORE_FLAG_RESTORE_METADATA) {
		*progress = RESTORE_PROGRESS_START;
	} else if ((g_backupRestoreFlags & BACKUP_RESTORE_FLAG_RESTORE_IMAGE) && g_receivedSize != 0
		   && g_totalSize != 0) {
		float ratio = (float)g_receivedSize / (float)g_totalSize;

		*progress = ratio * BACKUP_PROGRESS_MAX + 0.01;
	} else {
		*progress = s_progress;
	}
	s_progress = *progress;
	return 0;
}

/* checks that <name>'s metadata and image agree */
int checkBackupImage(int parentId, const char *name, bool checkModel)
{
	BackupImageAttr attr;
	BackupMetadata metadata(checkModel);
	char path[BACKUP_PATH_MAX];
	int ret;

	g_backupRestoreFlags = 0;
	if (name == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_INVALID_ARG;
	}
	if (sce_paf_strlen(name) >= MTP_ENTRY_NAME_MAX) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
	makeMetadataPath(name, path, sizeof(path));
	ret = restoreMetadata(parentId, path, &metadata, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (metadata.magic == metadata.defaultMagic
	    && sce_paf_strncmp(name, metadata.name, sce_paf_strlen(metadata.name)) != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	makeImagePath(name, path, sizeof(path));
	ret = GetBackupImageAttrOverMtp(parentId, path, &attr);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (attr.size != metadata.imageSize) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	return 0;
}

/* the last backup's or restore's sizes */
int getStatus(BackupRestoreStatus *status)
{
	int ret = 0;
	paf::string state("");

	switch (g_backupRestoreState) {
	case BACKUP_RESTORE_STATE_INVALID:
		status->doneSize = (SceUInt64)-1;
		status->totalSize = (SceUInt64)-1;
		state = "status_invalid";
		ret = SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
		break;
	case BACKUP_RESTORE_STATE_BACKUP:
		status->doneSize = g_sentSize;
		status->totalSize = g_backupTotalSize;
		state = "status_backup";
		break;
	case BACKUP_RESTORE_STATE_RESTORE:
		status->doneSize = g_receivedSize;
		status->totalSize = g_totalSize;
		state = "status_restore";
		break;
	case BACKUP_RESTORE_STATE_BACKUP_DONE:
		status->doneSize = g_backupTotalSize;
		status->totalSize = g_backupTotalSize;
		state = "status_backup_done";
		ret = SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
		break;
	case BACKUP_RESTORE_STATE_RESTORE_DONE:
		status->doneSize = g_totalSize;
		status->totalSize = g_totalSize;
		state = "status_restore_done";
		ret = SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
		break;
	}
	BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

int resetCancel(void)
{
	g_cancelFlags = 0;
	BACKUP_RESTORE_PRINT_ERROR();
	return 0;
}

/* the paths the last restore could not write */
extern "C" paf::vector<RestoreError> *SceBackupRestore_44EF1A4D(void)
{
	return s_restoreErrorList.errors;
}

extern "C" void SceBackupRestore_E4AB4572(void)
{
	s_restoreErrorList.clear();
}
