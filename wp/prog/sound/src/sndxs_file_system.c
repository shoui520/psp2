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

void *(*g_sndxsMalloc)(size_t size) = sndxsDefaultMalloc;
void (*g_sndxsFree)(void *ptr) = sndxsDefaultFree;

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
