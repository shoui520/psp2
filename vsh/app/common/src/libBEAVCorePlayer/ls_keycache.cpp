/*
 * The stream library's cache of segment keys by key URL: LS_KEY_CACHE_ENTRIES entries kept in
 * most-recently-used order, the least recently used one reused when all are taken (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_cache.h"
#include "ls_util.h"

#define LS_KEY_CACHE_END	(-1)

/* Forgets the key of the segments being read. */
void lsSessionClearKey(LsSession *session)
{
	session->ivSize = 0;
	session->keySize = 0;
}

/* Forgets the key with its URL, which the key fetch builds in the read buffer. */
void lsSessionResetKey(LsSession *session)
{
	char *url = session->readBuffer;

	session->ivSize = 0;
	session->keySize = 0;
	*url = '\0';
}

void lsKeyCacheInit(void)
{
	g_lsGlobals.keyCacheHead = LS_KEY_CACHE_END;
	g_lsGlobals.keyCacheTail = LS_KEY_CACHE_END;
	g_lsGlobals.keyCacheFree = 0;
	sceClibMemset(g_lsGlobals.keyCache, 0, sizeof(g_lsGlobals.keyCache));
}

void lsKeyCacheClear(void)
{
	int index;

	for (index = g_lsGlobals.keyCacheHead; index >= 0; index = g_lsGlobals.keyCache[index].next) {
		LsKeyCacheEntry *entry = &g_lsGlobals.keyCache[index];

		if (entry->url != 0) {
			lsFree(entry->url);
			entry->url = 0;
		}
	}
	g_lsGlobals.keyCacheTail = LS_KEY_CACHE_END;
	g_lsGlobals.keyCacheHead = LS_KEY_CACHE_END;
	g_lsGlobals.keyCacheFree = 0;
	sceClibMemset(g_lsGlobals.keyCache, 0, sizeof(g_lsGlobals.keyCache));
}

/* Copies the URL's key and makes its entry the most recently used; answers the entry, or -1. */
__attribute__((noinline)) int lsKeyCacheFind(struct LsSession *session, const char *url, void *key)
{
	int index;

	(void)session;
	index = g_lsGlobals.keyCacheHead;
	while (index >= 0) {
		LsKeyCacheEntry *entry = &g_lsGlobals.keyCache[index];
		int next = entry->next;

		if (sceClibStrncasecmp(url, g_lsGlobals.keyCache[index].url, g_lsGlobals.keyCache[index].urlSize) == 0) {
			int prev;

			sceClibMemcpy_safe(key, entry->key, LS_KEY_SIZE);
			prev = entry->prev;
			if (prev >= 0) {
				int head = g_lsGlobals.keyCacheHead;

				g_lsGlobals.keyCache[prev].next = next;
				if (next >= 0)
					g_lsGlobals.keyCache[next].prev = prev;
				else
					g_lsGlobals.keyCacheTail = prev;
				g_lsGlobals.keyCacheHead = index;
				g_lsGlobals.keyCache[head].prev = index;
				g_lsGlobals.keyCache[index].prev = LS_KEY_CACHE_END;
				g_lsGlobals.keyCache[index].next = head;
			}
			break;
		}
		index = next;
	}
	return index;
}

/* Stores a key as the most recently used, taking the least recently used entry when all are used. */
void lsKeyCacheAdd(struct LsSession *session, const void *url, SceSize urlSize, const void *key)
{
	LsKeyCacheEntry *entry;
	int index;
	int head;
	int prev;

	(void)session;
	index = g_lsGlobals.keyCacheFree;
	if (index < 0) {
		index = g_lsGlobals.keyCacheTail;
		entry = &g_lsGlobals.keyCache[index];
		prev = entry->prev;
		g_lsGlobals.keyCacheTail = prev;
		g_lsGlobals.keyCache[prev].next = LS_KEY_CACHE_END;
		if (g_lsGlobals.keyCache[index].url != 0 && urlSize > g_lsGlobals.keyCache[index].urlSize) {
			lsFree(g_lsGlobals.keyCache[index].url);
			g_lsGlobals.keyCache[index].url = 0;
			g_lsGlobals.keyCache[index].urlSize = 0;
		}
	} else {
		entry = &g_lsGlobals.keyCache[index];
		if (index >= LS_KEY_CACHE_ENTRIES - 1)
			g_lsGlobals.keyCacheFree = LS_KEY_CACHE_END;
		else
			g_lsGlobals.keyCacheFree++;
	}
	head = g_lsGlobals.keyCacheHead;
	g_lsGlobals.keyCache[index].next = head;
	g_lsGlobals.keyCache[index].prev = LS_KEY_CACHE_END;
	if (head < 0)
		g_lsGlobals.keyCacheTail = index;
	else
		g_lsGlobals.keyCache[head].prev = index;
	g_lsGlobals.keyCacheHead = index;
	sceClibMemcpy_safe(entry->key, key, LS_KEY_SIZE);
	if (g_lsGlobals.keyCache[index].url == 0) {
		g_lsGlobals.keyCache[index].url = (char *)lsAlloc(1, urlSize);
		g_lsGlobals.keyCache[index].urlSize = urlSize;
	}
	sceClibMemcpy_safe(g_lsGlobals.keyCache[index].url, url, urlSize);
}

/*
 * Loads the key of the segments: builds the key URL in the read buffer, with the session's query
 * appended when the URL has none, and opens the method's crypto plugin. The key comes from the key
 * cache, the cache's stored copy, the URL's session hook or the I/O plugins, retried until the
 * error is final, the stream runs dry or the retry time runs out. A fetched key is stored in the
 * cache.
 */
int lsSessionLoadKey(LsSession *session, const char *url, const char *method, const SceUInt8 *iv, SceSize ivSize)
{
	LsStream *stream = session->stream;
	SceUInt32 flags;
	int result;
	char timeshift;
	const char *query;
	SceSize queryLength;
	char recording;
	SceSize length;
	int found;
	char *key;
	int cacheResult;
	SceUInt64 start;
	LsKeyHost *host;
	int error;

	if (url == 0 || *url == '\0') {
		session->keySize = 0;
		return LS_ERROR_NOT_FOUND;
	}
	flags = session->flags;
	result = 0;
	timeshift = (flags & LS_SESSION_FLAG_TIMESHIFT) != 0;
	query = session->queries[LS_SESSION_QUERY_KEY];
	queryLength = session->queryLengths[LS_SESSION_QUERY_KEY];
	recording = (flags & LS_SESSION_FLAG_RECORDING) != 0;
	if (query == 0 && (flags & LS_SESSION_FLAG_QUERY_SEGMENT)) {
		query = session->queries[LS_SESSION_QUERY_PLAYLIST];
		queryLength = session->queryLengths[LS_SESSION_QUERY_PLAYLIST];
		if (query == 0 && (flags & LS_SESSION_FLAG_QUERY_PLAYLIST)) {
			query = session->queries[LS_SESSION_QUERY_SHARED];
			queryLength = session->queryLengths[LS_SESSION_QUERY_SHARED];
		}
	}
	length = lsUtilStrlen(url);
	if (sceClibStrchr(url, '?') != 0 || sceClibStrchr(url, '&') != 0 || query == 0) {
		query = 0;
		queryLength = 0;
		length++;
	}
	if (queryLength + length >= session->readBufferSize) {
		session->keySize = 0;
		return LS_ERROR_NOT_FOUND;
	}
	sceClibMemcpy_safe(session->readBuffer, url, length);
	if (query != 0) {
		sceClibMemcpy_safe(session->readBuffer + length, query, queryLength);
		length += queryLength + 1;
	}
	session->readBuffer[length] = '\0';
	found = lsKeyCacheFind(session, session->readBuffer, session->key);
	if (found < 0 || session->crypto == 0) {
		const LsCryptoNode *crypto;

		if (session->crypto != 0 && session->cryptoHandle != 0)
			lsCryptoClose(session->crypto, &session->cryptoHandle);
		crypto = static_cast<const LsCryptoNode *>(lsListFind(method, g_lsGlobals.cryptoPlugins.head));
		session->crypto = crypto;
		if (crypto == 0) {
			session->keySize = 0;
			return LS_ERROR_NOT_FOUND;
		}
		if (lsCryptoOpen(crypto, &session->cryptoHandle) != 0) {
			session->keySize = 0;
			return LS_ERROR_NOT_FOUND;
		}
	}
	if (found >= 0) {
		session->keySize = LS_KEY_SIZE;
		return result;
	}
	key = (char *)session->key;
	cacheResult = -9;
	if (g_lsGlobals.cache != 0 && (g_lsGlobals.flags & LS_FLAG_CACHE_KEYS)) {
		int stored;

		session->keySize = 0;
		stored = lsCacheGetFile(session, session->readBuffer, 0, 0, 0, &key, &session->keySize, LS_KEY_SIZE + 1, 1);
		if (session->keySize == LS_KEY_SIZE)
			cacheResult = stored;
		else
			cacheResult = -1;
	}
	if (cacheResult != 0) {
		start = sceKernelGetProcessTimeWide();
		host = 0;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS)
			host = lsSessionFindKeyHost(session, session->readBuffer);
		error = 0;
		session->keySize = 0;
		for (;;) {
			LsSessionHook hook = 0;
			void *hookArg = 0;
			SceUInt64 now;
			LsStream *owner;
			SceUInt64 limit;

			lsFindSessionHook(session->readBuffer, (const void **)&hook, &hookArg);
			if (hook != 0) {
				SceUInt64 hookStart = 0;

				session->keyIo = 0;
				session->keyHandle = 0;
				if (host != 0) {
					host->hookRequests++;
					hookStart = sceKernelGetProcessTimeWide();
				}
				error = lsCallSessionHook(session->stream, session, hook, hookArg, session->readBuffer, method, iv,
					ivSize, key, LS_KEY_SIZE + 1);
				if (host != 0) {
					if (error != 0) {
						host->hookFailures++;
					} else {
						SceUInt64 elapsed = sceKernelGetProcessTimeWide() - hookStart;
						float rate = (float)((SceUInt64)(LS_KEY_SIZE * 8 * 1000000) / elapsed) / 1000.0f;

						host->hookRateMinimum = (host->hookRateMinimum == 0.0f || rate <= host->hookRateMinimum) ?
							rate : host->hookRateMinimum;
						host->hookRateMaximum = (rate >= host->hookRateMaximum) ? rate : host->hookRateMaximum;
						host->hookRateAverage = (host->hookRateAverage != 0.0f) ?
							(host->hookRateAverage + rate) * 0.5f : rate;
					}
				}
				switch (error) {
				case 0:
				case LS_ERROR_NO_MEMORY:
					break;
				case LS_ERROR_HOOK_ABORTED:
					if (host != 0)
						host->hookAborted++;
					error = LS_ERROR_KEY_ABORTED;
					break;
				case LS_ERROR_HOOK_FORBIDDEN:
				case LS_ERROR_HOOK_UNAUTHORIZED:
					if (host != 0)
						host->hookForbidden++;
					error = LS_ERROR_HOOK_FORBIDDEN;
					break;
				case LS_ERROR_HOOK_NOT_FOUND_URL:
					if (host != 0)
						host->hookNotFound++;
					break;
				case LS_ERROR_HOOK_CANCELLED:
					break;
				case LS_ERROR_HOOK_TIMEOUT:
					if (host != 0)
						host->hookTimeouts++;
					error = LS_ERROR_KEY_TIMEOUT;
					break;
				case LS_ERROR_HOOK_REFUSED:
					if (host != 0)
						host->hookRefused++;
					error = LS_ERROR_KEY_REFUSED;
					break;
				case LS_ERROR_HOOK_BAD_STATUS:
					if (host != 0)
						host->hookBadStatus++;
					error = LS_ERROR_HOOK_FORBIDDEN;
					break;
				default:
					if (host != 0)
						host->hookErrors++;
					error = LS_ERROR_KEY_FAILED;
					break;
				}
			} else {
				switch (lsIoGetFile(session, session->readBuffer, &key, &session->keySize, LS_KEY_SIZE + 1,
					&host->stats, &session->keyIo, &session->keyHandle)) {
				case 0:
					error = 0;
					break;
				case -24:
					error = LS_ERROR_KEY_REFUSED;
					break;
				case -23:
					error = LS_ERROR_KEY_TIMEOUT;
					break;
				case -18:
				case -15:
				case -10:
					error = LS_ERROR_HOOK_FORBIDDEN;
					break;
				case -16:
					error = LS_ERROR_KEY_ABORTED;
					break;
				case -14:
					error = LS_ERROR_HOOK_NOT_FOUND_URL;
					break;
				case -12:
					error = LS_ERROR_NO_MEMORY;
					break;
				case -11:
					error = LS_ERROR_HOOK_CANCELLED;
					break;
				case -9:
					error = LS_ERROR_KEY_FAILED;
					break;
				case -7:
					error = LS_ERROR_HOOK_FALLBACK;
					break;
				default:
					error = LS_ERROR_NOT_FOUND;
					break;
				}
			}
			if (session->abort)
				return LS_ERROR_ABORTED;
			if (error == 0)
				break;
			now = sceKernelGetProcessTimeWide();
			owner = session->stream;
			if (error == LS_ERROR_KEY_FAILED || error == LS_ERROR_KEY_ABORTED || error == LS_ERROR_KEY_REFUSED ||
				error == LS_ERROR_KEY_TIMEOUT || error == LS_ERROR_HOOK_NOT_FOUND_URL || error == LS_ERROR_NO_MEMORY) {
				int report;

				if (session->fatalError == 0 && error == LS_ERROR_NO_MEMORY)
					session->fatalError = LS_ERROR_NO_MEMORY;
				report = lsReportError(error, owner->player, owner, session);
				if (session->abort)
					return LS_ERROR_ABORTED;
				if (error != LS_ERROR_NO_MEMORY && report == 0) {
					error = 0;
					start = now;
				}
			}
			if (error == LS_ERROR_KEY_FAILED || error == LS_ERROR_KEY_ABORTED || error == LS_ERROR_KEY_REFUSED ||
				error == LS_ERROR_NO_MEMORY)
				break;
			limit = (SceUInt64)-1;
			if (g_lsGlobals.targetDurationPercent != LS_INFINITE)
				limit = (SceUInt64)session->segmentDuration * g_lsGlobals.targetDurationPercent * 1000 / 100;
			if (error == LS_ERROR_HOOK_NOT_FOUND_URL && stream->bufferedBytes == 0) {
				SceUInt64 deadline = stream->deliverDeadline;

				if (deadline == 0 ||
					(g_lsGlobals.keyLifetimeUs != LS_INFINITE && now > deadline + g_lsGlobals.keyLifetimeUs))
					break;
				if (session->endOfStream)
					break;
			}
			if (error != LS_ERROR_HOOK_NOT_FOUND_URL && limit != (SceUInt64)-1 && now - start >= limit)
				break;
			if (lsSleepUnlessAborted((const SceUInt8 *)&session->abort, g_lsGlobals.reloadDelayUs, 100000) != 0)
				return LS_ERROR_ABORTED;
			if (error == 0)
				break;
		}
		if (error != 0)
			return error;
		session->keySize = LS_KEY_SIZE;
	}
	lsKeyCacheAdd(session, session->readBuffer, length, session->key);
	if (cacheResult != 0 && g_lsGlobals.cache != 0 && (g_lsGlobals.flags & LS_FLAG_CACHE_KEYS) && session->cacheAllowed &&
		!recording && (session->flags & LS_SESSION_FLAG_NO_CACHE) == 0 && !session->abort) {
		int recordError;

		if (session->keyRecorded) {
			lsCacheWaitHandle(session->stream, &session->keyRecordHandle);
			session->keyRecordHandle = 0;
			session->keyRecorded = 0;
		}
		recordError = session->keyRecordError;
		if (recordError == -11) {
			if (timeshift) {
				session->fatalError = LS_CACHE_ERROR_PLUGIN_NOT_FOUND;
				return LS_CACHE_ERROR_PLUGIN_NOT_FOUND;
			}
		} else if (recordError == LS_CACHE_ERROR_NO_MEMORY || recordError == -28) {
			session->fatalError = LS_ERROR_NO_MEMORY;
			return LS_ERROR_NO_MEMORY;
		}
		error = lsCacheStoreFile(session->stream, session->readBuffer, (const char *)session->key, session->keySize,
			&session->keyRecordHandle, &session->keyRecordError);
		if (error == 0)
			session->keyRecorded = 1;
		if (error == LS_ERROR_NO_MEMORY || error == LS_CACHE_ERROR_PLUGIN_NOT_FOUND) {
			session->fatalError = error;
			return error;
		}
	}
	return result;
}

/* Takes the playlist's IV of the segments; answers not found unless it is LS_M3U8_IV_SIZE bytes. */
int lsSessionSetIv(LsSession *session, const SceUInt8 *iv, SceSize size)
{
	if (iv != 0 && size == LS_M3U8_IV_SIZE) {
		sceClibMemcpy_safe(session->iv, iv, LS_M3U8_IV_SIZE);
		session->ivSize = LS_M3U8_IV_SIZE;
		return 0;
	}
	session->ivSize = 0;
	return LS_ERROR_NOT_FOUND;
}

/* Closes the decryption the session's segments were read through. */
void lsSessionCloseCrypto(LsSession *session)
{
	if (session->crypto != 0 && session->cryptoHandle != 0)
		lsCryptoClose(session->crypto, &session->cryptoHandle);
}
