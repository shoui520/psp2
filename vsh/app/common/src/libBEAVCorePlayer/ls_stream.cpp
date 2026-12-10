/*
 * The stream library's streams: a stream runs its queued sessions on its streamlist thread and
 * owns the buffer they fill (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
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
	created->spanWrite = spans;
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

/* Finishes closing the stream: empties its buffer and, outside the callbacks, its queue. */
static inline void lsStreamFinishClose(LsStream *stream)
{
	lsStreamBufferReset(stream);
	if (!stream->inErrorCallback && !stream->inEventCallback && !stream->inOtherCallback &&
		!g_lsGlobals.inRequestHook)
		lsStreamFlushQueue(stream);
	stream->closing = 0;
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
