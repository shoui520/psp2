/*
 * backup_restore_util.cpp: the engine's helpers (0x81007AC0-0x81008764): directory trees,
 * stage threads, the registry, the image key mode and the .psvmd metadata.
 */
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/threadmgr.h>
extern "C" {
#include <kernel/openpsid.h>
}
#include <ces/libces_ucs.h>
#include <modulemgr/module_info.h>
#include <regmgr/regmgr.h>
#include <system/system.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>

#include "backup_restore_internal.h"

#define BACKUP_THREAD_STACK_SIZE	0x2000
#define BACKUP_DIRECTORY_DEPTH_MAX	64
#define BACKUP_METADATA_BUFFER_SIZE	0x2000
#define BACKUP_KEY_ZERO			1
#define BACKUP_REGISTRY_MODE_DEFAULT	30
#define BACKUP_REGISTRY_MODE_ZERO_KEY	0

extern "C" int sceKernelGetSystemSwVersion(SceKernelSystemSwVersion *info);

/* what the .psvmd threads read and write through */
static char s_metadataBuffer[BACKUP_METADATA_BUFFER_SIZE];

int rmDir(const char *path)
{
	SceUID fds[BACKUP_DIRECTORY_DEPTH_MAX];
	SceIoDirent dirent;
	char work[SCE_IO_MAX_PATH_BUFFER_SIZE];
	SceUID fd;
	int depth;
	int ret;
	int i;

	if (sce_paf_strlen(path) >= sizeof(work)) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
	sce_paf_strncpy(work, path, sizeof(work));
	if (work[sce_paf_strlen(work) - 1] == '/')
		work[sce_paf_strlen(work) - 1] = '\0';
	fd = sceIoDopen(work);
	if (fd < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return fd;
	}
	depth = 0;
	fds[0] = fd;
	for (;;) {
		ret = sceIoDread(fd, &dirent);
		if (ret < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
		if (ret == 0) {
			/* the directory is empty now: remove it and go back up */
			ret = sceIoDclose(fd);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				goto out;
			}
			fds[depth] = -1;
			ret = sceIoRmdir(work);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				goto out;
			}
			if (depth == 0)
				goto out;
			*sce_paf_strrchr(work, '/') = '\0';
			depth--;
			fd = fds[depth];
			continue;
		}
		sce_paf_strncat(work, "/", sizeof(work) - sce_paf_strlen(work));
		sce_paf_strncat(work, dirent.d_name, sizeof(work) - sce_paf_strlen(work));
		if (SCE_STM_ISDIR(dirent.d_stat.st_mode)) {
			depth++;
			fd = sceIoDopen(work);
			fds[depth] = fd;
			if (fd < 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				return fd;
			}
		} else {
			ret = sceIoRemove(work);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				goto out;
			}
			*sce_paf_strrchr(work, '/') = '\0';
		}
	}
out:
	for (i = 0; i <= depth; i++) {
		if (fds[i] != -1) {
			sceIoClose(fds[i]);
			fds[i] = -1;
		}
	}
	return ret;
}

int mkDirs(const char *path)
{
	char dir[SCE_IO_MAX_PATH_BUFFER_SIZE];
	const char *p;
	const char *sep;
	int last;
	int ret;

	if (sce_paf_strlen(path) >= sizeof(dir)) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
	last = 0;
	for (p = path; ; p = sep + 1) {
		sep = sce_paf_strchr(p, '/');
		if (sep == NULL) {
			if (path[sce_paf_strlen(path) - 1] == '/' || last != 0)
				return 0;
			sep = path + sce_paf_strlen(path);
			last = 1;
		}
		sce_paf_strncpy(dir, path, sep - path);
		dir[sep - path] = '\0';
		ret = sceIoMkdir(dir, 06);
		if (ret != 0 && ret != SCE_ERROR_ERRNO_EEXIST) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
	}
}

/* "%04d %02d %02d: %02d %02d %02d" */
static void printTime(const SceDateTime *time)
{
	(void)time;
	sce_paf_printf_dummy();
}

/* st_mode=%#x(%#o), st_attr=%#x, st_size=%lld and the three time stamps */
void dumpStat(const SceIoStat *stat)
{
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	sce_paf_printf_dummy();
	printTime(&stat->st_ctime);
	sce_paf_printf_dummy();
	printTime(&stat->st_atime);
	sce_paf_printf_dummy();
	printTime(&stat->st_mtime);
}

int launchThread(const char *name, SceKernelThreadEntry entry, SceUID *thid, void *arg,
	int priorityOffset, int cpuAffinityMask)
{
	SceUID id;
	int ret;

	BACKUP_RESTORE_ASSERT(name != NULL && entry != NULL && thid != NULL && arg != NULL);
	*thid = -1;
	id = sceKernelCreateThread(name, entry, SCE_KERNEL_DEFAULT_PRIORITY_USER + priorityOffset,
		BACKUP_THREAD_STACK_SIZE, 0, cpuAffinityMask, NULL);
	if (id < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		*thid = id;
	}
	ret = sceKernelStartThread(id, sizeof(arg), &arg);
	if (ret < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		sceKernelDeleteThread(id);
		return ret;
	}
	*thid = id;
	return 0;
}

char *backupRestoreFindChar(char *s, int c)
{
	for (; *s != '\0'; s++) {
		if (*s == c)
			return s;
	}
	return NULL;
}

char *backupRestoreFindLastChar(char *s, int c)
{
	char *last = NULL;

	for (; *s != '\0'; s++) {
		if (*s == c)
			last = s;
	}
	return last;
}

int backupRestoreGetBackupKeyMode(int *mode)
{
	int ret;

	ret = sceRegMgrGetKeyInt("/CONFIG/SPECIFIC", "backup_key", mode);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		*mode = 0;
	}
	return 0;
}

int backupRestoreGetRegistryBackupMode(int *mode)
{
	int backupKey = 0;
	int value;
	int ret;

	ret = sceRegMgrGetKeyInt("/CONFIG/SPECIFIC", "backup_key", &backupKey);
	value = BACKUP_REGISTRY_MODE_DEFAULT;
	if (ret != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	else if (backupKey == BACKUP_KEY_ZERO)
		value = BACKUP_REGISTRY_MODE_ZERO_KEY;
	*mode = value;
	return 0;
}

/* copies the first maxChars characters of a UTF-8 string, or only the terminator when the
 * string is shorter or not valid UTF-8 */
int truncateUtf8(const char *src, char *dst, int maxChars)
{
	SceCesUcsContext context;
	uint32_t srcLen = 0;
	uint32_t dstLen = 0;
	uint32_t charSize;
	SceSize length;
	SceSize remaining;
	SceSize offset;
	SceSize size;
	int count;
	int ret;

	ret = sceCesUcsContextInit(&context);
	if (ret < 0)
		return ret;
	length = sce_paf_strlen(src);
	remaining = length;
	size = 0;
	if (length != 0) {
		offset = 0;
		count = 0;
		do {
			charSize = 0;
			if (sceCesUtf8CheckCode((const uint8_t *)src + offset, remaining, &charSize) != 0)
				break;
			count++;
			offset += charSize;
			remaining -= charSize;
			if (count == maxChars) {
				size = offset;
				break;
			}
		} while (length > offset);
	}
	ret = sceCesUtf8StrToCopyStr(&context, (const uint8_t *)src, size + 1, &srcLen,
		(uint8_t *)dst, size + 1, &dstLen);
	if (ret == SCE_CES_ERROR_SRC_BUFFER_END)
		ret = 0;
	return ret;
}

void backupRestoreReplaceControlChars(char *s, SceSize length, char replacement)
{
	SceSize i;

	for (i = 0; i < length; i++, s++) {
		if (*s >= 0 && *s < ' ')
			*s = replacement;
	}
}

/* whether path holds, in order, every string of one of the patterns */
int matchPatternList(BackupPatternList *list, const char *path)
{
	char work[SCE_IO_MAX_PATH_BUFFER_SIZE];
	BackupPattern *pattern;
	char *found;
	bool matched;
	int i;
	int j;

	sce_paf_strncpy(work, path, sizeof(work));
	for (i = 0; (pattern = list->items[i]) != NULL; i++) {
		matched = true;
		found = work;
		for (j = 0; pattern->items[j] != NULL; j++) {
			found = sce_paf_private_strtok(found, pattern->items[j]);
			if (found == NULL) {
				matched = false;
				break;
			}
		}
		if (matched)
			return 1;
	}
	return 0;
}

int checkWhiteList(BackupWhiteList *whiteList)
{
	(void)whiteList;
	return 0;
}

/* the target whose tree holds path */
int find(BackupWhiteList *whiteList, const char *path, BackupTarget **target)
{
	BackupTarget *entry;
	int i;

	BACKUP_RESTORE_ASSERT(target != NULL);
	*target = NULL;
	for (i = 0; whiteList->items[i] != NULL; i++) {
		entry = whiteList->items[i];
		if (sce_paf_strncmp(path, entry->getImagePath(), sce_paf_strlen(entry->getImagePath())) == 0) {
			*target = entry;
			break;
		}
	}
	return 0;
}

/* the .psvinf: its 8 bytes */
int backupRestoreWriteInf(SceSize argSize, void *argp)
{
	BackupKeyArg *arg = *(BackupKeyArg **)argp;
	Pipe *out = arg->out;
	int status;
	int ret;

	(void)argSize;
	ret = out->write2(arg->key, 8, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		status = out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret != 0 ? ret : status);
	return 0;
}

/* the additional .psvinf: the caller's data */
int backupRestoreWriteAdditionalInf(SceSize argSize, void *argp)
{
	BackupInfoArg *arg = *(BackupInfoArg **)argp;
	Pipe *out = arg->out;
	int status;
	int ret;

	(void)argSize;
	ret = out->write2(arg->data, arg->size, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		status = out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret != 0 ? ret : status);
	return 0;
}

int backupRestoreCreateAdditionalData(int type, const void *data, BackupAdditionalData **out)
{
	BACKUP_RESTORE_ASSERT(data != NULL && out != NULL);
	*out = NULL;
	if (type == BACKUP_METADATA_TYPE) {
		*out = new BackupAdditionalDataValue(data);
		if (*out == NULL) {
			BACKUP_RESTORE_PRINT_ERROR();
			return SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
		}
	} else {
		*out = new BackupAdditionalDataNone();
	}
	return 0;
}

BackupMetadata::BackupMetadata(bool checkModel)
{
	fwVersion = 0;
	magic = 0;
	type = 0;
	imageSize = 0;
	version = 0;
	totalSize = 0;
	additionalData = NULL;
	if (checkModel && paf::system::Model::GetType() == paf::system::Model::Type_Dolce)
		defaultMagic = BACKUP_METADATA_MAGIC_DOLCE;
	else
		defaultMagic = BACKUP_METADATA_MAGIC;
}

BackupMetadata::~BackupMetadata()
{
	if (additionalData != NULL) {
		delete additionalData;
		additionalData = NULL;
	}
}

int BackupMetadata::init(void)
{
	SceKernelSystemSwVersion swVersion;
	int ret;

	magic = defaultMagic;
	type = BACKUP_METADATA_TYPE;
	sce_paf_memset(&swVersion, 0, sizeof(swVersion));
	swVersion.size = sizeof(swVersion);
	ret = sceKernelGetSystemSwVersion(&swVersion);
	if (ret == 0) {
		fwVersion = (SceUInt64)swVersion.versionExtra << 32 | swVersion.version;
		ret = sceKernelGetOpenPsId(&psid);
	}
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		storageInfo[0] = 0;
		storageInfo[1] = 0;
		storageInfo[2] = 0;
		storageInfo[3] = 0;
	}
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	BACKUP_RESTORE_ASSERT(type == BACKUP_METADATA_TYPE);
	additionalData = new BackupAdditionalDataValue();
	return 0;
}

void BackupMetadata::setName(const char *name)
{
	this->name[0] = '\0';
	sce_paf_strncat(this->name, name, sizeof(this->name) - 1);
}

void BackupMetadata::setAdditionalValue(int value)
{
	additionalData->set(value);
}

int BackupMetadata::getAdditionalValue(void)
{
	return additionalData->get();
}

/* the .psvmd: the metadata object, or a file's contents */
int backupRestoreWriteMetadata(SceSize argSize, void *argp)
{
	BackupMetadataArg *arg = *(BackupMetadataArg **)argp;
	BackupMetadata *metadata = arg->metadata;
	Pipe *out = arg->pipe;
	const char *path = arg->path;
	int status;
	SceUID fd;
	int n;
	int ret = 0;

	(void)argSize;
	if (metadata != NULL) {
		ret = out->write2(metadata, BACKUP_METADATA_FILE_SIZE, NULL);
		if (ret == 0) {
			ret = metadata->additionalData->write(s_metadataBuffer, sizeof(s_metadataBuffer));
			if (ret == 0) {
				ret = out->write2(s_metadataBuffer, metadata->type == BACKUP_METADATA_TYPE ? 4 : 0, NULL);
				if (ret == 0)
					goto eof;
			}
		}
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		BACKUP_RESTORE_ASSERT(path != NULL);
		fd = sceIoOpen(path, BACKUP_O_PWLOCK | SCE_O_RDONLY, 0);
		if (fd < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = fd;
		} else {
			do {
				n = sceIoRead(fd, s_metadataBuffer, sizeof(s_metadataBuffer));
				if (n < 0)
					break;
				ret = out->write2(s_metadataBuffer, n, NULL);
			} while (ret == 0);
			BACKUP_RESTORE_PRINT_ERROR();
			status = sceIoClose(fd);
			if (status != 0)
				BACKUP_RESTORE_PRINT_ERROR();
		}
	}
	if (ret == 0) {
eof:
		status = out->setStatus(PIPE_STATUS_EOF, ret);
	} else {
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret != 0 ? ret : status);
	return 0;
}

/* a .psvmd back into the metadata object, or into a file */
int backupRestoreReadMetadata(SceSize argSize, void *argp)
{
	int status = 0;
	SceSize n;
	BackupMetadataArg *arg = *(BackupMetadataArg **)argp;
	BackupMetadata *metadata = arg->metadata;
	const char *path = arg->path;
	Pipe *in = arg->pipe;
	SceUID fd;
	int ret;

	(void)argSize;
	if (metadata == NULL) {
		BACKUP_RESTORE_ASSERT(path != NULL);
		fd = sceIoOpen(path, BACKUP_O_PWLOCK | SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 06);
		if (fd < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = fd;
			goto fail;
		}
		for (;;) {
			ret = in->read2(s_metadataBuffer, sizeof(s_metadataBuffer), &n);
			if (ret != 0)
				goto print;
			if (n == 0)
				break;
			ret = sceIoWrite(fd, s_metadataBuffer, n);
			if (ret < 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				break;
			}
		}
		sceIoClose(fd);
		goto fail;
	}
	ret = in->read2(metadata, BACKUP_METADATA_FILE_SIZE, &n);
	if (ret != 0)
		goto print;
	ret = in->read2(s_metadataBuffer, metadata->type == BACKUP_METADATA_TYPE ? 4 : 0, &n);
	if (ret != 0)
		goto print;
	ret = backupRestoreCreateAdditionalData(metadata->type, s_metadataBuffer, &metadata->additionalData);
	if (ret == 0)
		goto out;
print:
	BACKUP_RESTORE_PRINT_ERROR();
fail:
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			status = in->setStatus(PIPE_STATUS_CLOSED, ret);
	}
out:
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret != 0 ? ret : status);
	return 0;
}

/* the white lists: what a system backup covers */
#define BACKUP_TARGET(path)	{ path, path, NULL, 0, NULL, NULL, 1, NULL, NULL, NULL, NULL }

static BackupTarget s_registry = { "ur0:tmp/registry", NULL, NULL, 0, NULL, NULL, 1,
	backupRegistryBefore, backupRegistryFinal, restoreRegistryBefore, restoreRegistryFinal };
static BackupTarget s_contacts = BACKUP_TARGET("ur0:contacts");
static BackupTarget s_ur0Email = BACKUP_TARGET("ur0:email");
static BackupTarget s_ime = BACKUP_TARGET("ur0:ime");
static BackupTarget s_liblocation = BACKUP_TARGET("ur0:liblocation");

static const char *s_emuListSkip[] = { "title_list.bin", NULL };
static BackupPattern s_emuListSkipPattern(s_emuListSkip);
static BackupPattern *s_emuListSkipPatterns[] = { &s_emuListSkipPattern, NULL };
static BackupPatternList s_emuListSkipList(s_emuListSkipPatterns);
static BackupTarget s_emuList = { "ur0:emu_list", "ur0:emu_list", NULL, 0, &s_emuListSkipList, NULL, 1,
	NULL, NULL, NULL, NULL };

static const char *s_ur0ShellSkip[] = { "whats_new", NULL };
static BackupPattern s_ur0ShellSkipPattern(s_ur0ShellSkip);
static BackupPattern *s_ur0ShellSkipPatterns[] = { &s_ur0ShellSkipPattern, NULL };
static BackupPatternList s_ur0ShellSkipList(s_ur0ShellSkipPatterns);
static BackupTarget s_ur0Shell = { "ur0:shell", "ur0:shell", NULL, 0, &s_ur0ShellSkipList, NULL, 1,
	NULL, NULL, NULL, restoreShellFinal };
static BackupTarget s_ur0Appmeta = BACKUP_TARGET("ur0:appmeta");

static const char *s_ur0UserSkipSavedata[] = { "savedata/NPXS10012", NULL };
static const char *s_ur0UserSkipTrophy[] = { "trophy", NULL };
static const char *s_ur0UserSkipPsnfriend[] = { "psnfriend", NULL };
static const char *s_ur0UserSkipPsnmsg[] = { "psnmsg", NULL };
static const char *s_ur0UserSkipGrpmsg[] = { "grpmsg", NULL };
static const char *s_ur0UserSkipNp[] = { "np", NULL };
static const char *s_ur0UserSkipPodl[] = { "podl", NULL };
static const char *s_ur0UserSkipPlaylog[] = { "shell/playlog", NULL };
static const char *s_ur0UserSkipRemoteDownload[] = { "remotedownload/status.dat", NULL };
static BackupPattern s_ur0UserSkipSavedataPattern(s_ur0UserSkipSavedata);
static BackupPattern s_ur0UserSkipTrophyPattern(s_ur0UserSkipTrophy);
static BackupPattern s_ur0UserSkipPsnfriendPattern(s_ur0UserSkipPsnfriend);
static BackupPattern s_ur0UserSkipPsnmsgPattern(s_ur0UserSkipPsnmsg);
static BackupPattern s_ur0UserSkipGrpmsgPattern(s_ur0UserSkipGrpmsg);
static BackupPattern s_ur0UserSkipNpPattern(s_ur0UserSkipNp);
static BackupPattern s_ur0UserSkipPodlPattern(s_ur0UserSkipPodl);
static BackupPattern s_ur0UserSkipPlaylogPattern(s_ur0UserSkipPlaylog);
static BackupPattern s_ur0UserSkipRemoteDownloadPattern(s_ur0UserSkipRemoteDownload);
static BackupPattern *s_ur0UserSkipPatterns[] = {
	&s_ur0UserSkipSavedataPattern, &s_ur0UserSkipTrophyPattern, &s_ur0UserSkipPsnfriendPattern,
	&s_ur0UserSkipPsnmsgPattern, &s_ur0UserSkipGrpmsgPattern, &s_ur0UserSkipNpPattern,
	&s_ur0UserSkipPodlPattern, &s_ur0UserSkipPlaylogPattern, &s_ur0UserSkipRemoteDownloadPattern,
	NULL
};
static BackupPatternList s_ur0UserSkipList(s_ur0UserSkipPatterns);
static BackupTarget s_ur0User = { "ur0:user", "ur0:user", NULL, 0, &s_ur0UserSkipList, NULL, 1,
	NULL, NULL, NULL, NULL };
static BackupTarget s_game = BACKUP_TARGET("ur0:game");
static BackupTarget s_iconLayout = BACKUP_TARGET("ux0:iconlayout.ini");
static BackupTarget s_book = BACKUP_TARGET("ux0:book");

static const char *s_pictureSkip[] = { "temp", NULL };
static BackupPattern s_pictureSkipPattern(s_pictureSkip);
static BackupPattern *s_pictureSkipPatterns[] = { &s_pictureSkipPattern, NULL };
static BackupPatternList s_pictureSkipList(s_pictureSkipPatterns);
static BackupTarget s_picture = { "ux0:picture", "ux0:picture", NULL, 0, &s_pictureSkipList, NULL, 1,
	NULL, NULL, NULL, NULL };
static BackupTarget s_video = BACKUP_TARGET("ux0:video");
static BackupTarget s_mlnRoot = BACKUP_TARGET("ux0:MLN_ROOT");
static BackupTarget s_music = BACKUP_TARGET("ux0:music");
static BackupTarget s_ux0Email = BACKUP_TARGET("ux0:email");
static BackupTarget s_mms = BACKUP_TARGET("ux0:mms");
static BackupTarget s_mtp = BACKUP_TARGET("ux0:mtp");
static BackupTarget s_contentManager = BACKUP_TARGET("ux0:content_manager");
static BackupTarget s_ux0Appmeta = BACKUP_TARGET("ux0:appmeta");
static BackupTarget s_app = BACKUP_TARGET("ux0:app");
static BackupTarget s_patch = BACKUP_TARGET("ux0:patch");
static BackupTarget s_addcont = BACKUP_TARGET("ux0:addcont");

static const char *s_ux0UserSkipTrophy[] = { "ux0:user", "trophy", NULL };
static const char *s_ux0UserSkipSavedataPlus[] = { "ux0:user", "savedata_plus", NULL };
static BackupPattern s_ux0UserSkipTrophyPattern(s_ux0UserSkipTrophy);
static BackupPattern s_ux0UserSkipSavedataPlusPattern(s_ux0UserSkipSavedataPlus);
static BackupPattern *s_ux0UserSkipPatterns[] = {
	&s_ux0UserSkipTrophyPattern, &s_ux0UserSkipSavedataPlusPattern, NULL
};
static BackupPatternList s_ux0UserSkipList(s_ux0UserSkipPatterns);
static BackupTarget s_ux0User = { "ux0:user", "ux0:user", NULL, 0, &s_ux0UserSkipList, NULL, 1,
	NULL, NULL, NULL, NULL };
static BackupTarget s_license = BACKUP_TARGET("ux0:license");
static BackupTarget s_pspemu = BACKUP_TARGET("ux0:pspemu");
static BackupTarget s_psm = BACKUP_TARGET("ux0:psm");
static BackupTarget s_calendar = BACKUP_TARGET("ux0:calendar");
static BackupTarget s_ps1emu = BACKUP_TARGET("ux0:ps1emu");
static BackupTarget s_theme = BACKUP_TARGET("ux0:theme");

static BackupTarget *s_whiteListTargets[] = {
	&s_registry, &s_contacts, &s_ur0Email, &s_ime, &s_liblocation, &s_emuList, &s_ur0Shell,
	&s_ur0Appmeta, &s_ur0User, &s_game, &s_iconLayout, &s_book, &s_picture, &s_video, &s_mlnRoot,
	&s_music, &s_ux0Email, &s_mms, &s_mtp, &s_contentManager, &s_ux0Appmeta, &s_app, &s_patch,
	&s_addcont, &s_ux0User, &s_license, &s_pspemu, &s_psm, &s_calendar, &s_ps1emu, &s_theme,
	NULL
};

/* IDU (demo unit) consoles also keep the update data and ux0:shell */
static BackupTarget s_update = BACKUP_TARGET("ux0:data/PSP2/UPDATE");
static BackupTarget s_ux0Shell = BACKUP_TARGET("ux0:shell");

static BackupTarget *s_whiteListIduTargets[] = {
	&s_registry, &s_contacts, &s_ur0Email, &s_ime, &s_liblocation, &s_emuList, &s_ur0Shell,
	&s_ur0Appmeta, &s_ur0User, &s_game, &s_iconLayout, &s_book, &s_picture, &s_video, &s_mlnRoot,
	&s_music, &s_ux0Email, &s_mms, &s_mtp, &s_contentManager, &s_ux0Appmeta, &s_app, &s_patch,
	&s_addcont, &s_ux0User, &s_license, &s_pspemu, &s_psm, &s_calendar, &s_ps1emu, &s_theme,
	&s_update, &s_ux0Shell, NULL
};

BackupWhiteList g_whiteList(s_whiteListTargets);
BackupWhiteList g_whiteListIdu(s_whiteListIduTargets);
