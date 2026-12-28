/*
 * backup_restore_tar_header.cpp: the directory walker and the .psvimg entry records (a file
 * name of ours). The method names in Sony's messages are init, final, incrementDepth,
 * decrementDepth, getEntry, getTargetPath and TarHeader::dump.
 */
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
extern "C" {
#include <libkernel/libkernel.h>
}

#include "backup_restore_internal.h"

#define TAR_HEADER_END	"EndOfHeader\n"
#define TAR_TAILER_END	"EndOfTailer\n"

#define TAR_HEADER_FILL	'x'
#define TAR_TAILER_FILL	'z'

static SceUInt64 s_headerTimeV2;
static SceUInt64 s_headerTimeV1;

int DirIterator::init(const char *topDirectory)
{
	if (sce_paf_strlen(topDirectory) + sce_paf_strlen("/") >= DIR_ITERATOR_PATH_MAX) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
	sce_paf_strncpy(path, topDirectory, DIR_ITERATOR_PATH_MAX);
	if (topDirectory[sce_paf_strlen(topDirectory) - 1] != '/')
		sce_paf_strncat(path, "/", DIR_ITERATOR_PATH_MAX);
	depth = 0;
	SceUID dir = sceIoDopen(topDirectory);
	if (dir < 0)
		BACKUP_RESTORE_PRINT_ERROR();
	fd[depth] = dir;
	return 0;
}

int DirIterator::final(void)
{
	while (depth >= 0) {
		if (fd[depth] < 0)
			break;
		int ret = sceIoDclose(fd[depth]);
		if (ret < 0)
			BACKUP_RESTORE_PRINT_ERROR();
		depth--;
	}
	return 0;
}

void DirIterator::incrementDepth(const char *name)
{
	if (depth == DIR_ITERATOR_MAX_DEPTH - 1) {
		BACKUP_RESTORE_PRINT_ERROR();
		return;
	}
	if (sce_paf_strlen(path) + sce_paf_strlen(name) + sce_paf_strlen("/") >= DIR_ITERATOR_PATH_MAX) {
		BACKUP_RESTORE_PRINT_ERROR();
		return;
	}
	sce_paf_strncat(path, name, DIR_ITERATOR_PATH_MAX - sce_paf_strlen(path));
	sce_paf_strncat(path, "/", DIR_ITERATOR_PATH_MAX - sce_paf_strlen(path));
	depth++;
	SceUID dir = sceIoDopen(path);
	if (dir < 0)
		BACKUP_RESTORE_PRINT_ERROR();
	fd[depth] = dir;
}

void DirIterator::decrementDepth(void)
{
	int ret = sceIoDclose(fd[depth]);
	if (ret < 0)
		BACKUP_RESTORE_PRINT_ERROR();
	depth--;
	*sce_paf_strrchr(path, '/') = '\0';
	sce_paf_strrchr(path, '/')[1] = '\0';
}

int DirIterator::getEntry(SceIoDirent *dirEnt, bool *isEmpty)
{
	BACKUP_RESTORE_ASSERT(dirEnt && isEmpty);
	*isEmpty = false;
	if (fd[depth] < 0) {
		if (fd[depth] != SCE_ERROR_ERRNO_ENOENT)
			BACKUP_RESTORE_PRINT_ERROR();
		return fd[depth];
	}
	int ret = sceIoDread(fd[depth], dirEnt);
	if (ret < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (ret == 0)
		*isEmpty = true;
	return 0;
}

void TarHeader::setPaths(const char *parentPath, int attr, const char *relativePath)
{
	setParentPath(parentPath);
	setAttr(attr);
	setRelativePath(relativePath);
}

void TarHeader::getPaths(char **parentPath, int *attr, char **relativePath)
{
	getParentPath(parentPath);
	getAttr(attr);
	getRelativePath(relativePath);
}

#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
int TarHeader::getTargetPath(const char *restoreDirPath, char *path, SceSize size)
#else
int TarHeader::getTargetPath(char *path, SceSize size)
#endif
{
	char *parentPath;
	char *relativePath;

	getParentPath(&parentPath);
	getRelativePath(&relativePath);
	SceSize length = sce_paf_strlen(parentPath);
	if (size <= length) {
#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
		sceClibPrintf("MSG DirectoryArchive(%s %d):\n\t", "getTargetPath", 52);
		sceClibPrintf("restoreDirPath(%s) is too long\n", parentPath);
#else
		BACKUP_RESTORE_PRINT_ERROR();
#endif
		return SCE_BACKUP_RESTORE_ERROR_NAME_TOO_LONG;
	}
#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
	sce_paf_strncpy(path, restoreDirPath, size);
#else
	sce_paf_strncpy(path, parentPath, size);
#endif
	sce_paf_strncat(path, relativePath, size - length);
	return 0;
}

int createTarHeader(SceUInt64 version, TarHeader **header)
{
	TarHeader *created;

#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
	if (header == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "Generate", 62, "tarHeader");
		while (1)
			;
	}
#else
	BACKUP_RESTORE_ASSERT(header);
#endif
	if (version == TAR_FORMAT_VERSION_1)
		created = new TarHeaderV1();
	else if (version == TAR_FORMAT_VERSION_2)
		created = new TarHeaderV2();
	else
#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
	{
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "Generate", 69, "0", static_cast<unsigned int>(version));
		while (1)
			;
	}
#else
		BACKUP_RESTORE_ASSERT(0);
#endif
	*header = created;
	if (created == NULL) {
#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
		sceClibPrintf("ERROR DirectoryArchive(%s %d):\n\t", "Generate", 73);
		sceClibPrintf("new() failed.\n");
#else
		BACKUP_RESTORE_PRINT_ERROR();
#endif
		return SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
	}
	return 0;
}

int createTarTailer(SceUInt64 version, TarTailer **tailer)
{
	TarTailer *created;

#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
	if (tailer == NULL) {
		sceClibPrintf("ASSERT(%s %d \"%s\")\n", "Generate", 82, "tarTailer");
		while (1)
			;
	}
#else
	BACKUP_RESTORE_ASSERT(tailer);
#endif
	if (version == TAR_FORMAT_VERSION_1)
		created = new TarTailerV1();
	else if (version == TAR_FORMAT_VERSION_2)
		created = new TarTailerV2();
	else
#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
	{
		sceClibPrintf("ASSERT(%s %d \"%s\", 0x%x)\n", "Generate", 90, "0", static_cast<unsigned int>(version));
		while (1)
			;
	}
#else
		BACKUP_RESTORE_ASSERT(0);
#endif
	*tailer = created;
	if (created == NULL) {
#if defined(DIRECTORY_ARCHIVE_RESTORE_PATH)
		sceClibPrintf("ERROR DirectoryArchive(%s %d):\n\t", "Generate", 94);
		sceClibPrintf("new() failed.\n");
#else
		BACKUP_RESTORE_PRINT_ERROR();
#endif
		return SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
	}
	return 0;
}

/* a hex dump, then the same bytes as characters (the printing is compiled out) */
static inline void dumpRecord(int size)
{
	int i;

#ifdef DIRECTORY_ARCHIVE_QUIET_DUMP
	for (i = 0; i < size; i++) {
	}
	for (i = 0; i < size; i++) {
	}
#else
	sce_paf_printf_dummy();
	for (i = 0; i < size; i++) {
		if (i % 16 == 0)
			sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		if (i % 2 == 1 && i % 16 != 15)
			sce_paf_printf_dummy();
		if (i % 16 == 15)
			sce_paf_printf_dummy();
	}
	for (i = 0; i < size; i++) {
		if (i % 16 == 0)
			sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		if (i % 16 == 15)
			sce_paf_printf_dummy();
	}
#endif
}

/* the version 1 header zeroes its time where version 2 zeroes its flags */
void TarHeaderV1::init(void)
{
	sce_paf_memset(&data, TAR_HEADER_FILL, sizeof(*this));
	s_headerTimeV1 = sceKernelGetSystemTimeWide();
	sce_paf_memcpy(&data.systemTime, &s_headerTimeV1, sizeof(data.systemTime));
	sce_paf_memset(&data.systemTime, 0, sizeof(data.flags));
	sce_paf_memcpy((char *)&data + sizeof(data) - sce_paf_strlen(TAR_HEADER_END), TAR_HEADER_END,
		sce_paf_strlen(TAR_HEADER_END));
}

__attribute__((noinline)) TarHeaderV1::TarHeaderV1()
{
	init();
}

void TarHeaderV1::getStat(SceIoStat **stat)
{
	*stat = &data.stat;
}

void TarHeaderV1::setStat(const SceIoStat *stat)
{
	sce_paf_memcpy(&data.stat, stat, sizeof(data.stat));
}

void TarHeaderV1::setParentPath(const char *path)
{
	sce_paf_strncpy(data.parentPath, path, sce_paf_strlen(path) + 1);
}

void TarHeaderV1::setAttr(int attr)
{
	sce_paf_memcpy(&data.attr, &attr, sizeof(data.attr));
}

void TarHeaderV1::setRelativePath(const char *path)
{
	sce_paf_strncpy(data.relativePath, path, sce_paf_strlen(path) + 1);
}

void TarHeaderV1::getParentPath(char **path)
{
	*path = data.parentPath;
}

void TarHeaderV1::getAttr(int *attr)
{
	sce_paf_memcpy(attr, &data.attr, sizeof(data.attr));
}

void TarHeaderV1::getRelativePath(char **path)
{
	*path = data.relativePath;
}

bool TarHeaderV1::isValid(void)
{
	return sce_paf_strncmp(TAR_HEADER_END,
		(char *)&data + sizeof(data) - sce_paf_strlen(TAR_HEADER_END),
		sce_paf_strlen(TAR_HEADER_END)) == 0;
}

void TarHeaderV1::setPsidBound(void)
{
	SceUInt64 flags;

	sce_paf_memcpy(&flags, &data.flags, sizeof(flags));
	flags |= TAR_HEADER_FLAG_PSID_BOUND;
	sce_paf_memcpy(&data.flags, &flags, sizeof(flags));
}

bool TarHeaderV1::isPsidBound(void)
{
	SceUInt64 flags;

	sce_paf_memcpy(&flags, &data.flags, sizeof(flags));
	return (flags & TAR_HEADER_FLAG_PSID_BOUND) != 0;
}

void TarHeaderV1::dump(void)
{
	dumpRecord(sizeof(data));
}

void TarTailerV1::init(void)
{
	sce_paf_memset(data, TAR_TAILER_FILL, sizeof(*this));
	sce_paf_memcpy(data + sizeof(data) - sce_paf_strlen(TAR_TAILER_END), TAR_TAILER_END,
		sce_paf_strlen(TAR_TAILER_END));
}

bool TarTailerV1::isValid(void)
{
	return sce_paf_strncmp(TAR_TAILER_END, data + sizeof(data) - sce_paf_strlen(TAR_TAILER_END),
		sce_paf_strlen(TAR_TAILER_END)) == 0;
}

/* version 1 has no flags */
void TarTailerV1::setError(void)
{
}

bool TarTailerV1::hasError(void)
{
	return false;
}

void TarTailerV1::dump(void)
{
	dumpRecord(sizeof(data));
}

void TarHeaderV2::init(void)
{
	sce_paf_memset(&data, TAR_HEADER_FILL, sizeof(*this));
	s_headerTimeV2 = sceKernelGetSystemTimeWide();
	sce_paf_memcpy(&data.systemTime, &s_headerTimeV2, sizeof(data.systemTime));
	sce_paf_memset(&data.flags, 0, sizeof(data.flags));
	sce_paf_memcpy((char *)&data + sizeof(data) - sce_paf_strlen(TAR_HEADER_END), TAR_HEADER_END,
		sce_paf_strlen(TAR_HEADER_END));
}

__attribute__((noinline)) TarHeaderV2::TarHeaderV2()
{
	init();
}

void TarHeaderV2::getStat(SceIoStat **stat)
{
	*stat = &data.stat;
}

void TarHeaderV2::setStat(const SceIoStat *stat)
{
	sce_paf_memcpy(&data.stat, stat, sizeof(data.stat));
}

void TarHeaderV2::setParentPath(const char *path)
{
	sce_paf_strncpy(data.parentPath, path, sce_paf_strlen(path) + 1);
}

void TarHeaderV2::setAttr(int attr)
{
	sce_paf_memcpy(&data.attr, &attr, sizeof(data.attr));
}

void TarHeaderV2::setRelativePath(const char *path)
{
	sce_paf_strncpy(data.relativePath, path, sce_paf_strlen(path) + 1);
}

void TarHeaderV2::getParentPath(char **path)
{
	*path = data.parentPath;
}

void TarHeaderV2::getAttr(int *attr)
{
	sce_paf_memcpy(attr, &data.attr, sizeof(data.attr));
}

void TarHeaderV2::getRelativePath(char **path)
{
	*path = data.relativePath;
}

bool TarHeaderV2::isValid(void)
{
	return sce_paf_strncmp(TAR_HEADER_END,
		(char *)&data + sizeof(data) - sce_paf_strlen(TAR_HEADER_END),
		sce_paf_strlen(TAR_HEADER_END)) == 0;
}

void TarHeaderV2::setPsidBound(void)
{
	SceUInt64 flags;

	sce_paf_memcpy(&flags, &data.flags, sizeof(flags));
	flags |= TAR_HEADER_FLAG_PSID_BOUND;
	sce_paf_memcpy(&data.flags, &flags, sizeof(flags));
}

bool TarHeaderV2::isPsidBound(void)
{
	SceUInt64 flags;

	sce_paf_memcpy(&flags, &data.flags, sizeof(flags));
	return (flags & TAR_HEADER_FLAG_PSID_BOUND) != 0;
}

void TarHeaderV2::dump(void)
{
	dumpRecord(sizeof(data));
}

void TarTailerV2::init(void)
{
	sce_paf_memset(&data, TAR_TAILER_FILL, sizeof(*this));
	sce_paf_memset(&data.flags, 0, sizeof(data.flags));
	sce_paf_memcpy((char *)&data + sizeof(data) - sce_paf_strlen(TAR_TAILER_END), TAR_TAILER_END,
		sce_paf_strlen(TAR_TAILER_END));
}

bool TarTailerV2::isValid(void)
{
	return sce_paf_strncmp(TAR_TAILER_END,
		(char *)&data + sizeof(data) - sce_paf_strlen(TAR_TAILER_END),
		sce_paf_strlen(TAR_TAILER_END)) == 0;
}

void TarTailerV2::setError(void)
{
	SceUInt64 flags;

	sce_paf_memcpy(&flags, &data.flags, sizeof(flags));
	flags |= TAR_TAILER_FLAG_ERROR;
	sce_paf_memcpy(&data.flags, &flags, sizeof(flags));
}

bool TarTailerV2::hasError(void)
{
	SceUInt64 flags;

	sce_paf_memcpy(&flags, &data.flags, sizeof(flags));
	return (flags & TAR_TAILER_FLAG_ERROR) != 0;
}

void TarTailerV2::dump(void)
{
	dumpRecord(sizeof(data));
}
