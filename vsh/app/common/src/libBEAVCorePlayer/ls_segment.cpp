/*
 * The stream library's segment files: a session reads each segment through a transport or from
 * the cache, and records what it read into the cache (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_cache.h"
#include "ls_m3u8.h"
#include "ls_pts.h"

/*
 * Starts recording the segment being read into the cache, unless the session keeps nothing or
 * the playlist has it recorded already. position, start and duration override the session's.
 */
int lsSessionOpenRecord(LsSession *session, const SceUInt64 *position, const int *start, const SceUInt32 *duration)
{
	int result = 0;
	char keepKey = 0;

	if (g_lsGlobals.cache != 0 && session->cacheAllowed) {
		SceUInt32 flags = session->flags;

		if (!(flags & LS_SESSION_FLAG_NO_CACHE) && !(flags & LS_SESSION_FLAG_RECORDING) &&
			(g_lsGlobals.flags & LS_FLAG_CACHE_SEGMENTS) && !session->abort && !session->recording &&
			!session->seekState) {
			int index = session->segmentIndex;
			LsPlaylist *playlist = session->playlist;
			bool recorded = 0;

			lsMutexUnlock(g_lsGlobals.mutex);
			lsPlaylistIsRecorded(playlist, index, &recorded);
			lsMutexLock(g_lsGlobals.mutex, 0);
			flags = session->flags;
			if (!recorded) {
				char *full = 0;
				int sequence;
				SceUInt32 length;
				char segmentRead;
				LsStream *stream;
				SceUInt64 end;
				SceUInt64 size;
				int error;

				session->recordParam.type = LS_RECORD_TYPE_SEGMENT;
				session->recordParam.url = session->url;
				session->recordParam.startTime = start != 0 ? *start : session->segmentStart;
				session->recordParam.reservedTime = 0;
				session->recordParam.keyMethod = 0;
				session->recordParam.key = 0;
				session->recordParam.iv = 0;
				session->recordParam.discontinuity = 0;
				session->recordParam.bandwidth = session->variantBandwidth;
				session->recordParam.duration = duration != 0 ? *duration : session->segmentDuration;
				session->recordParam.dateTime = 0;
				sequence = index;
				if (!(flags & LS_SESSION_FLAG_TIMESHIFT))
					sequence = session->segmentSequence;
				session->recordParam.sequence = sequence;
				error = 0;
				segmentRead = session->segmentRead;
				stream = session->stream;
				end = position != 0 ? *position : session->segmentPosition;
				if (segmentRead) {
					size = 0;
				} else {
					SceUInt32 packet;

					if (session->keySize == 0 || (flags & LS_SESSION_FLAG_UNALIGNED))
						packet = LS_TS_PACKET_SIZE;
					else
						packet = session->keySize;
					size = end - end % packet;
				}
				session->recordError = error;
				result = lsCacheRequestCreate(stream, stream->readBuffer, size, &session->recordParam,
					&session->recordHandle, &session->recordError);
				if (result == 0) {
					int number;

					length = session->keySize;
					session->recordPosition = 0;
					session->recordStart = 0;
					session->recording = 1;
					if (length != 0 && !(session->flags & LS_SESSION_FLAG_UNALIGNED))
						keepKey = 1;
					number = session->segmentNumber;
					lsMutexUnlock(g_lsGlobals.mutex);
					lsPlaylistRecordSegment(playlist, number, index, keepKey, 1, full);
					lsMutexLock(g_lsGlobals.mutex, 0);
				}
			}
		}
	}
	return result;
}

/* Waits for the recording's writes: those of data when given, else all of them. */
void lsSessionWaitRecord(LsSession *session, const char *data, SceUInt32 size)
{
	if (session->recording && !session->abort) {
		SceUInt64 start = sceKernelGetProcessTimeWide();
		LsStream *stream = session->stream;

		if (data != 0)
			lsCacheWaitWrites(stream, data, size);
		else
			lsCacheWaitHandle(stream, &session->recordHandle);
		session->recordTime += sceKernelGetProcessTimeWide() - start;
	}
}

/* Closes the recording, waiting for its writes. */
int lsSessionCloseRecord(LsSession *session)
{
	int result = lsCacheRequestClose(session->stream, &session->recordHandle);

	if (result == 0) {
		if (session->recording && !session->abort) {
			SceUInt64 start = sceKernelGetProcessTimeWide();

			lsCacheWaitHandle(session->stream, &session->recordHandle);
			session->recordTime += sceKernelGetProcessTimeWide() - start;
		}
		session->recording = 0;
		session->recordHandle = 0;
	}
	return result;
}

/* Cuts the recording back to length bytes. */
int lsSessionTruncateRecord(LsSession *session, SceUInt64 length)
{
	int result = 0;

	if (session->recording && !session->abort && length <= session->recordPosition) {
		result = lsCacheRequestTruncate(session->stream, &session->recordHandle, length, &session->recordError);
		if (result == 0) {
			session->recordPosition = length;
			session->recordStart = length;
		}
	}
	return result;
}

/*
 * Ends the segment being read. Unless keep is set, the recording of it is closed, cut back to
 * whole packets first when truncate is set and it stopped short of the segment's end; then the
 * cached copy and the transport handle are closed.
 */
int lsSessionCloseSegment(LsSession *session, char keep, char truncate)
{
	if (!keep && !session->draining && !session->seekState && session->recording) {
		SceUInt64 position = session->recordPosition;
		LsStream *stream = session->stream;

		if (position < session->segmentPosition && truncate) {
			SceUInt32 unit = LS_TS_PACKET_SIZE;
			SceUInt32 minimum = LS_TS_PACKET_SIZE;

			if (session->keySize != 0 && !(session->flags & LS_SESSION_FLAG_UNALIGNED)) {
				unit = session->keySize;
				minimum = session->keySize + LS_TS_PACKET_SIZE;
			}
			if (position >= minimum) {
				position -= position % unit;
				session->recordPosition = position;
				session->segmentPosition = position;
				session->recordWritten = 0;
				if (!session->abort) {
					int error = lsCacheRequestTruncate(stream, &session->recordHandle, position,
						&session->recordError);

					stream = session->stream;
					if (error == 0) {
						session->recordPosition = position;
						session->recordStart = position;
					}
				}
			}
		}
		if (lsCacheRequestClose(stream, &session->recordHandle) == 0) {
			if (session->recording && !session->abort) {
				SceUInt64 start = sceKernelGetProcessTimeWide();

				lsCacheWaitHandle(session->stream, &session->recordHandle);
				session->recordTime += sceKernelGetProcessTimeWide() - start;
			}
			session->recording = 0;
			session->recordHandle = 0;
		}
	}
	if (session->cacheEntry != 0) {
		lsCacheCloseUnlocked(g_lsGlobals.cache, &session->cacheEntry);
		session->cacheEntry = 0;
		if (!(session->flags & LS_SESSION_FLAG_RECORDING))
			session->segmentOpen = 0;
	}
	if (session->handle != 0) {
		lsIoClose(session->io, &session->handle);
		session->handle = 0;
	}
	return 0;
}

/* Has the cache thread remove a recorded segment's file. */
int lsSessionRemoveRecorded(LsSession *session, const char *url, int number)
{
	return lsCacheRequestRemoveFile(session->stream, session, url, number, 0);
}

/*
 * The recorded segment's index entry at seconds into it: its packet's offset, with its PTS and
 * size; the first entry when none is that late or the one found is at the start.
 */
SceUInt32 lsRecordIndexFindTime(const LsRecordIndex *index, SceUInt32 seconds, SceInt64 *pts, SceUInt32 *size)
{
	SceUInt32 position = 0;
	SceUInt32 i = 0;

	*pts = 0;
	*size = 0;
	if (index != 0 && index->entryCount != 0) {
		const LsPtsEntry *entry = index->entries;
		SceInt64 target = 90000LL * seconds;

		for (; i < index->entryCount; i++, entry++) {
			if (lsPtsDifference(entry->pts, index->firstPts) >= target) {
				position = LS_TS_PACKET_SIZE * entry->packet;
				*pts = entry->pts;
				*size = LS_TS_PACKET_SIZE * entry->size;
				if (position != 0)
					return position;
				break;
			}
		}
		position = LS_TS_PACKET_SIZE * index->entries[0].packet;
		*pts = index->entries[0].pts;
		*size = LS_TS_PACKET_SIZE * index->entries[0].size;
	}
	return position;
}

/*
 * Opens a segment for reading: from the cache when it holds the segment (a recording session's
 * recorded segment, with its PTS index and trick-play start), else through the URL's transport,
 * reopened at the position the session reached when it can. Then starts recording it.
 */
int lsSessionOpenSegment(LsSession *session, const char *url)
{
	LsStream *stream = session->stream;
	SceUInt32 flags = session->flags;
	SceUInt64 length = 0;
	int notFound = -9;
	int result = 0;
	char recording = (flags & LS_SESSION_FLAG_RECORDING) != 0;
	char timeshift = (flags & LS_SESSION_FLAG_TIMESHIFT) != 0;
	char cached = 0;

	if (g_lsGlobals.cache != 0 && session->cacheAllowed && (recording || !session->recordFailed) && !timeshift) {
		LsCache *cache;
		int number;
		int error;

		if (!session->draining && recording) {
			const LsRecordIndex *index;
			LsPlaylist *playlist;
			int speed;

			session->recordIndex = 0;
			session->recordOpen = 0;
			session->pcrIndexCount = 0;
			playlist = session->playlist;
			lsMutexUnlock(g_lsGlobals.mutex);
			index = lsPlaylistGetRecordIndex(playlist, session->segmentNumber);
			lsMutexLock(g_lsGlobals.mutex, 0);
			if (index != 0) {
				SceUInt32 count;

				sceClibMemcpy_safe(session->pat, index->pat, LS_TS_PACKET_SIZE);
				sceClibMemcpy_safe(session->pmt, index->pmt, LS_TS_PACKET_SIZE);
				session->patSaved = 1;
				session->pmtSaved = 1;
				count = index->entryCount;
				if (count != 0) {
					SceInt64 first;
					SceInt64 last;
					SceInt64 pts;

					session->pcrIndexCount = count;
					session->recordIndex = index;
					session->segmentFirstVideoPts = index->firstPts;
					session->segmentLastVideoPts = index->lastPts;
					sceClibMemcpy_safe(session->pcrIndex, index->entries, count * sizeof(LsPtsEntry));
					first = session->segmentFirstVideoPts;
					last = session->segmentLastVideoPts;
					session->videoPts = first;
					session->audioPts = last;
					pts = session->pcrIndex[0].pts;
					session->syncAudioPts = pts;
					session->pcr = pts;
					session->segmentFirstPts = first;
					last = session->segmentLastVideoPts;
					session->segmentLastPts = last;
					session->deliveredAudioPts = first;
					session->outputPts = last;
					session->recordOpen = 1;
				}
			}
			speed = session->speed;
			if (speed != 0) {
				SceUInt64 position;

				if (!session->recordOpen)
					return LS_ERROR_NOT_RECORDED;
				session->trickPts = 0;
				session->trickSize = 0;
				if (session->trickTime < 0) {
					int start = session->startPosition;
					SceUInt32 offset = 0;
					SceUInt32 segmentStart = session->segmentStart;

					if (start > 0 && (SceUInt32)start > segmentStart)
						offset = start - segmentStart;
					session->trickTime = segmentStart + offset;
					position = lsRecordIndexFindTime(index, offset, &session->trickPts, &session->trickSize);
					session->trickPosition = position;
				} else {
					const LsPtsEntry *entry = session->pcrIndex;

					if (speed < 0)
						entry += session->pcrIndexCount - 1;
					position = (SceUInt32)(LS_TS_PACKET_SIZE * entry->packet);
					session->trickPosition = position;
					session->trickPts = entry->pts;
					session->trickSize = LS_TS_PACKET_SIZE * entry->size;
				}
				session->deliveredPosition = position;
				session->draining = 1;
			}
		}
		cache = g_lsGlobals.cache;
		cache->readTime = 0;
		cache->readBytes = 0;
		number = session->segmentNumber;
		error = lsCacheOpenFileUnlocked(session, g_lsGlobals.cache, url, number, 0, session->deliveredPosition,
			g_lsGlobals.keyTimeoutMs, &session->cacheEntry);
		if (error == 0) {
			session->segmentOpen = 1;
			session->openPosition = session->deliveredPosition;
			error = lsCacheGetLengthUnlocked(session, g_lsGlobals.cache, session->cacheEntry, &length);
			if (error == LS_CACHE_ERROR_NO_LENGTH) {
				length = LS_SEGMENT_LENGTH_UNKNOWN;
				session->segmentRead = 1;
				error = 0;
			} else if (session->speed != 0 && session->trickPosition > length - LS_TS_PACKET_SIZE) {
				lsSessionCloseSegment(session, 0, 0);
				session->trickPosition = 0;
				return LS_ERROR_NOT_RECORDED;
			}
		}
		if (error == LS_CACHE_ERROR_ABORTED || session->abort) {
			lsSessionCloseSegment(session, 0, 0);
			return LS_ERROR_ABORTED;
		}
		if (error == 0 && length != 0) {
			cached = 1;
		} else {
			if (error != 0) {
				session->info.lengthError = error;
				session->info.lengthPluginError = session->lastPluginError;
			} else {
				bool live;

				lsCacheCloseUnlocked(g_lsGlobals.cache, &session->cacheEntry);
				live = (session->flags & LS_SESSION_FLAG_RECORDING) == 0;
				session->cacheEntry = 0;
				if (live)
					lsCacheRequestRemoveFile(session->stream, session, url, number, 0);
				error = -1;
			}
			if (recording) {
				if (error == notFound) {
					LsPlaylist *playlist = session->playlist;
					bool playable = 0;

					lsMutexUnlock(g_lsGlobals.mutex);
					lsPlaylistCanPlayRecorded(playlist, number, &playable);
					lsMutexLock(g_lsGlobals.mutex, 0);
					return playable ? LS_ERROR_NO_PLAYLIST : LS_ERROR_NOT_RECORDED;
				}
				lsSessionCloseSegment(session, 0, 0);
				if (error == LS_CACHE_ERROR_NO_MEMORY || error == -28) {
					session->fatalError = LS_ERROR_NO_MEMORY;
					return LS_ERROR_NO_MEMORY;
				}
				return LS_ERROR_SESSION;
			}
		}
	}
	if (!cached) {
		LsIoNode *io = static_cast<LsIoNode *>(lsListFind(url, g_lsGlobals.ioPlugins.head));
		LsSegmentHost *host;
		int error;

		session->io = io;
		if (io == 0)
			return LS_ERROR_HOOK_FALLBACK;
		host = 0;
		if (session->flags & LS_SESSION_FLAG_COUNT_HOSTS) {
			host = lsSessionFindSegmentHost(session, url);
			io = session->io;
		}
		if (session->packedAudio || session->deliveredPosition == 0) {
			error = lsIoOpen(session, io, url, 0, g_lsGlobals.openTimeoutMs, &session->handle, &host->stats);
			session->openPosition = 0;
		} else {
			error = lsIoOpen(session, io, url, session->deliveredPosition, g_lsGlobals.openTimeoutMs,
				&session->handle, &host->stats);
			if (error == -20) {
				if (session->handle != 0) {
					lsIoClose(session->io, &session->handle);
					session->handle = 0;
				}
				error = lsIoOpen(session, session->io, url, 0, g_lsGlobals.openTimeoutMs, &session->handle,
					&host->stats);
				session->openPosition = 0;
			} else if (error == 0) {
				session->openPosition = session->deliveredPosition;
			}
		}
		if (session->abort)
			error = -11;
		if (error != 0) {
			session->info.openError = error;
			session->info.openPluginError = session->lastPluginError;
			switch (error) {
			case -23:
				return LS_ERROR_REFUSED;
			case -21:
				return LS_ERROR_HOOK_NOT_ACCEPTABLE;
			case -18:
				return LS_ERROR_HOOK_FORBIDDEN;
			case -14:
				return LS_ERROR_HOOK_NOT_FOUND_URL;
			case -13:
			case -12:
				session->fatalError = LS_ERROR_NO_MEMORY;
				return LS_ERROR_NO_MEMORY;
			case -11:
				return LS_ERROR_ABORTED;
			case -9:
				return LS_ERROR_NOT_RECORDED;
			default:
				return LS_ERROR_SESSION;
			}
		}
		if (!session->draining || session->openPosition == 0) {
			SceUInt64 size;

			error = lsIoGetLength(session, session->io, session->handle, &length, &host->stats);
			size = length;
			if (session->abort)
				error = -11;
			if (error == -17) {
				length = LS_SEGMENT_LENGTH_UNKNOWN;
				session->segmentRead = 1;
			} else {
				if (error == 0) {
					LsStreamStats *stats = &stream->stats;
					SceUInt32 maximum = stats->segmentSizeMaximum;
					SceUInt32 minimum = stats->segmentSizeMinimum;
					SceUInt32 average = stats->segmentSizeAverage;

					session->segmentRead = 0;
					session->info.segmentSize = (SceUInt32)size;
					if (minimum == 0 || size <= minimum)
						minimum = (SceUInt32)size;
					stats->segmentSizeMinimum = minimum;
					if (length >= maximum)
						maximum = (SceUInt32)length;
					stats->segmentSizeMaximum = maximum;
					stats->segmentSizeAverage = average != 0 ? (SceUInt32)((average + length) >> 1) : (SceUInt32)length;
					size = length;
				}
				if (error != 0) {
					switch (error) {
					case -23:
						return LS_ERROR_REFUSED;
					case -18:
						return LS_ERROR_HOOK_FORBIDDEN;
					case -14:
						return LS_ERROR_HOOK_NOT_FOUND_URL;
					case -13:
					case -12:
						session->fatalError = LS_ERROR_NO_MEMORY;
						return LS_ERROR_NO_MEMORY;
					case -11:
						return LS_ERROR_ABORTED;
					default:
						return LS_ERROR_SESSION;
					}
				}
				if (size == 0)
					return LS_ERROR_EMPTY_SEGMENT;
			}
		} else {
			length = session->segmentPosition;
		}
	}
	if (session->draining && session->openPosition != 0) {
		SceUInt64 opened = session->openPosition;

		session->segmentPosition = length;
		session->recordWritten = length - opened;
		session->segmentOffset = opened;
	} else {
		int recordError;

		if (session->deliveredPosition == 0)
			session->segmentSize = 0;
		if (session->keySize == 0)
			length -= length % LS_TS_PACKET_SIZE;
		session->segmentPosition = length;
		session->recordWritten = length;
		session->audioOverhead = 0;
		session->segmentLength = 0;
		session->segmentEnd = 0;
		session->segmentOffset = 0;
		if (timeshift) {
			session->pcrIndexCount = 0;
			session->videoIndexWrite = 0;
		}
		recordError = session->recordError;
		if (recordError == -11) {
			if (timeshift)
				result = LS_CACHE_ERROR_PLUGIN_NOT_FOUND;
		} else if (recordError == LS_CACHE_ERROR_NO_MEMORY || recordError == -28) {
			result = LS_ERROR_NO_MEMORY;
		}
		if (result == 0 && session->cacheEntry == 0)
			result = lsSessionOpenRecord(session, 0, 0, 0);
		if (result == LS_ERROR_NO_MEMORY || result == LS_CACHE_ERROR_PLUGIN_NOT_FOUND) {
			session->fatalError = result;
			return result;
		}
	}
	session->openPosition = 0;
	return result;
}

/* Moves the cached segment's read to offset bytes into it. */
int lsSessionSeekSegment(LsSession *session, SceUInt64 offset)
{
	int error = lsCacheSeek(g_lsGlobals.cache, session->cacheEntry, offset, g_lsGlobals.connectTimeoutMs);

	switch (error) {
	case 0:
		session->recordWritten = session->segmentPosition - offset;
		return 0;
	case LS_CACHE_ERROR_ABORTED:
		return LS_ERROR_ABORTED;
	case -28:
	case LS_CACHE_ERROR_NO_MEMORY:
		session->fatalError = LS_ERROR_NO_MEMORY;
		return LS_ERROR_NO_MEMORY;
	default:
		return LS_ERROR_SESSION;
	}
}

/*
 * Reads from the segment, from the cache or through the transport, once the recording has
 * written what it was given; counts the time and rate of the read.
 */
int lsSessionReadSegment(LsSession *session, char *data, SceUInt32 size, SceUInt32 *read)
{
	int ioError = 0;
	int cacheError = 0;
	SceUInt64 start;
	SceUInt64 elapsed;
	SceUInt32 got;
	void *entry;
	SceUInt64 left;
	SceUInt64 remaining;
	int result;

	*read = 0;
	start = sceKernelGetProcessTimeWide();
	if (session->recording && (session->keySize == 0 || !(session->flags & LS_SESSION_FLAG_UNALIGNED))) {
		char abort = session->abort;

		if (!abort) {
			SceUInt64 waitStart = sceKernelGetProcessTimeWide();
			LsStream *stream = session->stream;

			if (data != 0)
				lsCacheWaitWrites(stream, data, size);
			else
				lsCacheWaitHandle(stream, &session->recordHandle);
			abort = session->abort;
			session->recordTime += sceKernelGetProcessTimeWide() - waitStart;
		}
		if (abort)
			return LS_ERROR_ABORTED;
	}
	if (session->cacheEntry != 0)
		cacheError = lsCacheReadUnlocked(session, g_lsGlobals.cache, session->cacheEntry, data, size,
			g_lsGlobals.cacheTimeoutMs, read);
	else
		ioError = lsIoRead(session, session->io, session->handle, data, size, g_lsGlobals.readTimeoutMs, read,
			&session->segmentHost->stats);
	if (session->abort || cacheError == LS_CACHE_ERROR_ABORTED || ioError == -11)
		return LS_ERROR_ABORTED;
	elapsed = sceKernelGetProcessTimeWide() - start;
	got = *read;
	entry = session->cacheEntry;
	session->receiveTime += elapsed;
	left = session->recordWritten;
	if (got != 0) {
		SceUInt32 bytes = session->segmentBytes + got;
		SceUInt32 rate;

		session->lastReadTime = elapsed;
		session->lastReadSize = got;
		rate = (SceUInt64)got * 1000000 / elapsed * 8 / 1000;
		session->segmentBytes = bytes;
		session->lastReadRate = rate;
	}
	remaining = left - got;
	session->recordWritten = remaining;
	if (entry != 0) {
		if (cacheError != 0) {
			session->info.segmentError = cacheError;
			session->info.segmentPluginError = session->lastPluginError;
		}
		switch (cacheError) {
		case -28:
		case LS_CACHE_ERROR_NO_MEMORY:
			session->fatalError = LS_ERROR_NO_MEMORY;
			result = LS_ERROR_NO_MEMORY;
			break;
		case LS_CACHE_ERROR_END:
			session->segmentPosition -= remaining;
			session->recordWritten = 0;
			result = LS_ERROR_SEGMENT_SHORT;
			break;
		case -21:
			result = LS_ERROR_HOOK_UNAUTHORIZED;
			break;
		case -20:
			result = LS_ERROR_HOOK_FORBIDDEN;
			break;
		case -14:
			result = LS_ERROR_HOOK_NOT_FOUND_URL;
			break;
		case -12:
			result = LS_ERROR_SEGMENT_RETRY;
			break;
		case 0:
			result = 0;
			break;
		default:
			result = LS_ERROR_NOT_FOUND;
			break;
		}
	} else {
		if (ioError != 0) {
			session->info.readError = ioError;
			session->info.readPluginError = session->lastPluginError;
		}
		switch (ioError) {
		case -19:
			session->segmentPosition -= remaining;
			session->recordWritten = 0;
			result = LS_ERROR_SEGMENT_SHORT;
			break;
		case -18:
			result = LS_ERROR_HOOK_FORBIDDEN;
			break;
		case -15:
			result = LS_ERROR_HOOK_UNAUTHORIZED;
			break;
		case -14:
			result = LS_ERROR_HOOK_NOT_FOUND_URL;
			break;
		case -13:
		case -12:
			session->fatalError = LS_ERROR_NO_MEMORY;
			result = LS_ERROR_NO_MEMORY;
			break;
		case -10:
			result = LS_ERROR_SEGMENT_RETRY;
			break;
		case 0:
			result = 0;
			break;
		default:
			result = LS_ERROR_NOT_FOUND;
			break;
		}
	}
	return result;
}

/* Hands data to the recording to write after what it has. */
int lsSessionWriteRecord(LsSession *session, const char *data, SceUInt32 size, SceUInt64 position)
{
	int result = 0;

	if (session->recording && !session->abort) {
		result = lsCacheRequestWrite(session->stream, &session->recordHandle, data, size, &session->recordError);
		if (result == 0) {
			SceUInt64 end = session->recordPosition;
			SceUInt64 written = session->recordStart + size;

			session->recordStart = written;
			if (written > end)
				session->recordPosition = written;
		}
	}
	return result;
}

/* Moves the recording's writes back to position, within what it has. */
int lsSessionSeekRecord(LsSession *session, SceUInt64 position)
{
	int result = 0;

	if (session->recording && !session->abort && position < session->recordPosition) {
		result = lsCacheRequestSeek(session->stream, &session->recordHandle, position, &session->recordError);
		if (result == 0)
			session->recordStart = position;
	}
	return result;
}

/*
 * Sets the duration of the segment just recorded from its PTS range in the playlist; with
 * LS_FLAG_RELOAD_MINIMUM it also bounds the playlist's reloads.
 */
void lsSessionSetRecordedDuration(LsSession *session)
{
	SceInt64 total;
	SceUInt32 duration;
	LsPlaylist *playlist;

	if (session->packedAudio) {
		if (session->segmentLastPts == LS_PTS_INVALID || session->segmentFirstPts == LS_PTS_INVALID ||
			session->ptsOffset == 0)
			return;
		total = lsPtsDifference(session->segmentLastPts, session->segmentFirstPts) + session->ptsOffset;
	} else {
		if (session->segmentLastVideoPts == LS_PTS_INVALID || session->segmentFirstVideoPts == LS_PTS_INVALID ||
			session->videoPtsBase == 0)
			return;
		total = lsPtsDifference(session->segmentLastVideoPts, session->segmentFirstVideoPts) + session->videoPtsBase;
	}
	duration = (SceUInt32)((SceUInt64)total / 90);
	playlist = session->playlist;
	if (session->flags & LS_SESSION_FLAG_TIMESHIFT) {
		int index = session->segmentIndex;

		lsMutexUnlock(g_lsGlobals.mutex);
		lsPlaylistSetRecordedDuration(playlist, index, duration);
		lsMutexLock(g_lsGlobals.mutex, 0);
	}
	if (g_lsGlobals.flags & LS_FLAG_RELOAD_MINIMUM) {
		lsMutexUnlock(g_lsGlobals.mutex);
		lsPlaylistSetReloadMinimum(playlist, duration);
		lsMutexLock(g_lsGlobals.mutex, 0);
	}
}

/*
 * Hands the playlist the index of the segment just recorded: the PTS entries inside the recorded
 * packet range, their packets made relative to the segment's file, with the PAT and PMT to start
 * it with (null packets when none was seen).
 */
int lsSessionRecordIndex(LsSession *session, const LsPtsEntry *entries, SceUInt32 count, SceInt64 firstPts,
	SceInt64 lastPts, SceInt64 base, const SceUInt8 *pat, const SceUInt8 *pmt, int bandwidth, int sequence)
{
	if (session->flags & LS_SESSION_FLAG_TIMESHIFT) {
		if (count != 0) {
			SceUInt32 kept = 0;
			const LsPtsEntry *entry = entries;
			SceUInt32 i;
			SceInt64 duration;
			LsRecordIndex *index;
			LsPtsEntry *out;
			LsPlaylist *playlist;
			int number;
			int result;

			for (i = 0; i < count; i++) {
				if ((entry->flags & LS_PTS_ENTRY_RECORDED) && entry->packet >= session->recordPacketStart &&
					(session->recordPacketEnd == 0 || entry->packet + entry->size <= session->recordPacketEnd))
					kept++;
				entry++;
			}
			duration = lsPtsAdd(lsPtsDifference(lastPts, firstPts), base);
			index = (LsRecordIndex *)lsAlloc(8, sizeof(LsRecordIndex) + kept * sizeof(LsPtsEntry));
			if (index == 0)
				return LS_ERROR_NO_MEMORY;
			index->firstPts = firstPts;
			index->lastPts = lastPts;
			index->duration = duration;
			index->entryCount = kept;
			index->bandwidth = bandwidth;
			index->number = session->segmentIndex;
			index->sequence = sequence;
			if (pat != 0)
				sceClibMemcpy_safe(index->pat, pat, LS_TS_PACKET_SIZE);
			else
				lsTsMakeNullPacket(index->pat);
			if (pmt != 0)
				sceClibMemcpy_safe(index->pmt, pmt, LS_TS_PACKET_SIZE);
			else
				lsTsMakeNullPacket(index->pmt);
			entry = entries;
			out = index->entries;
			i = 0;
			do {
				if ((entry->flags & LS_PTS_ENTRY_RECORDED) && entry->packet >= session->recordPacketStart &&
					(session->recordPacketEnd == 0 || entry->packet + entry->size <= session->recordPacketEnd)) {
					out->pts = entry->pts;
					out->packet = entry->packet + session->recordPacketBase;
					out->size = entry->size;
					out->flags = entry->flags;
					out++;
				}
				i++;
				entry++;
			} while (i < count);
			playlist = session->playlist;
			number = session->segmentIndex;
			lsMutexUnlock(g_lsGlobals.mutex);
			result = lsPlaylistSetRecordIndex(playlist, number, index);
			lsMutexLock(g_lsGlobals.mutex, 0);
			if (result != 0)
				lsFree(index);
		}
		session->recordPacketBase = 0;
	}
	return 0;
}

/*
 * Records the segment just played (previous: the one before it) into the playlist with its
 * index; when the recording catches up with the segment the player is served, waits for it to
 * move on.
 */
int lsSessionRecordSegment(LsSession *session, char previous)
{
	int result = 0;
	char pending = 0;

	if (session->flags & LS_SESSION_FLAG_TIMESHIFT) {
		LsPtsEntry *entries = session->pcrIndex;
		SceUInt32 count = session->pcrIndexCount;
		SceInt64 firstPts = session->segmentFirstVideoPts;
		SceInt64 lastPts = session->segmentLastVideoPts;
		const SceUInt8 *pat = 0;
		int bandwidth = session->variantBandwidth;
		const SceUInt8 *pmt = 0;
		int sequence = session->segmentSequence;
		SceInt64 base = session->videoPtsBase;

		session->writePosition = session->recordPosition;
		if (!previous) {
			if (session->patSaved)
				pat = session->pat;
			if (session->pmtSaved)
				pmt = session->pmt;
		} else {
			entries = session->previousIndex;
			count = session->previousIndexCount;
			firstPts = session->previousSegmentFirstPts;
			lastPts = session->previousSegmentLastPts;
			sequence = session->previousSequence;
			bandwidth = session->previousBandwidth;
			base = session->previousPtsBase;
			if (session->previousPatSaved)
				pat = session->previousPat;
			if (session->previousPmtSaved)
				pmt = session->previousPmt;
		}
		if (entries == 0 || count == 0 || firstPts == LS_PTS_INVALID || lastPts == LS_PTS_INVALID ||
			(result = lsSessionRecordIndex(session, entries, count, firstPts, lastPts, base, pat, pmt, bandwidth,
				sequence)) == 0) {
			LsPlaylist *playlist = session->playlist;
			int number = session->segmentNumber;
			int recorded = session->segmentIndex;
			char full;
			int served;
			int first;

			lsMutexUnlock(g_lsGlobals.mutex);
			full = pending;
			lsPlaylistRecordSegment(playlist, number, recorded, 0, pending, &full);
			served = lsPlaylistGetRecordedServedNumber(playlist);
			first = lsPlaylistGetFirstRecorded(playlist);
			lsMutexLock(g_lsGlobals.mutex, 0);
			session->segmentIndex++;
			if (full && !session->live && served >= 0 && first >= served) {
				SceUInt64 begin = sceKernelGetProcessTimeWide();

				while (!session->abort) {
					if (first < served)
						break;
					lsSleepUnlessAborted((const SceUInt8 *)&session->abort, 100000, 100000);
					if (session->abort)
						break;
					lsMutexUnlock(g_lsGlobals.mutex);
					served = lsPlaylistGetRecordedServedNumber(playlist);
					lsMutexLock(g_lsGlobals.mutex, 0);
				}
				session->deliverTime += sceKernelGetProcessTimeWide() - begin;
			}
		}
	}
	return result;
}

/* The first recorded index entry later than pts: its packet's offset, with its PTS and size. */
SceUInt64 lsRecordIndexFindAfter(const LsRecordIndex *index, SceInt64 pts, SceInt64 *found, SceUInt32 *size)
{
	SceUInt64 position = 0;
	SceUInt32 i = 0;

	*found = 0;
	*size = 0;
	if (index != 0 && index->entryCount != 0) {
		const LsPtsEntry *entry = index->entries;

		for (; i < index->entryCount; i++, entry++) {
			if (lsPtsIsNewer(entry->pts, pts)) {
				*found = entry->pts;
				position = LS_TS_PACKET_SIZE * entry->packet;
				*size = LS_TS_PACKET_SIZE * entry->size;
				break;
			}
		}
	}
	return position;
}

/* The last recorded index entry earlier than pts: its packet's offset, with its PTS and size. */
SceUInt64 lsRecordIndexFindBefore(const LsRecordIndex *index, SceInt64 pts, SceInt64 *found, SceUInt32 *size)
{
	SceUInt64 position = 0;

	*found = 0;
	*size = 0;
	if (index != 0) {
		SceUInt32 count = index->entryCount;

		if (count != 0) {
			const LsPtsEntry *entry = &index->entries[count - 1];
			int i;

			for (i = count - 1; i >= 0; i--, entry--) {
				if (lsPtsIsNewer(pts, entry->pts)) {
					position = LS_TS_PACKET_SIZE * entry->packet;
					*found = entry->pts;
					*size = LS_TS_PACKET_SIZE * entry->size;
					break;
				}
			}
		}
	}
	return position;
}
