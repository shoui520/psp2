/*
 * A stream's ring buffer: its sessions write transport stream data into it in spans, one span
 * per run of a segment, and the player reads it back span by span (names ours).
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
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
	stream->lastRead = 0;
	stream->readCount = 0;
	stream->lastReadSize = 0;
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
int lsStreamBufferNextSpan(LsStream *stream)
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
