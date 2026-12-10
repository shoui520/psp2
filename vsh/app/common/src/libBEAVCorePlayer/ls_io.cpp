/*
 * The stream library's transports: the I/O plugins registered by URL scheme, with the transfer
 * statistics kept for each (names ours).
 */
#include "ls_globals.h"

/* Transfer statistics, kept per transport and per session. */
typedef struct LsIoStats {
	SceUInt32 opens;
	SceUInt32 openFailures;
	SceUInt32 openErrors[7];	/* by the plugin's error: -7, -9, -10, -14, -18, -21 and -23 */
	SceUInt32 lengthFailures;
	SceUInt32 lengthsUnknown;	/* chunked transfers */
	SceUInt32 emptyFiles;
	SceUInt32 reads;
	SceUInt32 readFailures;
	SceUInt32 readTimeouts;
	SceUInt32 emptyReads;
	SceUInt32 requestMinimum;	/* bytes asked for by one read */
	SceUInt32 requestMaximum;
	SceUInt32 requestAverage;
	SceUInt32 readMaximum;		/* bytes one read returned */
	SceUInt32 readAverage;
	float rateMinimum;		/* kbit/s of one read */
	float rateMaximum;
	float rateAverage;
} LsIoStats;

/* An I/O plugin registered for a URL scheme. */
struct LsIoNode : LsListNode {
	const LsHttpPlugin *plugin;
	SceUInt64 lastReadTime;		/* microseconds */
	SceUInt64 lastReadSize;
	SceUInt64 totalReadTime;
	SceUInt64 totalReadSize;
	LsIoStats stats;
};

int lsIoRegisterPlugin(const char *scheme, const LsHttpPlugin *plugin)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	LsIoNode *node;

	lsMutexLock(mutex, 0);
	if (!g_lsGlobals.initialized) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NOT_INITIALIZED;
	}
	if (scheme == 0 || *scheme == '\0') {
		lsMutexUnlock(mutex);
		return LS_ERROR_INVALID_ARGUMENT;
	}
	node = static_cast<LsIoNode *>(lsListFind(scheme, g_lsGlobals.ioPlugins.head));
	if (plugin == 0) {
		if (node != 0) {
			lsListRemove(&g_lsGlobals.ioPlugins, node);
			lsFree(node);
		}
		lsMutexUnlock(mutex);
		return 0;
	}
	if (lsTableCheck(plugin, LS_IO_PLUGIN_SIZE) != 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_INVALID_PLUGIN;
	}
	if ((SceUInt32)lsUtilStrlen(scheme) > g_lsGlobals.nameLengthMax) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NAME_TOO_LONG;
	}
	if (node != 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_ALREADY_REGISTERED;
	}
	node = static_cast<LsIoNode *>(lsAlloc(4, sizeof(LsIoNode)));
	if (node == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NO_MEMORY;
	}
	sceClibMemset(node, 0, sizeof(LsIoNode));
	node->name = scheme;
	node->plugin = plugin;
	lsListAppend(&g_lsGlobals.ioPlugins, node);
	lsMutexUnlock(mutex);
	return 0;
}

/* Aborts a transfer, the globals unlocked meanwhile. */
int lsIoAbortUnlocked(LsIoNode *io, LsHttpHandle *handle)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = io->plugin->abort(handle);
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

int lsIoAbort(LsIoNode *io, LsHttpHandle *handle)
{
	return io->plugin->abort(handle);
}

int lsIoClose(LsIoNode *io, LsHttpHandle **handle)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = io->plugin->close(handle);
	lsMutexLock(g_lsGlobals.mutex, 0);
	*handle = 0;
	return result;
}
