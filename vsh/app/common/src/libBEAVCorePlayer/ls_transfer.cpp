/*
 * The stream library's session transfers: a session reads one stream's playlist and segments
 * into its buffers for the player (names ours).
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_mem.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_cache.h"
#include "ls_m3u8.h"

/* Room for the session with its PTS tables; the read buffer follows. */
#define LS_SESSION_ALLOC_SIZE	(sizeof(LsSession) + LS_SESSION_PTS_TABLES * LS_SESSION_PTS_ENTRIES * sizeof(LsPtsEntry))
#define LS_SESSION_PTS_TABLE_SIZE	(LS_SESSION_PTS_ENTRIES * sizeof(LsPtsEntry))

/*
 * Starts the next run from a segment number: the one given, clamped to the numbers the current
 * variant reported, or one counted from its first sequence; a negative number starts at the
 * variant's starting segment.
 */
void lsSessionSetStartNumber(LsSession *session, int number, char fromSequence)
{
	int variant = session->variantIndex;
	int start;

	session->repositioned = 1;
	session->draining = 0;
	session->request = 0;
	session->deliveredPosition = 0;
	session->availableBytes = 0;
	start = session->variantNumbers[variant];
	if (number >= 0) {
		int first = session->variantFirstNumbers[variant];

		if (!fromSequence) {
			if (first > number)
				number = first;
			if (start < number)
				number = start;
			session->currentSequence = number;
		} else {
			int offset = number - session->variantFirstSequences[variant];

			if (offset < 0)
				offset = 0;
			number = offset + first;
			session->currentSequence = number;
			if (number > start) {
				session->currentSequence = start;
				number = start;
			}
		}
	} else {
		session->currentSequence = start;
		number = start;
	}
	if (number < 0)
		session->currentSequence = 0;
	session->firstNumber = 0;
}

/* Whether the stream is in its event callback for the event given, on this thread's slot. */
static char lsStreamInEvent(LsStream *stream, int event)
{
	return stream->inEventCallback && stream->events[lsThreadIsCurrent(stream->thread) & 1] == event;
}

/* Restarts the session on the variant given, with the start mode given. */
int lsSessionRequestStart(LsSession *session, int variant, int mode)
{
	session->endOfStream = 0;
	session->paused = 0;
	session->speed = 0;
	session->stream->stopped = 0;
	session->initialVariant = variant;
	session->requestedVariant = variant;
	session->mode = mode;
	if (!lsStreamInEvent(session->stream, LS_EVENT_SESSION_READY))
		lsSessionAbort(session);
	session->request = LS_SESSION_REQUEST_START;
	return LS_SESSION_REQUEST_START;
}

int lsSessionRequestSeek(LsSession *session, int target)
{
	session->endOfStream = 0;
	session->paused = 0;
	session->speed = 0;
	session->stream->stopped = 0;
	session->requestTarget = target;
	if (!lsStreamInEvent(session->stream, LS_EVENT_SESSION_READY))
		lsSessionAbort(session);
	session->request = LS_SESSION_REQUEST_SEEK;
	return LS_SESSION_REQUEST_SEEK;
}

int lsSessionRequestSeekLive(LsSession *session, int target)
{
	session->endOfStream = 0;
	session->paused = 0;
	session->speed = 0;
	session->stream->stopped = 0;
	session->requestTarget = target;
	if (!lsStreamInEvent(session->stream, LS_EVENT_SESSION_READY))
		lsSessionAbort(session);
	session->request = LS_SESSION_REQUEST_SEEK_LIVE;
	return LS_SESSION_REQUEST_SEEK_LIVE;
}

/* Restarts the session on the variant given; a recording session also takes the speed given. */
int lsSessionRequestPlay(LsSession *session, int speed, int direction, int variant, int mode)
{
	LsStream *stream = session->stream;
	char inEvent = stream->inEventCallback;
	int newSpeed = 0;

	if (session->flags & LS_SESSION_FLAG_RECORDING) {
		session->direction = direction;
		newSpeed = speed;
		session->packetBytes = (SceUInt32)-1;
	}
	session->speed = newSpeed;
	stream->stopped = 0;
	session->initialVariant = variant;
	session->requestedVariant = variant;
	session->mode = mode;
	session->paused = 0;
	session->endOfStream = 0;
	if (!inEvent || stream->events[lsThreadIsCurrent(stream->thread) & 1] != LS_EVENT_SESSION_READY)
		lsSessionAbort(session);
	session->request = LS_SESSION_REQUEST_START;
	return LS_SESSION_REQUEST_START;
}

char lsSessionExists(const LsSession *session)
{
	return session != 0;
}

/* Keeps a copy of the query to append to key URLs; an empty query only drops the old one. */
int lsSessionSetQuery(LsSession *session, int index, const char *query)
{
	session->hasQuery[index] = 1;
	if (session->queries[index] != 0) {
		lsFree(session->queries[index]);
		session->queries[index] = 0;
		session->queryLengths[index] = 0;
	}
	if (query != 0 && *query != '\0') {
		SceSize size = lsUtilStrlen(query) + 1;

		session->queries[index] = (char *)lsAlloc(1, size);
		if (session->queries[index] == 0)
			return LS_ERROR_NO_MEMORY;
		sceClibMemcpy_safe(session->queries[index], query, size);
		session->queryLengths[index] = size;
		session->hasQuery[index] = 1;
	}
	return 0;
}

/* A session reading url for the stream, with the URL's own query kept as the first one. */
LsSession *lsSessionCreate(LsStream *stream, const char *url, int variant, int mode, SceUInt32 flags)
{
	LsSession *session = (LsSession *)lsAlloc(4, g_lsGlobals.readBufferSize + LS_SESSION_ALLOC_SIZE);

	if (session != 0) {
		SceSize size;
		char *copy;
		const char *query;

		sceClibMemset(session, 0, sizeof(LsSession));
		session->pcrIndex = (LsPtsEntry *)&session->data[0];
		session->indexCapacity = LS_SESSION_PTS_ENTRIES;
		session->videoIndex = (LsPtsEntry *)&session->data[LS_SESSION_PTS_TABLE_SIZE];
		session->keyIndex = (LsPtsEntry *)&session->data[2 * LS_SESSION_PTS_TABLE_SIZE];
		session->audioIndex = (LsPtsEntry *)&session->data[3 * LS_SESSION_PTS_TABLE_SIZE];
		session->readBuffer = &session->data[LS_SESSION_PTS_TABLES * LS_SESSION_PTS_TABLE_SIZE];
		session->readBufferSize = g_lsGlobals.readBufferSize;
		size = lsUtilStrlen(url) + 1;
		copy = (char *)lsAlloc(1, size);
		if (copy == 0) {
			lsFree(session);
			return 0;
		}
		sceClibMemcpy_safe(copy, url, size);
		session->url = copy;
		session->stream = stream;
		session->requestedVariant = variant;
		session->mode = mode;
		session->flags = flags;
		session->active = 1;
		session->startTime = 0;
		session->firstPts = -1;
		session->lastPts = -1;
		session->initialVariant = variant;
		session->ready = 1;
		query = sceClibStrchr(url, '?');
		if (query == 0)
			query = sceClibStrchr(url, '&');
		if (query != 0) {
			if (lsSessionSetQuery(session, 0, query) != 0) {
				lsFree(session->url);
				lsFree(session);
				session = 0;
			}
			/* Sony's code clears the flag even after freeing the session */
			session->hasQuery[0] = 0;
		}
	}
	return session;
}

/*
 * Closes what the session reads through. Unless all is set while a request is pending, its
 * playlist and variant tables go too, and its cached files unless the cache keeps them.
 */
void lsSessionCloseTransfers(LsSession *session, char all)
{
	session->deliveredPosition = 0;
	session->recordPending = 0;
	session->draining = 0;
	lsSessionCloseSegment(session, 0, 0);
	lsSessionCloseCrypto(session);
	if (!all || !session->request) {
		if (session->playlist != 0) {
			LsPlaylist *playlist = session->playlist;

			lsMutexUnlock(g_lsGlobals.mutex);
			lsPlaylistClose(playlist, session);
			lsMutexLock(g_lsGlobals.mutex, 0);
			session->playlist = 0;
		}
		if (g_lsGlobals.cache != 0 && !(g_lsGlobals.cache->param.flags & LS_CACHE_PARAM_FLAG_KEEP) &&
			!(session->flags & LS_SESSION_FLAG_FIXED_VARIANT)) {
			lsCacheCancelPending();
			lsCacheWaitStream(session->stream);
			lsCacheRequestClear(session->stream, session->url);
		}
		lsCacheWaitStream(session->stream);
		if (session->variantMasks != 0) {
			lsFree(session->variantMasks);
			session->variantMasks = 0;
		}
		if (session->variantBandwidths != 0) {
			SceUInt32 index;

			for (index = 0; index < session->listedPrograms; index++) {
				if (session->variantBandwidths[index] != 0)
					lsFree(session->variantBandwidths[index]);
			}
		}
		if (session->programIds != 0)
			lsFree(session->programIds);
		if (session->variantCounts != 0)
			lsFree(session->variantCounts);
		if (session->variantBandwidths != 0)
			lsFree(session->variantBandwidths);
		session->playlist = 0;
		session->programIds = 0;
		session->variantBandwidths = 0;
		session->variantCounts = 0;
		lsSessionFreeHosts(session);
	}
	session->recording = 0;
	session->keyRecorded = 0;
	session->cacheEntry = 0;
	session->recordHandle = 0;
	session->io = 0;
	session->handle = 0;
	session->crypto = 0;
	session->cryptoHandle = 0;
	session->keyRecordHandle = 0;
	lsSessionResetKey(session);
}

/* Closes the session and frees it with its URL and queries. */
void lsSessionDestroy(LsSession *session)
{
	int index;

	lsSessionCloseTransfers(session, 0);
	for (index = 0; index < LS_SESSION_QUERIES; index++) {
		if (session->queries[index] != 0)
			lsFree(session->queries[index]);
		session->queries[index] = 0;
		session->queryLengths[index] = 0;
		session->hasQuery[index] = 0;
	}
	if (session->url != 0)
		lsFree(session->url);
	session->url = 0;
	lsFree(session);
}

/* Readies an aborted session to run again from the start of its buffer. */
void lsSessionReset(LsSession *session)
{
	LsStream *stream;

	lsSessionCloseTransfers(session, 1);
	lsSessionResetState(session);
	lsStreamBufferReset(session->stream);
	stream = session->stream;
	session->abort = 0;
	session->ready = 0;
	stream->paused = 0;
	stream->pausePending = 0;
}

/*
 * Aborts what the session is doing: its buffer, its cache entries and recordings, its segment,
 * key and playlist transfers and its decryption; the streamlist thread is woken if it waits.
 */
void lsSessionAbort(LsSession *session)
{
	LsMutex *mutex;
	LsStream *stream;

	if (session->abort)
		return;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session->abort = 1;
	session->request = 0;
	session->repositioned = 0;
	lsStreamBufferAbort(session->stream);
	if (g_lsGlobals.cache != 0) {
		char cancelled = 0;

		if (session->cacheEntry != 0)
			lsCacheAbortUnlocked(g_lsGlobals.cache, session->cacheEntry);
		if (session->recordHandle != 0 || session->recording) {
			lsCacheCancelRequests(session->stream, &session->recordHandle);
			cancelled = 1;
		}
		if (session->keyRecordHandle != 0 || session->keyRecorded) {
			lsCacheCancelRequests(session->stream, &session->keyRecordHandle);
			lsCacheWaitStream(session->stream);
		} else if (cancelled) {
			lsCacheWaitStream(session->stream);
		}
	}
	if (session->io != 0 && session->handle != 0)
		lsIoAbortUnlocked(session->io, session->handle);
	if (session->keyIo != 0 && session->keyHandle != 0)
		lsIoAbortUnlocked(session->keyIo, session->keyHandle);
	if (session->playlist != 0)
		lsPlaylistAbortIo(session->playlist);
	if (session->crypto != 0 && session->cryptoHandle != 0)
		lsCryptoEncrypt(session->crypto, session->cryptoHandle);
	stream = session->stream;
	if (stream->paused)
		lsSemaSignal(stream->queueSema);
	lsMutexUnlock(mutex);
}
