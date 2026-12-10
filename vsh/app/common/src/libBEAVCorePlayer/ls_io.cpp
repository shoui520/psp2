/*
 * The stream library's transports: the I/O plugins registered by URL scheme, with the transfer
 * statistics kept for each (names ours).
 */
#include <kernel/processmgr.h>
#include "ls_globals.h"
#include "ls_session.h"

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

/* Opens a URL through its transport, the globals unlocked meanwhile; a failed open is closed. */
int lsIoOpen(LsSession *session, LsIoNode *io, const char *url, SceUInt64 offset, SceUInt32 timeoutMs,
	LsHttpHandle **handle, LsIoStats *stats)
{
	int pluginError = 0;
	int result;

	if (stats != 0)
		stats->opens++;
	io->stats.opens++;
	lsMutexUnlock(g_lsGlobals.mutex);
	result = io->plugin->open(url, offset, timeoutMs, handle);
	if (result != 0 && *handle != 0) {
		const LsHttpPlugin *plugin = io->plugin;

		if (stats != 0)
			stats->openFailures++;
		io->stats.openFailures++;
		switch (result) {
		case -7:
			if (stats != 0)
				stats->openErrors[0]++;
			io->stats.openErrors[0]++;
			break;
		case -9:
			if (stats != 0)
				stats->openErrors[1]++;
			io->stats.openErrors[1]++;
			break;
		case -10:
			if (stats != 0)
				stats->openErrors[2]++;
			io->stats.openErrors[2]++;
			break;
		case -14:
			if (stats != 0)
				stats->openErrors[3]++;
			io->stats.openErrors[3]++;
			break;
		case -18:
			if (stats != 0)
				stats->openErrors[4]++;
			io->stats.openErrors[4]++;
			break;
		case -21:
			if (stats != 0)
				stats->openErrors[5]++;
			io->stats.openErrors[5]++;
			break;
		case -23:
			if (stats != 0)
				stats->openErrors[6]++;
			io->stats.openErrors[6]++;
			break;
		}
		plugin->getLastError(*handle, &pluginError);
		io->plugin->close(handle);
		*handle = 0;
	}
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (session != 0)
		session->lastPluginError = pluginError;
	return result;
}

int lsIoGetLength(LsSession *session, LsIoNode *io, LsHttpHandle *handle, SceUInt64 *length, LsIoStats *stats)
{
	int pluginError = 0;
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = io->plugin->getContentLength(handle, length);
	if (result != 0) {
		if (stats != 0)
			stats->lengthFailures++;
		io->stats.lengthFailures++;
		if (result == -17) {
			if (stats != 0)
				stats->lengthsUnknown++;
			io->stats.lengthsUnknown++;
		}
		io->plugin->getLastError(handle, &pluginError);
	}
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (session != 0)
		session->lastPluginError = pluginError;
	return result;
}

/* Reads through the transport, keeping the request sizes, the sizes read and the rates. */
int lsIoRead(LsSession *session, LsIoNode *io, LsHttpHandle *handle, void *buffer, SceUInt32 size,
	SceUInt32 timeoutMs, SceUInt32 *readSize, LsIoStats *stats)
{
	int pluginError = 0;
	SceUInt64 start;
	SceUInt64 elapsed;
	SceUInt64 bytes;
	int result;

	if (stats != 0) {
		stats->reads++;
		stats->requestMinimum = (stats->requestMinimum == 0 || size <= stats->requestMinimum) ?
			size : stats->requestMinimum;
		stats->requestMaximum = (size < stats->requestMaximum) ? stats->requestMaximum : size;
		stats->requestAverage = (stats->requestAverage != 0) ? (stats->requestAverage + size) >> 1 : size;
	}
	io->stats.reads++;
	io->stats.requestMinimum = (io->stats.requestMinimum == 0 || size <= io->stats.requestMinimum) ?
		size : io->stats.requestMinimum;
	io->stats.requestMaximum = (size < io->stats.requestMaximum) ? io->stats.requestMaximum : size;
	io->stats.requestAverage = (io->stats.requestAverage != 0) ? (io->stats.requestAverage + size) >> 1 : size;
	lsMutexUnlock(g_lsGlobals.mutex);
	start = sceKernelGetProcessTimeWide();
	result = io->plugin->read(handle, buffer, size, timeoutMs, readSize);
	if (result != 0) {
		if (stats != 0)
			stats->readFailures++;
		io->stats.readFailures++;
		if (result == -10) {
			if (stats != 0)
				stats->readTimeouts++;
			io->stats.readTimeouts++;
		}
		io->plugin->getLastError(handle, &pluginError);
	}
	elapsed = sceKernelGetProcessTimeWide() - start;
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (session != 0)
		session->lastPluginError = pluginError;
	bytes = *readSize;
	if (bytes != 0) {
		float rate;

		io->lastReadTime = elapsed;
		io->lastReadSize = bytes;
		io->totalReadTime += elapsed;
		io->totalReadSize += bytes;
		rate = (float)(bytes * 8 * 1000000 / elapsed) / 1000.0f;
		if (stats != 0) {
			stats->readMaximum = (*readSize >= stats->readMaximum) ? *readSize : stats->readMaximum;
			stats->readAverage = (stats->readAverage != 0) ? (stats->readAverage + *readSize) >> 1 : *readSize;
			stats->rateMinimum = (stats->rateMinimum == 0.0f || rate <= stats->rateMinimum) ?
				rate : stats->rateMinimum;
			stats->rateMaximum = (rate >= stats->rateMaximum) ? rate : stats->rateMaximum;
			stats->rateAverage = (stats->rateAverage != 0.0f) ? (stats->rateAverage + rate) * 0.5f : rate;
		}
		io->stats.readMaximum = (*readSize >= io->stats.readMaximum) ? *readSize : io->stats.readMaximum;
		io->stats.readAverage = (io->stats.readAverage != 0) ? (io->stats.readAverage + *readSize) >> 1 :
			*readSize;
		io->stats.rateMinimum = (io->stats.rateMinimum == 0.0f || rate <= io->stats.rateMinimum) ?
			rate : io->stats.rateMinimum;
		io->stats.rateMaximum = (rate >= io->stats.rateMaximum) ? rate : io->stats.rateMaximum;
		io->stats.rateAverage = (io->stats.rateAverage != 0.0f) ? (io->stats.rateAverage + rate) * 0.5f : rate;
	} else {
		if (stats != 0)
			stats->emptyReads++;
		io->stats.emptyReads++;
	}
	return result;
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

/*
 * Fetches a whole file into *buffer (allocated when null), at most maxSize - 1 bytes when the
 * transport cannot tell the length; the transfer is closed before this returns.
 */
int lsIoGetFile(LsSession *session, const char *url, char **buffer, SceUInt32 *size, SceUInt32 maxSize,
	LsIoStats *stats, LsIoNode **ioOut, LsHttpHandle **handleOut)
{
	LsIoNode *io;
	LsHttpHandle *handle;
	SceUInt64 length;
	SceUInt32 fileSize;
	char *data;
	char *cursor;
	SceUInt32 total;
	SceUInt32 readSize;
	char chunked;
	int result;

	*ioOut = 0;
	*handleOut = 0;
	*size = 0;
	io = static_cast<LsIoNode *>(lsListFind(url, g_lsGlobals.ioPlugins.head));
	if (io == 0)
		return -7;
	*ioOut = io;
	handle = 0;
	result = lsIoOpen(session, io, url, 0, g_lsGlobals.openTimeoutMs, &handle, stats);
	if (result != 0)
		return result;
	*handleOut = handle;
	length = 0;
	result = lsIoGetLength(session, io, handle, &length, stats);
	if (result == -17) {
		length = maxSize - 1;
		chunked = 1;
	} else {
		chunked = 0;
		if (result != 0) {
			*ioOut = 0;
			*handleOut = 0;
			lsIoClose(io, &handle);
			return result;
		}
	}
	if (length == 0) {
		if (stats != 0)
			stats->emptyFiles++;
		io->stats.emptyFiles++;
		*ioOut = 0;
		*handleOut = 0;
		lsIoClose(io, &handle);
		return -24;
	}
	if (maxSize != 0 && length >= maxSize) {
		*ioOut = 0;
		*handleOut = 0;
		lsIoClose(io, &handle);
		return -16;
	}
	fileSize = length;
	total = 0;
	data = *buffer;
	if (data == 0) {
		data = static_cast<char *>(lsAlloc(4, fileSize + 1));
		if (data == 0) {
			*ioOut = 0;
			*handleOut = 0;
			lsIoClose(io, &handle);
			return -12;
		}
	}
	cursor = data;
	do {
		readSize = 0;
		result = lsIoRead(session, io, handle, cursor, fileSize - total, g_lsGlobals.readTimeoutMs, &readSize,
			stats);
		cursor += readSize;
		total += readSize;
		if (result == 0 && readSize == 0)
			result = -19;
	} while (result == 0 && total < fileSize);
	if (result == -19 && total != 0 && (chunked || total == fileSize))
		result = 0;
	else if (result != 0 && !chunked && total == fileSize)
		result = 0;
	*ioOut = 0;
	*handleOut = 0;
	lsIoClose(io, &handle);
	if (result == 0) {
		if (chunked || total == fileSize) {
			data[total] = '\0';
			*buffer = data;
			*size = total;
			return 0;
		}
		result = -15;
	}
	if (*buffer == 0)
		lsFree(data);
	return result;
}
