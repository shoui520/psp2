/*
 * The stream library's streams: a stream runs its queued sessions on its streamlist thread and
 * owns the buffer they fill (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_m3u8.h"
#include "ls_mem.h"
#include "ls_session.h"
#include "ls_stream.h"

#define LS_STREAM_CLOSE_POLL_US		1000

/* The player's bandwidth settings, copied for the stream's sessions. */
void lsStreamUpdateSettings(LsStream *stream)
{
	stream->minimumBandwidth = lsPlayerGetMinimumBandwidth(stream->player);
	stream->maximumBandwidth = lsPlayerGetMaximumBandwidth(stream->player);
	stream->bandwidthLimit = lsPlayerGetBandwidthLimit(stream->player);
}

/* Releases the cache workers and destroys the streamlist thread and semaphores. */
void lsStreamStopWorkers(LsStream *stream)
{
	lsStreamReleaseCache(stream);
	if (stream->thread != 0)
		lsThreadDestroy(&stream->thread);
	if (stream->queueSema != 0)
		lsSemaDestroy(&stream->queueSema);
	if (stream->notEmptySema != 0)
		lsSemaDestroy(&stream->notEmptySema);
	if (stream->notFullSema != 0)
		lsSemaDestroy(&stream->notFullSema);
}

int lsStreamStartThread(LsStream *stream, int priority)
{
	int error = LS_ERROR_SEMA;

	stream->threadExit = 0;
	stream->queueSema = lsSemaCreate(256, "LSStreamlistQueueSema");
	if (stream->queueSema != 0) {
		stream->notEmptySema = lsSemaCreate(256, "LSStreamlistBufferNotEmptySema");
		if (stream->notEmptySema != 0) {
			stream->notFullSema = lsSemaCreate(256, "LSStreamlistBufferNotFullSema");
			if (stream->notFullSema != 0) {
				stream->thread = lsThreadCreate(lsStreamThread, stream, priority,
					g_lsGlobals.cacheThreadStackSize, "LSStreamlistThread");
				if (stream->thread != 0)
					return 0;
				error = LS_ERROR_THREAD;
			}
		}
	}
	lsStreamStopWorkers(stream);
	return error;
}

/*
 * A stream for the player with chunkCount chunks of chunkSize bytes: the last three chunks are
 * spares, the rest holds whole transport packets; three spans per chunk and the read buffer
 * follow the buffer.
 */
int lsStreamCreate(LsPlayer *player, SceSize chunkSize, SceUInt32 chunkCount, LsStream **stream)
{
	LsStream *created;
	SceSize bufferBytes;
	SceSize spansBytes;
	SceSize usable;
	SceSize words;
	LsBufferSpan *spans;
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (player == 0)
		return LS_ERROR_INVALID_PLAYER;
	if (stream == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	*stream = 0;
	if (chunkSize < LS_STREAM_BUFFER_MINIMUM)
		return LS_ERROR_INVALID_BUFFER;
	if (chunkCount < LS_STREAM_CHUNKS_MINIMUM)
		return LS_ERROR_INVALID_BUFFER;
	bufferBytes = chunkCount * chunkSize;
	spansBytes = 3 * chunkCount * sizeof(LsBufferSpan);
	created = (LsStream *)lsAlloc(4, spansBytes + bufferBytes + g_lsGlobals.readBufferSize + sizeof(LsStream));
	if (created == 0)
		return LS_ERROR_NO_MEMORY;
	sceClibMemset(created, 0, sizeof(LsStream));
	usable = chunkSize * chunkCount - 3 * chunkSize;
	created->player = player;
	created->buffer = created->data;
	created->requestedVariant = -1;
	spans = (LsBufferSpan *)&created->data[bufferBytes];
	created->spans = spans;
	created->spareChunks[0] = &created->data[usable];
	created->spareChunks[1] = &created->data[usable + chunkSize];
	created->spareChunks[2] = &created->data[2 * chunkSize + usable];
	words = usable / LS_TS_PACKET_SIZE * (LS_TS_PACKET_SIZE / 4);
	created->bufferEnd = &created->data[words * 4];
	created->bufferSize = words * 4;
	created->spansEnd = &spans[3 * chunkCount];
	created->spanRead = spans;
	created->chunkBytes = 16 * LS_TS_PACKET_SIZE * (chunkSize / (16 * LS_TS_PACKET_SIZE));
	created->spanCurrent = 0;
	created->spanCount = 3 * chunkCount;
	created->readBuffer = (char *)&spans[3 * chunkCount];
	created->readBuffer[0] = '\0';
	if (g_lsGlobals.version == LS_VERSION) {
		int error = lsStreamStartThread(created, g_lsGlobals.threadPriority);

		if (error != 0) {
			lsFree(created);
			return error;
		}
	}
	lsStreamBufferInit(created);
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	lsStreamUpdateSettings(created);
	created->prev = player->streamTail;
	created->next = 0;
	if (player->streamTail != 0)
		player->streamTail->next = created;
	else
		player->streamHead = created;
	player->streamTail = created;
	lsMutexUnlock(mutex);
	*stream = created;
	return 0;
}

/* Takes the session off the stream's queue. */
static inline void lsStreamUnqueue(LsStream *stream, LsSession *session)
{
	if (session->streamPrev != 0)
		session->streamPrev->streamNext = session->streamNext;
	else
		stream->sessionHead = session->streamNext;
	if (session->streamNext != 0)
		session->streamNext->streamPrev = session->streamPrev;
	else
		stream->sessionTail = session->streamPrev;
}

/* Destroys every queued session. */
void lsStreamFlushQueue(LsStream *stream)
{
	LsSession *session;

	stream->session = 0;
	while ((session = stream->sessionHead) != 0) {
		lsStreamUnqueue(stream, session);
		lsSessionDestroy(session);
	}
}

/* Aborts the running session and stops the streamlist thread. */
void lsStreamStop(LsStream *stream)
{
	LsSession *session = stream->session;

	stream->closing = 1;
	if (session != 0)
		lsSessionAbort(session);
	if (g_lsGlobals.version != 0 && stream->thread != 0) {
		char queueWaiting = stream->queueWaiting;

		stream->threadExit = 1;
		if (queueWaiting)
			lsSemaSignal(stream->queueSema);
		if (stream->notEmptyWaiting)
			lsSemaSignal(stream->notEmptySema);
		if (stream->notFullWaiting)
			lsSemaSignal(stream->notFullSema);
		while (stream->threadExit)
			lsThreadSleep(LS_STREAM_CLOSE_POLL_US);
	}
	lsStreamStopWorkers(stream);
}

int lsStreamDestroy(LsStream **stream)
{
	LsStream *destroyed;
	LsMutex *mutex;
	LsPlayer *player;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	destroyed = *stream;
	if (destroyed == 0)
		return LS_ERROR_INVALID_PLAYER;
	lsStreamStop(destroyed);
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	player = destroyed->player;
	if (destroyed->prev != 0)
		destroyed->prev->next = destroyed->next;
	else
		player->streamHead = destroyed->next;
	if (destroyed->next != 0)
		destroyed->next->prev = destroyed->prev;
	else
		player->streamTail = destroyed->prev;
	lsMutexUnlock(mutex);
	lsStreamFlushQueue(destroyed);
	lsFree(destroyed);
	*stream = 0;
	return 0;
}

int lsStreamSetCallback(LsStream *stream, LsStreamCallback callback, void *arg)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	stream->callback = callback;
	stream->callbackArg = arg;
	lsMutexUnlock(mutex);
	return 0;
}

/*
 * Queues a session for the URL behind the stream's others; the streamlist thread runs it when they
 * are done.
 */
int lsStreamQueueUrl(LsStream *stream, const char *url, int variant, int mode, SceUInt16 flags,
	LsSession **session)
{
	LsSession *created;
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (url == 0 || url[0] == '\0')
		return LS_ERROR_INVALID_URL;
	if (session == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if ((flags & (LS_SESSION_FLAG_TIMESHIFT | LS_SESSION_FLAG_RECORDING)) ==
		(LS_SESSION_FLAG_TIMESHIFT | LS_SESSION_FLAG_RECORDING))
		return LS_ERROR_INVALID_ARGUMENT;
	created = lsSessionCreate(stream, url, variant, mode, flags);
	if (created == 0)
		return LS_ERROR_NO_MEMORY;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	created->streamPrev = stream->sessionTail;
	created->streamNext = 0;
	if (stream->sessionTail != 0)
		stream->sessionTail->streamNext = created;
	else
		stream->sessionHead = created;
	stream->sessionTail = created;
	if (stream->session == 0)
		stream->session = stream->sessionHead;
	if (stream->queueWaiting)
		lsSemaSignal(stream->queueSema);
	lsMutexUnlock(mutex);
	*session = created;
	return 0;
}

/* Aborts the session the stream runs, waking the streamlist thread to go on to the next. */
void lsStreamSkip(LsStream *stream)
{
	if (stream->session != 0) {
		lsSessionAbort(stream->session);
		if (stream->queueWaiting)
			lsSemaSignal(stream->queueSema);
	}
}

/*
 * Plays the URL now: aborts the session the stream runs and puts a session for the URL in its
 * place in the queue, ahead of the others.
 */
int lsStreamOpenUrl(LsStream *stream, const char *url, int variant, int mode, SceUInt32 flags,
	LsSession **session)
{
	LsSession *created;
	LsSession *current;
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (url == 0 || url[0] == '\0')
		return LS_ERROR_INVALID_URL;
	if (session == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if ((flags & (LS_SESSION_FLAG_TIMESHIFT | LS_SESSION_FLAG_RECORDING)) ==
		(LS_SESSION_FLAG_TIMESHIFT | LS_SESSION_FLAG_RECORDING))
		return LS_ERROR_INVALID_ARGUMENT;
	if (flags & LS_SESSION_FLAG_TIMESHIFT) {
		if (flags & LS_SESSION_FLAG_NO_CACHE)
			return LS_ERROR_INVALID_ARGUMENT;
		if (g_lsGlobals.cache == 0)
			return LS_ERROR_INVALID_ARGUMENT;
		if (!(g_lsGlobals.flags & LS_FLAG_CACHE_SEGMENTS))
			return LS_ERROR_INVALID_ARGUMENT;
	}
	created = lsSessionCreate(stream, url, variant, mode, flags);
	if (created == 0)
		return LS_ERROR_NO_MEMORY;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	lsStreamSkip(stream);
	current = stream->session;
	if (current != 0) {
		if (current->streamPrev != 0)
			current->streamPrev->streamNext = created;
		else
			stream->sessionHead = created;
		created->streamPrev = current->streamPrev;
		created->streamNext = current;
		current->streamPrev = created;
	} else {
		LsSession *head = stream->sessionHead;

		created->streamPrev = 0;
		created->streamNext = head;
		if (head != 0)
			head->streamPrev = created;
		else
			stream->sessionTail = created;
		stream->sessionHead = created;
	}
	stream->session = created;
	if (stream->queueWaiting)
		lsSemaSignal(stream->queueSema);
	lsMutexUnlock(mutex);
	*session = created;
	return 0;
}

/* Ends the session the stream runs once its buffered data is read: it loads nothing more. */
int lsStreamEndSession(LsStream *stream, LsSession *session)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (session == 0)
		return LS_ERROR_INVALID_SESSION;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (stream->closing) {
		lsMutexUnlock(mutex);
		return LS_ERROR_SESSION_ABORTED;
	}
	if (session->abort || stream->session != session) {
		lsMutexUnlock(mutex);
		return LS_ERROR_ABORTED;
	}
	if (!session->endOfStream) {
		session->endOfStream = 1;
		if (stream->queueWaiting)
			lsSemaSignal(stream->queueSema);
	}
	lsMutexUnlock(mutex);
	return 0;
}

/* Asks the stream's sessions for a program; fails when the session's program list lacks it. */
int lsStreamSetProgram(LsStream *stream, int program)
{
	LsMutex *mutex;
	LsSession *session;
	SceUInt32 index;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	stream->requestedProgram = program;
	if (session != 0 && (index = 0, lsSessionFindRequestedProgram(stream, session, &index) != 0)) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NO_PROGRAMS;
	}
	lsMutexUnlock(mutex);
	return 0;
}

/* Asks the stream's sessions for a variant by index; a variant drops a requested bandwidth. */
int lsStreamSetVariant(LsStream *stream, int variant)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (stream->requestedVariant != variant)
		stream->variantChanged = 1;
	stream->requestedVariant = variant;
	if (variant >= 0 && (stream->requestedBandwidth = 0, stream->session != 0) &&
		lsSessionCheckRequestedVariant(stream, stream->session) != 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_INVALID_VARIANT;
	}
	lsMutexUnlock(mutex);
	return 0;
}

/* Sets the bandwidth the stream's sessions pick their variant by; nonzero drops a requested variant. */
int lsStreamSetBandwidth(LsStream *stream, int bandwidth)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (stream->requestedBandwidth != bandwidth)
		stream->bandwidthChanged = 1;
	if (bandwidth != 0)
		stream->requestedVariant = -1;
	stream->requestedBandwidth = bandwidth;
	lsMutexUnlock(mutex);
	return 0;
}

/* Two stream calls this version of the library refuses. */
int lsStreamSetTimeShift(LsStream *stream, int enable)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (enable != 0)
		return LS_ERROR_VERSION;
	return LS_ERROR_INVALID_ARGUMENT;
}

int lsStreamGetTimeShift(LsStream *stream)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	return LS_ERROR_VERSION;
}

/* The program of the session's per-program lists that plays. */
static inline SceUInt32 lsSessionListedProgram(const LsSession *session)
{
	SceUInt32 index = session->programIndex;

	if (index >= session->listedPrograms)
		index = 0;
	return index;
}

/* Sets a variant of the playing program aside: the session does not switch to it. */
int lsStreamDisableVariant(LsStream *stream, SceUInt32 variant)
{
	LsMutex *mutex;
	LsSession *session;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (session->playlist != 0 && session->variantMasks != 0) {
			SceUInt32 index = lsSessionListedProgram(session);
			SceUInt32 count;

			if (session->variantCounts != 0 && (count = session->variantCounts[index]) != 0 &&
				session->variantBandwidths != 0 && session->variantBandwidths[index] != 0 &&
				variant < count) {
				session->variantMasks[index] |= 1 << variant;
				result = 0;
			} else {
				result = LS_ERROR_INVALID_VARIANT;
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* Lets the session switch to a variant set aside again. */
int lsStreamEnableVariant(LsStream *stream, SceUInt32 variant)
{
	LsMutex *mutex;
	LsSession *session;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (session->playlist != 0) {
			SceUInt32 index = lsSessionListedProgram(session);
			SceUInt32 count;

			if (session->variantCounts != 0 && (count = session->variantCounts[index]) != 0 &&
				session->variantBandwidths != 0 && session->variantBandwidths[index] != 0 &&
				variant < count) {
				session->variantMasks[index] &= ~(1 << variant);
				result = 0;
			} else {
				result = LS_ERROR_INVALID_VARIANT;
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* Sets a query the session appends to its URLs (lsSessionSetQuery). */
int lsStreamSetQuery(LsStream *stream, int index, const char *query)
{
	LsMutex *mutex;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	if (stream->session != 0)
		result = lsSessionSetQuery(stream->session, index, query);
	lsMutexUnlock(mutex);
	return result;
}

char lsStreamExists(const LsStream *stream)
{
	return stream != 0;
}

/* The segments the session has buffered, or, while it plays, those it is ahead by. */
int lsStreamGetBufferedSegments(LsStream *stream, int *segments)
{
	LsMutex *mutex;
	LsSession *session;
	int result;
	int count;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (segments == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (session->live)
			count = session->safeDuration;
		else
			count = session->duration;
		result = 0;
	} else {
		count = 0;
	}
	*segments = count;
	lsMutexUnlock(mutex);
	return result;
}

/* Whether the session the stream runs is delivering data. */
int lsStreamIsActive(LsStream *stream, char *active)
{
	LsMutex *mutex;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (active == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	if (stream->session != 0) {
		result = 0;
		*active = stream->session->live;
	} else {
		*active = 0;
	}
	lsMutexUnlock(mutex);
	return result;
}

/* Whether the data the session delivers follows a discontinuity. */
int lsStreamGetDiscontinuity(LsStream *stream, char *discontinuity)
{
	LsMutex *mutex;
	LsSession *session;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (discontinuity == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (session->live)
			*discontinuity = session->numberJumped;
		else
			*discontinuity = 0;
		result = 0;
	} else {
		*discontinuity = 0;
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The time the stream has waited on its buffer, in microseconds. */
int lsStreamGetWaitTime(LsStream *stream, SceUInt64 *time)
{
	LsMutex *mutex;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (time == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	if (stream->session != 0) {
		result = 0;
		*time = stream->waitTime;
	} else {
		*time = 0;
	}
	lsMutexUnlock(mutex);
	return result;
}

/* Whether the stream runs no session. */
int lsStreamIsIdle(LsStream *stream, char *idle)
{
	LsMutex *mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (idle == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (stream->session != 0)
		*idle = 0;
	else
		*idle = 1;
	lsMutexUnlock(mutex);
	return 0;
}

int lsStreamGetSession(LsStream *stream, LsSession **session)
{
	LsMutex *mutex;
	LsSession *current;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (session == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	current = stream->session;
	*session = current;
	if (current != 0)
		result = 0;
	lsMutexUnlock(mutex);
	return result;
}

/* The id of the program that plays. */
int lsStreamGetProgramId(LsStream *stream, int *id)
{
	LsMutex *mutex;
	LsSession *session;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (id == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (session->playlist != 0) {
			if (session->listedPrograms != 0 && session->programIds != 0) {
				result = 0;
				*id = session->programIds[lsSessionListedProgram(session)];
			} else {
				result = LS_ERROR_NO_PROGRAMS;
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamGetProgramCount(LsStream *stream, SceUInt32 *count)
{
	LsMutex *mutex;
	LsSession *session;
	int result;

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
		if (session->playlist != 0) {
			result = 0;
			*count = session->listedPrograms;
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	} else {
		*count = 0;
	}
	lsMutexUnlock(mutex);
	return result;
}

/* Copies the playlist's program ids to ids, size bytes. */
int lsStreamGetProgramIds(LsStream *stream, int *ids, SceSize size)
{
	LsMutex *mutex;
	LsSession *session;
	int result;
	SceUInt32 count;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (ids == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (session->playlist != 0 && (count = session->listedPrograms) != 0 &&
			session->programIds != 0) {
			SceUInt32 index;

			if (size < count * sizeof(int)) {
				lsMutexUnlock(mutex);
				return LS_ERROR_INVALID_BUFFER;
			}
			result = 0;
			for (index = 0; index < count; index++)
				*ids++ = session->programIds[index];
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The playing program's variant count. */
int lsStreamGetVariantCount(LsStream *stream, SceUInt32 *count)
{
	LsMutex *mutex;
	LsSession *session;
	int result;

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
		if (session->playlist != 0) {
			SceUInt32 index = lsSessionListedProgram(stream->session);
			SceUInt32 *counts = stream->session->variantCounts;
			SceUInt32 variants;

			if (counts == 0 || (variants = counts[index]) == 0)
				variants = 0;
			result = 0;
			*count = variants;
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The variant that plays; -1 without a session. */
int lsStreamGetVariant(LsStream *stream, int *variant)
{
	LsMutex *mutex;
	LsSession *session;
	int result;
	int index;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (variant == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	index = -1;
	if (session != 0) {
		if (session->playlist != 0) {
			index = session->variantIndex;
			result = 0;
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	*variant = index;
	lsMutexUnlock(mutex);
	return result;
}

/* Whether a variant of the playing program is set aside. */
int lsStreamIsVariantDisabled(LsStream *stream, SceUInt32 variant, char *disabled)
{
	LsMutex *mutex;
	LsSession *session;
	int result;
	SceUInt32 *masks;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (disabled == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (session->playlist != 0 && (masks = session->variantMasks) != 0) {
			SceUInt32 index = lsSessionListedProgram(session);
			SceUInt32 count;

			if (session->variantCounts != 0 && (count = session->variantCounts[index]) != 0 &&
				session->variantBandwidths != 0 && session->variantBandwidths[index] != 0 &&
				variant < count) {
				result = 0;
				*disabled = (masks[index] & (1 << variant)) != 0;
			} else {
				result = LS_ERROR_INVALID_VARIANT;
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* A bandwidth's kbit/s; the playlists' lists mark some with a minus sign. */
static inline SceUInt32 lsBandwidthKbps(int bandwidth)
{
	if (bandwidth < 0)
		bandwidth = -bandwidth;
	return (SceUInt32)bandwidth / 1000;
}

/* A variant's bandwidth in kbit/s; variant -1: the one that plays. */
int lsStreamGetVariantBandwidth(LsStream *stream, int variant, SceUInt32 *kbps)
{
	LsMutex *mutex;
	LsSession *session;
	int result;
	SceUInt32 value;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (kbps == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	value = 0;
	session = stream->session;
	if (session != 0) {
		if (session->playlist != 0) {
			result = LS_ERROR_INVALID_VARIANT;
			SceUInt32 index = lsSessionListedProgram(session);
			SceUInt32 *counts = session->variantCounts;
			SceUInt32 count;

			if (counts != 0 && (count = counts[index]) != 0) {
				int which = session->variantIndex;
				int *bandwidths = session->variantBandwidths[index];

				if (variant >= 0)
					which = variant;
				if (bandwidths != 0 && (SceUInt32)which < count) {
					result = 0;
					value = lsBandwidthKbps(bandwidths[which]);
				}
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	*kbps = value;
	lsMutexUnlock(mutex);
	return result;
}

/* How many variants next to the variant share its kbit/s, itself included. */
int lsStreamGetBandwidthShare(LsStream *stream, int variant, int *share)
{
	LsMutex *mutex;
	LsSession *session;
	int result;
	int value;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (share == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	result = LS_ERROR_NO_SESSION;
	value = 0;
	if (session != 0) {
		if (session->playlist != 0) {
			SceUInt32 index = lsSessionListedProgram(session);
			SceUInt32 *counts = session->variantCounts;
			SceUInt32 count;

			result = LS_ERROR_INVALID_VARIANT;
			if (counts != 0 && (count = counts[index]) != 0) {
				SceUInt32 which = session->variantIndex;
				int *bandwidths = session->variantBandwidths[index];

				if (variant >= 0)
					which = variant;
				if (bandwidths != 0 && which < count) {
					SceUInt32 kbps;
					SceUInt32 other;

					result = 0;
					kbps = lsBandwidthKbps(bandwidths[which]);
					value = 1;
					if (which != 0) {
						other = which - 1;
						do {
							if (lsBandwidthKbps(bandwidths[other]) != kbps)
								break;
							value++;
						} while (--other != 0);
					}
					for (other = which + 1; other < count; other++) {
						if (lsBandwidthKbps(bandwidths[other]) != kbps)
							break;
						value++;
					}
				}
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	*share = value;
	lsMutexUnlock(mutex);
	return result;
}

/* How many variants before the variant share its kbit/s. */
int lsStreamGetBandwidthRank(LsStream *stream, int variant, int *rank)
{
	LsMutex *mutex;
	LsSession *session;
	int result;
	int value;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (rank == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	value = 0;
	if (session != 0) {
		if (session->playlist != 0) {
			SceUInt32 index = lsSessionListedProgram(session);
			SceUInt32 *counts = session->variantCounts;
			SceUInt32 count;

			result = LS_ERROR_INVALID_VARIANT;
			if (counts != 0 && (count = counts[index]) != 0) {
				SceUInt32 which = session->variantIndex;
				int *bandwidths = session->variantBandwidths[index];

				if (variant >= 0)
					which = variant;
				if (bandwidths != 0 && which < count) {
					SceUInt32 kbps = lsBandwidthKbps(bandwidths[which]);

					result = 0;
					while (which != 0) {
						which--;
						if (lsBandwidthKbps(bandwidths[which]) != kbps)
							break;
						value++;
					}
				}
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	*rank = value;
	lsMutexUnlock(mutex);
	return result;
}

/* The playing program's variant bandwidths in kbit/s, into size bytes; zeros without a list. */
int lsStreamGetVariantBandwidths(LsStream *stream, SceUInt32 *kbps, SceSize size)
{
	LsMutex *mutex;
	LsSession *session;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (kbps == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		SceUInt32 index = lsSessionListedProgram(session);
		SceUInt32 *counts = session->variantCounts;
		SceUInt32 count;

		if (counts != 0 && (count = counts[index]) != 0 && session->variantBandwidths != 0 &&
			session->variantBandwidths[index] != 0) {
			SceUInt32 variant;

			if (size < count * sizeof(SceUInt32)) {
				lsMutexUnlock(mutex);
				return LS_ERROR_INVALID_BUFFER;
			}
			for (variant = 0; variant < count; variant++) {
				int bandwidth = session->variantBandwidths[index][variant];

				if (bandwidth < 0)
					bandwidth = -bandwidth;
				*kbps++ = bandwidth / 1000;
			}
		} else {
			sceClibMemset(kbps, 0, size);
		}
		result = 0;
	}
	lsMutexUnlock(mutex);
	return result;
}

/*
 * The playlist, program id and variant index a variant query reads: the playing variant when
 * variant is negative.
 */
int lsStreamFindVariant(LsStream *stream, int variant, LsPlaylist **playlist, int *programId, int *index)
{
	int result = LS_ERROR_NO_SESSION;
	LsSession *session;

	lsMutexLock(g_lsGlobals.mutex, 0);
	session = stream->session;
	if (session != 0) {
		LsPlaylist *found = session->playlist;

		if (found != 0) {
			SceUInt32 program = session->programIndex;
			SceUInt32 *counts;

			result = LS_ERROR_INVALID_VARIANT;
			counts = session->variantCounts;
			if (program >= session->listedPrograms)
				program = 0;
			if (counts != 0 && counts[program] != 0) {
				SceUInt32 current = session->variantIndex;

				*index = current;
				if (variant >= 0) {
					*index = variant;
					current = variant;
				}
				if (session->variantBandwidths[program] != 0 && current < counts[program]) {
					*playlist = found;
					result = 0;
					*programId = session->programIds[program];
				}
			}
		} else {
			result = LS_ERROR_NO_PLAYLIST;
		}
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	return result;
}

/* A variant's URI from the master playlist. */
int lsStreamGetVariantUri(LsStream *stream, int variant, char *uri, SceSize *size)
{
	LsPlaylist *playlist = 0;
	int programId = 0;
	int index = 0;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (size == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	result = lsStreamFindVariant(stream, variant, &playlist, &programId, &index);
	if (result == 0) {
		int found = lsPlaylistGetVariantInfo(playlist, programId, index, uri, size, 0, 0, 0, 0, 0);

		if (found == LS_M3U8_ERROR_NOT_LOADED)
			result = LS_ERROR_NO_PLAYLIST;
		else if (found == LS_M3U8_ERROR_FAILED)
			result = LS_ERROR_INVALID_BUFFER;
	}
	return result;
}

/* A variant's RESOLUTION attribute. */
int lsStreamGetVariantResolution(LsStream *stream, int variant, int *width, int *height)
{
	LsPlaylist *playlist = 0;
	int programId = 0;
	int index = 0;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (width == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (height == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	result = lsStreamFindVariant(stream, variant, &playlist, &programId, &index);
	if (result == 0 && lsPlaylistGetVariantInfo(playlist, programId, index, 0, 0, 0, 0, 0, width, height) != 0)
		result = LS_ERROR_NO_PLAYLIST;
	return result;
}

/* A variant's CODECS attribute. */
int lsStreamGetVariantCodecs(LsStream *stream, int variant, char *codecs, SceSize *size)
{
	LsPlaylist *playlist = 0;
	int programId = 0;
	int index = 0;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (codecs == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (size == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	result = lsStreamFindVariant(stream, variant, &playlist, &programId, &index);
	if (result == 0) {
		int found = lsPlaylistGetVariantInfo(playlist, programId, index, 0, 0, 0, codecs, size, 0, 0);

		if (found == LS_M3U8_ERROR_NOT_LOADED)
			result = LS_ERROR_NO_PLAYLIST;
		else if (found == LS_M3U8_ERROR_FAILED)
			result = LS_ERROR_INVALID_BUFFER;
	}
	return result;
}

/* The target duration of the playing variant, in seconds. */
int lsStreamGetTargetDuration(LsStream *stream, SceUInt32 *duration)
{
	int result = LS_ERROR_NO_SESSION;
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (duration == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*duration = 0;
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (session->playlist != 0) {
			result = 0;
			*duration = session->targetDuration;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The segments the playing variant's playlist lists. */
int lsStreamGetSegmentCount(LsStream *stream, SceUInt32 *count)
{
	int result = LS_ERROR_NO_SESSION;
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (count == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*count = 0;
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (session->playlist != 0) {
			int variant = session->variantIndex;
			int first = session->variantFirstNumbers[variant];

			if (first >= 0) {
				int last = session->variantNumbers[variant];

				if (last >= 0) {
					*count = last - first + 1;
					result = 0;
				}
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The number of the playing variant's first listed segment. */
int lsStreamGetFirstNumber(LsStream *stream, int *number)
{
	int result = LS_ERROR_NO_SESSION;
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (number == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*number = 0;
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (session->playlist != 0) {
			int first = session->variantFirstNumbers[session->variantIndex];

			if (first >= 0) {
				result = 0;
				*number = first;
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The number of the playing variant's last listed segment. */
int lsStreamGetLastNumber(LsStream *stream, int *number)
{
	int result = LS_ERROR_NO_SESSION;
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (number == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*number = 0;
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (session->playlist != 0) {
			int variant = session->variantIndex;

			if (session->variantFirstNumbers[variant] >= 0) {
				result = 0;
				*number = session->variantNumbers[variant];
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The first PTS the session delivered (LS_FLAG_PTS). */
int lsStreamGetFirstPts(LsStream *stream, SceInt64 *pts)
{
	int result = LS_ERROR_NO_SESSION;
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (pts == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (!(g_lsGlobals.flags & LS_FLAG_PTS))
		return LS_ERROR_INVALID_FLAGS;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*pts = 0;
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (session->playlist != 0 && session->variantFirstNumbers[session->variantIndex] >= 0) {
			SceInt64 first = session->firstPts;

			if (first != -1) {
				result = 0;
				*pts = first;
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The program date and time the session started at (LS_FLAG_MEDIA_TIMES or _MASTER_TIMES). */
int lsStreamGetStartTime(LsStream *stream, SceUInt64 *time)
{
	int result = LS_ERROR_NO_SESSION;
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (time == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (!(g_lsGlobals.flags & (LS_FLAG_MEDIA_TIMES | LS_FLAG_MASTER_TIMES)))
		return LS_ERROR_NO_TIME;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*time = 0;
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (session->playlist != 0) {
			SceUInt64 start = session->startTime;

			if (start != 0) {
				result = 0;
				*time = start;
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/*
 * Describes a segment of the playing playlist, the one being read when number is negative, into
 * segment, *size bytes with the strings the flags ask for; without segment, *size answers the
 * size needed.
 */
int lsStreamDescribeSegment(LsStream *stream, int number, char flags, LsStreamSegment *segment, SceSize *size)
{
	int result = LS_ERROR_NO_SESSION;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (size == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	lsMutexLock(g_lsGlobals.mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_SESSION_ABORTED;
		if (!session->abort) {
			LsPlaylist *playlist = session->playlist;

			result = LS_ERROR_NO_PLAYLIST;
			if (playlist != 0) {
				int found = session->currentSequence;
				char bySequence = 0;
				char recorded;
				SceSize urlSize = 0;
				SceSize keyUrlSize = 0;
				SceSize ivSize = 0;
				SceSize needed;
				int status = 0;
				LsM3u8SegmentDesc desc;

				if (number >= 0)
					found = number;
				if (flags & LS_STREAM_SEGMENT_BY_SEQUENCE) {
					if (number < 0)
						found = session->segmentSequence;
					bySequence = 1;
				}
				if (flags & LS_STREAM_SEGMENT_IV)
					ivSize = session->ivSize;
				recorded = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
				lsMutexUnlock(g_lsGlobals.mutex);

				if (flags & (LS_STREAM_SEGMENT_URL | LS_STREAM_SEGMENT_KEY_URL)) {
					status = lsPlaylistDescribeSegment(playlist, found, bySequence, 0, 0,
						(flags & LS_STREAM_SEGMENT_URL) ? &urlSize : 0, 0,
						(flags & LS_STREAM_SEGMENT_KEY_URL) ? &keyUrlSize : 0, recorded);
					if (status != 0) {
						switch (status) {
						case LS_M3U8_ERROR_NOT_LOADED:
							break;
						case LS_M3U8_ERROR_INVALID:
							result = LS_ERROR_INVALID_BUFFER;
							break;
						default:
							result = LS_ERROR_SESSION_ABORTED;
							break;
						}
						if (segment == 0)
							*size = 0;
						return result;
					}
				}
				needed = sizeof(LsStreamSegment) + urlSize + keyUrlSize + ivSize;
				if (segment == 0)
					*size = needed;
				if (segment != 0) {
					char *next;
					char *url;
					char *keyUrl;
					char *iv;

					if (*size < needed)
						return LS_ERROR_INVALID_BUFFER;
					next = (char *)(segment + 1);
					url = 0;
					if (flags & LS_STREAM_SEGMENT_URL) {
						url = next;
						next += urlSize;
					}
					keyUrl = 0;
					if ((flags & LS_STREAM_SEGMENT_KEY_URL) && keyUrlSize != 0) {
						keyUrl = next;
						next += keyUrlSize;
					}
					iv = 0;
					if ((flags & LS_STREAM_SEGMENT_IV) && ivSize != 0)
						iv = next;
					status = lsPlaylistDescribeSegment(playlist, found, bySequence, &desc, url,
						url ? &urlSize : 0, keyUrl, keyUrl ? &keyUrlSize : 0, recorded);
					if (status == 0) {
						if (iv != 0 && ivSize != 0)
							sceClibMemcpy_safe(iv, desc.iv, ivSize);
						segment->url = url;
						segment->keyUrl = keyUrl;
						segment->reserved[0] = 0;
						segment->reserved[1] = 0;
						segment->sequence = desc.sequence;
						segment->number = desc.number;
						segment->duration = desc.duration;
						segment->start = desc.start;
						segment->bandwidth = desc.bandwidth;
						segment->encrypted = desc.keyMethod != 0;
						segment->discontinuity = desc.discontinuity;
						segment->local = desc.local;
					}
				}
				switch (status) {
				case 0:
					result = 0;
					break;
				case LS_M3U8_ERROR_NOT_LOADED:
					break;
				case LS_M3U8_ERROR_INVALID:
					result = LS_ERROR_INVALID_BUFFER;
					break;
				default:
					result = LS_ERROR_SESSION_ABORTED;
					break;
				}
				return result;
			}
		}
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	return result;
}

/*
 * Copies a query the session appends to its URLs into buffer, *size bytes; *size answers its
 * length. Query 0 needs no playlist.
 */
int lsStreamGetQuery(LsStream *stream, int index, void *buffer, SceSize *size)
{
	int result = LS_ERROR_NO_SESSION;
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (size == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		if (index != 0 && session->playlist == 0) {
			result = LS_ERROR_NO_PLAYLIST;
		} else {
			result = LS_ERROR_SESSION_ABORTED;
			if (!session->abort) {
				const char *query = session->queries[index];
				SceSize length = session->queryLengths[index];

				result = 0;
				if (query != 0 && length != 0 && buffer != 0) {
					if (*size < length) {
						result = LS_ERROR_INVALID_BUFFER;
					} else {
						sceClibMemcpy_safe(buffer, query, length);
						length = session->queryLengths[index];
					}
				}
				*size = length;
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The last error the session's I/O plugin reported. */
int lsStreamGetLastError(LsStream *stream, int *error)
{
	LsMutex *mutex;
	int result;
	int value;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (error == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	value = 0;
	if (stream->session != 0) {
		value = stream->session->lastPluginError;
		result = 0;
	}
	*error = value;
	lsMutexUnlock(mutex);
	return result;
}

/* A segment's EXT-X-PROGRAM-DATE-TIME text into text, size bytes; the last segment's when number is out of range. */
int lsStreamGetDateTime(LsStream *stream, int number, char *text, SceSize size)
{
	int result;
	LsSession *session;
	LsPlaylist *playlist;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (text == 0 || size < 32)
		return LS_ERROR_INVALID_ARGUMENT;
	result = LS_ERROR_NO_SESSION;
	playlist = 0;
	lsMutexLock(g_lsGlobals.mutex, 0);
	session = stream->session;
	if (session != 0) {
		int last = session->variantNumbers[session->variantIndex];

		playlist = session->playlist;
		if (number < 0 || (SceUInt32)number > (SceUInt32)last)
			number = last;
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	if (session != 0) {
		result = LS_ERROR_SESSION_ABORTED;
		if (!session->abort) {
			result = LS_ERROR_NO_PLAYLIST;
			if (playlist != 0) {
				SceSize length = 0;
				int status = lsPlaylistGetDateTime(playlist, number, 0, &length);

				if (status == 0) {
					if (length == 0)
						status = LS_M3U8_ERROR_NOT_FOUND;
					else if (size < length)
						status = LS_M3U8_ERROR_INVALID;
					else
						status = lsPlaylistGetDateTime(playlist, number, text, &length);
				}
				switch (status) {
				case 0:
					result = 0;
					break;
				case LS_M3U8_ERROR_NOT_LOADED:
					break;
				case LS_M3U8_ERROR_INVALID:
					result = LS_ERROR_INVALID_BUFFER;
					break;
				case LS_M3U8_ERROR_NOT_FOUND:
					result = LS_ERROR_NO_SEGMENT;
					break;
				default:
					result = LS_ERROR_SESSION_ABORTED;
					break;
				}
			}
		}
	}
	return result;
}

/* The segment and start time the session's playlist has for a time (lsPlaylistFindTime). */
int lsStreamFindTime(LsStream *stream, int time, int *start, int *number, int *sequence, char extrapolate)
{
	LsPlaylist *playlist = 0;
	char recorded = 0;
	int result = LS_ERROR_NO_SESSION;
	LsSession *session;
	int found;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	lsMutexLock(g_lsGlobals.mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_SESSION_ABORTED;
		if (!session->abort) {
			recorded = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
			result = LS_ERROR_NO_PLAYLIST;
			playlist = session->playlist;
		}
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	if (playlist != 0) {
		int unused = 0;

		if (number == 0)
			number = &unused;
		found = lsPlaylistFindTime(playlist, time, number, sequence, start, 0, 0, extrapolate, recorded);
		switch (found) {
		case 0:
			result = 0;
			break;
		case LS_M3U8_ERROR_NO_SESSION:
			result = LS_ERROR_SESSION_ABORTED;
			break;
		default:
			result = LS_ERROR_NO_PLAYLIST;
			break;
		}
	}
	return result;
}

/* The session's playback speed. */
int lsStreamGetSpeed(LsStream *stream, int *speed)
{
	int result = LS_ERROR_NO_SESSION;
	int value;

	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (speed == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	value = 0;
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (stream->session != 0) {
		value = stream->session->speed;
		result = 0;
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	*speed = value;
	return result;
}

/* Finishes closing the stream: empties its buffer and, outside the callbacks, its queue. */
int lsStreamFinishClose(LsStream *stream)
{
	lsStreamBufferReset(stream);
	if (!stream->inErrorCallback && !stream->inEventCallback && !stream->inSessionHook &&
		!g_lsGlobals.inRequestHook)
		lsStreamFlushQueue(stream);
	stream->closing = 0;
	return 0;
}

/*
 * Closes the stream: aborts its session and, on the streamlist thread or without one, empties the
 * buffer and the queue at once; from another thread, wakes the streamlist thread and waits for it.
 */
void lsStreamClose(LsStream *stream)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	int locked = 1;
	char direct;

	lsMutexLock(mutex, 0);
	direct = 1;
	if (g_lsGlobals.version != 0 && stream->thread != 0)
		direct = lsThreadIsCurrent(stream->thread);
	if (!stream->closing) {
		LsSession *session = stream->session;

		stream->closing = 1;
		if (session != 0) {
			lsSessionAbort(session);
			session = stream->session;
		}
		if (direct) {
			if (session != 0)
				lsSessionReset(session);
		} else {
			if (stream->paused)
				lsSemaSignal(stream->queueSema);
			if (stream->queueWaiting)
				lsSemaSignal(stream->queueSema);
		}
	}
	if (direct) {
		lsStreamFinishClose(stream);
		lsMutexUnlock(mutex);
		return;
	}
	if (stream->paused)
		lsSemaSignal(stream->queueSema);
	if (stream->queueWaiting)
		lsSemaSignal(stream->queueSema);
	if (!stream->closing) {
		lsMutexUnlock(mutex);
		return;
	}
	do {
		if (locked != 0) {
			locked--;
			lsMutexUnlock(mutex);
		}
		lsThreadSleep(LS_STREAM_CLOSE_POLL_US);
		lsMutexLock(mutex, 0);
		locked++;
	} while (stream->closing);
	if (locked != 0)
		lsMutexUnlock(mutex);
}

/*
 * Runs the stream's queued sessions in turn. A session that ended waits for its successor to
 * start, or until a second past the delivery deadline, before it is taken off the queue; an
 * aborted session with a request runs again from its start.
 */
int lsStreamRunQueue(LsStream *stream)
{
	LsSession *session = stream->session;
	int result;

	if (session != 0 && !session->abort && !stream->closing)
		lsReportEvent(LS_EVENT_STREAM_START, stream->player, stream, session);
	result = 0;
	while (session != 0) {
		result = lsSessionRun(stream, session);
		if (stream->closing)
			break;
		if (result == LS_ERROR_ABORTED && session->request) {
			session->state = LS_SESSION_STATE_START;
			continue;
		}
		if (result == 0) {
			while (!session->started && !session->endOfStream && !stream->closing && !session->abort) {
				stream->queueWaiting = 1;
				lsMutexUnlock(g_lsGlobals.mutex);
				lsSemaWait(stream->queueSema, 2000);
				lsMutexLock(g_lsGlobals.mutex, 0);
				stream->queueWaiting = 0;
				if (!session->endOfStream && !stream->closing && !session->abort &&
					(stream->deliverDeadline == 0 || sceKernelGetProcessTimeWide() > stream->deliverDeadline + 1000000))
					break;
			}
			if (stream->closing)
				break;
		}
		if (!session->abort) {
			LsSession *next = session->streamNext;

			if (result == LS_ERROR_ABORTED) {
				lsStreamUnqueue(stream, session);
				lsSessionDestroy(session);
				break;
			}
			lsStreamUnqueue(stream, session);
			lsSessionDestroy(session);
			session = next;
			stream->session = next;
		}
	}
	if (stream->closing) {
		lsStreamFinishClose(stream);
		return LS_ERROR_SESSION_ABORTED;
	}
	if (result != 0 || stream->session != 0)
		return 0;
	if (stream->notEmptyWaiting)
		lsSemaSignal(stream->notEmptySema);
	lsReportEvent(LS_EVENT_STREAM_END, stream->player, stream, session);
	return LS_ERROR_NO_SESSION;
}

/* The streamlist thread: runs the queued sessions, waiting for one when the queue is empty. */
int lsStreamThread(void *arg)
{
	LsStream *stream = (LsStream *)arg;

	lsMutexLock(g_lsGlobals.mutex, 0);
	while (!stream->threadExit) {
		while (stream->session == 0 && !stream->threadExit) {
			if (stream->closing)
				lsStreamFinishClose(stream);
			stream->queueWaiting = 1;
			lsMutexUnlock(g_lsGlobals.mutex);
			lsSemaWait(stream->queueSema, g_lsGlobals.streamlistTimeout);
			lsMutexLock(g_lsGlobals.mutex, 0);
			stream->queueWaiting = 0;
		}
		lsStreamRunQueue(stream);
	}
	if (stream->closing)
		lsStreamFinishClose(stream);
	stream->threadExit = 0;
	lsMutexUnlock(g_lsGlobals.mutex);
	lsThreadExit(0);
	return 0;
}

void lsStreamPause(LsStream *stream)
{
	stream->paused = 1;
}

void lsStreamResume(LsStream *stream)
{
	if (stream->paused) {
		SceUID sema = stream->queueSema;

		stream->pausePending = 0;
		stream->paused = 0;
		lsSemaSignal(sema);
	}
}

void lsStreamRequestStart(LsStream *stream, int variant, int mode)
{
	if (stream->session != 0) {
		lsSessionRequestStart(stream->session, variant, mode);
		if (stream->queueWaiting)
			lsSemaSignal(stream->queueSema);
	}
}

void lsStreamRequestSeek(LsStream *stream, int target)
{
	if (stream->session != 0) {
		lsSessionRequestSeek(stream->session, target);
		if (stream->queueWaiting)
			lsSemaSignal(stream->queueSema);
	}
}

void lsStreamRequestSeekLive(LsStream *stream, int target)
{
	if (stream->session != 0) {
		lsSessionRequestSeekLive(stream->session, target);
		if (stream->queueWaiting)
			lsSemaSignal(stream->queueSema);
	}
}

/* Calls the stream callback with the globals unlocked, counting the time against the session. */
void lsStreamNotify(LsPlayer *player, LsStream *stream, LsSession *session, int variant, int value, void *data)
{
	LsStreamCallback callback = stream->callback;

	if (callback != 0) {
		SceUInt64 start = sceKernelGetProcessTimeWide();
		void *callbackArg = stream->callbackArg;

		stream->inCallback = 1;
		lsMutexUnlock(g_lsGlobals.mutex);
		callback(player, stream, session, variant, value, data, callbackArg);
		lsMutexLock(g_lsGlobals.mutex, 0);
		stream->inCallback = 0;
		session->callbackTime += sceKernelGetProcessTimeWide() - start;
	}
}

void lsStreamRequestPlay(LsStream *stream, int speed, int direction, int variant, int mode)
{
	if (stream->session != 0) {
		lsSessionRequestPlay(stream->session, speed, direction, variant, mode);
		if (stream->queueWaiting)
			lsSemaSignal(stream->queueSema);
	}
}

int lsStreamSetLocal(LsStream *stream, char local)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	stream->local = local;
	return 0;
}
