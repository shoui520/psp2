/*
 * The stream library's global state: the system plugins it was initialized with, the callbacks
 * and plugin lists registered by name, the session and cache workers, the tuning parameters
 * copied from lsInitialize's parameters, and the cache of segment keys.
 *
 * Sony's binary keeps no names for this library beyond its object names ("LSGlobalsMutex" and
 * the like); every type, field and function name here is ours, taken from what the code does.
 */
#ifndef LS_GLOBALS_H
#define LS_GLOBALS_H

#include <scetypes.h>
#include <libkernel/libkernel.h>
#include "ls_plugin.h"
#include "ls_util.h"

#define LS_INFINITE			0xFFFFFFFF	/* a timeout or share that is off */

#define LS_ERROR_NOT_FOUND		((int)0x80010001)
#define LS_ERROR_INVALID_ARGUMENT	((int)0x80010002)
#define LS_ERROR_INVALID_PLUGIN		((int)0x80010008)	/* a plugin table with an empty slot */
#define LS_ERROR_HOOK_FALLBACK		((int)0x80010004)	/* a request hook leaves the URL to the I/O plugins */
#define LS_ERROR_INVALID_PLAYER		((int)0x80010009)
#define LS_ERROR_INVALID_HANDLE		((int)0x8001000A)
#define LS_ERROR_ALREADY_REGISTERED	((int)0x80010011)
#define LS_ERROR_NAME_TOO_LONG		((int)0x80010012)
#define LS_ERROR_HOOK_ABORTED		((int)0x80010013)
#define LS_ERROR_HOOK_FORBIDDEN		((int)0x80010017)
#define LS_ERROR_HOOK_UNAUTHORIZED	((int)0x80010018)
#define LS_ERROR_WRONG_THREAD		((int)0x80010015)	/* called from the session thread */
#define LS_ERROR_INVALID_FLAGS		((int)0x80010019)
#define LS_ERROR_HOOK_NOT_FOUND_URL	((int)0x8001001A)
#define LS_ERROR_HOOK_NOT_ACCEPTABLE	((int)0x80010024)
#define LS_ERROR_HOOK_CANCELLED		((int)0x8001001B)
#define LS_ERROR_HOOK_TIMEOUT		((int)0x8001001D)
#define LS_ERROR_HOOK_EXISTS		((int)0x8001001E)
#define LS_ERROR_HOOK_NOT_FOUND		((int)0x8001001F)
#define LS_ERROR_HOOK_REFUSED		((int)0x80010021)	/* also: the hook returned no data */
#define LS_ERROR_HOOK_BAD_STATUS	((int)0x80010022)
#define LS_ERROR_CONFLICTING_FLAGS	((int)0x80010023)
#define LS_ERROR_INVALID_SESSION	((int)0x8001000B)
#define LS_ERROR_INVALID_URL		((int)0x8001000C)
#define LS_ERROR_NO_PLAYLIST		((int)0x80010016)	/* the stream's session has loaded none */
#define LS_ERROR_NO_TIME		((int)0x8001001C)	/* the flags keep no program time */
#define LS_ERROR_NO_SEGMENT		((int)0x80010020)	/* the segment has no URL */
#define LS_ERROR_SESSION_ABORTED	((int)0x80040001)	/* the stream or its session is being closed */
#define LS_ERROR_NO_SESSION		((int)0x80040004)	/* the stream runs no session */
#define LS_ERROR_SESSION		((int)0x80080000)	/* the cached segment could not be repositioned */
#define LS_ERROR_ABORTED		((int)0x80080001)
#define LS_ERROR_DECRYPT		((int)0x80400000)	/* a segment block did not decrypt */
#define LS_ERROR_KEY_FAILED		((int)0x8008000A)
#define LS_ERROR_KEY_TIMEOUT		((int)0x80080012)
#define LS_ERROR_KEY_REFUSED		((int)0x80080017)
#define LS_ERROR_KEY_ABORTED		((int)0x80080018)
#define LS_ERROR_TRANSFER_ABORTED	((int)0x80400001)	/* nothing in this build returns it */
#define LS_ERROR_OPEN_REFUSED		((int)0x80080010)	/* the master playlist's server refused it */
#define LS_ERROR_NO_VARIANT		((int)0x80080006)	/* a program lists no variant */
#define LS_ERROR_PLAYLIST_FAILED	((int)0x80080014)
#define LS_ERROR_BAD_MASTER_PLAYLIST	((int)0xC0080002)	/* invalid, or listing no program */
#define LS_ERROR_NO_PLAYABLE_VARIANT	((int)0xC0080004)
#define LS_ERROR_OPEN_FAILED		((int)0xC0080008)	/* the master playlist could not be loaded */
#define LS_ERROR_VARIANT_NOT_FOUND	((int)0xC008000C)
#define LS_ERROR_OPEN_CANCELLED		((int)0xC0080015)
#define LS_ERROR_NOT_RECORDED		((int)0x8008000B)	/* the recorded segment cannot be played from the cache */
#define LS_ERROR_REFUSED		((int)0x80080013)
#define LS_ERROR_SESSION_RESET		((int)0x80080003)
#define LS_ERROR_SEGMENT_SKIPPED	((int)0x80080019)	/* a segment that kept failing was left out */
#define LS_ERROR_END_OF_STREAM		((int)0x80080005)
#define LS_ERROR_EMPTY_SEGMENT		((int)0x80800000)
#define LS_ERROR_SEGMENT_FAILED		((int)0x80800002)	/* a segment read failed */
#define LS_ERROR_SEGMENT_RETRY		((int)0x80800005)	/* the read failed in a way worth retrying */
#define LS_ERROR_SEGMENT_SHORT		((int)0x80800006)	/* the segment ended before its length */
#define LS_ERROR_POSITION_PENDING	((int)0x80800004)	/* the segment being read has no position yet */
#define LS_ERROR_NO_PROGRAMS		((int)0x8008000D)	/* the session has no program list */
#define LS_ERROR_INVALID_VARIANT	((int)0x8008000E)
#define LS_ERROR_SEEK_FAILED		((int)0x80080007)
#define LS_ERROR_PLAYLIST_NOT_FOUND	((int)0x80080009)
#define LS_ERROR_INVALID_PLAYLIST	((int)0x8008000F)
#define LS_ERROR_PLAYLIST_REFUSED	((int)0x80080011)
#define LS_ERROR_PLAYLIST_CANCELLED	((int)0xC0080016)
#define LS_ERROR_SEEK_SKIPPED		((int)0x80010016)	/* the data is before the switch's PTS: not delivered */
#define LS_ERROR_SWITCH_PENDING		((int)0x9008001A)	/* the switched variant has not reached the old PTS yet */
#define LS_ERROR_NOT_INITIALIZED	((int)0xC0010003)
#define LS_ERROR_VERSION		((int)0xC0010007)
#define LS_ERROR_AUDIO_INVALID		((int)0x80010016)	/* not what was looked for, or not enough of it */
#define LS_ERROR_AUDIO_INCOMPLETE	((int)0x80010025)	/* the packed audio header continues in the next read */
#define LS_ERROR_NO_AUDIO_FRAME		((int)0xC0800003)	/* the packed audio segment has no ADTS frame */
#define LS_ERROR_NO_MEMORY		((int)0xC001000D)
#define LS_SEGMENT_LENGTH_UNKNOWN	0x06400000	/* what a segment of no known length is taken to hold */
#define LS_ERROR_NO_HOST		((int)0xC0200003)	/* no host record at the index */
#define LS_ERROR_THREAD			((int)0xC001000E)	/* a thread could not be created */
#define LS_ERROR_NO_RESOURCES		((int)0xC001000F)
#define LS_ERROR_SEMA			((int)0xC0010010)	/* a semaphore could not be created */
#define LS_ERROR_INVALID_BUFFER		((int)0xC0040002)	/* a stream buffer below the minimum */

#define LS_VERSION	2

/* lsInitialize's flags (names ours). */
#define LS_FLAG_PTS		0x00000001	/* sessions track PTS: time seeks, the first PTS */
#define LS_FLAG_CACHE_ALWAYS	0x00000002	/* cache whatever #EXT-X-ALLOW-CACHE says */
#define LS_FLAG_CACHE_KEYS	0x00000004	/* the cache keeps segment keys */
#define LS_FLAG_CACHE_PLAYLISTS	0x00000008	/* the cache keeps playlists */
#define LS_FLAG_CACHE_SEGMENTS	0x00000010	/* the cache keeps segments */
#define LS_FLAG_KEEP_VARIANTS	0x00000040	/* keep every loaded variant's segments */
#define LS_FLAG_CONTINUOUS	0x00000080	/* segments without a discontinuity keep the demuxer's state */
#define LS_FLAG_PTS_SWITCH	0x00000100	/* a variant switch continues at the old variant's PTS, dropping the packets before it */
#define LS_FLAG_NULL_UNSYNCED	0x00000200	/* packets out of sync become null packets */
#define LS_FLAG_SWITCH_TABLES	0x00000400	/* the matched switch delivers the PAT and PMT first */
#define LS_FLAG_MEDIA_TIMES	0x00000800	/* media playlists keep their #EXT-X-PROGRAM-DATE-TIMEs */
#define LS_FLAG_MASTER_TIMES	0x00001000	/* master playlists keep them */
#define LS_FLAG_SWITCH_BY_SEQUENCE	0x00002000	/* a variant switch finds its segment by sequence, not time */
#define LS_FLAG_UNSCALED_REPORT	0x00004000	/* a restart starts below the reported bandwidth, not below it over pi */
#define LS_FLAG_NUMBER_BY_TIME	0x00010000	/* a new variant's numbers follow from the elapsed time */
#define LS_FLAG_SEEK_BY_TIME	0x00020000	/* a switch that missed the PTS looks its next segment up by time */
#define LS_FLAG_SKIP_MIXED_END	0x00040000	/* the first open sets aside a variant that ends unlike the one before */
#define LS_FLAG_SPLIT_FAILOVER	0x00080000	/* a failover switch does not continue the segment run */
#define LS_FLAG_AUD_FIRST	0x00100000	/* an access unit delimiter after an SPS moves in front of it */
#define LS_FLAG_SEQUENCE_NUMBERS	0x00200000	/* the library's numbers follow the media sequence */
#define LS_FLAG_RELOAD_MINIMUM	0x00400000	/* reload no later than the playlist's minimum */
#define LS_FLAG_CHECK_VERSION	0x00800000	/* playlists newer than version 3 fail */
#define LS_FLAG_LIVE_EDGE	0x01000000	/* live starts one segment nearer the end */
#define LS_FLAG_DIRECT_SWITCH	0x02000000	/* bandwidth switches go straight to the variant that fits, not a step */

/* The tables a system plugin's size is checked against: every slot must be set. */
#define LS_THREAD_PLUGIN_SIZE	24
#define LS_MUTEX_PLUGIN_SIZE	16
#define LS_SEMA_PLUGIN_SIZE	16
#define LS_MEM_PLUGIN_SIZE	8
#define LS_CRYPTO_PLUGIN_SIZE	20
#define LS_IO_PLUGIN_SIZE	24

/* The OS timeouts lsGlobalsInit sets; the library waits this long on its objects. */
#define LS_OS_TIMEOUT_DEFAULT	1000
#define LS_OS_SEMA_TIMEOUT	(-6)	/* lsSemaWait: the wait timed out */

/* lsInitialize's parameters, defaulted by lsInitParamInit. */
typedef struct LsInitParam {
	const LsMemPlugin *memPlugin;
	const LsThreadPlugin *threadPlugin;
	const LsMutexPlugin *mutexPlugin;
	const LsSemaPlugin *semaPlugin;
	int version;			/* LS_VERSION */
	int threadPriority;		/* the session and cache threads' */
	SceUInt32 flags;
	SceSize cacheThreadStackSize;
	SceUInt32 openTimeoutMs;
	SceUInt32 readTimeoutMs;
	SceUInt32 keyTimeoutMs;
	SceUInt32 connectTimeoutMs;
	SceUInt32 resolveTimeoutMs;
	SceUInt32 cacheTimeoutMs;
	SceUInt32 abortTimeoutMs;
	SceUInt32 stallTimeoutSec;	/* -1: none */
	SceUInt32 keyLifetimeSec;	/* -1: none */
	SceUInt32 retryDelayMs;
	SceUInt32 reloadTimeoutMs;	/* -1: none */
	SceUInt32 reloadPercent;
	SceUInt32 reloadDelayMs;
	SceUInt32 targetDurationPercent;
	SceUInt32 minimumSegments;
	SceUInt32 bufferPercent;
	SceUInt32 switchUpBuffer;		/* percent of the stream buffer filled before a switch up */
	SceUInt32 switchUpSegments;	/* segments played before a switch up */
	SceUInt32 bandwidthHistory;	/* at most LS_BANDWIDTH_HISTORY_MAX */
	SceUInt32 switchDownSegments;
	SceUInt32 seekWindow;
	SceUInt32 liveEdgeMinutes;
	SceUInt32 switchIntervalMs;
	SceUInt32 syncTolerance;
	SceUInt32 loadedVariantsMax;
	SceUInt32 nameLengthMax;	/* a registered plugin's name */
	SceSize fileSizeMax;		/* of a playlist or key lsIoGetFile loads */
	SceSize readBufferSize;		/* a session's and a stream's read buffer */
	int reloadExtraMs;
	SceUInt32 reloadIntervalMs;
	SceUInt32 switchUpWait;
} LsInitParam;

#define LS_BANDWIDTH_HISTORY_MAX	10

/* A plugin or callback registered by name: the lists are doubly linked. */
struct LsListNode {
	LsListNode *prev;
	LsListNode *next;
	const char *name;
};

struct LsCryptoNode : LsListNode {
	const LsCryptoPlugin *plugin;
};

struct LsHookNode : LsListNode {
	const void *hook;
	void *arg;
};

struct LsList {
	LsListNode *head;
	LsListNode *tail;
};

/* The first node whose name and the given one agree, ignoring case, over the shorter length. */
static inline LsListNode *lsListLookup(const char *name, LsListNode *node)
{
	SceUInt32 length = lsUtilStrlen(name);

	for (; node != 0; node = node->next) {
		SceUInt32 compared = lsUtilStrlen(node->name);

		if (compared >= length)
			compared = length;
		if (sceClibStrncasecmp(name, node->name, compared) == 0)
			break;
	}
	return node;
}

static inline void lsListAppend(LsList *list, LsListNode *node)
{
	node->prev = list->tail;
	node->next = 0;
	if (list->tail != 0)
		list->tail->next = node;
	else
		list->head = node;
	list->tail = node;
}

static inline void lsListRemove(LsList *list, LsListNode *node)
{
	if (node->prev != 0)
		node->prev->next = node->next;
	else
		list->head = node->next;
	if (node->next != 0)
		node->next->prev = node->prev;
	else
		list->tail = node->prev;
}

/* Segment keys by URL, most recently used first; the links are entry indexes, -1 ending them. */
#define LS_KEY_CACHE_ENTRIES	16
#define LS_KEY_SIZE		16

typedef struct LsKeyCacheEntry {
	SceUInt8 key[LS_KEY_SIZE * 2];	/* room for 256-bit keys; the library stores 128 */
	char *url;
	SceSize urlSize;
	SceInt8 prev;
	SceInt8 next;
} LsKeyCacheEntry;

struct LsPlayer;
struct LsStream;
struct LsSession;
struct LsCache;
struct LsCacheRequest;

/* What the error callback answers replaces the error. */
typedef int (*LsErrorCallback)(int error, struct LsPlayer *player, struct LsStream *stream, struct LsSession *session,
	void *arg);
typedef void (*LsEventCallback)(int event, struct LsPlayer *player, struct LsStream *stream, struct LsSession *session,
	void *arg);

/* A request hook fetches a URL itself instead of the I/O plugins. */
/* Fetches a segment key into key, at most keySize bytes. */
typedef int (*LsSessionHook)(const char *url, const char *method, const SceUInt8 *iv, SceSize ivSize, void *arg,
	void *key, SceSize keySize);
typedef int (*LsRequestHook)(const char *url, void *arg, void **data, SceUInt32 *size, const char *abort);

typedef struct LsGlobals {
	SceUInt64 sessionTime;			/* when the session thread started */
	const LsMemPlugin *memPlugin;
	const LsThreadPlugin *threadPlugin;
	const LsMutexPlugin *mutexPlugin;
	const LsSemaPlugin *semaPlugin;
	LsErrorCallback errorCallback;
	void *errorCallbackArg;
	LsEventCallback eventCallback;
	void *eventCallbackArg;
	const void *defaultRequestHook;
	void *defaultRequestHookArg;
	const void *defaultSessionHook;
	void *defaultSessionHookArg;
	SceUInt32 errorMask;
	SceUInt32 eventMask;
	LsList requestHooks;
	LsList sessionHooks;
	LsList ioPlugins;
	LsList cryptoPlugins;
	struct LsCache *cache;
	struct LsPlayer *playerHead;
	struct LsPlayer *playerTail;
	int version;
	int threadPriority;
	SceUID sessionSema;
	LsThread *sessionThread;
	LsMutex *mutex;
	SceSize cacheThreadStackSize;
	LsThread *cacheThread;
	SceUID cacheSema;
	LsMutex *cacheMutex;
	struct LsCacheRequest *cacheRequests;
	SceUInt32 cacheUsers;
	SceUInt32 cacheWriteIndex;
	SceUInt32 cacheReadIndex;
	SceUInt32 cacheRequestCount;
	SceUInt32 cacheStatistics[3];		/* nothing in this build touches them */
	SceUInt32 threadJoinTimeout;
	SceUInt32 mutexTimeout;
	SceUInt32 threadDestroyTimeout;
	SceUInt32 semaTimeout;
	SceUInt32 streamlistTimeout;
	SceUInt32 openTimeoutMs;
	SceUInt32 readTimeoutMs;
	SceUInt32 keyTimeoutMs;
	SceUInt32 connectTimeoutMs;
	SceUInt32 resolveTimeoutMs;
	SceUInt32 cacheTimeoutMs;
	SceUInt32 abortTimeoutMs;
	SceUInt32 stallTimeoutUs;		/* -1: none */
	SceUInt32 keyLifetimeUs;		/* -1: none */
	SceUInt32 retryDelayUs;
	SceUInt32 reloadTimeoutUs;		/* -1: none */
	SceUInt32 reloadPercent;
	SceUInt32 reloadDelayUs;
	SceUInt32 targetDurationPercent;
	SceUInt32 minimumSegments;
	SceUInt32 bufferPercent;
	SceUInt32 switchDownLimit;
	SceUInt32 switchUpBuffer;
	SceUInt32 switchUpSegments;
	SceUInt32 bandwidthHistory;
	SceUInt32 switchDownSegments;
	SceUInt32 seekWindow;
	SceUInt32 liveEdgeMinutes;
	SceUInt32 switchIntervalUs;
	SceUInt32 syncTolerance;
	SceUInt32 loadedVariantsMax;
	int reloadExtraMs;
	SceUInt32 switchUpWait;
	SceUInt32 reloadIntervalMs;
	SceUInt32 nameLengthMax;
	SceSize fileSizeMax;		/* of a playlist or key lsIoGetFile loads */
	SceSize readBufferSize;		/* a session's and a stream's read buffer */
	SceUInt32 flags;
	LsKeyCacheEntry keyCache[LS_KEY_CACHE_ENTRIES];
	SceInt8 keyCacheHead;			/* most recently used */
	SceInt8 keyCacheTail;
	SceInt8 keyCacheFree;			/* the next unused entry, -1 when all are used */
	char initialized;
	char sessionThreadExit;
	char inRequestHook;
	char cacheWaiting;			/* the cache thread waits on cacheSema */
	char cacheThreadExit;
} LsGlobals;

extern LsGlobals g_lsGlobals;

/* ls_globals.cpp */
int lsCryptoRegisterPlugin(const char *method, const LsCryptoPlugin *plugin);
int lsCryptoGetVersion(const LsCryptoNode *node);
int lsCryptoOpen(const LsCryptoNode *node, int *handle);
int lsCryptoDecrypt(const LsCryptoNode *node, int handle, const SceUInt8 *source, SceUInt32 size, const void *key,
	SceUInt32 keySize, const SceUInt8 *iv, SceUInt32 nextIvSize, int padding, SceUInt8 *destination,
	SceUInt32 destinationSize, SceUInt32 *decryptedSize, void *nextIv);
int lsCryptoEncrypt(const LsCryptoNode *node, int handle);
int lsCryptoClose(const LsCryptoNode *node, int *handle);
int lsGlobalsInit(const LsInitParam *param);
void lsGlobalsTerm(void);
int lsSetErrorCallback(SceUInt32 mask, LsErrorCallback callback, void *arg);
int lsSetEventCallback(SceUInt32 mask, LsEventCallback callback, void *arg);
LsListNode *lsListFind(const char *name, LsListNode *node);
int lsRegisterRequestHook(const char *prefix, const void *hook, void *arg);
int lsRegisterSessionHook(const char *prefix, const void *hook, void *arg);
LsRequestHook lsFindRequestHook(const char *url, void **arg);
int lsCallRequestHook(LsRequestHook hook, void *arg, const char *url, void **data, SceUInt32 *size,
	const char *abort);
void lsFindSessionHook(const char *url, const void **hook, void **arg);
int lsCallSessionHook(struct LsStream *stream, struct LsSession *session, LsSessionHook hook, void *arg,
	const char *url, const char *method, const SceUInt8 *iv, SceSize ivSize, void *key, SceSize keySize);

/* ls_os.cpp: the plugins' calls; a failure answers 0 for an object */
LsThread *lsThreadCreate(LsThreadFunc func, void *arg, int priority, SceSize stackSize, const char *name);
void lsThreadSleep(SceUInt32 us);
void lsThreadJoin(LsThread *thread);
char lsThreadIsCurrent(LsThread *thread);
void lsThreadExit(int status);	/* the status goes unused */
void lsThreadDestroy(LsThread **thread);
LsMutex *lsMutexCreate(const char *name);
void lsMutexDestroy(LsMutex **mutex);
int lsMutexLock(LsMutex *mutex, int timeoutMs);
int lsMutexUnlock(LsMutex *mutex);
SceUID lsSemaCreate(int maxCount, const char *name);
int lsSemaWait(SceUID sema, SceUInt32 timeoutMs);
int lsSemaSignal(SceUID sema);
void lsSemaDestroy(SceUID *sema);
int lsTableCheck(const void *table, SceSize size);
int lsSleepUnlessAborted(const SceUInt8 *abort, SceUInt32 us, SceUInt32 step);
const char *lsFindTsExtension(const char *url);
const char *lsFindAudioExtension(const char *url);

/* ls_io.cpp */
struct LsIoNode;
int lsIoAbortUnlocked(struct LsIoNode *io, LsHttpHandle *handle);
int lsIoAbort(struct LsIoNode *io, LsHttpHandle *handle);
int lsIoClose(struct LsIoNode *io, LsHttpHandle **handle);

/* ls_mem.cpp */
void *lsAlloc(SceSize alignment, SceSize size);
void lsFree(void *memory);

/* ls_keycache.cpp */
void lsKeyCacheInit(void);
void lsKeyCacheClear(void);
int lsKeyCacheFind(struct LsSession *session, const char *url, void *key);
void lsKeyCacheAdd(struct LsSession *session, const void *url, SceSize urlSize, const void *key);

/* ls_init.cpp */
int lsInitParamInit(LsInitParam *param);
int lsInitialize(const LsInitParam *param);
int lsPoll(void);
int lsCloseAll(void);
int lsTerminate(void);

/* ls_session.cpp */
int lsSessionInit(void);
void lsSessionTerm(void);
int lsSessionPoll(void);
int lsSessionCloseAll(void);

/* ls_m3u8.cpp */
#define LS_M3U8_BUFFER_SIZE	4096

int lsM3u8Init(SceSize bufferSize);
void lsM3u8Term(void);
void lsM3u8SetMediaTimes(char enable);
void lsM3u8SetMasterTimes(char enable);

#endif
