/*
 * The session thread's delivery: failing over to other variants, the bandwidth limit, writing
 * segment data into the stream's buffer, the per-segment reset and the stall checks.
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_pts.h"

/* Advances the failover candidate one variant in the failover direction, wrapping at the ends. */
static inline int lsSessionNextFailoverVariant(LsSession *session, int candidate, SceUInt32 last)
{
	if (session->failoverDirection > 0) {
		if (candidate >= last) {
			candidate = 0;
			session->failoverVariant = 0;
		} else {
			candidate++;
			session->failoverVariant = candidate;
		}
	} else if (candidate != 0) {
		candidate--;
		session->failoverVariant = candidate;
	} else {
		session->failoverVariant = last;
		candidate = last;
	}
	return candidate;
}

/*
 * Moves off a failing variant: tries the program's other variants the bandwidth limits allow, away
 * from the end the failing one sits at, until one opens or the session stalls; a session ending a
 * seek ends it instead.
 */
int lsSessionFailOver(LsSession *session, int error)
{
	int variant = session->variantIndex;
	LsStream *stream = session->stream;
	int result = LS_ERROR_NOT_FOUND;
	int *bandwidths;
	SceUInt32 count;

	session->variantCounters[variant]++;
	if (session->switchedUp) {
		lsSessionEndSeek(session, 1, 1);
		return 0;
	}
	if (session->variantBandwidths == 0 || session->variantCounts == 0 ||
		session->programIndex >= session->listedPrograms)
		return result;
	bandwidths = session->variantBandwidths[session->programIndex];
	if (bandwidths == 0)
		return result;
	count = session->variantCounts[session->programIndex];
	if (count > 1) {
		SceUInt32 last = count - 1;
		int candidate = session->failoverVariant;

		session->failingOver = 1;
		if (session->failoverTries == 0) {
			if (session->failoverDirection == 0) {
				if (variant != 0)
					session->failoverDirection = -1;
				else
					session->failoverDirection = 1;
			}
			session->failoverTries = count;
			if (!session->live && count > 1)
				session->failoverTries = last;
			candidate = variant;
		}
		for (candidate = lsSessionNextFailoverVariant(session, candidate, last); candidate != session->variantIndex;
			candidate = lsSessionNextFailoverVariant(session, session->failoverVariant, last)) {
			int bandwidth;

			if (session->failoverTries == 0)
				break;
			session->failoverTries--;
			bandwidth = bandwidths[candidate];
			if (bandwidth > 0 && lsStreamClampBandwidth(stream, bandwidth / 1000) == (SceUInt32)(bandwidth / 1000)) {
				char keep;
				int number;

				lsStreamNotify(stream->player, stream, session, session->variantIndex, error, &session->failoverVariant);
				if (bandwidths[session->failoverVariant] < 0)
					bandwidths[session->failoverVariant] = -bandwidths[session->failoverVariant];
				session->failoverCount++;
				if (session->switchSegment >= 0) {
					number = session->switchSegment + 1;
					keep = 1;
				} else {
					number = session->segmentNumber;
					keep = 0;
				}
				session->currentSequence = number;
				session->switchVariant = session->failoverVariant;
				if (keep) {
					if ((g_lsGlobals.flags & LS_FLAG_SPLIT_FAILOVER) || (session->flags & LS_SESSION_FLAG_SPLIT_CATCH_UP))
						keep = 0;
					else
						keep = session->variantDone;
				}
				result = lsSessionSwitchVariant(session, keep);
				if (session->abort)
					return LS_ERROR_ABORTED;
				if (result == 0 || result == LS_ERROR_HOOK_NOT_FOUND_URL || result == LS_ERROR_NO_MEMORY)
					break;
			}
			error = result;
			if (lsSessionIsStalled(stream, session, sceKernelGetProcessTimeWide(), g_lsGlobals.stallTimeoutUs,
				g_lsGlobals.stallTimeoutUs, 0))
				break;
			if (session->failoverTries == 0 && !session->live) {
				session->failingOver = 0;
				session->failoverExhausted = 1;
			}
		}
	}
	if (result != 0) {
		session->switchVariant = session->variantIndex;
		session->failingOver = 0;
	} else {
		session->switchedUp = 0;
		session->switchedDown = 0;
		session->catchingUp = 1;
		session->failingOver = 0;
		stream->stats.variantFailovers++;
	}
	return result;
}

/* Lowers a byte rate to the stream's bandwidth limit, if it has one. */
__attribute__((noinline)) void lsStreamLimitRate(const LsStream *stream, SceUInt32 *rate)
{
	if (stream->bandwidthLimit != 0) {
		SceUInt32 limit = stream->bandwidthLimit * 1000 / 8;

		if (*rate > limit)
			*rate = limit;
	}
}

/*
 * Holds the session thread back to the stream's bandwidth limit: sleeps for most of the time the
 * segment read so far should have taken at that rate, less the time already spent on it.
 */
int lsSessionThrottle(LsStream *stream, LsSession *session)
{
	if (stream->bandwidthLimit != 0) {
		SceUInt32 bytes = (SceUInt32)(session->segmentPosition - session->recordWritten);
		SceUInt64 now = sceKernelGetProcessTimeWide();
		SceUInt64 due = (float)bytes * 8.0f / ((float)stream->bandwidthLimit * 1000.0f) * 1000000.0f;
		int ahead = (int)(due - (now - session->loopTime - session->stallTime - session->deliverTime -
			session->recordTime - session->callbackTime));
		int wait = (int)(ahead * 980ULL / 1000);

		if (wait > 0 && lsSleepUnlessAborted((const SceUInt8 *)&session->abort, wait, 100000) != 0)
			return LS_ERROR_ABORTED;
	}
	return 0;
}

/* Microseconds the segment read so far takes at the bandwidth the stream estimates. */
SceUInt64 lsSessionTransferTime(const LsStream *stream, const LsSession *session)
{
	SceUInt32 bandwidth = stream->estimatedBandwidth;
	SceUInt32 rate = session->lastReadRate;

	if (bandwidth == 0) {
		bandwidth = stream->bandwidth;
		if (bandwidth == 0)
			bandwidth = session->variantBandwidth;
	}
	if (rate != 0 && rate < bandwidth)
		bandwidth = rate;
	return (float)session->segmentPosition / (float)(bandwidth * 1000 / 8) * 1000000.0f;
}

/*
 * Moves the delivery deadline by the player's reported position: the deadline is when the data
 * delivered runs out at the player's pace.
 */
__attribute__((noinline)) void lsStreamSyncPlayTime(LsStream *stream, const LsSession *session, SceUInt64 now)
{
	if (stream->playTimeSet) {
		SceUInt32 playTime = stream->playTime;
		SceUInt32 delivered = session->deliveredTime;

		if (playTime != 0) {
			if (playTime != stream->syncedPlayTime || delivered != stream->syncedDeliveredTime) {
				SceInt64 lead = (SceInt64)delivered - (SceInt64)(playTime + 250);

				if (lead < delivered + 2000 && lead >= -2000) {
					stream->syncedPlayTime = playTime;
					stream->syncedDeliveredTime = delivered;
					stream->deliverDeadline = now + lead * 1000;
				}
			}
		} else {
			stream->deliverDeadline = now + delivered * 1000;
		}
	}
}

/* Whether reading size more bytes at the measured bandwidth, with a margin, misses the delivery deadline. */
char lsStreamReadMissesDeadline(LsStream *stream, LsSession *session, SceUInt32 bandwidth, SceUInt32 duration,
	SceUInt32 size, SceUInt64 now, float margin)
{
	float needed;
	float remaining;

	if (stream->deliverDeadline == 0)
		return 0;
	lsStreamSyncPlayTime(stream, session, now);
	needed = (float)size / (float)(stream->measuredBandwidth * 1000 / 8) * 1000000.0f * margin;
	remaining = 0.0f;
	if (now < stream->deliverDeadline)
		remaining = (float)stream->deliverDeadline - (float)now;
	return needed > remaining;
}

/*
 * Copies a demuxed run into the stream's buffer, committing each piece; a timeshift session only
 * consumes it. The data and size advance past what was written.
 */
int lsSessionWriteDemuxed(LsStream *stream, LsSession *session, const char **data, SceSize *size, char span)
{
	char *start = 0;
	SceSize available = 0;
	SceSize length = *size;
	int result;

	if (session->flags & LS_SESSION_FLAG_TIMESHIFT) {
		*size = 0;
		*data += length;
		return 0;
	}
	if (length == 0)
		return 0;
	do {
		do
			result = lsStreamBufferBeginWrite(stream, session, *size, &start, &available);
		while ((result != LS_BUFFER_ERROR_NO_SPACE ||
			lsStreamBufferWaitSpace(stream, session, 0) != LS_BUFFER_ERROR_ABORTED) &&
			result == LS_BUFFER_ERROR_NO_SPACE && !session->abort);
		if (result == LS_BUFFER_ERROR_NO_SPACE)
			return result;
		if (result == LS_BUFFER_ERROR_ABORTED)
			return result;
		if (result != 0)
			return result;
		if (start == 0)
			return LS_ERROR_NOT_FOUND;
		if (available == 0)
			return LS_ERROR_NOT_FOUND;
		if (available > *size)
			return LS_ERROR_NOT_FOUND;
		lsMutexUnlock(g_lsGlobals.mutex);
		sceClibMemcpy_safe(start, *data, available);
		lsMutexLock(g_lsGlobals.mutex, 0);
		result = lsStreamBufferEndWrite(stream, session, available, 1);
		if (result == LS_BUFFER_ERROR_ABORTED || result != 0)
			return result;
		*size -= available;
		*data += available;
	} while (*size != 0);
	return 0;
}

/* The same for segment data, committing the spans as asked. */
int lsSessionWriteSegmentData(LsStream *stream, LsSession *session, const char **data, SceSize *size, char commit)
{
	char *start = 0;
	SceSize available = 0;
	SceSize length = *size;
	int result;

	if (session->flags & LS_SESSION_FLAG_TIMESHIFT) {
		*size = 0;
		*data += length;
		return 0;
	}
	if (length == 0)
		return 0;
	do {
		do
			result = lsStreamBufferBeginWrite(stream, session, *size, &start, &available);
		while ((result != LS_BUFFER_ERROR_NO_SPACE ||
			lsStreamBufferWaitSpace(stream, session, 0) != LS_BUFFER_ERROR_ABORTED) &&
			result == LS_BUFFER_ERROR_NO_SPACE && !session->abort);
		if (result == LS_BUFFER_ERROR_NO_SPACE)
			return result;
		if (result == LS_BUFFER_ERROR_ABORTED)
			return result;
		if (result != 0)
			return result;
		if (start == 0)
			return LS_ERROR_NOT_FOUND;
		if (available == 0)
			return LS_ERROR_NOT_FOUND;
		if (available > *size)
			return LS_ERROR_NOT_FOUND;
		lsMutexUnlock(g_lsGlobals.mutex);
		sceClibMemcpy_safe(start, *data, available);
		lsMutexLock(g_lsGlobals.mutex, 0);
		result = lsStreamBufferEndWrite(stream, session, available, commit);
		if (result == LS_BUFFER_ERROR_ABORTED || result != 0)
			return result;
		*size -= available;
		*data += available;
	} while (*size != 0);
	return 0;
}

/*
 * Delivers a block of the segment to the stream: the demuxer's data span first when it has one,
 * then the rest. The session's PTS are kept for the block and the time spent waiting on the
 * buffer is counted as idle.
 */
int lsSessionDeliverBlock(LsStream *stream, LsSession *session, const char *data, SceSize size, char last,
	char keepSpan)
{
	SceUInt64 recordTime = session->recordTime;
	SceUInt64 callbackTime = session->callbackTime;
	SceUInt64 start = sceKernelGetProcessTimeWide();
	int result = 0;
	SceUInt64 idle;

	if (size != 0) {
		SceSize remaining;

		session->videoDts = session->videoPts;
		session->audioDts = session->audioPts;
		session->seekPts = session->pcrBase;
		session->seekVideoPts = session->pcrPosition;
		if (session->packedAudio) {
			if (session->metadataBytes != 0) {
				size -= session->metadataBytes;
				session->segmentInfo.flags |= LS_SEGMENT_INFO_DATA;
				session->segmentInfo.dataIndex = session->metadataSize;
				lsSessionWriteDemuxed(stream, session, &data, &session->metadataBytes, 0);
				if (!keepSpan)
					lsStreamBufferRewindSpan(stream);
				session->segmentInfo.dataIndex = 0;
				session->segmentInfo.flags &= ~LS_SEGMENT_INFO_DATA;
			}
			remaining = size;
			result = lsSessionWriteDemuxed(stream, session, &data, &size, 1);
			session->segmentSize += remaining - size;
		} else {
			remaining = size;
			result = lsSessionWriteSegmentData(stream, session, &data, &size, 1);
			session->segmentSize += remaining - size;
		}
	}
	idle = session->idleTime + (sceKernelGetProcessTimeWide() - start);
	session->idleTime = idle - (session->recordTime - recordTime) - (session->callbackTime - callbackTime);
	return result;
}

/* Clears the session's per-segment state for a new start: positions, timing, PTS and the demuxer. */
void lsSessionResetState(LsSession *session)
{
	LsStream *stream = session->stream;
	LsPlayer *player;
	char repositioned;
	int speed;
	char recording;
	SceUInt32 threshold;

	session->draining = 0;
	session->reset = 0;
	session->audioIndexCount = 0;
	session->previousIndexCount = 0;
	stream->sessionBytes = 0;
	session->io = 0;
	session->handle = 0;
	session->cacheEntry = 0;
	session->recordHandle = 0;
	session->crypto = 0;
	session->cryptoHandle = 0;
	session->segmentPosition = 0;
	session->segmentSize = 0;
	session->audioOverhead = 0;
	session->recordWritten = 0;
	session->segmentLength = 0;
	session->segmentEnd = 0;
	session->receiveTime = 0;
	session->stallTime = 0;
	session->callbackTime = 0;
	session->recordTime = 0;
	session->deliverTime = 0;
	session->parseTime = 0;
	session->idleTime = 0;
	session->decryptTime = 0;
	session->copyTime = 0;
	session->deliveredPosition = 0;
	session->openPosition = 0;
	session->deliveredTime = 0;
	session->switchDuration = 0;
	session->previousVariant = 0;
	session->deliveredPts = LS_PTS_INVALID;
	session->videoPts = LS_PTS_INVALID;
	session->audioPts = LS_PTS_INVALID;
	session->videoDts = LS_PTS_INVALID;
	session->audioDts = LS_PTS_INVALID;
	session->seekPts = LS_PTS_INVALID;
	session->seekVideoPts = LS_PTS_INVALID;
	session->segmentFirstPts = LS_PTS_INVALID;
	session->segmentLastPts = LS_PTS_INVALID;
	session->segmentFirstVideoPts = LS_PTS_INVALID;
	session->segmentLastVideoPts = LS_PTS_INVALID;
	session->lastVideoPts = LS_PTS_INVALID;
	session->lastAudioPts = LS_PTS_INVALID;
	session->syncAudioPts = LS_PTS_INVALID;
	session->pcr = LS_PTS_INVALID;
	session->pcrBase = LS_PTS_INVALID;
	session->pcrPosition = LS_PTS_INVALID;
	session->pcrPts = LS_PTS_INVALID;
	session->deliveredVideoPts = LS_PTS_INVALID;
	session->deliveredAudioPts = LS_PTS_INVALID;
	session->outputPts = LS_PTS_INVALID;
	session->indexDropped = 0;
	session->seekWindow = 0;
	session->outputVideoPts = LS_PTS_INVALID;
	session->outputAudioPts = LS_PTS_INVALID;
	session->syncPts = LS_PTS_INVALID;
	session->syncVideoPts = LS_PTS_INVALID;
	if (!session->repositioned)
		session->seekState = 0;
	session->patSaved = 0;
	session->pmtSaved = 0;
	session->pmtPid = 0xFFFF;
	session->videoPid = 0xFFFF;
	session->pcrIndexCount = 0;
	session->videoIndexRead = 0;
	session->videoIndexWrite = 0;
	session->videoIndexCount = 0;
	session->metadataBytes = 0;
	session->metadataCrc = 0xFFFFFFFF;
	session->metadataSize = 0;
	session->resyncPending = 0;
	session->segmentCountTotal = 0;
	session->pcrFound = 0;
	session->syncDone = 0;
	lsSessionClearCatchUp(session);
	sceClibMemset(session->variantCounters, 0, sizeof(session->variantCounters));
	session->ivSize = 0;
	session->keySize = 0;
	lsSessionResetKey(session);
	sceClibMemset(session->iv, 0, sizeof(session->iv) + sizeof(session->ivSpare));
	stream = session->stream;
	player = stream->player;
	repositioned = session->repositioned;
	speed = session->speed;
	recording = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
	if (repositioned)
		threshold = player->restartThreshold;
	else
		threshold = player->startThreshold;
	stream->startThreshold = threshold;
	if (speed == 0 || speed == 100) {
		if (threshold != 0)
			stream->buffering = 1;
		else
			stream->buffering = 0;
		stream->underrun = 0;
		if (!session->request && !repositioned && recording)
			stream->underrun = 1;
	} else {
		stream->buffering = 0;
		stream->underrun = 0;
	}
	session->underrunNumber = -1;
	if (!(g_lsGlobals.flags & LS_FLAG_KEEP_VARIANTS) && session->variantCounts != 0 && session->variantBandwidths != 0) {
		int *bandwidth = session->variantBandwidths[session->programIndex];
		SceUInt32 count = session->variantCounts[session->programIndex];

		if (bandwidth != 0 && count != 0) {
			SceUInt32 disabled = 0;
			SceUInt32 index;

			if (session->variantMasks != 0)
				disabled = session->variantMasks[session->programIndex];
			for (index = 0; index < count; index++, bandwidth++) {
				if (disabled & (1 << index)) {
					if (*bandwidth >= 0)
						*bandwidth = -*bandwidth;
				} else {
					int value = *bandwidth;
					SceUInt32 kbps;
					SceUInt32 clamped;

					if (value < 0)
						value = -value;
					kbps = value / 1000;
					clamped = lsStreamClampBandwidth(stream, kbps);
					if ((clamped != kbps && *bandwidth >= 0) || (clamped == kbps && *bandwidth < 0))
						*bandwidth = -*bandwidth;
				}
			}
		}
	}
}

/*
 * Whether the session has stalled: nothing read for the timeout, or past the delivery deadline by
 * the slack; a recording session never stalls and a waiting live one restarts its clock.
 */
char lsSessionIsStalled(LsStream *stream, LsSession *session, SceUInt64 now, SceUInt32 timeout, int slack,
	char withStalls)
{
	SceUInt64 busy;
	SceUInt64 active;

	if (session->flags & LS_SESSION_FLAG_RECORDING)
		return 0;
	if (timeout == (SceUInt32)-1)
		return 0;
	if ((session->flags & LS_SESSION_FLAG_WAIT_RELOAD) && stream->deliverDeadline != 0 && !stream->stalled) {
		session->switchTime = now;
		return 0;
	}
	if (stream->bufferedBytes != 0 && stream->deliverDeadline != 0)
		return 0;
	if (stream->playTimeSet)
		lsStreamSyncPlayTime(stream, session, now);
	busy = session->switchTime + session->deliverTime + session->recordTime + session->callbackTime;
	if (stream->deliverDeadline == 0)
		return now > busy + timeout;
	if (session->endOfStream)
		return 1;
	active = session->loopTime + session->deliverTime + session->recordTime + session->callbackTime;
	if (withStalls)
		active += session->stallTime;
	if (timeout != 0 && slack >= (int)timeout && now <= busy + timeout && now <= active + timeout)
		return 0;
	if (now > stream->deliverDeadline + slack)
		return 1;
	if (timeout != 0 && slack >= (int)timeout) {
		if (now > busy + timeout)
			return 1;
		if (now > active + timeout)
			return 1;
	}
	return 0;
}

/*
 * Ends a trick play segment: closes it and moves to the next one in the play direction, or at the
 * playlist's end stops the stream and reports it. Returns 1 at the end.
 */
char lsSessionNextTrickSegment(LsStream *stream, LsSession *session)
{
	char ended = 0;
	int number;
	int variant;

	lsSessionCloseSegment(session, 0, 0);
	session->draining = 0;
	session->recordWritten = 0;
	session->deliveredPosition = 0;
	variant = session->variantIndex;
	number = session->segmentNumber;
	if (session->speed >= 0) {
		if (number + 1 < session->variantLastNumbers[variant])
			return ended;
	} else if (number > session->variantFirstNumbers[variant]) {
		session->currentSequence = number - 1;
		return ended;
	}
	session->speed = 0;
	session->currentSequence = number;
	lsReportEvent(LS_EVENT_TRICK_PLAY_END, stream->player, stream, session);
	ended = 1;
	stream->stopped = 1;
	stream->paused = 1;
	return ended;
}

/* Holds the session thread while the stream is paused; the wait counts as delivery time. Returns the abort flag. */
char lsSessionWaitWhilePaused(LsStream *stream, LsSession *session)
{
	SceUInt64 start = sceKernelGetProcessTimeWide();

	while (stream->paused && !session->abort) {
		lsMutexUnlock(g_lsGlobals.mutex);
		lsSemaWait(stream->queueSema, 500);
		lsMutexLock(g_lsGlobals.mutex, 0);
	}
	session->deliverTime += sceKernelGetProcessTimeWide() - start;
	return session->abort;
}

/*
 * The size of the next read: a buffer chunk, less while matching a seek or in a trick play, no more
 * than the segment has left. A key without a version reads the whole segment in one go, which must
 * fit a chunk and the bandwidth limit; *whole says so. 0 when nothing may be read.
 */
SceUInt32 lsSessionReadSize(LsStream *stream, LsSession *session, char *whole)
{
	SceUInt32 chunk = stream->chunkBytes;
	SceUInt64 left = session->recordWritten;
	SceUInt64 size;
	SceUInt32 limited;

	if (session->seekState == LS_SESSION_SEEK_MATCH)
		chunk = LS_SESSION_SEEK_READ_SIZE;
	if (session->speed != 0 && session->trickSize != 0 && chunk > session->trickSize)
		chunk = session->trickSize;
	size = left;
	if (chunk <= left)
		size = chunk;
	*whole = 0;
	if (session->keySize != 0) {
		if (session->crypto == 0)
			return 0;
		if (lsCryptoGetVersion(session->crypto) == 0) {
			SceUInt64 position = session->segmentPosition;

			if (position > stream->chunkBytes) {
				session->fatalError = LS_ERROR_INVALID_BUFFER;
				lsReportError(LS_ERROR_INVALID_BUFFER, stream->player, stream, session);
				return 0;
			}
			*whole = 1;
			size = position;
		}
		if (session->abort)
			return 0;
	}
	if (session->cacheEntry == 0) {
		limited = (SceUInt32)size;
		lsStreamLimitRate(stream, &limited);
		if (*whole && limited < (SceUInt32)size) {
			session->fatalError = LS_ERROR_VERSION;
			lsReportError(LS_ERROR_VERSION, stream->player, stream, session);
			return 0;
		}
		size = limited;
	}
	return (SceUInt32)size;
}

/*
 * Gives the buffer to read into and trims the read to whole units: half a chunk for the demuxer,
 * whole packets of cipher blocks (or whole blocks) of an encrypted segment short of its end, whole
 * packets otherwise.
 */
void lsSessionAlignReadSize(const LsStream *stream, const LsSession *session, SceUInt32 *size, char **buffer)
{
	SceUInt32 keySize;
	SceUInt32 want;

	*buffer = stream->spareChunks[0];
	keySize = session->keySize;
	want = *size;
	if (keySize != 0) {
		if (session->packedAudio) {
			if (want > stream->chunkBytes / 2)
				*size = stream->chunkBytes / 2;
		} else if (want < session->recordWritten) {
			if (want >= keySize) {
				SceUInt32 block = keySize * LS_TS_PACKET_SIZE;

				if (want >= block)
					*size = want - want % block;
				else
					*size = want - want % keySize;
			}
		} else {
			*size = (SceUInt32)session->recordWritten;
		}
	} else if (session->packedAudio) {
		if (want > stream->chunkBytes / 2)
			*size = stream->chunkBytes / 2;
	} else if (session->recordWritten != want && want > LS_TS_PACKET_SIZE) {
		*size = want - want % LS_TS_PACKET_SIZE;
	}
}
