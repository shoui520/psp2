/*
 * The stream library's players and its session thread. The player calls apply settings and
 * requests to every stream a player holds; the session thread wakes when signalled, at the
 * latest every second, and polls the open streams with the globals locked (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_mem.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_util.h"

#define LS_SESSION_THREAD_STACK	0x8000
#define LS_SESSION_POLL_MS	1000
#define LS_SESSION_STOP_POLL_US	1000

int lsSessionThread(void *arg);

/* Starts the session thread at the priority given. */
int lsSessionStart(int priority)
{
	g_lsGlobals.sessionThreadExit = 0;
	g_lsGlobals.sessionSema = lsSemaCreate(256, "LSSessionSignal");
	if (g_lsGlobals.sessionSema == 0)
		return LS_ERROR_SEMA;
	g_lsGlobals.sessionThread = lsThreadCreate(lsSessionThread, 0, priority, LS_SESSION_THREAD_STACK,
		"LSSessionThread");
	if (g_lsGlobals.sessionThread != 0)
		return 0;
	lsSemaDestroy(&g_lsGlobals.sessionSema);
	return LS_ERROR_THREAD;
}

int lsSessionInit(void)
{
	if (g_lsGlobals.version == 0)
		return 0;
	return lsSessionStart(g_lsGlobals.threadPriority);
}

/* Marks every player closing and stops the session thread. */
void lsSessionStopThread(void)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	LsPlayer *player;

	lsMutexLock(mutex, 0);
	for (player = g_lsGlobals.playerHead; player != 0; player = player->next)
		player->closing = 1;
	g_lsGlobals.sessionThreadExit = 1;
	lsMutexUnlock(mutex);
	while (g_lsGlobals.sessionThreadExit) {
		lsSemaSignal(g_lsGlobals.sessionSema);
		lsThreadSleep(LS_SESSION_STOP_POLL_US);
	}
	lsThreadDestroy(&g_lsGlobals.sessionThread);
	lsSemaDestroy(&g_lsGlobals.sessionSema);
}

/* Stops the streams' threads and the session thread, then destroys every player. */
void lsSessionTerm(void)
{
	LsPlayer *player;

	if (g_lsGlobals.version != 0) {
		if (g_lsGlobals.version == LS_VERSION) {
			for (player = g_lsGlobals.playerHead; player != 0; player = player->next) {
				LsStream *stream;

				for (stream = player->streamHead; stream != 0; stream = stream->next)
					lsStreamStop(stream);
			}
		}
		lsSessionStopThread();
	}
	while (g_lsGlobals.playerHead != 0) {
		player = g_lsGlobals.playerHead;
		lsPlayerDestroy(&player);
	}
}

/*
 * Runs the player's stream queues (without streamlist threads) and clears its closing flag,
 * answering LS_ERROR_PLAYER_CLOSING when it was set. A stream closed meanwhile restarts the walk
 * at the same position.
 */
int lsPlayerPoll(LsPlayer *player)
{
	if (g_lsGlobals.version == 0 || g_lsGlobals.version == 1) {
		LsStream *stream = player->streamHead;
		int index;

		for (index = 0; stream != 0; index++) {
			LsStream *current = stream;

			stream = stream->next;
			lsStreamRunQueue(current);
			if (current->next != stream) {
				int skipped;

				stream = player->streamHead;
				for (skipped = 0; stream != 0 && skipped <= index; skipped++)
					stream = stream->next;
			}
		}
	}
	if (!player->closing)
		return 0;
	player->closing = 0;
	return LS_ERROR_PLAYER_CLOSING;
}

int lsSessionPoll(void)
{
	LsPlayer *player = g_lsGlobals.playerHead;
	int index;

	for (index = 0; player != 0; index++) {
		LsPlayer *next = player->next;

		lsPlayerPoll(player);
		if (player->next != next) {
			int skipped;

			next = g_lsGlobals.playerHead;
			for (skipped = 0; next != 0 && skipped <= index; skipped++)
				next = next->next;
		}
		player = next;
	}
	return 0;
}

int lsSessionThread(void *arg)
{
	(void)arg;
	g_lsGlobals.sessionTime = sceKernelGetProcessTimeWide();
	while (!g_lsGlobals.sessionThreadExit) {
		lsSemaWait(g_lsGlobals.sessionSema, LS_SESSION_POLL_MS);
		lsMutexLock(g_lsGlobals.mutex, 0);
		lsSessionPoll();
		lsMutexUnlock(g_lsGlobals.mutex);
	}
	g_lsGlobals.sessionThreadExit = 0;
	return 0;
}

/* Closes every player, the globals unlocked around each; see lsSessionPoll for the walk. */
int lsSessionCloseAll(void)
{
	LsPlayer *player;
	int index;

	lsMutexLock(g_lsGlobals.mutex, 0);
	player = g_lsGlobals.playerHead;
	for (index = 0; player != 0; index++) {
		LsPlayer *current = player;

		player = player->next;
		lsMutexUnlock(g_lsGlobals.mutex);
		lsPlayerClose(current);
		lsMutexLock(g_lsGlobals.mutex, 0);
		if (current->next != player) {
			int skipped;

			player = g_lsGlobals.playerHead;
			for (skipped = 0; player != 0 && skipped <= index; skipped++)
				player = player->next;
		}
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	return 0;
}

/*
 * The host record for the URL's "scheme://host" part, added when the session counts hosts and
 * has none for it yet; null when it does not count them or is out of memory.
 */
LsHost *lsSessionFindPlaylistHost(LsSession *session, const char *url)
{
	LsHost *host;
	const char *name;
	const char *end;
	char character;
	SceSize length;

	if (!(session->flags & LS_SESSION_FLAG_COUNT_HOSTS))
		return 0;
	host = session->playlistHostHead;
	name = sceClibStrchr(url, ':');
	if (name != 0) {
		character = name[1];
		name++;
	} else {
		name = url;
		character = *url;
	}
	if (character == '/') {
		character = name[1];
		name++;
	}
	if (character == '/')
		name++;
	end = sceClibStrchr(name, '/');
	if (end == 0)
		end = url;
	length = end - url;
	if (sceClibStrchr(end, '/') == 0)
		length = lsUtilStrlen(url);
	for (; host != 0; host = host->next) {
		if (sceClibStrncasecmp(url, host->name, length) == 0)
			break;
	}
	if (host == 0) {
		host = (LsHost *)lsAlloc(4, sizeof(LsHost) + length + 1);
		if (host == 0) {
			session->fatalError = LS_ERROR_NO_MEMORY;
			return 0;
		}
		sceClibMemset(host, 0, sizeof(LsHost) + length + 1);
		host->name = host->data;
		sceClibMemcpy_safe(host->data, url, length);
		if (session->playlistHostHead != 0)
			session->playlistHostTail->next = host;
		else
			session->playlistHostHead = host;
		session->playlistHostTail = host;
	}
	return host;
}

/* The length of the URL's "scheme://host" part; the whole URL when it has no path. */
static inline SceSize lsSessionHostLength(const char *url)
{
	const char *name;
	const char *end;
	char character;
	SceSize length;

	name = sceClibStrchr(url, ':');
	if (name != 0) {
		character = name[1];
		name++;
	} else {
		name = url;
		character = *url;
	}
	if (character == '/') {
		character = name[1];
		name++;
	}
	if (character == '/')
		name++;
	end = sceClibStrchr(name, '/');
	if (end == 0)
		end = url;
	length = end - url;
	if (sceClibStrchr(end, '/') == 0)
		length = lsUtilStrlen(url);
	return length;
}

/* The key host record for the URL's "scheme://host" part, added when there is none for it yet. */
LsKeyHost *lsSessionFindKeyHost(LsSession *session, const char *url)
{
	LsKeyHost *host = session->keyHostHead;
	LsKeyHost *head;
	SceSize length;

	length = lsSessionHostLength(url);
	for (; host != 0; host = host->next) {
		if (sceClibStrncasecmp(url, host->name, length) == 0)
			break;
	}
	if (host == 0) {
		host = (LsKeyHost *)lsAlloc(4, sizeof(LsKeyHost) + length + 1);
		if (host == 0) {
			session->fatalError = LS_ERROR_NO_MEMORY;
			return 0;
		}
		sceClibMemset(host, 0, sizeof(LsKeyHost) + length + 1);
		host->name = host->data;
		sceClibMemcpy_safe(host->data, url, length);
		head = session->keyHostHead;
		host->firstSegment = session->segmentNumber;
		if (head != 0)
			session->keyHostTail->next = host;
		else
			session->keyHostHead = host;
		session->keyHostTail = host;
	}
	return host;
}

/* The segment host record for the URL, added when there is none yet; it becomes the current one. */
LsSegmentHost *lsSessionFindSegmentHost(LsSession *session, const char *url)
{
	LsSegmentHost *host = session->segmentHostHead;
	LsSegmentHost *head;
	SceSize length;

	length = lsSessionHostLength(url);
	for (; host != 0; host = host->next) {
		if (sceClibStrncasecmp(url, host->name, length) == 0)
			break;
	}
	if (host == 0) {
		host = (LsSegmentHost *)lsAlloc(4, sizeof(LsSegmentHost) + length + 1);
		if (host == 0) {
			session->fatalError = LS_ERROR_NO_MEMORY;
			return 0;
		}
		sceClibMemset(host, 0, sizeof(LsSegmentHost) + length + 1);
		host->name = host->data;
		sceClibMemcpy_safe(host->data, url, length);
		head = session->segmentHostHead;
		host->firstSegment = session->segmentNumber;
		if (head != 0)
			session->segmentHostTail->next = host;
		else
			session->segmentHostHead = host;
		session->segmentHostTail = host;
	}
	session->segmentHost = host;
	return host;
}

/* Frees the session's host records. */
void lsSessionFreeHosts(LsSession *session)
{
	LsHost *host;
	LsKeyHost *keyHost;
	LsSegmentHost *segmentHost;

	for (host = session->playlistHostHead; host != 0;) {
		LsHost *next = host->next;

		lsFree(host);
		host = next;
	}
	session->playlistHostHead = 0;
	session->playlistHostTail = 0;
	for (keyHost = session->keyHostHead; keyHost != 0;) {
		LsKeyHost *next = keyHost->next;

		lsFree(keyHost);
		keyHost = next;
	}
	session->keyHostHead = 0;
	session->keyHostTail = 0;
	for (segmentHost = session->segmentHostHead; segmentHost != 0;) {
		LsSegmentHost *next = segmentHost->next;

		lsFree(segmentHost);
		segmentHost = next;
	}
	session->segmentHostHead = 0;
	session->segmentHostTail = 0;
}

#define LS_PLAYER_CLOSE_POLL_US		1000

int lsPlayerCreate(LsPlayer **player)
{
	LsPlayer *created;
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	*player = 0;
	created = (LsPlayer *)lsAlloc(4, sizeof(LsPlayer));
	if (created == 0)
		return LS_ERROR_NO_MEMORY;
	sceClibMemset(created, 0, sizeof(LsPlayer));
	created->adaptive = 1;
	created->switchMode = 0;
	created->bufferLevelsInPercent = 0;
	created->variantMode = 0;
	created->minimumBandwidth = 64;
	created->maximumBandwidth = 20000;
	created->bandwidthLimit = 0;
	created->startThreshold = 0;
	created->restartThreshold = 0;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	created->prev = g_lsGlobals.playerTail;
	created->next = 0;
	if (g_lsGlobals.playerTail != 0)
		g_lsGlobals.playerTail->next = created;
	else
		g_lsGlobals.playerHead = created;
	g_lsGlobals.playerTail = created;
	lsMutexUnlock(mutex);
	*player = created;
	return 0;
}

void lsPlayerClearClosing(LsPlayer *player)
{
	player->closing = 0;
}

/*
 * Closes every stream of the player. With streamlist threads, waits until the session thread
 * clears the closing flag, unless a stream has no thread or the caller is one of them.
 */
int lsPlayerClose(LsPlayer *player)
{
	LsMutex *mutex;
	LsStream *stream;
	int locked;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	mutex = g_lsGlobals.mutex;
	locked = 1;
	lsMutexLock(mutex, 0);
	if (!player->closing) {
		player->closing = 1;
		if (g_lsGlobals.sessionThread != 0 && g_lsGlobals.sessionSema != 0) {
			if (lsThreadIsCurrent(g_lsGlobals.sessionThread)) {
				lsMutexUnlock(mutex);
				return LS_ERROR_WRONG_THREAD;
			}
			if (g_lsGlobals.version != 0)
				lsSemaSignal(g_lsGlobals.sessionSema);
		}
		stream = player->streamHead;
		while (stream != 0) {
			LsStream *next = stream->next;

			if (locked != 0) {
				locked--;
				lsMutexUnlock(mutex);
			}
			lsStreamClose(stream);
			lsMutexLock(mutex, 0);
			locked++;
			if (next != stream->next)
				next = player->streamHead;
			stream = next;
		}
	}
	if (g_lsGlobals.version != 0) {
		char wait = 1;

		for (stream = player->streamHead; stream != 0; stream = stream->next) {
			if (stream->thread == 0 || lsThreadIsCurrent(stream->thread)) {
				wait = 0;
				break;
			}
		}
		if (wait) {
			if (locked != 0) {
				locked--;
				lsMutexUnlock(mutex);
			}
			while (player->closing)
				lsThreadSleep(LS_PLAYER_CLOSE_POLL_US);
			lsMutexLock(mutex, 0);
			locked++;
		} else {
			player->closing = 0;
		}
	} else {
		player->closing = 0;
	}
	if (locked != 0)
		lsMutexUnlock(mutex);
	return 0;
}

/* Out of line in Sony's lsSessionTerm too. */
__attribute__((noinline)) int lsPlayerDestroy(LsPlayer **player)
{
	LsPlayer *closed;
	LsMutex *mutex;
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	closed = *player;
	if (closed == 0)
		return LS_ERROR_INVALID_PLAYER;
	lsPlayerClose(closed);
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (closed->prev != 0)
		closed->prev->next = closed->next;
	else
		g_lsGlobals.playerHead = closed->next;
	if (closed->next != 0)
		closed->next->prev = closed->prev;
	else
		g_lsGlobals.playerTail = closed->prev;
	for (stream = closed->streamHead; stream != 0; stream = closed->streamHead)
		lsStreamDestroy(&stream);
	lsMutexUnlock(mutex);
	lsFree(closed);
	*player = 0;
	return 0;
}

int lsPlayerSetAdaptive(LsPlayer *player, int adaptive)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	player->adaptive = adaptive;
	lsMutexUnlock(mutex);
	return 0;
}

int lsPlayerSetSwitchMode(LsPlayer *player, int mode)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	player->switchMode = mode;
	lsMutexUnlock(mutex);
	return 0;
}

int lsPlayerSetThresholds(LsPlayer *player, SceUInt32 start, SceUInt32 restart)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	player->startThreshold = start;
	player->restartThreshold = restart;
	player->bufferLevelsInPercent = 0;
	lsMutexUnlock(mutex);
	return 0;
}

/* The low level is kept within 1..99 percent, the high one within 2..100. */
int lsPlayerSetBufferPercent(LsPlayer *player, SceUInt8 low, SceUInt8 high)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	if (low >= high)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	player->bufferLevelsInPercent = 1;
	player->bufferLowPercent = (((low <= 99) ? low : 99) > 1) ? ((low <= 99) ? low : 99) : 1;
	player->bufferHighPercent = (((high <= 100) ? high : 100) > 2) ? ((high <= 100) ? high : 100) : 2;
	lsMutexUnlock(mutex);
	return 0;
}

void lsPlayerUpdateStreams(LsPlayer *player)
{
	LsStream *stream;

	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamUpdateSettings(stream);
}

int lsPlayerSetVariantMode(LsPlayer *player, int mode, int arg, SceUInt32 minimum, SceUInt32 maximum)
{
	LsMutex *mutex;
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	if (mode == 2)
		return LS_ERROR_VERSION;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	player->variantMode = mode;
	player->variantArg = arg;
	player->minimumBandwidth = minimum;
	player->maximumBandwidth = maximum;
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamUpdateSettings(stream);
	lsMutexUnlock(mutex);
	return 0;
}

int lsPlayerSetBandwidthLimit(LsPlayer *player, SceUInt32 limit)
{
	LsMutex *mutex;
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	player->bandwidthLimit = limit;
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamUpdateSettings(stream);
	lsMutexUnlock(mutex);
	return 0;
}

int lsPlayerPause(LsPlayer *player)
{
	LsMutex *mutex;
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamPause(stream);
	lsMutexUnlock(mutex);
	return 0;
}

int lsPlayerResume(LsPlayer *player)
{
	LsMutex *mutex;
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamResume(stream);
	lsMutexUnlock(mutex);
	return 0;
}

/* Start mode 1 needs flag 1 at lsInitialize. */
int lsPlayerRequestStart(LsPlayer *player, int variant, int mode)
{
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	if (mode == 1 && !(g_lsGlobals.flags & LS_FLAG_PTS))
		return LS_ERROR_INVALID_FLAGS;
	lsMutexLock(g_lsGlobals.mutex, 0);
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamRequestStart(stream, variant, mode);
	lsMutexUnlock(g_lsGlobals.mutex);
	return 0;
}

int lsPlayerRequestSeek(LsPlayer *player, int target)
{
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	lsMutexLock(g_lsGlobals.mutex, 0);
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamRequestSeek(stream, target);
	lsMutexUnlock(g_lsGlobals.mutex);
	return 0;
}

int lsPlayerRequestSeekLive(LsPlayer *player, int target)
{
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	lsMutexLock(g_lsGlobals.mutex, 0);
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamRequestSeekLive(stream, target);
	lsMutexUnlock(g_lsGlobals.mutex);
	return 0;
}

/* Speeds need flag 1 at lsInitialize. */
int lsPlayerRequestPlay(LsPlayer *player, int speed, int direction, int variant, int mode)
{
	LsStream *stream;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	if (!(g_lsGlobals.flags & LS_FLAG_PTS))
		return LS_ERROR_INVALID_FLAGS;
	lsMutexLock(g_lsGlobals.mutex, 0);
	for (stream = player->streamHead; stream != 0; stream = stream->next)
		lsStreamRequestPlay(stream, speed, direction, variant, mode);
	lsMutexUnlock(g_lsGlobals.mutex);
	return 0;
}

char lsPlayerExists(const LsPlayer *player)
{
	return player != 0;
}

SceUInt32 lsPlayerGetMinimumBandwidth(const LsPlayer *player)
{
	return player->minimumBandwidth;
}

SceUInt32 lsPlayerGetMaximumBandwidth(const LsPlayer *player)
{
	return player->maximumBandwidth;
}

SceUInt32 lsPlayerGetBandwidthLimit(const LsPlayer *player)
{
	return player->bandwidthLimit;
}

/* The transfer statistics of the I/O plugin registered for the scheme. */
int lsGetIoStats(const char *scheme, LsIoStats *stats)
{
	LsIoNode *node;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (scheme == 0 || stats == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	node = static_cast<LsIoNode *>(lsListFind(scheme, g_lsGlobals.ioPlugins.head));
	if (node == 0)
		return LS_ERROR_HOOK_FALLBACK;
	sceClibMemcpy_safe(stats, &node->stats, sizeof(LsIoStats));
	return 0;
}

int lsStreamGetStats(LsStream *stream, LsStreamStats *stats)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (stats == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	sceClibMemcpy_safe(stats, &stream->stats, sizeof(LsStreamStats));
	return 0;
}

int lsStreamClearStats(LsStream *stream)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	sceClibMemset(&stream->stats, 0, sizeof(LsStreamStats));
	return 0;
}

int lsStreamGetSessionInfo(LsStream *stream, LsSessionInfo *info)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (info == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		sceClibMemcpy_safe(info, &session->info, sizeof(LsSessionInfo));
		result = 0;
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamGetPlaylistHostCount(LsStream *stream, SceUInt32 *count)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (count == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_NO_TIME;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS) {
			LsHost *host = session->playlistHostHead;
			SceUInt32 hosts = 0;

			for (result = 0; host != 0; hosts++)
				host = host->next;
			*count = hosts;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamGetPlaylistHost(LsStream *stream, SceUInt32 index, LsHost **host)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (host == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_NO_TIME;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS) {
			LsHost *found = session->playlistHostHead;
			SceUInt32 i = 0;

			result = LS_ERROR_NO_HOST;
			if (found != 0) {
				for (;;) {
					if (i == index) {
						*host = found;
						result = 0;
						break;
					}
					found = found->next;
					i++;
					if (found == 0)
						break;
				}
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamGetKeyHostCount(LsStream *stream, SceUInt32 *count)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (count == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_NO_TIME;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS) {
			LsKeyHost *host = session->keyHostHead;
			SceUInt32 hosts = 0;

			for (result = 0; host != 0; hosts++)
				host = host->next;
			*count = hosts;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamGetKeyHost(LsStream *stream, SceUInt32 index, LsKeyHost **host)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (host == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_NO_TIME;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS) {
			LsKeyHost *found = session->keyHostHead;
			SceUInt32 i = 0;

			result = LS_ERROR_NO_HOST;
			if (found != 0) {
				for (;;) {
					if (i == index) {
						*host = found;
						result = 0;
						break;
					}
					found = found->next;
					i++;
					if (found == 0)
						break;
				}
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamGetSegmentHostCount(LsStream *stream, SceUInt32 *count)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (count == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_NO_TIME;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS) {
			LsSegmentHost *host = session->segmentHostHead;
			SceUInt32 hosts = 0;

			for (result = 0; host != 0; hosts++)
				host = host->next;
			*count = hosts;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamGetSegmentHost(LsStream *stream, SceUInt32 index, LsSegmentHost **host)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (host == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_NO_TIME;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS) {
			LsSegmentHost *found = session->segmentHostHead;
			SceUInt32 i = 0;

			result = LS_ERROR_NO_HOST;
			if (found != 0) {
				for (;;) {
					if (i == index) {
						*host = found;
						result = 0;
						break;
					}
					found = found->next;
					i++;
					if (found == 0)
						break;
				}
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* Not supported by this version of the library. */
int lsStreamGetTransportInfo(LsStream *stream, void *info)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0 || info == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	return LS_ERROR_VERSION;
}

void lsSessionInfoInit(LsSessionInfo *info)
{
	sceClibMemset(info, 0, sizeof(LsSessionInfo));
}
