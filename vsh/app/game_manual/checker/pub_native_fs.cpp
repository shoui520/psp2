#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include "pub_fs.h"

#define NATIVE_DIR_MODE		(SCE_STM_RWU)
#define NATIVE_FILE_MODE	0x186

static inline void SetTime(PubTime *time, const SceDateTime &from)
{
	time->timezone = 0;
	time->year = from.year;
	time->month = from.month;
	time->day = from.day;
	time->hour = from.hour;
	time->minute = from.minute;
	time->second = from.second;
	time->centisecond = from.microsecond / 10000;
}

CFileSystem *CNativeFs::create(const char *root)
{
	return new CNativeFileSystem(root);
}

int CNativeFs::createDir(const char *path)
{
	int ret = -1;

	if (sceIoMkdir(path, 6) == 0)
		ret = 0;
	return ret;
}

bool CNativeFs::exists(const char *path, bool *isFile)
{
	SceIoStat stat;

	*isFile = false;
	if (sceIoGetstat(path, &stat) != 0)
		return false;
	if (stat.st_mode & 0x2000) {
		*isFile = true;
		return true;
	}
	if (stat.st_mode & 0x1000) {
		*isFile = false;
		return true;
	}
	return false;
}

CFile *CNativeFs::openFile(const char *path, bool mustExist)
{
	if (path == NULL)
		return NULL;

	int size = PubStrlen(path) + 1;
	char *root = new char[size];
	PubStrncpy(root, path, size);

	char *separator = PubStrrchr(root, PUB_PATH_SEPARATOR);
	const char *directory = "";
	if (separator != NULL) {
		*separator = '\0';
		directory = root;
	}
	const char *name = separator != NULL ? separator + 1 : root;

	CFileSystem *fs = new CNativeFileSystem(directory);
	if (!mustExist) {
		CFsEntry *rootEntry = fs->getRoot();
		int ret = fs->createFile(rootEntry, name);

		delete rootEntry;
		if (ret != 0) {
			delete fs;
			delete[] root;
			return NULL;
		}
	}

	CFsEntry *entry = fs->getEntry(name);
	if (entry != NULL) {
		if (entry->isFile()) {
			entry->m_ownsFs = true;
			delete[] root;
			return static_cast<CFile *>(entry);
		}
		delete entry;
	}
	delete fs;
	delete[] root;
	return NULL;
}

int64_t CNativeFs::getFileSize(const char *path)
{
	SceIoStat stat;

	if (sceIoGetstat(path, &stat) != 0)
		return -1;
	return stat.st_size;
}

int CNativeFs::getFileTime(const char *path, PubTime *time)
{
	SceIoStat stat;

	if (sceIoGetstat(path, &stat) != 0)
		return -1;
	SetTime(time, stat.st_mtime);
	return 0;
}

int CNativeFs::deleteFile(const char *path, bool force)
{
	int ret = -1;

	if (sceIoRemove(path) == 0)
		ret = 0;
	return ret;
}

int CNativeFs::createFile(const char *path)
{
	SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT, NATIVE_FILE_MODE);

	if (fd < 0)
		return -1;
	if (sceIoClose(fd) != 0)
		return -1;
	return 0;
}

int CNativeFs::deleteDir(const char *path, bool recursive, bool force)
{
	if (!recursive) {
		int ret = -1;

		if (sceIoRmdir(path) == 0)
			ret = 0;
		return ret;
	}
	PubPrintf("CNativeFs::deleteDir() is not implemented!!\n");
	return -1;
}
