/*
 * The stream library's cache of segment keys by key URL: LS_KEY_CACHE_ENTRIES entries kept in
 * most-recently-used order, the least recently used one reused when all are taken (names ours).
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"

#define LS_KEY_CACHE_END	(-1)

/* Forgets the key of the segments being read. */
void lsSessionClearKey(LsSession *session)
{
	session->keyMethod = 0;
	session->keySize = 0;
}

/* Forgets the key with its URL, which the key fetch builds in the read buffer. */
void lsSessionResetKey(LsSession *session)
{
	char *url = session->readBuffer;

	session->keyMethod = 0;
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
int lsKeyCacheFind(struct LsSession *session, const char *url, void *key)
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

/* Closes the decryption the session's segments were read through. */
void lsSessionCloseCrypto(LsSession *session)
{
	if (session->crypto != 0 && session->cryptoHandle != 0)
		lsCryptoClose(session->crypto, &session->cryptoHandle);
}
