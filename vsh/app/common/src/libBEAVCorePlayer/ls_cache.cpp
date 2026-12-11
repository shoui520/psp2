/*
 * The stream library's cache: the cache plugin's entries and the shared worker thread that
 * carries out cache requests for the streams (names ours).
 */
#include <kernel/processmgr.h>
#include "ls_globals.h"
#include "ls_mem.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_cache.h"

#define LS_CACHE_POLL_US	1000
#define LS_CACHE_WAIT_US	10000	/* between looks at the request ring */
#define LS_CACHE_SEMA_MAX	256

static int lsCacheThread(void *arg);

/* The plugin's init and term with the globals lock dropped. */
int lsCacheInitUnlocked(LsCache *cache, const LsCacheParam *param)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = cache->plugin->init(param);
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

int lsCacheTermUnlocked(LsCache *cache)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = cache->plugin->term();
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

/* Registers the cache plugin with its parameters; a null plugin terminates and removes it. */
int lsCacheRegisterPlugin(const LsCachePlugin *plugin, const LsCacheParam *param)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	int result = 0;
	LsCache *cache;
	int error;

	lsMutexLock(mutex, 0);
	if (!g_lsGlobals.initialized) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NOT_INITIALIZED;
	}
	if (plugin == 0) {
		cache = g_lsGlobals.cache;
		if (cache != 0) {
			lsMutexUnlock(g_lsGlobals.mutex);
			cache->plugin->term();
			lsMutexLock(g_lsGlobals.mutex, 0);
			cache = g_lsGlobals.cache;
		}
		lsFree(cache);
		g_lsGlobals.cache = 0;
		lsMutexUnlock(mutex);
		return 0;
	}
	if (lsTableCheck(plugin, LS_CACHE_PLUGIN_SIZE) != 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_INVALID_PLUGIN;
	}
	if (param == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_INVALID_ARGUMENT;
	}
	if (g_lsGlobals.cache != 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_ALREADY_REGISTERED;
	}
	cache = (LsCache *)lsAlloc(4, sizeof(LsCache));
	if (cache == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NO_MEMORY;
	}
	sceClibMemset(cache, 0, sizeof(LsCache));
	cache->plugin = plugin;
	lsMutexUnlock(g_lsGlobals.mutex);
	error = cache->plugin->init(param);
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (error == 1) {
		result = LS_CACHE_WARNING;
	} else if (error != 0) {
		lsFree(cache);
		switch (error) {
		case LS_CACHE_ERROR_NO_MEMORY:
			result = LS_ERROR_NO_MEMORY;
			break;
		case LS_CACHE_ERROR_NOT_FOUND:
			result = LS_CACHE_ERROR_PLUGIN_NOT_FOUND;
			break;
		default:
			result = LS_ERROR_NOT_FOUND;
			break;
		}
		lsMutexUnlock(mutex);
		return result;
	}
	sceClibMemcpy_safe(&cache->param, param, sizeof(LsCacheParam));
	g_lsGlobals.cache = cache;
	lsMutexUnlock(mutex);
	return result;
}

/*
 * The plugin calls the transfers make, with the globals lock released around them; a failed open
 * closes what it left open, and the plugin's own error goes to the session.
 */
int lsCacheOpenUnlocked(LsSession *session, LsCache *cache, const char *url, SceUInt64 offset,
	SceUInt32 timeoutMs, void **handle)
{
	int pluginError = 0;
	int error;

	lsMutexUnlock(g_lsGlobals.mutex);
	error = cache->plugin->open(url, offset, timeoutMs, handle);
	if (error != 0 && *handle != 0) {
		cache->plugin->getLastError(*handle, &pluginError);
		cache->plugin->close(handle);
		*handle = 0;
	}
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (session != 0)
		session->lastPluginError = pluginError;
	return error;
}

int lsCacheOpenFileUnlocked(LsSession *session, LsCache *cache, const char *url, int number, char other,
	SceUInt64 offset, SceUInt32 timeoutMs, void **handle)
{
	LsCacheKey key;
	int pluginError = 0;
	int error;

	key.streamUrl = session->url;
	key.version = LS_CACHE_KEY_VERSION;
	key.type = other ? LS_CACHE_FILE_OTHER : LS_CACHE_FILE_SEGMENT;
	key.url = url;
	key.number = number;
	lsMutexUnlock(g_lsGlobals.mutex);
	error = cache->plugin->openFile(&key, offset, timeoutMs, handle);
	if (error != 0 && *handle != 0) {
		cache->plugin->getLastError(*handle, &pluginError);
		cache->plugin->close(handle);
		*handle = 0;
	}
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (session != 0)
		session->lastPluginError = pluginError;
	return error;
}

int lsCacheGetLengthUnlocked(LsSession *session, LsCache *cache, void *handle, SceUInt64 *length)
{
	int pluginError = 0;
	SceUInt64 value = 0;
	int error;

	lsMutexUnlock(g_lsGlobals.mutex);
	error = cache->plugin->getLength(handle, &value);
	if (error != 0)
		cache->plugin->getLastError(handle, &pluginError);
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (session != 0)
		session->lastPluginError = pluginError;
	*length = value;
	return error;
}

int lsCacheReadUnlocked(LsSession *session, LsCache *cache, void *handle, void *buffer, SceUInt32 size,
	SceUInt32 timeoutMs, SceUInt32 *readSize)
{
	int pluginError = 0;
	SceUInt64 start;
	SceUInt64 elapsed;
	int error;

	lsMutexUnlock(g_lsGlobals.mutex);
	start = sceKernelGetProcessTimeWide();
	error = cache->plugin->read(handle, buffer, size, timeoutMs, readSize);
	elapsed = sceKernelGetProcessTimeWide() - start;
	if (error != 0)
		cache->plugin->getLastError(handle, &pluginError);
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (session != 0)
		session->lastPluginError = pluginError;
	cache->readTime += elapsed;
	cache->readBytes += *readSize;
	return error;
}

/* The plugin calls the cache thread makes, the cache mutex released by the caller. */
int lsCacheSeek(LsCache *cache, void *handle, SceUInt64 position, int whence)
{
	int pluginError = 0;
	int error = cache->plugin->seek(handle, position, whence);

	if (error != 0)
		cache->plugin->getLastError(handle, &pluginError);
	return error;
}

int lsCacheTruncate(LsCache *cache, void *handle, SceUInt64 length, int whence)
{
	int pluginError = 0;
	int error = cache->plugin->truncate(handle, length, whence);

	if (error != 0)
		cache->plugin->getLastError(handle, &pluginError);
	return error;
}

int lsCacheAbortUnlocked(LsCache *cache, void *handle)
{
	int error;

	lsMutexUnlock(g_lsGlobals.mutex);
	error = cache->plugin->abort(handle);
	lsMutexLock(g_lsGlobals.mutex, 0);
	return error;
}

int lsCacheCloseUnlocked(LsCache *cache, void **handle)
{
	int error;

	lsMutexUnlock(g_lsGlobals.mutex);
	error = cache->plugin->close(handle);
	lsMutexLock(g_lsGlobals.mutex, 0);
	*handle = 0;
	return error;
}

int lsCacheCreate(LsCache *cache, const char *url, SceUInt64 size, const LsRecordParam *param,
	SceUInt32 timeoutMs, void **handle)
{
	return cache->plugin->create(url, size, param, timeoutMs, handle);
}

int lsCacheWrite(LsCache *cache, void *handle, const void *data, SceUInt32 size, SceUInt32 timeoutMs,
	SceUInt32 *written)
{
	SceUInt64 start = sceKernelGetProcessTimeWide();
	int error = cache->plugin->write(handle, data, size, timeoutMs, written);

	cache->writeTime += sceKernelGetProcessTimeWide() - start;
	cache->writtenBytes += *written;
	return error;
}

int lsCacheAbort(LsCache *cache, void *handle)
{
	return cache->plugin->abort(handle);
}

int lsCacheClose(LsCache *cache, void **handle)
{
	int error = cache->plugin->close(handle);

	*handle = 0;
	return error;
}

int lsCacheRemove(LsCache *cache, const char *url)
{
	return cache->plugin->remove(url);
}

int lsCacheRemoveFile(LsSession *session, LsCache *cache, const char *url, int number, char other)
{
	LsCacheKey key;

	key.streamUrl = session->url;
	key.version = LS_CACHE_KEY_VERSION;
	key.type = other ? LS_CACHE_FILE_OTHER : LS_CACHE_FILE_SEGMENT;
	key.url = url;
	key.number = number;
	return cache->plugin->removeFile(&key);
}

int lsCacheRemoveAll(LsCache *cache)
{
	return cache->plugin->removeAll();
}

int lsCacheRemoveMatching(LsCache *cache, const char *url)
{
	return cache->plugin->removeMatching(url);
}

/*
 * Reads a whole cached file into *buffer (allocated when 0) of at most maxSize bytes, by its key
 * when a number is given; *size asks for that many bytes when not 0. terminate adds a '\0'.
 */
int lsCacheGetFile(LsSession *session, const char *url, const int *number, char other, SceUInt64 offset,
	char **buffer, SceUInt32 *size, SceUInt32 maxSize, char terminate)
{
	LsCache *cache = g_lsGlobals.cache;
	void *handle;
	SceUInt64 length;
	SceUInt32 wanted;
	SceUInt32 total;
	char *data;
	char *position;
	char unknownLength;
	int error;

	if (cache == 0)
		return -1;
	handle = 0;
	if (number != 0)
		error = lsCacheOpenFileUnlocked(session, cache, url, *number, other, offset, g_lsGlobals.keyTimeoutMs,
			&handle);
	else
		error = lsCacheOpenUnlocked(session, cache, url, offset, g_lsGlobals.keyTimeoutMs, &handle);
	if (error != 0) {
		*size = 0;
		return error;
	}
	error = lsCacheGetLengthUnlocked(session, cache, handle, &length);
	if (error == LS_CACHE_ERROR_NO_LENGTH) {
		length = maxSize;
		if (terminate)
			length = maxSize - 1ULL;
		unknownLength = 1;
	} else {
		unknownLength = 0;
		if (error != 0) {
			lsCacheCloseUnlocked(cache, &handle);
			*size = 0;
			return error;
		}
	}
	if (length == 0) {
		lsCacheCloseUnlocked(cache, &handle);
		*size = 0;
		return LS_CACHE_ERROR_EMPTY;
	}
	wanted = (SceUInt32)length;
	if (*size != 0) {
		if (*size > (SceUInt32)length || *size > maxSize) {
			lsCacheCloseUnlocked(cache, &handle);
			*size = 0;
			return LS_CACHE_ERROR_SIZE;
		}
		wanted = *size;
	} else if (length >= maxSize) {
		lsCacheCloseUnlocked(cache, &handle);
		*size = 0;
		return LS_CACHE_ERROR_TOO_LARGE;
	}
	data = *buffer;
	if (data == 0) {
		data = (char *)lsAlloc(4, terminate ? wanted + 1 : wanted);
		if (data == 0) {
			lsCacheCloseUnlocked(cache, &handle);
			*size = 0;
			return LS_CACHE_ERROR_NO_MEMORY;
		}
	}
	total = 0;
	position = data;
	do {
		SceUInt32 readSize = 0;

		error = lsCacheReadUnlocked(session, cache, handle, position, wanted - total, g_lsGlobals.cacheTimeoutMs,
			&readSize);
		if ((error | readSize) == 0 && lsSleepUnlessAborted((const SceUInt8 *)&session->abort,
				LS_CACHE_POLL_US, LS_CACHE_POLL_US) != 0)
			return LS_CACHE_ERROR_ABORTED;	/* Sony's leaves the file open */
		position += readSize;
		total += readSize;
	} while (error == 0 && total < wanted);
	lsCacheCloseUnlocked(cache, &handle);
	if (error == LS_CACHE_ERROR_END && total != 0 && (unknownLength || total == wanted)) {
		error = 0;
	} else if (error != 0 && error != LS_CACHE_ERROR_END) {
		if (*buffer == 0)
			lsFree(data);
		return error;
	}
	if (terminate)
		data[total] = '\0';
	*buffer = data;
	*size = total;
	return error;
}

void lsCacheFreeRequests(void)
{
	if (g_lsGlobals.cacheRequests != 0) {
		lsFree(g_lsGlobals.cacheRequests);
		g_lsGlobals.cacheRequests = 0;
	}
}

/* Asks the cache thread to exit, waking it while it waits, then frees its objects. */
void lsCacheStopThread(void)
{
	if (g_lsGlobals.cacheThread != 0) {
		g_lsGlobals.cacheThreadExit = 1;
		do {
			if (g_lsGlobals.cacheWaiting)
				lsSemaSignal(g_lsGlobals.cacheSema);
			lsThreadSleep(LS_CACHE_POLL_US);
		} while (g_lsGlobals.cacheThreadExit);
		lsThreadDestroy(&g_lsGlobals.cacheThread);
	}
	if (g_lsGlobals.cacheSema != 0)
		lsSemaDestroy(&g_lsGlobals.cacheSema);
	if (g_lsGlobals.cacheMutex != 0)
		lsMutexDestroy(&g_lsGlobals.cacheMutex);
}

int lsCacheStartThread(int priority)
{
	if (g_lsGlobals.cacheThread != 0)
		return 0;
	g_lsGlobals.cacheThreadExit = 0;
	g_lsGlobals.cacheSema = lsSemaCreate(LS_CACHE_SEMA_MAX, "LSCacheSema");
	if (g_lsGlobals.cacheSema == 0) {
		lsCacheStopThread();
		return LS_ERROR_SEMA;
	}
	g_lsGlobals.cacheMutex = lsMutexCreate("LSCacheMutex");
	if (g_lsGlobals.cacheMutex == 0) {
		lsCacheStopThread();
		return LS_ERROR_NO_RESOURCES;
	}
	g_lsGlobals.cacheThread = lsThreadCreate(lsCacheThread, 0, priority, g_lsGlobals.cacheThreadStackSize,
		"LSCacheThread");
	if (g_lsGlobals.cacheThread == 0) {
		lsCacheStopThread();
		return LS_ERROR_THREAD;
	}
	return 0;
}

/* Drops the stream's reference on the shared cache worker; the last one stops and frees it. */
void lsStreamReleaseCache(LsStream *stream)
{
	SceUInt32 users;

	if (!stream->sharedWorkers)
		return;
	stream->sharedWorkers = 0;
	users = g_lsGlobals.cacheUsers;
	if (users == 0)
		return;
	g_lsGlobals.cacheUsers = users - 1;
	if (users != 1)
		return;
	if (g_lsGlobals.cacheThread != 0) {
		g_lsGlobals.cacheThreadExit = 1;
		do {
			if (g_lsGlobals.cacheWaiting)
				lsSemaSignal(g_lsGlobals.cacheSema);
			lsThreadSleep(LS_CACHE_POLL_US);
		} while (g_lsGlobals.cacheThreadExit);
		lsThreadDestroy(&g_lsGlobals.cacheThread);
	}
	if (g_lsGlobals.cacheSema != 0)
		lsSemaDestroy(&g_lsGlobals.cacheSema);
	if (g_lsGlobals.cacheMutex != 0)
		lsMutexDestroy(&g_lsGlobals.cacheMutex);
	if (g_lsGlobals.cacheRequests != 0) {
		lsFree(g_lsGlobals.cacheRequests);
		g_lsGlobals.cacheRequests = 0;
	}
}

/* Waits, with both locks released, until none of the stream's requests is queued. */
__attribute__((noinline)) void lsCacheWaitStream(LsStream *stream)
{
	SceUInt32 count;

	if (g_lsGlobals.cacheRequests == 0)
		return;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = g_lsGlobals.cacheRequestCount;
	while (count != 0) {
		SceUInt32 index = g_lsGlobals.cacheReadIndex;

		for (; count != 0; count--) {
			if (g_lsGlobals.cacheRequests[index].stream == stream)
				break;
			index = (index + 1) % LS_CACHE_REQUESTS;
		}
		if (count == 0)
			break;
		lsMutexUnlock(g_lsGlobals.cacheMutex);
		lsMutexUnlock(g_lsGlobals.mutex);
		lsThreadSleep(LS_CACHE_WAIT_US);
		lsMutexLock(g_lsGlobals.mutex, 0);
		lsMutexLock(g_lsGlobals.cacheMutex, 0);
		count = g_lsGlobals.cacheRequestCount;
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
}

/* Allocates the request ring and starts the cache thread, for the first stream that writes. */
static inline int lsCacheAttach(LsStream *stream)
{
	int error;

	stream->sharedWorkers = 1;
	error = LS_ERROR_NO_MEMORY;
	g_lsGlobals.cacheRequests = (LsCacheRequest *)lsAlloc(8, LS_CACHE_REQUESTS * sizeof(LsCacheRequest));
	if (g_lsGlobals.cacheRequests != 0) {
		sceClibMemset(g_lsGlobals.cacheRequests, 0, LS_CACHE_REQUESTS * sizeof(LsCacheRequest));
		g_lsGlobals.cacheWriteIndex = 0;
		g_lsGlobals.cacheUsers = 1;
		g_lsGlobals.cacheReadIndex = 0;
		g_lsGlobals.cacheRequestCount = 0;
		error = lsCacheStartThread(g_lsGlobals.threadPriority);
		if (error == 0)
			return 0;
	}
	if (g_lsGlobals.cacheRequests != 0) {
		lsFree(g_lsGlobals.cacheRequests);
		g_lsGlobals.cacheRequests = 0;
	}
	return error;
}

/* With the cache mutex held: the requests queued, after waiting out the stream's when the ring is full. */
static inline SceUInt32 lsCacheReserve(LsStream *stream)
{
	SceUInt32 count = g_lsGlobals.cacheRequestCount;

	if (count == LS_CACHE_REQUESTS) {
		lsMutexUnlock(g_lsGlobals.cacheMutex);
		lsCacheWaitStream(stream);
		lsMutexLock(g_lsGlobals.cacheMutex, 0);
		count = g_lsGlobals.cacheRequestCount;
	}
	return count;
}

/* Queues the request filled in at the write index after count others; the first one wakes the thread. */
static inline void lsCacheQueue(SceUInt32 count)
{
	count++;
	g_lsGlobals.cacheWriteIndex = (g_lsGlobals.cacheWriteIndex + 1) % LS_CACHE_REQUESTS;
	g_lsGlobals.cacheRequestCount = count;
	if (count == 1)
		lsSemaSignal(g_lsGlobals.cacheSema);
}

/* The same once the request's string was copied. */
static inline void lsCacheQueueRequest(void)
{
	g_lsGlobals.cacheWriteIndex = (g_lsGlobals.cacheWriteIndex + 1) % LS_CACHE_REQUESTS;
	if (++g_lsGlobals.cacheRequestCount == 1)
		lsSemaSignal(g_lsGlobals.cacheSema);
}

int lsCacheRequestCreate(LsStream *stream, const char *url, SceUInt64 fileSize, const LsRecordParam *param,
	void **handle, int *result)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;
	SceSize size;

	if (g_lsGlobals.cacheRequests == 0) {
		error = lsCacheAttach(stream);
		if (error != 0)
			return error;
	}
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->type = LS_CACHE_REQUEST_CREATE;
		request->stream = stream;
		request->running = 0;
		request->handle = handle;
		request->result = result;
		request->create.size = fileSize;
		size = lsUtilStrlen(url) + 1;
		request->create.url = (char *)lsAlloc(1, size);
		if (request->create.url != 0) {
			sceClibMemcpy_safe(request->create.url, url, size);
			request->create.param = param;
			lsCacheQueueRequest();
		} else {
			error = LS_ERROR_NO_MEMORY;
		}
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

int lsCacheRequestWrite(LsStream *stream, void **handle, const char *data, SceUInt32 size, int *result)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;

	if (g_lsGlobals.cacheRequests == 0)
		return 0;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->type = LS_CACHE_REQUEST_WRITE;
		request->stream = stream;
		request->running = 0;
		request->handle = handle;
		request->result = result;
		request->write.data = data;
		request->write.size = size;
		lsCacheQueue(count);
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

int lsCacheRequestSeek(LsStream *stream, void **handle, SceUInt64 position, int *result)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;

	if (g_lsGlobals.cacheRequests == 0)
		return 0;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->type = LS_CACHE_REQUEST_SEEK;
		request->stream = stream;
		request->running = 0;
		request->handle = handle;
		request->result = result;
		request->position = position;
		lsCacheQueue(count);
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

int lsCacheRequestTruncate(LsStream *stream, void **handle, SceUInt64 length, int *result)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;

	if (g_lsGlobals.cacheRequests == 0)
		return 0;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->type = LS_CACHE_REQUEST_TRUNCATE;
		request->stream = stream;
		request->running = 0;
		request->handle = handle;
		request->result = result;
		request->position = length;
		lsCacheQueue(count);
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

int lsCacheRequestClose(LsStream *stream, void **handle)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;

	if (g_lsGlobals.cacheRequests == 0)
		return 0;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->stream = stream;
		request->type = LS_CACHE_REQUEST_CLOSE;
		request->running = 0;
		request->handle = handle;
		request->result = 0;
		lsCacheQueue(count);
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

/* Waits, with both locks released, until no request on the file is queued or the stream closes. */
void lsCacheWaitHandle(LsStream *stream, void **handle)
{
	SceUInt32 count;

	if (g_lsGlobals.cacheRequests == 0 || g_lsGlobals.cacheRequestCount == 0)
		return;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = g_lsGlobals.cacheRequestCount;
	while (count != 0) {
		SceUInt32 index = g_lsGlobals.cacheReadIndex;

		for (; count != 0; count--) {
			if (g_lsGlobals.cacheRequests[index].handle == handle)
				break;
			index = (index + 1) % LS_CACHE_REQUESTS;
		}
		if (count == 0)
			break;
		lsMutexUnlock(g_lsGlobals.cacheMutex);
		if (stream->closing)
			return;
		lsMutexUnlock(g_lsGlobals.mutex);
		lsThreadSleep(LS_CACHE_WAIT_US);
		lsMutexLock(g_lsGlobals.mutex, 0);
		if (stream->closing)
			return;
		lsMutexLock(g_lsGlobals.cacheMutex, 0);
		count = g_lsGlobals.cacheRequestCount;
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
}

/* Waits likewise until no queued or running write still reads from data..data+size. */
void lsCacheWaitWrites(LsStream *stream, const char *data, SceUInt32 size)
{
	SceUInt32 count;

	if (data == 0 || g_lsGlobals.cacheRequests == 0 || g_lsGlobals.cacheRequestCount == 0)
		return;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = g_lsGlobals.cacheRequestCount;
	while (count != 0) {
		SceUInt32 index = g_lsGlobals.cacheReadIndex;

		for (; count != 0; count--) {
			const LsCacheRequest *request = &g_lsGlobals.cacheRequests[index];

			if ((request->type == LS_CACHE_REQUEST_WRITE || request->running == LS_CACHE_REQUEST_WRITE)
					&& data < request->write.data + request->write.size
					&& data + size > request->write.data)
				break;
			index = (index + 1) % LS_CACHE_REQUESTS;
		}
		if (count == 0)
			break;
		lsMutexUnlock(g_lsGlobals.cacheMutex);
		if (stream->closing)
			return;
		lsMutexUnlock(g_lsGlobals.mutex);
		lsThreadSleep(LS_CACHE_WAIT_US);
		lsMutexLock(g_lsGlobals.mutex, 0);
		if (stream->closing)
			return;
		lsMutexLock(g_lsGlobals.cacheMutex, 0);
		count = g_lsGlobals.cacheRequestCount;
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
}

/*
 * Cancels the queued requests on a file: a queued close stays (and an abort follows it) unless
 * the file's create was cancelled too.
 */
int lsCacheCancelRequests(LsStream *stream, void **handle)
{
	int error = 0;

	if (g_lsGlobals.cacheRequests == 0)
		return 0;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	if (g_lsGlobals.cacheRequestCount != 0) {
		SceUInt32 index = g_lsGlobals.cacheReadIndex;
		SceUInt32 count = g_lsGlobals.cacheRequestCount;
		SceUInt32 i;
		char createCancelled = 0;
		char abortPending = 0;

		for (i = 0; i < count; i++) {
			LsCacheRequest *request = &g_lsGlobals.cacheRequests[index];

			if (request->handle == handle) {
				int type = request->type;

				if (type == LS_CACHE_REQUEST_CREATE || type == LS_CACHE_REQUEST_WRITE
						|| type == LS_CACHE_REQUEST_SEEK || type == LS_CACHE_REQUEST_TRUNCATE
						|| type == LS_CACHE_REQUEST_CLOSE) {
					if (type == LS_CACHE_REQUEST_CLOSE && !createCancelled) {
						abortPending = 1;
					} else {
						if (type == LS_CACHE_REQUEST_CREATE) {
							createCancelled = 1;
							lsFree(request->create.url);
							request->create.url = 0;
							count = g_lsGlobals.cacheRequestCount;
						}
						request->type = 0;
						request->handle = 0;
					}
				}
			}
			index = (index + 1) % LS_CACHE_REQUESTS;
		}
		if (abortPending) {
			if (count == LS_CACHE_REQUESTS) {
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				lsCacheWaitStream(stream);
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				count = g_lsGlobals.cacheRequestCount;
			}
			if (count >= LS_CACHE_REQUESTS) {
				error = LS_ERROR_NO_MEMORY;
			} else {
				LsCacheRequest *request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];

				request->type = LS_CACHE_REQUEST_ABORT;
				request->stream = stream;
				request->running = 0;
				request->handle = handle;
				request->result = 0;
				lsCacheQueue(count);
			}
		}
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

/* Cancels every queued request but the closes. */
int lsCacheCancelPending(void)
{
	if (g_lsGlobals.cacheRequests == 0)
		return 0;
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	if (g_lsGlobals.cacheRequestCount != 0) {
		SceUInt32 count = g_lsGlobals.cacheRequestCount;
		SceUInt32 index = g_lsGlobals.cacheReadIndex;
		LsCacheRequest *requests = g_lsGlobals.cacheRequests;
		SceUInt32 i;

		for (i = 0; i < count; i++) {
			LsCacheRequest *request = &requests[index];

			if (request->type != 0 && request->type != LS_CACHE_REQUEST_CLOSE) {
				request->type = 0;
				request->handle = 0;
				request->stream = 0;
			}
			index = (index + 1) % LS_CACHE_REQUESTS;
		}
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return 0;
}

int lsCacheRequestRemove(LsStream *stream, const char *url)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;
	SceSize size;

	if (g_lsGlobals.cacheRequests == 0) {
		error = lsCacheAttach(stream);
		if (error != 0)
			return error;
	}
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->type = LS_CACHE_REQUEST_REMOVE;
		request->stream = stream;
		request->running = 0;
		request->handle = 0;
		request->result = 0;
		size = lsUtilStrlen(url) + 1;
		request->url = (char *)lsAlloc(1, size);
		if (request->url != 0) {
			sceClibMemcpy_safe(request->url, url, size);
			lsCacheQueueRequest();
		} else {
			error = LS_ERROR_NO_MEMORY;
		}
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

int lsCacheRequestRemoveFile(LsStream *stream, LsSession *session, const char *url, int number, char other)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;
	SceSize size;

	if (g_lsGlobals.cacheRequests == 0) {
		error = lsCacheAttach(stream);
		if (error != 0)
			return error;
	}
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->type = LS_CACHE_REQUEST_REMOVE_FILE;
		request->stream = stream;
		request->running = 0;
		request->handle = 0;
		request->result = 0;
		size = lsUtilStrlen(url) + 1;
		request->removeFile.url = (char *)lsAlloc(1, size);
		if (request->removeFile.url != 0) {
			sceClibMemcpy_safe(request->removeFile.url, url, size);
			request->removeFile.session = session;
			request->removeFile.number = number;
			request->removeFile.other = other;
			lsCacheQueueRequest();
		} else {
			error = LS_ERROR_NO_MEMORY;
		}
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

/* Queues the removal of the files whose URLs match url, or of every file. */
int lsCacheRequestClear(LsStream *stream, const char *url)
{
	int error = 0;
	SceUInt32 count;
	LsCacheRequest *request;
	SceSize size;

	if (g_lsGlobals.cacheRequests == 0) {
		error = lsCacheAttach(stream);
		if (error != 0)
			return error;
	}
	lsMutexLock(g_lsGlobals.cacheMutex, 0);
	count = lsCacheReserve(stream);
	if (count >= LS_CACHE_REQUESTS) {
		error = LS_ERROR_NO_MEMORY;
	} else {
		request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];
		request->type = LS_CACHE_REQUEST_CLEAR;
		request->stream = stream;
		request->running = 0;
		request->handle = 0;
		request->result = 0;
		if (url != 0) {
			size = lsUtilStrlen(url) + 1;
			request->url = (char *)lsAlloc(1, size);
			if (request->url != 0)
				sceClibMemcpy_safe(request->url, url, size);
			else
				error = LS_ERROR_NO_MEMORY;
		} else {
			request->url = 0;
		}
		if (error == 0)
			lsCacheQueueRequest();
	}
	lsMutexUnlock(g_lsGlobals.cacheMutex);
	return error;
}

/* Queues a whole file: its create, its one write and its close. */
int lsCacheStoreFile(LsStream *stream, const char *url, const char *data, SceUInt32 size, void **handle,
	int *result)
{
	int error = lsCacheRequestCreate(stream, url, size, 0, handle, result);
	int closeError;

	if (error != 0)
		return error;
	error = lsCacheRequestWrite(stream, handle, data, size, result);
	closeError = lsCacheRequestClose(stream, handle);
	if (error == 0)
		error = closeError;
	return error;
}

/* A request the plugin found busy goes back at the end of the ring: its copy at the write index. */
static inline LsCacheRequest *lsCacheRequeue(int type, const LsCacheRequest *from)
{
	LsCacheRequest *request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheWriteIndex];

	request->type = type;
	request->running = 0;
	request->handle = 0;
	request->result = 0;
	request->stream = from->stream;
	return request;
}

/* Then the copy is queued; the thread is running, so no wake-up. */
static inline void lsCacheRequeued(void)
{
	g_lsGlobals.cacheWriteIndex = (g_lsGlobals.cacheWriteIndex + 1) % LS_CACHE_REQUESTS;
	g_lsGlobals.cacheRequestCount++;
}

/* The cache thread: carries out the queued requests in order, the cache mutex released around the plugin. */
static int lsCacheThread(void *arg)
{
	while (!g_lsGlobals.cacheThreadExit) {
		g_lsGlobals.cacheWaiting = 1;
		lsSemaWait(g_lsGlobals.cacheSema, 0);
		g_lsGlobals.cacheWaiting = 0;
		if (g_lsGlobals.cacheThreadExit)
			break;
		lsMutexLock(g_lsGlobals.cacheMutex, 0);
		while (!g_lsGlobals.cacheThreadExit && g_lsGlobals.cacheRequestCount != 0) {
			LsCacheRequest *request = &g_lsGlobals.cacheRequests[g_lsGlobals.cacheReadIndex];
			int type = request->type;

			request->type = 0;
			request->running = type;
			switch (type) {
			case LS_CACHE_REQUEST_CREATE: {
				LsCache *cache = g_lsGlobals.cache;
				void *handle = *request->handle;
				int *result = request->result;
				SceUInt64 size = request->create.size;
				char *url = request->create.url;
				const LsRecordParam *param = request->create.param;
				int error;

				*result = 0;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				error = lsCacheCreate(cache, url, size, param, g_lsGlobals.resolveTimeoutMs, &handle);
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				lsFree(request->create.url);
				request->create.url = 0;
				*request->handle = handle;
				if (error != 0)
					*result = error;
				break;
			}
			case LS_CACHE_REQUEST_WRITE: {
				void *handle = *request->handle;
				LsCache *cache = g_lsGlobals.cache;
				const char *data = request->write.data;
				SceUInt32 size = request->write.size;
				int *result = request->result;
				int error;

				if (handle == 0)
					break;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				do {
					SceUInt32 written = 0;

					error = lsCacheWrite(cache, handle, data, size, g_lsGlobals.abortTimeoutMs, &written);
					data += written;
					size -= written;
				} while (error == 0 && size != 0 && !g_lsGlobals.cacheThreadExit);
				if (error != 0 || g_lsGlobals.cacheThreadExit) {
					lsCacheAbort(cache, handle);
					lsCacheClose(cache, request->handle);
				}
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				if (error != 0 && *result == 0)
					*result = error;
				break;
			}
			case LS_CACHE_REQUEST_SEEK: {
				void *handle = *request->handle;
				LsCache *cache = g_lsGlobals.cache;
				int *result = request->result;
				int error;

				if (handle == 0)
					break;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				error = lsCacheSeek(cache, handle, request->position, 0);
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				if (error != 0 && *result == 0)
					*result = error;
				break;
			}
			case LS_CACHE_REQUEST_TRUNCATE: {
				void *handle = *request->handle;
				LsCache *cache = g_lsGlobals.cache;
				int *result = request->result;
				int error;

				if (handle == 0)
					break;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				error = lsCacheTruncate(cache, handle, request->position, 0);
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				if (error != 0 && *result == 0)
					*result = error;
				break;
			}
			case LS_CACHE_REQUEST_CLOSE:
				if (*request->handle == 0)
					break;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				lsCacheClose(g_lsGlobals.cache, request->handle);
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				break;
			case LS_CACHE_REQUEST_REMOVE: {
				char *url = request->url;
				int error;

				if (url == 0)
					break;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				error = lsCacheRemove(g_lsGlobals.cache, url);
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				if (error == LS_CACHE_ERROR_BUSY) {
					LsCacheRequest *again = lsCacheRequeue(LS_CACHE_REQUEST_REMOVE, request);

					again->url = request->url;
					lsCacheRequeued();
				} else {
					lsFree(request->url);
				}
				request->url = 0;
				break;
			}
			case LS_CACHE_REQUEST_REMOVE_FILE: {
				LsSession *session = request->removeFile.session;
				char *url = request->removeFile.url;
				int number = request->removeFile.number;
				char other = request->removeFile.other;
				int error;

				if (url == 0)
					break;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				error = lsCacheRemoveFile(session, g_lsGlobals.cache, url, number, other);
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				if (error == LS_CACHE_ERROR_BUSY) {
					LsCacheRequest *again;

					again = lsCacheRequeue(LS_CACHE_REQUEST_REMOVE_FILE, request);
					again->removeFile.session = session;
					again->removeFile.url = request->removeFile.url;
					again->removeFile.number = number;
					again->removeFile.other = other;
					lsCacheRequeued();
				} else {
					lsFree(request->removeFile.url);
				}
				request->removeFile.session = 0;	/* (sic) the URL is what was handed on or freed */
				break;
			}
			case LS_CACHE_REQUEST_ABORT: {
				void *handle = *request->handle;

				if (handle == 0)
					break;
				lsMutexUnlock(g_lsGlobals.cacheMutex);
				lsCacheAbort(g_lsGlobals.cache, &handle);	/* (sic) the handle's address */
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				break;
			}
			case LS_CACHE_REQUEST_CLEAR: {
				char *url = request->url;

				lsMutexUnlock(g_lsGlobals.cacheMutex);
				if (url != 0) {
					lsCacheRemoveMatching(g_lsGlobals.cache, url);
					lsFree(request->url);
					request->url = 0;
				} else {
					lsCacheRemoveAll(g_lsGlobals.cache);
				}
				lsMutexLock(g_lsGlobals.cacheMutex, 0);
				break;
			}
			default:
				break;
			}
			request->handle = 0;
			request->running = 0;
			g_lsGlobals.cacheReadIndex = (g_lsGlobals.cacheReadIndex + 1) % LS_CACHE_REQUESTS;
			g_lsGlobals.cacheRequestCount--;
		}
		lsMutexUnlock(g_lsGlobals.cacheMutex);
	}
	g_lsGlobals.cacheThreadExit = 0;
	lsThreadExit(0);
	return 0;
}

/*
 * Whether reads may go on after the reader ran dry: a recording session must first get two segments
 * past the one the underrun started at; any other session at once.
 */
int lsStreamUnderrunOver(LsStream *stream)
{
	LsSession *session = stream->session;

	if (session != 0) {
		if (session->flags & LS_SESSION_FLAG_RECORDING) {
			int start = session->underrunNumber;
			int last = session->variantLastNumbers[session->variantIndex];

			if (start < 0) {
				start = session->segmentNumber;
				session->underrunNumber = start;
			}
			if (last >= 0 && last - start >= 2) {
				session->underrunNumber = -1;
				return 1;
			}
		} else {
			return 1;
		}
	}
	return 0;
}
