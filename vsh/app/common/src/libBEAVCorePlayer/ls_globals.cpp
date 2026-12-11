/*
 * The stream library's global state: the crypto plugins by method name, lsInitialize's copy of
 * its parameters, the error and event callbacks, and the request and session hooks by URL prefix.
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_util.h"
#include "ls_cache.h"

#define LS_US_PER_SEC	1000000
#define LS_US_PER_MS	1000

LsGlobals g_lsGlobals;

int lsCryptoRegisterPlugin(const char *method, const LsCryptoPlugin *plugin)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	LsCryptoNode *node;

	lsMutexLock(mutex, 0);
	if (!g_lsGlobals.initialized) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NOT_INITIALIZED;
	}
	if (method == 0 || *method == '\0') {
		lsMutexUnlock(mutex);
		return LS_ERROR_INVALID_ARGUMENT;
	}
	node = static_cast<LsCryptoNode *>(lsListFind(method, g_lsGlobals.cryptoPlugins.head));
	if (plugin == 0) {
		if (node != 0) {
			lsListRemove(&g_lsGlobals.cryptoPlugins, node);
			lsFree(node);
		}
		lsMutexUnlock(mutex);
		return 0;
	}
	if (lsTableCheck(plugin, LS_CRYPTO_PLUGIN_SIZE) != 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_INVALID_PLUGIN;
	}
	if ((SceUInt32)lsUtilStrlen(method) > g_lsGlobals.nameLengthMax) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NAME_TOO_LONG;
	}
	if (node != 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_ALREADY_REGISTERED;
	}
	node = static_cast<LsCryptoNode *>(lsAlloc(4, sizeof(LsCryptoNode)));
	if (node == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NO_MEMORY;
	}
	node->name = method;
	node->plugin = plugin;
	lsListAppend(&g_lsGlobals.cryptoPlugins, node);
	lsMutexUnlock(mutex);
	return 0;
}

/* The crypto plugin's calls run with the globals unlocked. */
int lsCryptoGetVersion(const LsCryptoNode *node)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = node->plugin->getVersion();
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

int lsCryptoOpen(const LsCryptoNode *node, int *handle)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = node->plugin->open(handle);
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

int lsCryptoDecrypt(const LsCryptoNode *node, int handle, const SceUInt8 *source, SceUInt32 size, const void *key,
	SceUInt32 keySize, const SceUInt8 *iv, SceUInt32 nextIvSize, int padding, SceUInt8 *destination,
	SceUInt32 destinationSize, SceUInt32 *decryptedSize, void *nextIv)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = node->plugin->decrypt(handle, source, size, key, keySize, iv, nextIvSize, padding, destination,
		destinationSize, decryptedSize, nextIv);
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

int lsCryptoEncrypt(const LsCryptoNode *node, int handle)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = node->plugin->encrypt(handle);
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

int lsCryptoClose(const LsCryptoNode *node, int *handle)
{
	int result;

	lsMutexUnlock(g_lsGlobals.mutex);
	result = node->plugin->close(handle);
	lsMutexLock(g_lsGlobals.mutex, 0);
	return result;
}

int lsGlobalsInit(const LsInitParam *param)
{
	const LsThreadPlugin *threadPlugin;
	const LsMutexPlugin *mutexPlugin;
	const LsSemaPlugin *semaPlugin;
	SceUInt32 flags;

	sceClibMemset(&g_lsGlobals, 0, sizeof(g_lsGlobals));
	flags = param->flags;
	if (flags == 0 && ((flags & 0x80) || (flags & 0x200) || (flags & 0x400)))
		return LS_ERROR_INVALID_FLAGS;
	if (!(flags & 0x80) && (flags & 0x100))
		return LS_ERROR_CONFLICTING_FLAGS;
	g_lsGlobals.threadJoinTimeout = LS_OS_TIMEOUT_DEFAULT;
	g_lsGlobals.mutexTimeout = LS_OS_TIMEOUT_DEFAULT;
	g_lsGlobals.threadDestroyTimeout = LS_OS_TIMEOUT_DEFAULT;
	g_lsGlobals.semaTimeout = LS_OS_TIMEOUT_DEFAULT;
	g_lsGlobals.streamlistTimeout = LS_OS_TIMEOUT_DEFAULT;
	g_lsGlobals.switchDownLimit = LS_BANDWIDTH_HISTORY_MAX;
	if (param->version != LS_VERSION)
		return LS_ERROR_VERSION;
	g_lsGlobals.memPlugin = param->memPlugin;
	if (param->version != 0) {
		if (param->threadPlugin == 0)
			return LS_ERROR_INVALID_ARGUMENT;
		if (param->mutexPlugin == 0)
			return LS_ERROR_INVALID_ARGUMENT;
		if (param->semaPlugin == 0)
			return LS_ERROR_INVALID_ARGUMENT;
		if (lsTableCheck(param->threadPlugin, LS_THREAD_PLUGIN_SIZE) != 0)
			return LS_ERROR_INVALID_PLUGIN;
		if (lsTableCheck(param->mutexPlugin, LS_MUTEX_PLUGIN_SIZE) != 0)
			return LS_ERROR_INVALID_PLUGIN;
		if (lsTableCheck(param->semaPlugin, LS_SEMA_PLUGIN_SIZE) != 0)
			return LS_ERROR_INVALID_PLUGIN;
		threadPlugin = param->threadPlugin;
		mutexPlugin = param->mutexPlugin;
		semaPlugin = param->semaPlugin;
	} else {
		semaPlugin = 0;
		threadPlugin = 0;
		mutexPlugin = 0;
	}
	g_lsGlobals.version = param->version;
	g_lsGlobals.threadPriority = param->threadPriority;
	g_lsGlobals.flags = param->flags;
	g_lsGlobals.cacheThreadStackSize = param->cacheThreadStackSize;
	g_lsGlobals.openTimeoutMs = param->openTimeoutMs;
	g_lsGlobals.readTimeoutMs = param->readTimeoutMs;
	g_lsGlobals.threadPlugin = threadPlugin;
	g_lsGlobals.semaPlugin = semaPlugin;
	g_lsGlobals.mutexPlugin = mutexPlugin;
	g_lsGlobals.keyTimeoutMs = param->keyTimeoutMs;
	g_lsGlobals.connectTimeoutMs = param->connectTimeoutMs;
	g_lsGlobals.resolveTimeoutMs = param->resolveTimeoutMs;
	g_lsGlobals.cacheTimeoutMs = param->cacheTimeoutMs;
	g_lsGlobals.abortTimeoutMs = param->abortTimeoutMs;
	g_lsGlobals.stallTimeoutUs = param->stallTimeoutSec == LS_INFINITE ? LS_INFINITE :
		param->stallTimeoutSec * LS_US_PER_SEC;
	g_lsGlobals.keyLifetimeUs = param->keyLifetimeSec == LS_INFINITE ? LS_INFINITE :
		param->keyLifetimeSec * LS_US_PER_SEC;
	g_lsGlobals.retryDelayUs = param->retryDelayMs * LS_US_PER_MS;
	g_lsGlobals.reloadTimeoutUs = param->reloadTimeoutMs == LS_INFINITE ? LS_INFINITE :
		param->reloadTimeoutMs * LS_US_PER_MS;
	g_lsGlobals.reloadPercent = param->reloadPercent;
	g_lsGlobals.reloadDelayUs = param->reloadDelayMs * LS_US_PER_MS;
	g_lsGlobals.targetDurationPercent = param->targetDurationPercent;
	g_lsGlobals.minimumSegments = param->minimumSegments;
	g_lsGlobals.bufferPercent = param->bufferPercent;
	g_lsGlobals.switchUpBuffer = param->switchUpBuffer;
	g_lsGlobals.switchUpSegments = param->switchUpSegments;
	g_lsGlobals.bandwidthHistory = param->bandwidthHistory > LS_BANDWIDTH_HISTORY_MAX ? LS_BANDWIDTH_HISTORY_MAX :
		param->bandwidthHistory;
	g_lsGlobals.switchDownSegments = param->switchDownSegments;
	g_lsGlobals.seekWindow = param->seekWindow;
	g_lsGlobals.liveEdgeMinutes = param->liveEdgeMinutes;
	g_lsGlobals.switchIntervalUs = param->switchIntervalMs * LS_US_PER_MS;
	g_lsGlobals.syncTolerance = param->syncTolerance;
	g_lsGlobals.nameLengthMax = param->nameLengthMax;
	g_lsGlobals.fileSizeMax = param->fileSizeMax;
	g_lsGlobals.readBufferSize = param->readBufferSize;
	g_lsGlobals.loadedVariantsMax = param->loadedVariantsMax;
	g_lsGlobals.reloadExtraMs = param->reloadExtraMs;
	g_lsGlobals.switchUpWait = param->switchUpWait;
	g_lsGlobals.reloadIntervalMs = param->reloadIntervalMs;
	g_lsGlobals.mutex = lsMutexCreate("LSGlobalsMutex");
	if (g_lsGlobals.mutex == 0)
		return LS_ERROR_NO_RESOURCES;
	lsKeyCacheInit();
	return 0;
}

/* Empties a list of registered plugins or hooks. */
static inline void lsListFreeAll(LsList *list)
{
	while (list->head != 0) {
		LsListNode *node = list->head;

		lsListRemove(list, node);
		lsFree(node);
	}
}

/* Stops the cache thread and frees what lsGlobalsInit and the registrations allocated. */
void lsGlobalsTerm(void)
{
	lsCacheStopThread();
	lsCacheFreeRequests();
	lsKeyCacheClear();
	lsListFreeAll(&g_lsGlobals.requestHooks);
	lsListFreeAll(&g_lsGlobals.sessionHooks);
	lsListFreeAll(&g_lsGlobals.ioPlugins);
	lsListFreeAll(&g_lsGlobals.cryptoPlugins);
	if (g_lsGlobals.cache != 0) {
		if (g_lsGlobals.cache->plugin != 0)
			g_lsGlobals.cache->plugin->term();
		lsFree(g_lsGlobals.cache);
	}
	lsMutexDestroy(&g_lsGlobals.mutex);
}

int lsSetErrorCallback(SceUInt32 mask, LsErrorCallback callback, void *arg)
{
	LsMutex *mutex = g_lsGlobals.mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (callback != 0 && mask == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	lsMutexLock(mutex, 0);
	g_lsGlobals.errorCallback = callback;
	g_lsGlobals.errorCallbackArg = arg;
	g_lsGlobals.errorMask = mask;
	lsMutexUnlock(mutex);
	return 0;
}

int lsSetEventCallback(SceUInt32 mask, LsEventCallback callback, void *arg)
{
	LsMutex *mutex = g_lsGlobals.mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (callback != 0 && mask == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	lsMutexLock(mutex, 0);
	g_lsGlobals.eventCallback = callback;
	g_lsGlobals.eventCallbackArg = arg;
	g_lsGlobals.eventMask = mask;
	lsMutexUnlock(mutex);
	return 0;
}

__attribute__((noinline)) LsListNode *lsListFind(const char *name, LsListNode *node)
{
	return lsListLookup(name, node);
}

/* A null prefix sets the default hook; a null hook removes the prefix's. */
int lsRegisterRequestHook(const char *prefix, const void *hook, void *arg)
{
	LsMutex *mutex;
	LsHookNode *node;
	int result = 0;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (prefix != 0) {
		if (hook != 0) {
			node = static_cast<LsHookNode *>(lsListLookup(prefix, g_lsGlobals.requestHooks.head));
			if (node != 0) {
				result = LS_ERROR_HOOK_EXISTS;
			} else {
				node = static_cast<LsHookNode *>(lsAlloc(4, sizeof(LsHookNode)));
				if (node != 0) {
					node->name = prefix;
					node->hook = hook;
					node->arg = arg;
					lsListAppend(&g_lsGlobals.requestHooks, node);
				} else {
					result = LS_ERROR_NO_MEMORY;
				}
			}
		} else {
			node = static_cast<LsHookNode *>(lsListLookup(prefix, g_lsGlobals.requestHooks.head));
			if (node != 0) {
				lsListRemove(&g_lsGlobals.requestHooks, node);
				lsFree(node);
			} else {
				result = LS_ERROR_HOOK_NOT_FOUND;
			}
		}
	} else {
		if (g_lsGlobals.defaultRequestHook != 0 && hook != 0) {
			result = LS_ERROR_HOOK_EXISTS;
		} else {
			g_lsGlobals.defaultRequestHook = hook;
			g_lsGlobals.defaultRequestHookArg = arg;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsRegisterSessionHook(const char *prefix, const void *hook, void *arg)
{
	LsMutex *mutex;
	LsHookNode *node;
	int result = 0;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (prefix != 0) {
		if (hook != 0) {
			node = static_cast<LsHookNode *>(lsListLookup(prefix, g_lsGlobals.sessionHooks.head));
			if (node != 0) {
				result = LS_ERROR_HOOK_EXISTS;
			} else {
				node = static_cast<LsHookNode *>(lsAlloc(4, sizeof(LsHookNode)));
				if (node != 0) {
					node->name = prefix;
					node->hook = hook;
					node->arg = arg;
					lsListAppend(&g_lsGlobals.sessionHooks, node);
				} else {
					result = LS_ERROR_NO_MEMORY;
				}
			}
		} else {
			node = static_cast<LsHookNode *>(lsListLookup(prefix, g_lsGlobals.sessionHooks.head));
			if (node != 0) {
				lsListRemove(&g_lsGlobals.sessionHooks, node);
				lsFree(node);
			} else {
				result = LS_ERROR_HOOK_NOT_FOUND;
			}
		}
	} else {
		/* Sony's check looks at the default's argument, not the default hook */
		if (g_lsGlobals.defaultSessionHookArg != 0 && hook != 0) {
			result = LS_ERROR_HOOK_EXISTS;
		} else {
			g_lsGlobals.defaultSessionHook = hook;
			g_lsGlobals.defaultSessionHookArg = arg;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* Reports an error to the error callback; its answer, or the error itself when no callback takes it. */
int lsReportError(int error, LsPlayer *player, LsStream *stream, LsSession *session)
{
	LsErrorCallback callback = g_lsGlobals.errorCallback;

	if (callback != 0 && (g_lsGlobals.errorMask & error)) {
		SceUInt64 start = 0;
		void *arg;

		if (session != 0)
			start = sceKernelGetProcessTimeWide();
		if (stream != 0)
			stream->inErrorCallback = 1;
		arg = g_lsGlobals.errorCallbackArg;
		lsMutexUnlock(g_lsGlobals.mutex);
		error = callback(error, player, stream, session, arg);
		lsMutexLock(g_lsGlobals.mutex, 0);
		if (stream != 0)
			stream->inErrorCallback = 0;
		if (session != 0)
			session->callbackTime += sceKernelGetProcessTimeWide() - start;
	}
	return error;
}

void lsReportEvent(int event, LsPlayer *player, LsStream *stream, LsSession *session)
{
	LsEventCallback callback = g_lsGlobals.eventCallback;

	if (callback != 0 && (g_lsGlobals.eventMask & event)) {
		SceUInt64 start = 0;
		char slot = 0;
		void *arg;

		if (session != 0)
			start = sceKernelGetProcessTimeWide();
		if (stream != 0) {
			slot = lsThreadIsCurrent(stream->thread) & 1;
			stream->events[slot] = event;
			stream->inEventCallback = 1;
		}
		arg = g_lsGlobals.eventCallbackArg;
		lsMutexUnlock(g_lsGlobals.mutex);
		callback(event, player, stream, session, arg);
		lsMutexLock(g_lsGlobals.mutex, 0);
		if (stream != 0) {
			stream->inEventCallback = 0;
			stream->events[slot] = 0;
		}
		if (session != 0)
			session->callbackTime += sceKernelGetProcessTimeWide() - start;
	}
}

/* The URL's request hook and its argument, or the default ones. */
LsRequestHook lsFindRequestHook(const char *url, void **arg)
{
	LsHookNode *node;
	LsRequestHook hook;

	if (g_lsGlobals.requestHooks.head != 0) {
		node = static_cast<LsHookNode *>(lsListLookup(url, g_lsGlobals.requestHooks.head));
		if (node != 0) {
			hook = (LsRequestHook)node->hook;
			*arg = node->arg;
			if (hook != 0)
				return hook;
		}
	}
	hook = (LsRequestHook)g_lsGlobals.defaultRequestHook;
	*arg = g_lsGlobals.defaultRequestHookArg;
	return hook;
}

/* Calls a request hook with the globals unlocked. */
int lsCallRequestHook(LsRequestHook hook, void *arg, const char *url, void **data, SceUInt32 *size,
	const char *abort)
{
	int result;

	g_lsGlobals.inRequestHook = 1;
	lsMutexUnlock(g_lsGlobals.mutex);
	result = hook(url, arg, data, size, abort);
	lsMutexLock(g_lsGlobals.mutex, 0);
	g_lsGlobals.inRequestHook = 0;
	return result;
}

/* The URL's session hook and its argument, or the default ones. */
void lsFindSessionHook(const char *url, const void **hook, void **arg)
{
	LsHookNode *node = 0;
	const void *found;
	void *foundArg;

	if (g_lsGlobals.sessionHooks.head != 0)
		node = static_cast<LsHookNode *>(lsListLookup(url, g_lsGlobals.sessionHooks.head));
	if (node == 0 || (foundArg = node->arg, (found = node->hook) == 0)) {
		found = g_lsGlobals.defaultSessionHook;
		foundArg = g_lsGlobals.defaultSessionHookArg;
	}
	*hook = found;
	*arg = foundArg;
}

/* Calls a session hook with the globals unlocked, counting the time in the session's callback time. */
int lsCallSessionHook(LsStream *stream, LsSession *session, LsSessionHook hook, void *arg, const char *url,
	const char *method, const SceUInt8 *iv, SceSize ivSize, void *key, SceSize keySize)
{
	int result = 0;
	SceUInt64 start = 0;

	if (session != 0)
		start = sceKernelGetProcessTimeWide();
	if (hook != 0) {
		if (stream != 0)
			stream->inSessionHook = 1;
		lsMutexUnlock(g_lsGlobals.mutex);
		result = hook(url, method, iv, ivSize, arg, key, keySize);
		lsMutexLock(g_lsGlobals.mutex, 0);
		if (stream != 0)
			stream->inSessionHook = 0;
	}
	if (session != 0)
		session->callbackTime += sceKernelGetProcessTimeWide() - start;
	return result;
}
