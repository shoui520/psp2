/*
 * A stream's ring buffer: its sessions write transport stream data into it in spans, one span
 * per run of a segment, and the player reads it back span by span (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_pts.h"
#include "ls_session.h"
#include "ls_stream.h"

/* Forgets the read position; the ring is empty when the next span is the one being written. */
static void lsStreamBufferEndRead(LsStream *stream)
{
	stream->spanEnd = 0;
	stream->spanRead = 0;
	stream->readCount = 0;
	stream->readPosition = 0;
}

/* Moves the reader to the next span that holds data; answers whether the reader moved or ended. */
int lsStreamBufferNextReadSpan(LsStream *stream, char reset)
{
	LsBufferSpan *write = stream->spanWrite;
	LsBufferSpan *read = stream->spanRead;

	if (read == write) {
		if (reset) {
			lsStreamBufferEndRead(stream);
			return 1;
		}
	} else {
		LsBufferSpan *next = read + 1;

		if (next == stream->spansEnd)
			next = stream->spans;
		if (next->readBytes != 0 && (next != write || stream->spansUsed != 0)) {
			stream->spanRead = next;
			stream->spanEnd = next->start;
			return 1;
		}
		lsStreamBufferEndRead(stream);
		return 1;
	}
	return 0;
}

/* Empties the buffer: no spans, every byte free. */
int lsStreamBufferReset(LsStream *stream)
{
	char *buffer = stream->buffer;
	SceSize size;
	LsBufferSpan *spans;
	SceUInt32 count;

	stream->writePointer = buffer;
	size = stream->bufferSize;
	stream->writeLimit = buffer;
	spans = stream->spans;
	count = stream->spanCount;
	stream->bufferedBytes = 0;
	stream->freeBytes = size;
	stream->spanWrite = spans;
	stream->spanCurrent = 0;
	stream->spansUsed = 0;
	stream->spansFree = count;
	sceClibMemset(spans, 0, count * sizeof(LsBufferSpan));
	stream->spanEnd = 0;
	stream->writeStart = 0;
	stream->readCount = 0;
	stream->writeSize = 0;
	stream->wrapped = 0;
	stream->writeCount = 0;
	stream->writing = 0;
	stream->reading = 0;
	stream->notFullWaiting = 0;
	stream->notEmptyWaiting = 0;
	stream->deliverInterval = 0;
	stream->deliverDeadline = 0;
	stream->spanRead = 0;
	stream->readPosition = 0;
	stream->lowWater = 0;
	stream->measuring = 0;
	stream->restarting = 0;
	stream->noStartTime = 0;
	return 0;
}

int lsStreamBufferInit(LsStream *stream)
{
	lsStreamBufferReset(stream);
	stream->flushed = 0;
	return 0;
}

/* Lets the current span grow only to what was written into it. */
int lsStreamBufferRewindSpan(LsStream *stream)
{
	LsBufferSpan *span = stream->spanCurrent;

	if (span != 0)
		span->limit = span->writtenBytes;
	return 0;
}

/* Closes the current span and opens the next one of the ring. */
__attribute__((noinline)) int lsStreamBufferNextSpan(LsStream *stream)
{
	LsBufferSpan *span;
	LsBufferSpan *next;

	if (stream->spansFree == 0)
		return LS_BUFFER_ERROR_NO_SPACE;
	span = stream->spanCurrent;
	if (span != 0) {
		span->limit = span->writtenBytes;
		next = span + 1;
		if (next >= stream->spansEnd)
			next = stream->spans;
		if (next == stream->spanRead) {
			if (stream->spansUsed != 0 && stream->bufferedBytes != 0)
				return LS_BUFFER_ERROR_NO_SPACE;
			if (lsStreamBufferNextReadSpan(stream, 1) == 0)
				lsStreamBufferEndRead(stream);
		}
	} else {
		next = stream->spans;
		stream->spanWrite = next;
	}
	stream->spanCurrent = next;
	return 0;
}

/*
 * Gives out room for up to size bytes at the write pointer, opening a new span when the session
 * moved on to another segment, variant or key; fails when the ring has no room.
 */
int lsStreamBufferBeginWrite(LsStream *stream, LsSession *session, SceSize size, char **start, SceSize *available)
{
	SceSize freeBytes;
	char *write;
	int room;
	char wraps;
	SceSize length;
	LsBufferSpan *span;

	if (stream->closing || session->abort)
		return LS_BUFFER_ERROR_ABORTED;
	if (stream->writing)
		return LS_BUFFER_ERROR_BUSY;
	freeBytes = stream->freeBytes;
	write = 0;
	room = 0;
	wraps = 0;
	while (freeBytes != 0) {
		int moved;

		write = stream->writePointer;
		if (stream->spanEnd != 0) {
			room = stream->spanEnd - write;
			wraps = 0;
			if (room < 0) {
				wraps = 1;
				room = stream->bufferEnd - write;
			}
		} else {
			room = stream->writeLimit - write;
			if (room < 0 || (wraps = 0, stream->bufferedBytes == 0)) {
				wraps = 1;
				room = stream->bufferEnd - write;
			}
		}
		if (room != 0 || (stream->spansUsed != 0 && stream->bufferedBytes != 0))
			break;
		moved = lsStreamBufferNextReadSpan(stream, 1);
		freeBytes = stream->freeBytes;
		if (!moved)
			lsStreamBufferEndRead(stream);
	}
	if (room != 0 && (room >= LS_TS_PACKET_SIZE || wraps)) {
		length = size;
		if (size > (SceSize)room)
			length = room;
		span = stream->spanCurrent;
		if (span != 0 && !(session->segmentInfo.flags & LS_SEGMENT_INFO_NEW) && span->writtenBytes < span->limit &&
			span->info.sequence == session->segmentInfo.sequence &&
			span->info.number == session->segmentInfo.number &&
			span->info.bandwidth == session->segmentInfo.bandwidth &&
			!((session->segmentInfo.flags ^ span->info.flags) & LS_SEGMENT_INFO_KEYED)) {
			span->limit = session->segmentPosition + (SceUInt32)session->packetCount;
		} else if (lsStreamBufferNextSpan(stream) != 0) {
			span = 0;
		} else {
			span = stream->spanCurrent;
			span->limit = session->segmentPosition + (SceUInt32)session->packetCount;
			span->readBytes = 0;
			span->writtenBytes = 0;
			span->startTime = session->segmentStart;
			span->duration = session->segmentDuration;
			span->start = write;
			sceClibMemcpy_safe(&span->info, &session->segmentInfo, sizeof(LsSegmentInfo));
			span->info.flags = (span->info.flags & ~LS_SEGMENT_INFO_HAS_PTS) | LS_SEGMENT_INFO_NO_PTS;
			session->segmentInfo.flags &= ~LS_SEGMENT_INFO_NEW;
			stream->spansUsed++;
			stream->spansFree--;
		}
		if (span != 0) {
			*start = write;
			*available = length;
			stream->writeStart = write;
			stream->writeSize = length;
			stream->writing = 1;
			return 0;
		}
	}
	*start = 0;
	*available = 0;
	return LS_BUFFER_ERROR_NO_SPACE;
}

/*
 * Ends a write lsStreamBufferBeginWrite started with the bytes written; paced writes also move the
 * delivery clock on by their share of the segment's duration. Lets other threads run after a write.
 */
int lsStreamBufferEndWrite(LsStream *stream, LsSession *session, SceSize written, char paced)
{
	LsBufferSpan *span;

	if (stream->closing || session->abort)
		return LS_BUFFER_ERROR_ABORTED;
	if (stream->writing != 1 || stream->writeStart == 0 || stream->writeSize == 0)
		return LS_BUFFER_ERROR_NOT_WRITING;
	span = stream->spanCurrent;
	if (written != 0) {
		char *next = stream->writeStart + written;
		SceSize buffered;

		stream->writePointer = next;
		if (next >= stream->bufferEnd)
			stream->writePointer = stream->buffer;
		if (span != 0) {
			SceUInt64 total;
			SceSize keySize;
			SceUInt32 block;

			if (paced) {
				float share = (float)written / (float)span->limit;
				SceUInt64 interval = (SceUInt64)((float)span->duration * 1000.0f * share);

				stream->deliverInterval += (SceUInt64)((float)interval * 0.98f);
			}
			total = span->writtenBytes + written;
			span->writtenBytes = total;
			if (!paced) {
				span->startTime = 0;
				span->duration = 0;
			}
			keySize = session->keySize;
			block = LS_TS_PACKET_SIZE;
			if (keySize != 0)
				block = (keySize + LS_TS_PACKET_SIZE - 1) / keySize * keySize;
			if (paced && keySize != 0 && session->recordWritten < block &&
				total >= session->segmentLength + (SceUInt32)session->packetCount)
				span->limit = total;
		}
		buffered = stream->bufferedBytes + written;
		stream->bufferedBytes = buffered;
		stream->freeBytes -= written;
		stream->writing = 0;
		stream->writeStart = 0;
		stream->writeSize = 0;
		if (buffered != 0) {
			char waiting = stream->notEmptyWaiting;

			if (waiting)
				lsSemaSignal(stream->notEmptySema);
			lsReportEvent(LS_EVENT_BUFFER_DATA, stream->player, stream, session);
			if (!waiting && stream->freeBytes == 0)
				lsReportEvent(LS_EVENT_BUFFER_FULL, stream->player, stream, session);
		}
		if (stream->closing)
			return LS_ERROR_SESSION_ABORTED;
		lsMutexUnlock(g_lsGlobals.mutex);
		lsThreadSleep(100);
		lsMutexLock(g_lsGlobals.mutex, 0);
		return 0;
	}
	if (span != 0 && span->writtenBytes == 0) {
		span->limit = 0;
		span->readBytes = 0;
		span->writtenBytes = 0;
		span->info.sequence = LS_SEGMENT_NONE;
		span->info.number = LS_SEGMENT_NONE;
		span->info.flags = 0;
		span->start = 0;
	}
	stream->writing = 0;
	stream->writeStart = 0;
	stream->writeSize = 0;
	return 0;
}

/*
 * Waits with the mutex dropped until the reader frees room. A recording session waits half a
 * segment first and, when the reader stalls, ends the segment it records at a whole block.
 */
int lsStreamBufferWaitSpace(LsStream *stream, LsSession *session, SceUInt32 timeoutMs)
{
	SceUInt64 begin = sceKernelGetProcessTimeWide();
	LsMutex *mutex = g_lsGlobals.mutex;
	char recording = 0;
	SceUInt32 wait = 3000;
	SceUInt64 now;

	if ((session->flags & LS_SESSION_FLAG_RECORDING) && session->cacheEntry != 0) {
		recording = 1;
		wait = session->segmentDuration / 2;
		if (wait == 0) {
			wait = session->targetDuration / 2;
			if (wait == 0)
				wait = 3000;
		}
	}
	stream->notFullWaiting = 1;
	lsMutexUnlock(mutex);
	if (!recording || lsSemaWait(stream->notFullSema, wait) == LS_OS_SEMA_TIMEOUT) {
		if (recording) {
			SceUInt64 written;

			lsMutexLock(g_lsGlobals.mutex, 0);
			written = session->recordWritten;
			if (written != 0) {
				SceUInt64 pending;
				SceSize keySize;

				session->draining = 1;
				pending = session->segmentPosition - written;
				keySize = session->keySize;
				session->deliveredPosition = pending;
				if (keySize != 0) {
					SceUInt32 partial = pending % keySize;

					session->retryCount = partial;
					session->deliveredPosition = pending - partial;
				} else {
					session->retryCount = 0;
				}
			} else {
				session->deliveredPosition = 0;
				session->draining = 0;
			}
			lsSessionCloseSegment(session, 0, 0);
			lsMutexUnlock(g_lsGlobals.mutex);
		}
		lsSemaWait(stream->notFullSema, timeoutMs);
	}
	lsMutexLock(g_lsGlobals.mutex, 0);
	stream->notFullWaiting = 0;
	now = sceKernelGetProcessTimeWide();
	session->recordTime += now - begin;
	if (stream->closing)
		return LS_BUFFER_ERROR_ABORTED;
	if (session->abort)
		return LS_BUFFER_ERROR_ABORTED;
	if (stream->deliverDeadline != 0 && now >= stream->deliverDeadline) {
		if (stream->deliverInterval != 0)
			stream->deliverDeadline = now + stream->deliverInterval;
		else
			stream->deliverDeadline = now + 10000000;
	}
	return 0;
}

/* Empties the buffer under the globals lock and wakes both sides; reads and writes then fail. */
int lsStreamBufferAbort(LsStream *stream)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	char notFullWaiting;
	char notEmptyWaiting;

	lsMutexLock(mutex, 0);
	notFullWaiting = stream->notFullWaiting;
	notEmptyWaiting = stream->notEmptyWaiting;
	if (stream->reading)
		stream->flushed = 1;
	lsStreamBufferReset(stream);
	if (notFullWaiting == 1)
		lsSemaSignal(stream->notFullSema);
	if (notEmptyWaiting == 1)
		lsSemaSignal(stream->notEmptySema);
	lsMutexUnlock(mutex);
	return LS_BUFFER_ERROR_ABORTED;
}
