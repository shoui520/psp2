/*
 * BECore's files: see be_file.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include "be_file.h"
#include "be_os.h"

/* rw-rw- for the owner and the others */
#define BE_FILE_CREATE_MODE	0x186
#define BE_FILE_OPEN_MODE	0x100

static char g_beFileRoot[BE_FILE_PATH_MAX];

void beFileMakePath(char *path, const char *name)
{
	if (name == 0 || path == 0)
		return;
	if (name[0] == ':' && name[1] == ':') {
		g_beClibStrncpy(path, name + 2, BE_FILE_PATH_MAX);
	} else if (name[0] == '/') {
		g_beClibStrncpy(path, g_beFileRoot, BE_FILE_PATH_MAX);
		g_beClibStrncat(path, name + 1, BE_FILE_PATH_MAX);
	} else {
		g_beClibStrncpy(path, name, BE_FILE_PATH_MAX);
	}
}

void beFileGetRoot(char *root, int size)
{
	g_beClibStrncpy(root, g_beFileRoot, size < BE_FILE_PATH_MAX ? size : BE_FILE_PATH_MAX);
}

void beFileSetRoot(const char *root)
{
	g_beClibStrncpy(g_beFileRoot, root, BE_FILE_PATH_MAX);
}

SceUID beFileOpen(const char *name, int flags)
{
	char path[BE_FILE_PATH_MAX];
	SceIoMode mode = BE_FILE_OPEN_MODE;
	int openFlags = SCE_O_RDONLY;

	if (flags & BE_FILE_WRITE)
		openFlags = SCE_O_RDWR;
	if (flags & BE_FILE_READ_WRITE)
		openFlags |= SCE_O_RDWR;
	if (flags & BE_FILE_APPEND)
		openFlags |= SCE_O_APPEND;
	if (flags & BE_FILE_CREATE) {
		mode = BE_FILE_CREATE_MODE;
		openFlags |= SCE_O_CREAT;
	}
	if (flags & BE_FILE_TRUNCATE)
		openFlags |= SCE_O_TRUNC;
	beFileMakePath(path, name);
	return sceIoOpen(path, openFlags, mode);
}

SceInt64 beFileRead(SceUID file, void *data, SceSize size)
{
	return sceIoRead(file, data, size);
}

SceInt64 beFileWrite(SceUID file, const void *data, SceSize size)
{
	return sceIoWrite(file, data, size);
}

SceInt64 beFileSeek(SceUID file, SceInt64 offset, int origin)
{
	int whence = SCE_SEEK_SET;

	if (origin == BE_FILE_SEEK_SET)
		whence = SCE_SEEK_SET;
	else if (origin == BE_FILE_SEEK_CUR)
		whence = SCE_SEEK_CUR;
	else if (origin == BE_FILE_SEEK_END)
		whence = SCE_SEEK_END;
	return sceIoLseek(file, offset, whence);
}

SceInt64 beFilePread(SceUID file, void *data, SceSize size, SceInt64 offset)
{
	int result;

	result = sceIoPread(file, data, size, offset);
	if (result >= 0)
		sceIoLseek(file, offset + result, SCE_SEEK_SET);
	return result;
}

SceInt64 beFilePwrite(SceUID file, const void *data, SceSize size, SceInt64 offset)
{
	int result;

	result = sceIoPwrite(file, data, size, offset);
	if (result >= 0)
		sceIoLseek(file, offset + result, SCE_SEEK_SET);
	return result;
}

SceInt64 beFileTell(SceUID file)
{
	return sceIoLseek(file, 0, SCE_SEEK_CUR);
}

bool beFileSync(SceUID file)
{
	return sceIoSyncByFd(file, 0) == 0;
}

SceInt64 beFileGetSize(SceUID file)
{
	SceIoStat stat;
	SceInt64 size = 0;

	sceIoSyncByFd(file, 0);
	if (sceIoGetstatByFd(file, &stat) == 0)
		size = stat.st_size;
	return size;
}

int beFileClose(SceUID file)
{
	return sceIoClose(file);
}

bool beFileRemove(const char *name)
{
	char path[BE_FILE_PATH_MAX];

	beFileMakePath(path, name);
	return sceIoRemove(path) == 0;
}
