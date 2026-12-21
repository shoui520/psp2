#include "sndx_helpers.h"
#include "sndx_system.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct SndxHandleLayout {
	unsigned int m_indexBits;
	unsigned int m_nextBase;
} SndxHandleLayout;

typedef struct SndxStreamHandlers {
	void *m_open;
	void *m_close;
	void *m_read;
	void *m_userData;
} SndxStreamHandlers;

typedef int (*SndxsSubInitFn)(SndxArena *arena, const SndxParamList *params,
			      SndxHandleLayout *layout);
typedef void (*SndxsSubTermFn)(void);

extern void sndxMemZero(void *dst, unsigned int size);
extern void *sndxMemMove(void *dst, const void *src, unsigned int size);
extern int sndxLogOutput(int channel, int level, int err, const char *file, int line,
			 const char *fmt, va_list args);

extern int sndxsRequestOpen(const char *path, unsigned int flags);
extern int sndxsRequestClose(int handle, unsigned int flags);
extern int sndxsRequestRead(int handle, void *buf, unsigned int size, unsigned int offset,
			    unsigned int flags, int extra, unsigned int extraFlags);
extern int sndxsRequestWait(int handle, unsigned int flags);
extern int sndxsRequestStatus(int handle);
extern int sndxsRequestInit(SndxArena *arena, const SndxParamList *params,
			    SndxHandleLayout *layout);
extern void sndxsRequestTerm(void);
extern int sndxsInstanceInit(SndxArena *arena, const SndxParamList *params,
			     SndxHandleLayout *layout);
extern void sndxsInstanceTerm(void);

static void *sndxsDefaultMalloc(size_t size)
{
	void *(*allocFn)(size_t) = NULL;
	sndxSystemGetAllocFuncs(&allocFn, NULL);
	if (allocFn != NULL)
		return allocFn(size);
	return NULL;
}

static void sndxsDefaultFree(void *ptr)
{
	void (*freeFn)(void *) = NULL;
	sndxSystemGetAllocFuncs(NULL, &freeFn);
	if (freeFn != NULL)
		freeFn(ptr);
}

static int sndxsNullInit(SndxArena *arena, const SndxParamList *params, SndxHandleLayout *layout)
{
	(void)arena;
	(void)params;
	(void)layout;
	return 0;
}

static void sndxsNullTerm(void)
{
}

static int sndxsStreamOpen(void *ctx, const char *path, int *outHandle)
{
	int ret;

	(void)ctx;
	if (outHandle != NULL)
		*outHandle = 0;
	ret = sndxsRequestOpen(path, 0x108u);
	if (ret < 0)
		return ret;
	if (outHandle != NULL)
		*outHandle = ret;
	return 0;
}

static int sndxsStreamClose(void *ctx, unsigned int flags, int handle)
{
	int ret;

	(void)ctx;
	(void)flags;
	ret = sndxsRequestClose(handle, 0x100u);
	if (ret < 0)
		return ret;
	return 0;
}

static int sndxsStreamRead(void *ctx, unsigned int unused, int handle, void *buf,
			   unsigned int size, unsigned int offset, int extra)
{
	int ret;

	(void)ctx;
	(void)unused;
	ret = sndxsRequestRead(handle, buf, size, offset, 0x100u, extra, 0);
	if (ret < 0)
		return ret;
	return 0;
}

static int sndxsStreamPoll(void *ctx, unsigned int unused, int handle)
{
	int ret;

	(void)ctx;
	(void)unused;
	ret = sndxsRequestWait(handle, 0);
	if (ret >= 0 && sndxsRequestStatus(handle) == -11)
		return -66;
	return ret;
}

static void *sndxsCallMalloc(size_t size);
void sndxsCallFree(void *ptr);

void *(*g_sndxsMalloc)(size_t size) = sndxsDefaultMalloc;
void (*g_sndxsFree)(void *ptr) = sndxsDefaultFree;
void *(*g_sndxsDataMalloc)(size_t size) = sndxsCallMalloc;
void (*g_sndxsDataFree)(void *ptr) = sndxsCallFree;

SndxsSubInitFn g_sndxsSubInitTable[] = {
	sndxsNullInit,
	sndxsRequestInit,
	sndxsInstanceInit,
	NULL,
};

SndxsSubTermFn g_sndxsSubTermTable[] = {
	sndxsNullTerm,
	sndxsRequestTerm,
	sndxsInstanceTerm,
	NULL,
};

const SndxStreamHandlers g_sndxsStreamHandlers = {
	(void *)sndxsStreamOpen,
	(void *)sndxsStreamClose,
	(void *)sndxsStreamRead,
	(void *)sndxsStreamPoll,
};

int g_sndxsFileState = 0;
void *g_sndxsFileMem = NULL;
void *g_sndxsFileHeaderTag = NULL;
void *g_sndxsFileFooterTag = NULL;

static int sndxsFileLogLocal(int err, const char *file, int line, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxApiFlags & 1u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(1, 1, err, file, line, fmt, args);
	va_end(args);
	return err;
}

const SndxStreamHandlers *wpSndxGetStream(void)
{
	return &g_sndxsStreamHandlers;
}

static int sndxsFileBuildSubsystems(SndxArena *arena, const SndxParamList *params,
				    SndxHandleLayout *layout)
{
	void *tag;
	unsigned int count = 0;
	int ret = 0;

	tag = sndxArenaAlloc(arena, 4, 0);
	if (tag != NULL) {
		sndxMemMove(tag, "SXFH", 4);
		g_sndxsFileHeaderTag = tag;
	}

	while (g_sndxsSubInitTable[count] != NULL) {
		ret = g_sndxsSubInitTable[count](arena, params, layout);
		if (ret < 0) {
			if (sndxArenaBase(arena) != NULL) {
				while (count > 0) {
					count--;
					g_sndxsSubTermTable[count]();
				}
			}
			return ret;
		}
		count++;
	}

	tag = sndxArenaAlloc(arena, 4, 0);
	if (tag != NULL) {
		sndxMemMove(tag, "SXFF", 4);
		g_sndxsFileFooterTag = tag;
	}
	return 0;
}

int wpSndxsFileInit(const char *paramsText)
{
	unsigned int state;
	unsigned int paramSize = 0;
	void *paramBuf;
	SndxParamList *params = NULL;
	SndxHandleLayout layout;
	SndxArena arena;
	unsigned int totalSize;
	void *mem = NULL;
	unsigned int bits;
	int ret;

	do {
		state = __ldrex((unsigned int *)&g_sndxsFileState);
	} while (state == 0 && __strex(1u, (unsigned int *)&g_sndxsFileState) != 0);

	if (state != 0) {
		if (state == 1u) {
			return sndxsFileLogLocal(
				-6, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_system.c",
				317, "File system is already starting now\n");
		}
		if (state == 2u) {
			return sndxsFileLogLocal(
				-2, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_system.c",
				319, "File system is already started\n");
		}
		if (state == 3u) {
			return sndxsFileLogLocal(
				-6, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_system.c",
				321, "File system is already shutting down now\n");
		}
		return -1;
	}

	ret = sndxMeasureParamsSize(paramsText, &paramSize);
	if (ret < 0)
		return ret;

	paramBuf = alloca((paramSize + 7u) & ~7u);
	sndxParseParamsIntoBuffer(paramsText, paramBuf, paramSize, &params);

	layout.m_indexBits = 0;
	layout.m_nextBase = 16;
	sndxArenaInit(&arena, NULL);
	ret = sndxsFileBuildSubsystems(&arena, params, &layout);
	if (ret >= 0) {
		totalSize = sndxArenaTotalSize(&arena);
		mem = g_sndxsMalloc(totalSize);
		if (mem == NULL) {
			sndxsFileLogLocal(
				-4, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_system.c",
				83, "Couldn't allocate system memory (%d)\n", totalSize);
			ret = -4;
		} else {
			sndxMemZero(mem, totalSize);
			for (bits = 1; bits < 32; bits++) {
				unsigned int mask = (1u << bits) - 1u;
				unsigned int target = layout.m_nextBase - 1u;
				if ((mask & target) == target)
					break;
			}
			layout.m_indexBits = bits;
			layout.m_nextBase = 16;
			sndxArenaInit(&arena, mem);
			ret = sndxsFileBuildSubsystems(&arena, params, &layout);
			if (ret >= 0) {
				g_sndxsFileMem = mem;
				ret = sndxParamCheckUnknown(params);
				if (ret < 0)
					return ret;
				g_sndxsFileState = 2;
				return 0;
			}
		}
	}

	if (mem != NULL)
		g_sndxsFree(mem);
	g_sndxsFileState = 0;
	return ret;
}

#include <kernel.h>

extern void sndxStrCopyN(char *dst, unsigned int size, const char *src);
extern void sndxStrCatN(char *dst, unsigned int size, const char *src);
extern int sndxStrCmp(const char *lhs, const char *rhs);
extern int sndxWildcardMatch(const char *name, const char *pattern);

typedef struct SndxsDirEntry {
	char *m_namePtr;             /* 0x000 */
	char m_path[1024];           /* 0x004 */
	unsigned short m_year;       /* 0x404 */
	unsigned char m_month;       /* 0x406 */
	unsigned char m_day;         /* 0x407 */
	unsigned char m_reserved;    /* 0x408 */
	unsigned char m_hour;        /* 0x409 */
	unsigned char m_minute;      /* 0x40A */
	unsigned char m_second;      /* 0x40B */
	unsigned int m_isDir;        /* 0x40C */
	SceOff m_size;               /* 0x410 */
} SndxsDirEntry;

typedef struct SndxsFileIoCmd {
	unsigned char m_op;          /* 0x00 */
	unsigned char m_ioMode;      /* 0x01 */
	unsigned char m_align[2];
	const char *m_path;          /* 0x04 */
	unsigned int m_openFlags;    /* 0x08 */
	unsigned int m_rwFlags;      /* 0x0C */
	SceUID *m_fdOut;             /* 0x10 */
	SceOff *m_sizeOut;           /* 0x14 */
	SceOff m_offset;             /* 0x18 */
	void *m_buf;                 /* 0x20 */
	unsigned int m_size;         /* 0x24 */
	unsigned int *m_countOut;    /* 0x28 */
	int *m_statusOut;            /* 0x2C */
} SndxsFileIoCmd;

void *sndxsFileDataAlloc(int size)
{
	void *ptr = g_sndxsDataMalloc((size_t)size);

	if (ptr == NULL) {
		sndxsFileLogLocal(
			-4, "c:/projects/sndx_systems/source/sndxs_file/sndxs_file_system.c",
			148, "Couldn't allocate data memory (%d)\n", size);
		return NULL;
	}
	return ptr;
}

void sndxsFileDataFree(void *ptr)
{
	if (ptr != NULL)
		g_sndxsDataFree(ptr);
}

int sndxsSplitPath(const char *path, char *dirOut, unsigned int dirSize,
		   char *nameOut, unsigned int nameSize)
{
	int lastSep = -1;
	unsigned int idx = 0;

	while (path[idx] != '\0') {
		char ch = path[idx];
		if (ch == ':' || ch == '\\' || ch == '/')
			lastSep = (int)idx + 1;
		idx++;
	}

	if (dirOut != NULL && dirSize != 0) {
		if (lastSep < 0) {
			dirOut[0] = '\0';
		} else {
			unsigned int i;
			for (i = 0; i < (unsigned int)lastSep; i++) {
				if (dirSize > i)
					dirOut[i] = path[i];
			}
			dirOut[dirSize > i ? i : dirSize] = '\0';
		}
	}

	if (nameOut != NULL && nameSize != 0) {
		if (lastSep < 0)
			sndxStrCopyN(nameOut, nameSize, path);
		else
			sndxStrCopyN(nameOut, nameSize, path + lastSep);
	}
	return 0;
}

unsigned int g_sndxsApiFlags = 0;

static int sndxsIoLogTrace(int err, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if ((g_sndxsApiFlags & 0x10000u) != 0 || g_sndxLogErrState != 0)
		sndxLogOutput(1, 0x10000, err, NULL, 0, fmt, args);
	va_end(args);
	return err;
}

static int sndxsIoMapError(const SndxsFileIoCmd *cmd, int err)
{
	const char *path = cmd->m_path;

	*cmd->m_statusOut = err;
	if (err > (int)0x80010030u) {
		if (err > (int)0x80010038u) {
			if (err == (int)0x8001005Bu) {
				sndxsIoLogTrace(err, "Too long file name (%s,%X)\n", path, err);
				return -7;
			}
		} else if (err > (int)0x80010037u) {
			sndxsIoLogTrace(err, "Dead lock error (%s,%X)\n", path, err);
			return -7;
		}
		sndxsIoLogTrace(err, "Failed to open file (%s,%X)\n", path, err);
		return -1;
	}
	if (err > (int)0x8001001Eu) {
		if (err > (int)0x8001002Eu) {
			sndxsIoLogTrace(err, "Bad operation (%s,%X)\n", path, err);
			return -7;
		}
		sndxsIoLogTrace(err, "Failed to open file (%s,%X)\n", path, err);
		return -1;
	}
	if (err <= (int)0x80010001u) {
		sndxsIoLogTrace(err, "Failed to open file (%s,%X)\n", path, err);
		return -1;
	}

	switch (err) {
	case (int)0x80010002u:
		sndxsIoLogTrace(err, "File not found (%s,%X)\n", path, err);
		return -11;
	case (int)0x80010009u:
		sndxsIoLogTrace(err, "Bad descriptor (%s,%X,%d)\n", path, err, *cmd->m_fdOut);
		return -9;
	case (int)0x80010011u:
		sndxsIoLogTrace(err, "Already exist file (%s,%X)\n", path, err);
		return -14;
	case (int)0x80010013u:
		sndxsIoLogTrace(err, "Unknow device name (%s,%X)\n", path, err);
		return -7;
	case (int)0x80010017u:
	case (int)0x80010018u:
		sndxsIoLogTrace(err, "Too many open files (%s,%X)\n", path, err);
		return -4;
	case (int)0x8001001Bu:
		sndxsIoLogTrace(err, "Too bit file (%s,%X)\n", path, err);
		return -8;
	case (int)0x8001001Eu:
		sndxsIoLogTrace(err, "Bad operation (%s,%X)\n", path, err);
		return -7;
	default:
		sndxsIoLogTrace(err, "Failed to open file (%s,%X)\n", path, err);
		return -1;
	}
}

int sndxsIoEnumDir(const char *path, unsigned char recursive, SndxsDirEntry *outEntries,
		   unsigned int maxEntries, unsigned int *outCount, int *statusOut)
{
	char dirBuf[1024];
	char patternBuf[1024];
	char workBuf[1024];
	SceIoDirent dir;
	SceUID fd;
	unsigned int count = 0;
	int ret;

	if (outCount != NULL)
		*outCount = 0;
	sndxsSplitPath(path, dirBuf, sizeof(dirBuf), patternBuf, sizeof(patternBuf));
	sndxStrCopyN(workBuf, sizeof(workBuf), dirBuf);
	fd = sceIoDopen(workBuf);
	if (fd < 0)
		return fd;

	ret = 0;
	while (sceIoDread(fd, &dir) > 0) {
		if (sndxStrCmp(dir.d_name, ".") == 0 || sndxStrCmp(dir.d_name, "..") == 0)
			continue;
		if ((dir.d_stat.st_mode & 0xF000) == 0x1000 && recursive != 0) {
			unsigned int subCount = 0;
			SndxsDirEntry *subOut = (outEntries != NULL) ? &outEntries[count] : NULL;

			sndxStrCopyN(workBuf, sizeof(workBuf), dirBuf);
			sndxStrCatN(workBuf, sizeof(workBuf), dir.d_name);
			sndxStrCatN(workBuf, sizeof(workBuf), "/");
			sndxStrCatN(workBuf, sizeof(workBuf), patternBuf);
			ret = sndxsIoEnumDir(workBuf, recursive, subOut, maxEntries - count,
					     &subCount, statusOut);
			if (ret < 0)
				break;
			count += subCount;
		} else if (sndxWildcardMatch(dir.d_name, patternBuf) != 0) {
			if (outEntries != NULL && count < maxEntries) {
				SndxsDirEntry *entry = &outEntries[count];

				sndxStrCopyN(entry->m_path, sizeof(entry->m_path), dirBuf);
				sndxStrCatN(entry->m_path, sizeof(entry->m_path), dir.d_name);
				entry->m_namePtr = entry->m_path;
				entry->m_size = dir.d_stat.st_size;
				entry->m_isDir = ((dir.d_stat.st_mode & 0xF000) == 0x1000) ? 1u : 0u;
				entry->m_year = dir.d_stat.st_mtime.year;
				entry->m_month = (unsigned char)dir.d_stat.st_mtime.month;
				entry->m_day = (unsigned char)dir.d_stat.st_mtime.day;
				entry->m_reserved = 0;
				entry->m_hour = (unsigned char)dir.d_stat.st_mtime.hour;
				entry->m_minute = (unsigned char)dir.d_stat.st_mtime.minute;
				entry->m_second = (unsigned char)dir.d_stat.st_mtime.second;
			}
			count++;
		}
	}

	sceIoDclose(fd);
	if (outCount != NULL)
		*outCount = count;
	return ret;
}

int sndxsIoDispatch(const void *rawCmd)
{
	const SndxsFileIoCmd *cmd = (const SndxsFileIoCmd *)rawCmd;
	SceIoStat statBuf;
	SceUID fd;
	int ret;

	switch (cmd->m_op) {
	case 0: {
		int openMode = 0;
		SceOff fileSize;

		*cmd->m_fdOut = -1;
		if ((cmd->m_openFlags & 1u) != 0)
			openMode |= 0x200;
		if ((cmd->m_openFlags & 2u) != 0)
			openMode |= 0x400;
		if ((cmd->m_openFlags & 4u) != 0)
			openMode |= 0x002;
		if ((cmd->m_openFlags & 8u) != 0)
			openMode |= 0x001;
		if (cmd->m_path != NULL && cmd->m_path[0] == '\0') {
			sndxsIoLogTrace((int)0x80010002u, "File not found (%s)\n", cmd->m_path);
			return -11;
		}
		fd = sceIoOpen(cmd->m_path, openMode, 0x180);
		if (fd < 0)
			return sndxsIoMapError(cmd, fd);
		fileSize = sceIoLseek(fd, 0, SCE_SEEK_END);
		if ((int)fileSize < 0) {
			sceIoClose(fd);
			return sndxsIoMapError(cmd, (int)fileSize);
		}
		*cmd->m_statusOut = 0;
		*cmd->m_fdOut = fd;
		*cmd->m_sizeOut = fileSize;
		return 0;
	}
	case 1:
		fd = *cmd->m_fdOut;
		if (fd >= 0) {
			ret = sceIoClose(fd);
			if (ret != 0)
				return sndxsIoMapError(cmd, ret);
		}
		*cmd->m_statusOut = 0;
		*cmd->m_fdOut = 0;
		return 0;
	case 2:
	case 3: {
		int whence = ((cmd->m_rwFlags & 0x200u) != 0) ? SCE_SEEK_CUR :
			     ((cmd->m_rwFlags & 0x400u) != 0) ? SCE_SEEK_END : SCE_SEEK_SET;

		fd = *cmd->m_fdOut;
		if (fd < 0)
			return -9;
		ret = (int)sceIoLseek(fd, cmd->m_offset, whence);
		if (ret < 0)
			return sndxsIoMapError(cmd, ret);
		ret = sceIoRead(fd, cmd->m_buf, cmd->m_size);
		if (ret != (int)cmd->m_size)
			return sndxsIoMapError(cmd, ret);
		return 0;
	}
	case 4: {
		int whence = ((cmd->m_rwFlags & 0x200u) != 0) ? SCE_SEEK_CUR :
			     ((cmd->m_rwFlags & 0x400u) != 0) ? SCE_SEEK_END : SCE_SEEK_SET;

		fd = *cmd->m_fdOut;
		if (fd < 0)
			return -9;
		ret = (int)sceIoLseek(fd, cmd->m_offset, whence);
		if (ret < 0)
			return sndxsIoMapError(cmd, ret);
		ret = sceIoWrite(fd, cmd->m_buf, cmd->m_size);
		if (ret != (int)cmd->m_size)
			return sndxsIoMapError(cmd, ret);
		return 0;
	}
	case 5: {
		SceOff curPos;
		SceOff endPos;

		fd = *cmd->m_fdOut;
		if (fd < 0)
			return -9;
		curPos = sceIoLseek(fd, 0, SCE_SEEK_CUR);
		if ((int)curPos < 0)
			return sndxsIoMapError(cmd, (int)curPos);
		endPos = sceIoLseek(fd, 0, SCE_SEEK_END);
		if ((int)endPos < 0)
			return sndxsIoMapError(cmd, (int)endPos);
		ret = (int)sceIoLseek(fd, curPos, SCE_SEEK_SET);
		if (ret < 0)
			return sndxsIoMapError(cmd, ret);
		if (cmd->m_buf != NULL) {
			if (cmd->m_size == 4u)
				*(unsigned int *)cmd->m_buf = (unsigned int)endPos;
			else if (cmd->m_size == 8u)
				*(SceOff *)cmd->m_buf = endPos;
		}
		return 0;
	}
	case 6:
		ret = sceIoGetstat(cmd->m_path, &statBuf);
		if (ret < 0)
			return sndxsIoMapError(cmd, ret);
		if (cmd->m_buf != NULL) {
			SndxsDirEntry *entry = (SndxsDirEntry *)cmd->m_buf;

			entry->m_namePtr = (char *)cmd->m_path;
			entry->m_size = statBuf.st_size;
			entry->m_isDir = ((statBuf.st_mode & 0xF000) == 0x1000) ? 1u : 0u;
			entry->m_year = statBuf.st_mtime.year;
			entry->m_month = (unsigned char)statBuf.st_mtime.month;
			entry->m_day = (unsigned char)statBuf.st_mtime.day;
			entry->m_reserved = 0;
			entry->m_hour = (unsigned char)statBuf.st_mtime.hour;
			entry->m_minute = (unsigned char)statBuf.st_mtime.minute;
			entry->m_second = (unsigned char)statBuf.st_mtime.second;
		}
		return 0;
	case 7:
	case 8:
		return 0;
	case 9:
		ret = sndxsIoEnumDir(cmd->m_path, ((cmd->m_openFlags & 0x2000u) != 0) ? 1 : 0,
				     (SndxsDirEntry *)cmd->m_buf,
				     cmd->m_size / sizeof(SndxsDirEntry),
				     cmd->m_countOut, cmd->m_statusOut);
		if (ret < 0)
			return sndxsIoMapError(cmd, ret);
		return 0;
	default:
		return 0;
	}
}

extern void (*g_sndxsFree)(void *ptr);

/* 0x8109f75a */
void *sndxsCallMalloc(size_t size)
{
	if (g_sndxsMalloc != NULL)
		return g_sndxsMalloc(size);
	return NULL;
}

/* 0x8109f776 */
void sndxsCallFree(void *ptr)
{
	if (g_sndxsFree != NULL)
		g_sndxsFree(ptr);
}
