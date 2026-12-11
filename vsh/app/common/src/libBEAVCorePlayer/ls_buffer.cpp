/*
 * A stream's ring buffer: its sessions write transport stream data into it in spans, one span
 * per run of a segment, and the player reads it back span by span (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_m3u8.h"
#include "ls_pts.h"
#include "ls_session.h"
#include "ls_stream.h"

/* Forgets the played data kept for rewinding. */
void lsStreamBufferDropKept(LsStream *stream)
{
	stream->keptStart = 0;
	stream->spanKept = 0;
	stream->keptBytes = 0;
	stream->readPosition = 0;
}

/* Lets go of the oldest kept span for the next one that holds data; answers whether it moved. */
int lsStreamBufferNextReadSpan(LsStream *stream, char reset)
{
	LsBufferSpan *reading = stream->spanRead;
	LsBufferSpan *kept = stream->spanKept;

	if (kept == reading) {
		if (reset) {
			lsStreamBufferDropKept(stream);
			return 1;
		}
	} else {
		LsBufferSpan *next = kept + 1;

		if (next == stream->spansEnd)
			next = stream->spans;
		if (next->readBytes != 0 && (next != reading || stream->spansUsed != 0)) {
			stream->spanKept = next;
			stream->keptStart = next->start;
			return 1;
		}
		lsStreamBufferDropKept(stream);
		return 1;
	}
	return 0;
}

/* Copies the info of the span a read starts in, with where the read lies in it. */
static inline void lsStreamBufferReadInfo(const LsBufferSpan *span, LsSegmentInfo *info)
{
	SceUInt32 flags;

	sceClibMemcpy_safe(info, &span->info, sizeof(LsSegmentInfo));
	flags = info->flags;
	info->flags = flags & ~(LS_READ_INFO_SPAN_START | LS_READ_INFO_SPAN_END);
	if (span->readBytes == 0)
		info->flags = (flags & ~(LS_READ_INFO_SPAN_START | LS_READ_INFO_SPAN_END)) | LS_READ_INFO_SPAN_START;
	else
		info->flags = flags & ~(LS_READ_INFO_SPAN_START | LS_READ_INFO_SPAN_END | LS_SEGMENT_INFO_NEW |
			LS_SEGMENT_INFO_LOCAL);
}

/*
 * The info of the span the next read starts in. Fails while the buffer fills to its start level,
 * after an underrun, or while it holds less than a packet.
 */
int lsStreamPeekRead(LsStream *stream, LsSegmentInfo *info)
{
	char empty = 0;
	LsMutex *mutex;
	SceSize buffered;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (info == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	if (stream->reading) {
		lsMutexUnlock(mutex);
		return LS_BUFFER_ERROR_BUSY;
	}
	if (stream->closing) {
		lsMutexUnlock(mutex);
		return LS_BUFFER_ERROR_ABORTED;
	}
	buffered = stream->bufferedBytes;
	if (buffered == 0 || stream->spansUsed == 0)
		empty = 1;
	if (!stream->underrun || lsStreamUnderrunOver(stream)) {
		char waits = 0;

		if (stream->underrun) {
			stream->underrun = 0;
			buffered = stream->bufferedBytes;
		}
		if (!empty) {
			SceUInt32 percent = 100 * buffered / stream->bufferSize;
			LsPlayer *player = stream->player;

			if (player->bufferLevelsInPercent == 1) {
				if (stream->buffering) {
					if (percent >= player->bufferHighPercent || (session = stream->session) == 0 || session->paused)
						stream->buffering = 0;
					else
						waits = 1;
				} else if (percent < player->bufferLowPercent) {
					stream->buffering = 1;
					waits = 1;
				}
			} else if (stream->buffering) {
				SceUInt32 threshold;

				if (percent >= 90 || (session = stream->session) == 0 || session->paused ||
					((threshold = stream->startThreshold) != 0 && stream->deliverInterval / 1000000 >= threshold)) {
					stream->buffering = 0;
					stream->startThreshold = 0;
				} else {
					waits = 1;
				}
			}
		}
		if (!waits && !empty) {
			char wraps = 0;
			int readable = stream->writePointer - stream->readPointer;

			if (readable <= 0) {
				wraps = 1;
				readable = stream->bufferEnd - stream->readPointer;
			}
			if (readable >= LS_TS_PACKET_SIZE || wraps) {
				lsStreamBufferReadInfo(stream->spanRead, info);
				lsMutexUnlock(mutex);
				return 0;
			}
		}
	}
	if (stream->notFullWaiting)
		lsSemaSignal(stream->notFullSema);
	session = stream->session;
	if (session == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NO_SESSION;
	}
	if (session->fatalError != 0) {
		int error = session->fatalError;

		lsMutexUnlock(mutex);
		return error;
	}
	if (session->paused || stream->stopped) {
		lsMutexUnlock(mutex);
		return LS_ERROR_END_OF_STREAM;
	}
	if (!stream->buffering && !stream->underrun && session->speed == 0 && stream->stalled && !stream->paused)
		stream->underrun = 1;
	lsMutexUnlock(mutex);
	return LS_BUFFER_ERROR_EMPTY;
}

/*
 * Gives out up to size bytes of the buffer to read, whole packets once more than one, within the
 * span being read; the read ends with lsStreamBufferEndRead. Fails as lsStreamPeekRead does.
 */
int lsStreamBufferBeginRead(LsStream *stream, SceSize size, char **start, LsSegmentInfo *info, SceSize *available)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	char empty = 0;
	SceSize buffered;
	LsSession *session;

	lsMutexLock(mutex, 0);
	if (stream->reading) {
		lsMutexUnlock(mutex);
		return LS_BUFFER_ERROR_BUSY;
	}
	if (stream->closing) {
		lsMutexUnlock(mutex);
		return LS_BUFFER_ERROR_ABORTED;
	}
	buffered = stream->bufferedBytes;
	if (buffered == 0 || stream->spansUsed == 0)
		empty = 1;
	if (!stream->underrun || (lsStreamUnderrunOver(stream) && stream->session != 0)) {
		char waits = 0;

		if (stream->underrun) {
			stream->underrun = 0;
			buffered = stream->bufferedBytes;
		}
		if (!empty) {
			SceUInt32 percent = 100 * buffered / stream->bufferSize;
			LsPlayer *player = stream->player;

			if (player->bufferLevelsInPercent == 1) {
				if (stream->buffering) {
					if (percent >= player->bufferHighPercent || (session = stream->session) == 0 || session->paused)
						stream->buffering = 0;
					else
						waits = 1;
				} else if (percent < player->bufferLowPercent) {
					stream->buffering = 1;
					waits = 1;
				}
			} else if (stream->buffering) {
				SceUInt32 threshold;

				if (percent >= 90 || (session = stream->session) == 0 || session->paused ||
					((threshold = stream->startThreshold) != 0 && stream->deliverInterval / 1000000 >= threshold)) {
					stream->buffering = 0;
					stream->startThreshold = 0;
				} else {
					waits = 1;
				}
			}
		}
		if (!waits && !empty) {
			char wraps = 0;
			char *read = stream->readPointer;
			int readable = stream->writePointer - read;

			if (readable <= 0) {
				readable = stream->bufferEnd - read;
				wraps = 1;
			}
			if (readable >= LS_TS_PACKET_SIZE || wraps) {
				LsBufferSpan *span = stream->spanRead;
				SceSize limit = readable;
				SceUInt64 room = (SceUInt32)readable;

				for (;;) {
					SceUInt64 written = span->writtenBytes;
					SceUInt64 done = span->readBytes;
					SceUInt64 left = written - done;

					if (room <= left)
						break;
					if (left >= LS_TS_PACKET_SIZE) {
						limit = written - done;
						break;
					}
					if (span->limit - written >= (SceUInt32)(LS_TS_PACKET_SIZE - left)) {
						waits = 1;
						break;
					}
					if (done < span->limit) {
						limit = written - done;
						break;
					}
					stream->spansUsed--;
					stream->spansFree++;
					span++;
					if (span >= stream->spansEnd)
						span = stream->spans;
					stream->spanRead = span;
					if (stream->spansUsed == 0) {
						waits = 1;
						break;
					}
				}
				if (!waits) {
					SceSize length = size;

					if (length > limit)
						length = limit;
					if (length > LS_TS_PACKET_SIZE)
						length -= length % LS_TS_PACKET_SIZE;
					if (info != 0) {
						lsStreamBufferReadInfo(span, info);
						if (span->readBytes + length >= span->limit)
							info->flags |= LS_READ_INFO_SPAN_END;
					}
					*available = length;
					*start = read;
					stream->reading = 1;
					stream->readStart = read;
					stream->readSize = length;
					lsMutexUnlock(mutex);
					return 0;
				}
			}
		}
	}
	if (stream->notFullWaiting)
		lsSemaSignal(stream->notFullSema);
	*start = 0;
	session = stream->session;
	*available = 0;
	if (session == 0) {
		lsMutexUnlock(mutex);
		return LS_ERROR_NO_SESSION;
	}
	if (session->fatalError != 0) {
		int error = session->fatalError;

		lsMutexUnlock(mutex);
		return error;
	}
	if (session->paused || stream->stopped) {
		lsMutexUnlock(mutex);
		return LS_ERROR_END_OF_STREAM;
	}
	if (!stream->buffering && !stream->underrun && session->speed == 0 && stream->stalled && !stream->paused)
		stream->underrun = 1;
	lsMutexUnlock(mutex);
	return LS_BUFFER_ERROR_EMPTY;
}

int lsStreamBeginRead(LsStream *stream, SceSize size, char **start, LsSegmentInfo *info, SceSize *available)
{
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (size == 0 || start == 0 || available == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	result = lsStreamBufferBeginRead(stream, size, start, info, available);
	if (result != 0) {
		*start = 0;
		*available = 0;
	}
	return result;
}

/*
 * Lets go of played data kept for rewinding once the player is a keep time past the end of the
 * oldest kept span, or, without a play time, once the reader caught up with the writer there.
 */
static inline void lsStreamBufferTrimKept(LsStream *stream, SceUInt32 time)
{
	if (stream->playTimeSet) {
		LsBufferSpan *kept = stream->spanKept;
		SceUInt32 since;

		if (time <= (SceUInt32)kept->startTime)
			return;
		since = time - kept->startTime;
		if (since < stream->keepTime)
			return;
		if (since < kept->duration || since - kept->duration < stream->keepTime)
			return;
	} else if (stream->readPointer != stream->writePointer || stream->writePointer != stream->keptStart) {
		return;
	}
	lsStreamBufferNextReadSpan(stream, 0);
}

/* Ends the read lsStreamBufferBeginRead started: the data is consumed and moves the delivery clock. */
int lsStreamBufferEndRead(LsStream *stream)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	int result;
	char *start;
	SceSize size;

	lsMutexLock(mutex, 0);
	if (stream->flushed) {
		stream->flushed = 0;
		result = LS_BUFFER_ERROR_ABORTED;
		lsMutexUnlock(mutex);
		return result;
	}
	if (stream->closing) {
		result = LS_BUFFER_ERROR_ABORTED;
		lsMutexUnlock(mutex);
		return result;
	}
	if (stream->reading != 1 || (start = stream->readStart) == 0 || (size = stream->readSize) == 0) {
		result = LS_BUFFER_ERROR_NOT_PENDING;
		lsMutexUnlock(mutex);
		return result;
	}
	{
		char *next = start + size;
		LsBufferSpan *span;
		SceUInt64 interval;
		SceUInt64 now;
		SceUInt64 deadline;
		SceUInt64 pending;
		SceUInt64 early;
		SceUInt32 keep;
		SceSize buffered;

		stream->readPointer = next;
		if (next >= stream->bufferEnd)
			stream->readPointer = stream->buffer;
		span = stream->spanRead;
		interval = (SceUInt64)((float)span->duration * 1000.0f * ((float)size / (float)span->limit));
		span->readBytes += size;
		now = sceKernelGetProcessTimeWide();
		deadline = stream->deliverDeadline;
		pending = stream->deliverInterval;
		keep = stream->keepTime;
		early = deadline;
		if (deadline >= 600000)
			early = deadline - 600000;
		if (deadline == 0 || early <= now)
			deadline = now;
		stream->deliverDeadline = deadline + interval;
		if (pending < interval)
			stream->deliverInterval = 0;
		else
			stream->deliverInterval = pending - interval;
		if (keep != 0) {
			if (stream->keptStart != 0 && stream->keptBytes != 0) {
				lsStreamBufferTrimKept(stream, stream->playTime);
			} else {
				stream->keptStart = start;
				stream->keptBytes = size;
				stream->spanKept = span;
			}
		}
		buffered = stream->bufferedBytes;
		if (span->readBytes >= span->limit) {
			LsBufferSpan *following = span + 1;

			stream->spansUsed--;
			stream->spansFree++;
			if (following >= stream->spansEnd)
				following = stream->spans;
			stream->spanRead = following;
		}
		buffered -= size;
		stream->bufferedBytes = buffered;
		stream->freeBytes += size;
		stream->reading = 0;
		stream->readStart = 0;
		stream->readSize = 0;
		if (buffered == 0)
			stream->deliverInterval = 0;
		if (stream->notFullWaiting)
			lsSemaSignal(stream->notFullSema);
		else if (buffered == 0)
			lsReportEvent(LS_EVENT_BUFFER_EMPTY, stream->player, stream, stream->session);
		result = 0;
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamEndRead(LsStream *stream)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	return lsStreamBufferEndRead(stream);
}

/* Copies up to size bytes of the buffer out; read is what was copied. */
int lsStreamRead(LsStream *stream, void *buffer, SceSize size, LsSegmentInfo *info, SceSize *read)
{
	char *start;
	SceSize length;
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (buffer == 0 || size == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (read == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	start = 0;
	length = 0;
	result = lsStreamBufferBeginRead(stream, size, &start, info, &length);
	if (result == 0) {
		if (start != 0 && length != 0)
			sceClibMemcpy_safe(buffer, start, length);
		result = lsStreamBufferEndRead(stream);
	}
	*read = length;
	return result;
}

/* Checks the stream and its session can still deliver; answers 0 when they can. */
static inline int lsStreamBufferReadable(LsStream *stream)
{
	LsSession *session;

	if (stream->closing)
		return LS_BUFFER_ERROR_ABORTED;
	session = stream->session;
	if (session == 0)
		return LS_ERROR_NO_SESSION;
	if (session->fatalError != 0)
		return session->fatalError;
	if (session->reset)
		return LS_ERROR_SESSION_RESET;
	return 0;
}

/* Waits with the mutex dropped until data was written into the buffer. */
int lsStreamBufferWaitData(LsStream *stream)
{
	LsMutex *mutex = g_lsGlobals.mutex;
	int result;

	lsMutexLock(mutex, 0);
	result = lsStreamBufferReadable(stream);
	if (result == 0) {
		stream->notEmptyWaiting = 1;
		lsMutexUnlock(mutex);
		lsSemaWait(stream->notEmptySema, 0);
		mutex = g_lsGlobals.mutex;
		lsMutexLock(mutex, 0);
		stream->notEmptyWaiting = 0;
		result = lsStreamBufferReadable(stream);
	}
	lsMutexUnlock(mutex);
	return result;
}

int lsStreamWaitData(LsStream *stream)
{
	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	return lsStreamBufferWaitData(stream);
}

/* The session's position in its stream, once the segment being read has one. */
int lsStreamGetSegmentPosition(LsStream *stream, SceUInt64 *position)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (position == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*position = 0;
	if (session != 0) {
		result = LS_ERROR_POSITION_PENDING;
		if (!session->segmentRead) {
			result = 0;
			*position = session->segmentPosition;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* What the session recorded so far, in bytes. */
int lsStreamGetRecordedBytes(LsStream *stream, SceUInt64 *bytes)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (bytes == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	*bytes = 0;
	if (session != 0) {
		result = LS_ERROR_POSITION_PENDING;
		if (!session->segmentRead) {
			result = 0;
			*bytes = session->recordWritten;
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/* The number of the segment the session delivers. */
int lsStreamGetSegmentNumber(LsStream *stream, int *number)
{
	LsMutex *mutex;
	int result;
	LsSession *session;
	int value;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (number == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	value = 0;
	if (session != 0) {
		value = session->segmentNumber;
		result = 0;
	}
	*number = value;
	lsMutexUnlock(mutex);
	return result;
}

/* The media sequence number of that segment. */
int lsStreamGetSegmentSequence(LsStream *stream, int *sequence)
{
	LsMutex *mutex;
	int result;
	LsSession *session;
	int value;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (sequence == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	value = 0;
	if (session != 0) {
		value = session->segmentSequence;
		result = 0;
	}
	*sequence = value;
	lsMutexUnlock(mutex);
	return result;
}

/* The #EXT-X-PROGRAM-DATE-TIME of the segment the session delivers; text holds at least 32 bytes. */
int lsStreamGetDateTime(LsStream *stream, char *text, SceSize size)
{
	int result;
	int number;
	LsSession *session;
	LsPlaylist *playlist;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (text == 0 || size < 32)
		return LS_ERROR_INVALID_ARGUMENT;
	result = LS_ERROR_NO_SESSION;
	number = 0;
	lsMutexLock(g_lsGlobals.mutex, 0);
	session = stream->session;
	playlist = 0;
	if (session != 0) {
		playlist = session->playlist;
		number = session->segmentNumber;
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (playlist != 0) {
			SceSize length = 0;
			int error;

			result = LS_ERROR_INVALID_ARGUMENT;
			error = lsPlaylistGetDateTime(playlist, number, 0, &length);
			if (error == 0) {
				if (length != 0) {
					if (size >= length) {
						error = lsPlaylistGetDateTime(playlist, number, text, &length);
						if (error == 0)
							result = 0;
					}
				} else {
					result = LS_ERROR_NO_SEGMENT;
				}
			}
			if (error == -2)
				result = LS_ERROR_NO_PLAYLIST;
		}
	}
	return result;
}

/* How full the buffer is, in percent. */
int lsStreamGetBufferPercent(LsStream *stream, float *percent)
{
	float value;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (percent == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	value = (float)stream->bufferedBytes / (float)stream->bufferSize * 100.0f;
	if (value < 0.0f)
		value = 0.0f;
	if (value > 100.0f)
		value = 100.0f;
	*percent = value;
	return 0;
}

/* How long played data is kept for rewinding, in milliseconds: 0 or at least 500. */
int lsStreamSetKeepTime(LsStream *stream, SceUInt32 time)
{
	LsMutex *mutex = g_lsGlobals.mutex;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (time != 0 && time < 500)
		return LS_ERROR_INVALID_ARGUMENT;
	lsMutexLock(mutex, 0);
	stream->keepTime = time;
	if (time == 0)
		lsStreamBufferDropKept(stream);
	lsMutexUnlock(mutex);
	return 0;
}

/* The start time of the oldest kept span, when it starts before time and enough data is kept. */
int lsStreamGetKeptStartTime(LsStream *stream, SceUInt32 time, SceUInt32 *start)
{
	LsMutex *mutex;
	int result;
	SceUInt32 i;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (start == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	i = 1;
	lsMutexLock(mutex, 0);
	if (stream->keepTime == 0) {
		lsMutexUnlock(mutex);
		return LS_BUFFER_ERROR_NO_KEEP;
	}
	if (stream->session != 0) {
		result = LS_BUFFER_ERROR_NOT_KEPT;
		if (stream->keptStart != 0) {
			LsBufferSpan *kept = stream->spanKept;

			if (kept != 0) {
				LsBufferSpan *reading = stream->spanRead;
				char *keptStart = stream->keptStart;
				char *read = stream->readPointer;
				SceSize keptBytes = read - keptStart;
				LsBufferSpan *span = reading;

				if (keptStart > read)
					keptBytes = stream->bufferEnd - stream->buffer;
				if (reading != 0 && keptBytes >= 64 * LS_TS_PACKET_SIZE) {
					SceUInt32 count = 0;

					if (stream->spansUsed == 0 && stream->bufferedBytes == 0 && reading != kept) {
						span = reading - 1;
						count = 1;
						if (span < stream->spans) {
							count = 1;
							span = stream->spansEnd - 1;
						}
					}
					while (span != 0) {
						count++;
						if (span == kept) {
							if (count != 0 && (SceUInt32)span->startTime < time) {
								for (; i < count; i++) {
									reading--;
									if (reading < stream->spans)
										reading = stream->spansEnd - 1;
								}
								result = 0;
								*start = reading->startTime;
							}
							break;
						}
						span--;
						if (span < stream->spans)
							span = stream->spansEnd - 1;
					}
				}
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/*
 * Moves the reader back into the kept data to the segment the session's playlist has for time.
 * With LS_FLAG_PTS and mode 1 the read starts at that segment's key frame nearest to the time.
 * start receives the time the read starts at. The library mutex is held.
 */
int lsStreamBufferSeekKept(LsStream *stream, int time, int mode, SceUInt32 *start)
{
	int result = LS_ERROR_NO_SESSION;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	session = stream->session;
	if (session != 0) {
		LsPlaylist *playlist;

		result = LS_ERROR_NO_PLAYLIST;
		playlist = session->playlist;
		if (playlist != 0 && session->programCount != 0) {
			int failed = LS_ERROR_NO_PLAYLIST;
			int number = 0;
			SceUInt32 offset = 0;
			int segmentStart = 0;
			float fraction = 0;
			char recorded;
			int found;

			lsMutexUnlock(g_lsGlobals.mutex);
			recorded = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
			found = lsPlaylistFindTime(playlist, time, &number, 0, &segmentStart, &offset, &fraction, 0, recorded);
			lsMutexLock(g_lsGlobals.mutex, 0);
			result = failed;
			if (found == 0) {
				LsBufferSpan *current;

				result = LS_BUFFER_ERROR_NOT_FOUND;
				current = stream->spanCurrent;
				if (current != 0) {
					LsBufferSpan *span = current;
					SceUInt64 budget = stream->bufferSize;
					SceUInt64 written = current->writtenBytes;
					SceUInt32 count = 0;

					for (;;) {
						count++;
						if (span->start != 0 && written != 0 && span->duration != 0 && span->info.number == number)
							break;
						if (written >= budget || span == stream->spanKept)
							return result;
						span--;
						budget -= written;
						if (span < stream->spans)
							span = stream->spansEnd - 1;
						if (span == current)
							return result;
						written = span->writtenBytes;
						if (written == 0 || span == 0)
							return result;
					}
					if (count != 0) {
						SceUInt32 elapsed;
						char *data;
						SceUInt64 target = 0;
						SceUInt32 position = 0;
						SceInt64 pts = 0;
						SceUInt32 startTime;
						SceUInt32 skip;
						char *read;
						char *write;
						SceSize size;
						SceUInt32 used;
						SceUInt32 free;
						SceUInt32 flags;
						char reading;
						char notEmptyWaiting;
						SceSize buffered;
						SceUInt32 n;

						span = current;
						current->readBytes = 0;
						for (n = 1; n < count; n++) {
							span--;
							if (span < stream->spans)
								span = stream->spansEnd - 1;
							span->readBytes = 0;
						}
						stream->spanRead = span;
						elapsed = time - span->startTime;
						data = span->start;
						if (elapsed < span->duration)
							target = (SceUInt32)(90 * elapsed);
						if (target != 0 && (g_lsGlobals.flags & LS_FLAG_PTS) && mode == 1) {
							SceSize toEnd = stream->bufferEnd - data;
							SceUInt64 distance = 0;
							SceUInt64 spanBytes = span->writtenBytes;

							if (toEnd >= spanBytes) {
								lsTsFindKeyFrame((SceUInt8 *)data, spanBytes, target, &position, &distance, &pts);
							} else {
								SceUInt32 wrappedPosition;
								SceUInt64 wrappedDistance;
								SceInt64 wrappedPts;

								lsTsFindKeyFrame((SceUInt8 *)data, toEnd, target, &position, &distance, &pts);
								wrappedPosition = 0;
								wrappedDistance = 0;
								wrappedPts = 0;
								lsTsFindKeyFrame((SceUInt8 *)stream->buffer, span->writtenBytes - toEnd, target,
									&wrappedPosition, &wrappedDistance, &wrappedPts);
								if (distance > wrappedDistance) {
									position = stream->bufferEnd - data + wrappedPosition;
									distance = wrappedDistance;
									pts = wrappedPts;
								}
							}
							startTime = span->startTime + (SceUInt32)((SceUInt64)pts / 90);
							skip = position;
						} else {
							startTime = span->startTime;
							skip = 0;
						}
						*start = startTime;
						span->readBytes = skip;
						read = data + position;
						stream->readPointer = read;
						write = stream->writePointer;
						size = stream->bufferSize;
						used = stream->spansUsed;
						free = stream->spansFree;
						flags = span->info.flags;
						reading = stream->reading;
						notEmptyWaiting = stream->notEmptyWaiting;
						if (read >= stream->bufferEnd) {
							read = stream->buffer + (read - stream->bufferEnd);
							stream->readPointer = read;
						}
						if (count > free)
							count = free;
						stream->spansUsed = count + used;
						stream->spansFree = free - count;
						if (read <= write) {
							buffered = size;
							if (read < write)
								buffered = write - read;
						} else {
							buffered = stream->bufferEnd - read + (write - stream->buffer);
						}
						stream->bufferedBytes = buffered;
						stream->freeBytes = size - buffered;
						span->info.flags = flags | LS_SEGMENT_INFO_NEW;
						if (reading) {
							stream->flushed = 1;
							stream->reading = 0;
							stream->readStart = 0;
							stream->readSize = 0;
						}
						if (notEmptyWaiting)
							lsSemaSignal(stream->notEmptySema);
						if (stream->freeBytes != 0 && stream->notFullWaiting)
							lsSemaSignal(stream->notFullSema);
						if (stream->spanKept != 0)
							lsStreamBufferTrimKept(stream, startTime);
						result = 0;
					}
				}
			}
		}
	}
	return result;
}

/* Moves the reader back into the kept data to time (lsStreamBufferSeekKept) and reports it. */
int lsStreamSeekKept(LsStream *stream, int time, int mode, SceUInt32 *start)
{
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (start == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	lsMutexLock(g_lsGlobals.mutex, 0);
	result = lsStreamBufferSeekKept(stream, time, mode, start);
	if (result == 0)
		lsReportEvent(LS_EVENT_BUFFER_SEEK, stream->player, stream, stream->session);
	lsMutexUnlock(g_lsGlobals.mutex);
	return result;
}

/*
 * The PAT and PMT the session saved, 188 bytes each; a size of 0 when it saved none. Needs
 * LS_FLAG_PTS.
 */
int lsStreamGetProgramTables(LsStream *stream, void *pat, SceSize *patSize, void *pmt, SceSize *pmtSize)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (pat == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (patSize == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (pmt == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (pmtSize == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (!(g_lsGlobals.flags & LS_FLAG_PTS))
		return LS_ERROR_INVALID_FLAGS;
	mutex = g_lsGlobals.mutex;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		SceSize size = 0;

		if (session->patSaved) {
			sceClibMemcpy_safe(pat, session->pat, LS_TS_PACKET_SIZE);
			size = LS_TS_PACKET_SIZE;
		}
		*patSize = size;
		size = 0;
		if (session->pmtSaved) {
			sceClibMemcpy_safe(pmt, session->pmt, LS_TS_PACKET_SIZE);
			size = LS_TS_PACKET_SIZE;
		}
		result = 0;
		*pmtSize = size;
	}
	lsMutexUnlock(mutex);
	return result;
}

/*
 * The segment's PCR index and the PTS range it spans, from the callback of
 * LS_EVENT_SEGMENT_INDEXED only; needed is the entry count.
 */
int lsStreamGetPcrIndex(LsStream *stream, LsPtsRange *range, LsPtsEntry *entries, SceUInt32 count, SceUInt32 *needed)
{
	LsMutex *mutex;
	int result;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (range == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (entries == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (count == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (needed == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (!(g_lsGlobals.flags & LS_FLAG_PTS))
		return LS_ERROR_INVALID_FLAGS;
	result = LS_ERROR_NO_SESSION;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0) {
		result = LS_ERROR_NO_PLAYLIST;
		if (stream->events[lsThreadIsCurrent(stream->thread) & 1] == LS_EVENT_SEGMENT_INDEXED) {
			SceUInt32 entryCount;

			result = LS_BUFFER_ERROR_TOO_SMALL;
			entryCount = session->pcrIndexCount;
			*needed = entryCount;
			if (entryCount <= count) {
				SceInt64 first;
				SceInt64 last;

				if (!session->packedAudio && (first = session->segmentFirstVideoPts) != LS_PTS_INVALID &&
					(last = session->segmentLastVideoPts) != LS_PTS_INVALID) {
					range->first = first;
					range->last = last;
					range->time = lsPtsDifference(last, first) + session->videoPtsBase;
				} else if ((first = session->segmentFirstPts) != LS_PTS_INVALID &&
					(last = session->segmentLastPts) != LS_PTS_INVALID) {
					range->first = first;
					range->last = last;
					range->time = lsPtsDifference(last, first) + session->ptsOffset;
				} else {
					range->first = 0;
					range->last = 0;
					range->time = 0;
				}
				entryCount = session->pcrIndexCount;
				if (entryCount != 0)
					sceClibMemcpy_safe(entries, session->pcrIndex, entryCount * sizeof(LsPtsEntry));
				result = 0;
			}
		}
	}
	lsMutexUnlock(mutex);
	return result;
}

/*
 * The player's position, in milliseconds: kept data is let go of by it. A position more than two
 * seconds past the segment being delivered is not taken.
 */
int lsStreamSetPlayTime(LsStream *stream, SceUInt32 time)
{
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0 && session->playlist != 0 && session->programCount != 0) {
		SceUInt32 start = session->segmentStart;

		if (time >= start && time - start > 2000) {
			stream->playTimeSet = 0;
			stream->playTimeStamp = sceKernelGetProcessTimeWide();
		} else {
			stream->playTime = time;
			stream->playTimeStamp = sceKernelGetProcessTimeWide();
			stream->playTimeSet = 1;
		}
	}
	lsMutexUnlock(mutex);
	return 0;
}

/* The player ran dry (stalled set) or plays again; counts the stalls and times them. */
int lsStreamSetStalled(LsStream *stream, char stalled)
{
	LsMutex *mutex;
	LsSession *session;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	mutex = g_lsGlobals.mutex;
	lsMutexLock(mutex, 0);
	session = stream->session;
	if (session != 0 && session->playlist != 0 && session->programCount != 0 && session->speed == 0) {
		SceUInt64 now = sceKernelGetProcessTimeWide();

		if (!stream->stalled || stalled) {
			if (stalled) {
				session->stallCount++;
				stream->stallStart = now;
			}
		} else {
			stream->stallDuration = now - stream->stallStart;
		}
		stream->stalled = stalled;
		if (!stalled) {
			LsSession *current = stream->session;

			if (current != 0)
				current->switchTime = now;
		}
	}
	lsMutexUnlock(mutex);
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
	stream->readPointer = buffer;
	spans = stream->spans;
	count = stream->spanCount;
	stream->bufferedBytes = 0;
	stream->freeBytes = size;
	stream->spanRead = spans;
	stream->spanCurrent = 0;
	stream->spansUsed = 0;
	stream->spansFree = count;
	sceClibMemset(spans, 0, count * sizeof(LsBufferSpan));
	stream->keptStart = 0;
	stream->writeStart = 0;
	stream->keptBytes = 0;
	stream->writeSize = 0;
	stream->readStart = 0;
	stream->readSize = 0;
	stream->writing = 0;
	stream->reading = 0;
	stream->notFullWaiting = 0;
	stream->notEmptyWaiting = 0;
	stream->deliverInterval = 0;
	stream->deliverDeadline = 0;
	stream->spanKept = 0;
	stream->readPosition = 0;
	stream->playTime = 0;
	stream->playTimeSet = 0;
	stream->underrun = 0;
	stream->stalled = 0;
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
		if (next == stream->spanKept) {
			if (stream->spansUsed != 0 && stream->bufferedBytes != 0)
				return LS_BUFFER_ERROR_NO_SPACE;
			if (lsStreamBufferNextReadSpan(stream, 1) == 0)
				lsStreamBufferDropKept(stream);
		}
	} else {
		next = stream->spans;
		stream->spanRead = next;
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
		if (stream->keptStart != 0) {
			room = stream->keptStart - write;
			wraps = 0;
			if (room < 0) {
				wraps = 1;
				room = stream->bufferEnd - write;
			}
		} else {
			room = stream->readPointer - write;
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
			lsStreamBufferDropKept(stream);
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
			span->limit = session->segmentPosition + (SceUInt32)session->audioOverhead;
		} else if (lsStreamBufferNextSpan(stream) != 0) {
			span = 0;
		} else {
			span = stream->spanCurrent;
			span->limit = session->segmentPosition + (SceUInt32)session->audioOverhead;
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
		return LS_BUFFER_ERROR_NOT_PENDING;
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
				total >= session->segmentLength + (SceUInt32)session->audioOverhead)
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

					session->decryptSkip = partial;
					session->deliveredPosition = pending - partial;
				} else {
					session->decryptSkip = 0;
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

/*
 * Moves the reader back to the newest written span of the segment with the given number (or
 * media sequence number), as far back as the buffer and the kept data reach.
 */
int lsStreamSeekSegment(LsStream *stream, int number, char bySequence)
{
	int result;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	result = LS_ERROR_NO_SESSION;
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (stream->session != 0) {
		LsBufferSpan *current = stream->spanCurrent;

		result = LS_BUFFER_ERROR_NO_SPAN;
		if (current != 0) {
			LsBufferSpan *span = current;
			SceSize size = stream->bufferSize;
			SceSize budget = size;
			SceUInt64 written = current->writtenBytes;
			SceUInt32 count = 0;

			for (;;) {
				count++;
				if (span->start != 0 && written != 0 && span->duration != 0 &&
					((!bySequence && span->info.number == number) || (bySequence && span->info.sequence == number)))
					break;
				if (written < budget && span != stream->spanKept) {
					span--;
					budget -= written;
					if (span < stream->spans)
						span = stream->spansEnd - 1;
					if (span != current) {
						written = span->writtenBytes;
						if (written != 0 && span != 0)
							continue;
					}
				}
				count = 0;
				break;
			}
			if (count != 0) {
				SceUInt32 i;
				char *read;
				char *write;
				SceUInt32 spansFree;
				SceSize buffered;
				char waiting;

				span = stream->spanCurrent;
				current->readBytes = 0;
				for (i = 1; i < count; i++) {
					span--;
					if (span < stream->spans)
						span = stream->spansEnd - 1;
					span->readBytes = 0;
				}
				stream->spanRead = span;
				read = span->start;
				spansFree = stream->spansFree;
				stream->readPointer = read;
				write = stream->writePointer;
				if (count > spansFree)
					count = spansFree;
				stream->spansFree = spansFree - count;
				stream->spansUsed += count;
				if (read <= write) {
					buffered = size;
					if (read < write)
						buffered = write - read;
				} else {
					buffered = stream->bufferEnd - read + write - stream->buffer;
				}
				stream->bufferedBytes = buffered;
				stream->freeBytes = size - buffered;
				span->info.flags |= LS_SEGMENT_INFO_NEW;
				waiting = stream->notEmptyWaiting;
				if (stream->reading) {
					stream->flushed = 1;
					stream->reading = 0;
					stream->readStart = 0;
					stream->readSize = 0;
				}
				if (waiting)
					lsSemaSignal(stream->notEmptySema);
				if (stream->freeBytes != 0 && stream->notFullWaiting)
					lsSemaSignal(stream->notFullSema);
				if (stream->spanKept != 0)
					lsStreamBufferTrimKept(stream, span->startTime);
				result = 0;
			}
		}
	}
	lsMutexUnlock(g_lsGlobals.mutex);
	return result;
}

/* Drops the read lsStreamBufferBeginRead started without consuming anything. */
__attribute__((noinline)) int lsStreamBufferCancelRead(LsStream *stream)
{
	LsMutex *mutex = g_lsGlobals.mutex;

	lsMutexLock(mutex, 0);
	if (stream->reading == 1 && stream->readStart != 0 && stream->readSize != 0) {
		stream->readSize = 0;
		stream->readStart = 0;
		stream->reading = 0;
		lsMutexUnlock(mutex);
		return 0;
	}
	lsMutexUnlock(mutex);
	return LS_BUFFER_ERROR_NOT_PENDING;
}

/*
 * Reads the payload of a span of data packets (LS_SEGMENT_INFO_DATA): its first packet names the
 * data (up to 15 characters into name) and its type, the rest carry it in their payloads.
 */
int lsStreamReadData(LsStream *stream, char *buffer, SceSize size, SceSize *read, char *name, char *type)
{
	char *start;
	SceSize length;
	LsSegmentInfo info;
	int result;
	SceSize copied;

	if (!g_lsGlobals.initialized)
		return LS_ERROR_NOT_INITIALIZED;
	if (stream == 0)
		return LS_ERROR_INVALID_HANDLE;
	if (buffer == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (size < LS_TS_PACKET_SIZE)
		return LS_BUFFER_ERROR_TOO_SMALL;
	if (read == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (name == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	if (type == 0)
		return LS_ERROR_INVALID_ARGUMENT;
	copied = 0;
	start = 0;
	length = 0;
	result = lsStreamBufferBeginRead(stream, size - size % LS_TS_PACKET_SIZE, &start, &info, &length);
	if (result == 0) {
		if (!(info.flags & LS_SEGMENT_INFO_DATA)) {
			lsStreamBufferCancelRead(stream);
			*read = 0;
			return LS_BUFFER_ERROR_NOT_DATA;
		}
		copied = 0;
		if (start != 0 && length != 0) {
			copied = 0;
			if (info.flags & LS_READ_INFO_SPAN_START) {
				const char *text;
				SceUInt32 count;
				SceSize rest;

				if (length < LS_TS_PACKET_SIZE) {
					lsStreamBufferCancelRead(stream);
					*read = 0;
					return 0;
				}
				text = start + 15;
				count = 0;
				while (*text != '\0') {
					if (count < 15)
						name[count++] = *text;
					text++;
				}
				name[count] = '\0';
				*type = text[1];
				text += 2;
				while (*text != '\0')
					text++;
				rest = LS_TS_PACKET_SIZE - (text + 1 - start);
				copied = 0;
				if (rest != 0) {
					sceClibMemcpy_safe(buffer, text + 1, rest);
					buffer += rest;
					copied = rest;
				}
				start += LS_TS_PACKET_SIZE;
				length -= LS_TS_PACKET_SIZE;
			}
			while (length >= LS_TS_PACKET_SIZE) {
				sceClibMemcpy_safe(buffer, start + 4, LS_TS_PACKET_SIZE - 4);
				start += LS_TS_PACKET_SIZE;
				length -= LS_TS_PACKET_SIZE;
				buffer += LS_TS_PACKET_SIZE - 4;
				copied += LS_TS_PACKET_SIZE - 4;
			}
		}
		result = lsStreamBufferEndRead(stream);
	}
	*read = copied;
	return result;
}
