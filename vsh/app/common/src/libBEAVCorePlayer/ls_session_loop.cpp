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
#include "ls_m3u8.h"
#include "ls_util.h"
#include "ls_cache.h"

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
__attribute__((noinline)) char lsStreamReadMissesDeadline(LsStream *stream, LsSession *session, SceUInt32 bandwidth, SceUInt32 duration,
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

/*
 * Keeps the PTS ranges, the PIDs, the PAT and PMT and the variant of the segment just indexed as
 * the previous segment's; a timeshift session also copies its indexes into the recorded ones.
 */
static inline void lsSessionKeepSegmentState(LsSession *session, char timeshift)
{
	session->previousSegmentFirstPts = session->segmentFirstVideoPts;
	session->previousSegmentLastPts = session->segmentLastVideoPts;
	session->previousPtsBase = session->videoPtsBase;
	session->previousFirstPts = session->segmentFirstPts;
	session->previousLastPts = session->segmentLastPts;
	session->segmentPtsOffset = session->ptsOffset;
	session->previousPmtPid = session->pmtPid;
	session->previousAudioPid = session->audioPid;
	session->previousVideoPid = session->videoPid;
	session->previousPatSaved = session->patSaved;
	session->previousPmtSaved = session->pmtSaved;
	sceClibMemcpy_safe(session->previousPat, session->pat, 2 * LS_TS_PACKET_SIZE);
	session->previousBandwidth = session->variantBandwidth;
	session->previousSequence = session->segmentSequence;
	if (timeshift) {
		session->videoIndexWrite = 0;
		lsPtsCopyIndex(session->videoIndex, session->indexCapacity, session->audioIndex, session->audioIndexCount, 0,
			&session->videoIndexWrite);
		session->pcrIndexCount = 0;
		lsPtsCopyIndex(session->pcrIndex, session->indexCapacity, session->previousIndex,
			session->previousIndexCount, 1, &session->pcrIndexCount);
	}
}

/*
 * Delivers the old variant's data a matched switch kept aside once the switch is done: as the
 * previous segment's, with its sequence and bandwidth.
 */
static inline int lsSessionDeliverKept(LsStream *stream, LsSession *session, SceSize *bytes)
{
	const char *kept = stream->spareChunks[2];
	int overhead = session->audioOverhead;
	int result;

	session->audioOverhead = overhead + *bytes;
	session->segmentInfo.sequence = session->previousSequence;
	session->segmentInfo.flags &= ~LS_SEGMENT_INFO_NEW;
	session->segmentInfo.bandwidth = session->previousBandwidth;
	result = lsSessionWriteSegmentData(stream, session, &kept, bytes, 0);
	session->audioOverhead = overhead;
	session->videoDts = session->lastVideoPts;
	session->audioDts = lsPtsIsNewer(session->previousFirstVideoPts, session->previousLastVideoPts) ?
		session->previousFirstVideoPts : session->previousLastVideoPts;
	session->seekPts = session->previousFirstVideoPts;
	session->seekVideoPts = session->previousLastVideoPts;
	session->segmentInfo.bandwidth = session->variantBandwidth;
	session->segmentInfo.sequence = session->segmentSequence;
	return result;
}

/*
 * Records a block of the segment, less what an earlier read of it already recorded, at its place
 * in the segment's recording.
 */
static inline void lsSessionRecordBlock(LsSession *session, const char *data, SceSize size)
{
	if (session->deliveredPosition != 0) {
		SceUInt32 recorded = session->recordPosition - session->deliveredPosition;

		if (size <= recorded)
			return;
		data += recorded;
		size -= recorded;
	}
	if (size != 0)
		lsSessionWriteRecord(session, data, size, session->segmentPosition + (SceUInt32)session->audioOverhead);
}

/*
 * Takes a block of encrypted segment data: decrypts it whole key blocks at a time, drops the
 * bytes already delivered and any partial packet, then goes on as lsSessionProcessData does. Also
 * keeps the stream's receive rate figures.
 */
int lsSessionProcessEncrypted(LsSession *session, char *data, SceSize size)
{
	SceSize decryptedSize = 0;
	LsStream *stream = session->stream;
	const LsCryptoNode *crypto = session->crypto;
	char *decrypted = stream->spareChunks[1];
	char timeshift = (session->flags & LS_SESSION_FLAG_TIMESHIFT) != 0;
	char recording = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
	char hold = 0;
	int indexed;
	SceUInt64 started;
	SceUInt8 nextIv[16];
	int result;

	if (g_lsGlobals.flags & LS_FLAG_PTS_SWITCH)
		hold = session->segmentDone && session->seekState == 0;
	indexed = recording || timeshift;
	if (!indexed && session->segmentDone && session->seekState == 0 && (g_lsGlobals.flags & LS_FLAG_PTS_SWITCH) &&
		session->segmentPosition > stream->chunkBytes) {
		hold = 0;
		session->segmentDone = 0;
		session->variantDone = 0;
	}
	if (crypto == 0)
		return LS_ERROR_NOT_FOUND;
	if (session->cryptoHandle == 0)
		return LS_ERROR_NOT_FOUND;
	if (size < session->keySize)
		return 0;
	started = sceKernelGetProcessTimeWide();
	if (session->recording && (session->flags & LS_SESSION_FLAG_UNALIGNED)) {
		lsSessionWaitRecord(session, decrypted, size);
		if (session->abort)
			return LS_ERROR_ABORTED;
	}
	if (session->segmentLength == 0)
		result = lsCryptoDecrypt(session->crypto, session->cryptoHandle, (const SceUInt8 *)data, size, session->key,
			session->keySize, session->iv, session->ivSize, 1, (SceUInt8 *)decrypted, size, &decryptedSize, nextIv);
	else
		result = lsCryptoDecrypt(session->crypto, session->cryptoHandle, (const SceUInt8 *)data, size, session->key,
			session->keySize, session->nextIv, session->ivSize, 1, (SceUInt8 *)decrypted, size, &decryptedSize,
			nextIv);
	if (result != 0) {
		session->info.parseError = result;
		return LS_ERROR_DECRYPT;
	}
	sceClibMemcpy_safe(session->nextIv, nextIv, sizeof(nextIv));
	session->decryptTime += sceKernelGetProcessTimeWide() - started;
	if (decryptedSize >= LS_TS_PACKET_SIZE) {
		SceUInt32 skip = session->decryptSkip;

		session->decryptSkip = 0;
		decrypted += skip;
		decryptedSize = (decryptedSize - skip) - (decryptedSize - skip) % LS_TS_PACKET_SIZE;
		if (session->seekState == 0 && session->segmentEnd == 0) {
			session->audioIndexCount = 0;
			session->previousIndexCount = 0;
			stream->sessionBytes = 0;
		}
		if (session->packedAudio || (session->recordOpen == 0 && (g_lsGlobals.flags & LS_FLAG_PTS))) {
			started = sceKernelGetProcessTimeWide();
			if (session->packedAudio) {
				char *converted = stream->spareChunks[0];
				SceSize convertedSize = 0;

				lsMutexUnlock(g_lsGlobals.mutex);
				result = lsSessionConvertPackedAudio(session, (const SceUInt8 *)decrypted, decryptedSize,
					(SceUInt8 *)converted, &convertedSize);
				lsMutexLock(g_lsGlobals.mutex, 0);
				if (result != 0) {
					session->info.decryptError = result;
					return result;
				}
				decryptedSize = convertedSize;
				decrypted = converted;
			} else if (!session->seekState) {
				lsMutexUnlock(g_lsGlobals.mutex);
				lsSessionIndexPackets(session, (SceUInt8 *)decrypted, decryptedSize, &session->audioIndex,
					&session->audioIndexCount, &session->previousIndex, &session->previousIndexCount, 0);
				lsMutexLock(g_lsGlobals.mutex, 0);
				lsSessionKeepSegmentState(session, timeshift);
			} else {
				lsMutexUnlock(g_lsGlobals.mutex);
				lsSessionIndexPackets(session, (SceUInt8 *)decrypted, decryptedSize, &session->videoIndex,
					&session->videoIndexWrite, &session->pcrIndex, &session->pcrIndexCount, 1);
				lsMutexLock(g_lsGlobals.mutex, 0);
			}
			if (!indexed && session->seekState == 0 && session->segmentDone &&
				(g_lsGlobals.flags & LS_FLAG_PTS_SWITCH) && stream->sessionBytes + decryptedSize <= stream->chunkBytes) {
				sceClibMemcpy_safe(stream->spareChunks[2] + stream->sessionBytes, decrypted, decryptedSize);
				stream->sessionBytes += decryptedSize;
			}
			if (session->abort)
				return LS_ERROR_ABORTED;
			result = session->fatalError;
			if (result != 0)
				return result;
			session->parseTime += sceKernelGetProcessTimeWide() - started;
			if (session->firstPts == LS_PTS_INVALID) {
				session->firstPts = session->packedAudio ? session->segmentFirstPts : session->segmentFirstVideoPts;
				if (g_lsGlobals.flags & LS_FLAG_PTS)
					lsReportEvent(LS_EVENT_FIRST_PTS, stream->player, stream, session);
			}
		}
		if (session->recording && session->seekState == 0) {
			const char *record;
			SceSize recordSize;

			if (!(session->flags & LS_SESSION_FLAG_UNALIGNED)) {
				record = data;
				recordSize = size;
			} else {
				record = decrypted;
				recordSize = decryptedSize;
			}
			lsSessionRecordBlock(session, record, recordSize);
		}
		if (recording && session->speed != 0 && session->segmentSize == 0)
			lsSessionWriteProgramTables(stream, session);
		if (session->seekState != 0) {
			SceSize kept = 0;
			char state;

			started = sceKernelGetProcessTimeWide();
			result = lsSessionSeekData(session, decrypted, decryptedSize, &kept);
			if (session->abort)
				return LS_ERROR_ABORTED;
			session->copyTime += sceKernelGetProcessTimeWide() - started;
			if (result == LS_ERROR_SWITCH_PENDING)
				return result;
			state = session->seekState;
			if (result == LS_ERROR_SEEK_SKIPPED) {
				if (state != 1) {
					session->segmentLength += decryptedSize;
					decryptedSize = 0;
				}
			} else {
				if (!session->loadPending) {
					session->segmentLength += decryptedSize - kept;
					decryptedSize = kept;
				}
				if (state == 0 && !session->loadPending) {
					SceSize bytes = stream->sessionBytes;

					stream->sessionBytes = 0;
					if (bytes != 0) {
						SceSize before = bytes;

						result = lsSessionDeliverKept(stream, session, &bytes);
						session->segmentSize += before - bytes;
						if (result != 0)
							return result;
						if (!timeshift)
							lsStreamBufferRewindSpan(stream);
					}
					hold = 0;
					session->segmentInfo.flags |= LS_SEGMENT_INFO_NEW;
				}
			}
		}
	}
	session->segmentLength += decryptedSize;
	if (hold) {
		result = 0;
		session->heldData = decrypted;
		session->heldSize = decryptedSize;
	} else {
		session->heldData = 0;
		session->heldSize = 0;
		result = lsSessionDeliverBlock(stream, session, decrypted, decryptedSize, recording, timeshift);
	}
	if (session->recordWritten == 0) {
		float rate = (float)(session->segmentPosition * 8 * 1000000 / session->decryptTime) / 1000.0f;

		if (stream->stats.rateMinimum == 0.0f || rate <= stream->stats.rateMinimum)
			stream->stats.rateMinimum = rate;
		if (rate >= stream->stats.rateMaximum)
			stream->stats.rateMaximum = rate;
		if (stream->stats.rateAverage != 0.0f)
			rate = (stream->stats.rateAverage + rate) * 0.5f;
		stream->stats.rateAverage = rate;
	}
	return result;
}

/*
 * Takes a block of plain segment data: indexes its packets (or converts packed audio), keeps a
 * copy while a PTS switch's old variant ends, records it, lets a running seek consume it, then
 * delivers what is left or holds it back for the switch.
 */
int lsSessionProcessData(LsSession *session, char *data, SceSize size)
{
	LsStream *stream = session->stream;
	char seekState = session->seekState;
	char packedAudio = session->packedAudio;
	char timeshift = (session->flags & LS_SESSION_FLAG_TIMESHIFT) != 0;
	char recording = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
	char hold = 0;
	SceUInt64 started;
	int result;

	if (g_lsGlobals.flags & LS_FLAG_PTS_SWITCH)
		hold = session->segmentDone && seekState == 0;
	if (!(recording || timeshift) && session->segmentDone && seekState == 0 && (g_lsGlobals.flags & LS_FLAG_PTS_SWITCH) &&
		session->segmentPosition > stream->chunkBytes) {
		session->segmentDone = 0;
		session->variantDone = 0;
		hold = 0;
	}
	if (seekState == 0 && session->segmentEnd == 0) {
		session->audioIndexCount = 0;
		session->previousIndexCount = 0;
		stream->sessionBytes = 0;
	}
	if (packedAudio || (session->recordOpen == 0 && (g_lsGlobals.flags & LS_FLAG_PTS))) {
		started = sceKernelGetProcessTimeWide();
		if (session->packedAudio) {
			char *converted = stream->spareChunks[1];
			SceSize convertedSize = 0;

			lsMutexUnlock(g_lsGlobals.mutex);
			result = lsSessionConvertPackedAudio(session, (const SceUInt8 *)data, size, (SceUInt8 *)converted,
				&convertedSize);
			lsMutexLock(g_lsGlobals.mutex, 0);
			if (result != 0) {
				session->info.decryptError = result;
				return result;
			}
			size = convertedSize;
			data = converted;
		} else {
			if (session->seekState) {
				lsMutexUnlock(g_lsGlobals.mutex);
				lsSessionIndexPackets(session, (SceUInt8 *)data, size, &session->videoIndex,
					&session->videoIndexWrite, &session->pcrIndex, &session->pcrIndexCount, 1);
			} else {
				lsMutexUnlock(g_lsGlobals.mutex);
				lsSessionIndexPackets(session, (SceUInt8 *)data, size, &session->audioIndex,
					&session->audioIndexCount, &session->previousIndex, &session->previousIndexCount, 0);
				lsSessionKeepSegmentState(session, timeshift);
			}
			lsMutexLock(g_lsGlobals.mutex, 0);
		}
		if (!(recording || timeshift) && session->seekState == 0 && session->segmentDone && (g_lsGlobals.flags & LS_FLAG_PTS_SWITCH) &&
			stream->sessionBytes + size <= stream->chunkBytes) {
			sceClibMemcpy_safe(stream->spareChunks[2] + stream->sessionBytes, data, size);
			stream->sessionBytes += size;
		}
		if (session->abort)
			return LS_ERROR_ABORTED;
		result = session->fatalError;
		if (result != 0)
			return result;
		session->parseTime += sceKernelGetProcessTimeWide() - started;
		if (session->firstPts == LS_PTS_INVALID) {
			session->firstPts = session->packedAudio ? session->segmentFirstPts : session->segmentFirstVideoPts;
			if (g_lsGlobals.flags & LS_FLAG_PTS)
				lsReportEvent(LS_EVENT_FIRST_PTS, stream->player, stream, session);
		}
	}
	if (session->recording && session->seekState == 0)
		lsSessionRecordBlock(session, data, size);
	if (recording && session->speed != 0 && session->segmentSize == 0)
		lsSessionWriteProgramTables(stream, session);
	if (session->seekState != 0) {
		SceSize kept = 0;
		SceUInt64 started = sceKernelGetProcessTimeWide();
		char state;

		result = lsSessionSeekData(session, data, size, &kept);
		if (session->abort)
			return LS_ERROR_ABORTED;
		session->copyTime += sceKernelGetProcessTimeWide() - started;
		if (result == LS_ERROR_SWITCH_PENDING)
			return result;
		state = session->seekState;
		if (result == LS_ERROR_SEEK_SKIPPED) {
			if (state != 1)
				size = 0;
		} else {
			if (!session->loadPending)
				size = kept;
			if (state == 0 && !session->loadPending) {
				SceSize bytes = stream->sessionBytes;

				stream->sessionBytes = 0;
				hold = 0;
				if (bytes != 0) {
					result = lsSessionDeliverKept(stream, session, &bytes);
					if (result != 0)
						return result;
					if (!timeshift)
						lsStreamBufferRewindSpan(stream);
				}
				session->segmentInfo.flags |= LS_SEGMENT_INFO_NEW;
			}
		}
	}
	if (hold) {
		session->heldData = data;
		session->heldSize = size;
		return 0;
	}
	session->heldData = 0;
	session->heldSize = 0;
	return lsSessionDeliverBlock(stream, session, data, size, recording, timeshift);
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
	session->audioPid = 0xFFFF;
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
__attribute__((noinline)) char lsSessionNextTrickSegment(LsStream *stream, LsSession *session)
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

/* The segment number moved up to the variant's first segment when it is before it. */
static inline SceUInt32 lsSessionFirstNumberFrom(const LsSession *session, SceUInt32 number)
{
	int first = session->variantFirstNumbers[session->variantIndex];

	if (first > 0 && number < (SceUInt32)first)
		number = first;
	return number;
}

/*
 * Gets the next segment's URL from the playlist and opens the segment, retrying, skipping
 * segments that keep failing and failing over to other variants. Returns 0 once a segment is
 * open or the session closes, LS_ERROR_END_OF_STREAM at the end of a finished playlist, or the
 * error that ends the session.
 */
int lsSessionOpenNextSegment(LsStream *stream, LsSession *session, char reload, char *done)
{
	SceUInt64 started;
	SceUInt64 limit;
	SceUInt32 sequence;
	char recording;
	int status;
	char *query;

	lsSessionCloseSegment(session, 0, 0);
	started = sceKernelGetProcessTimeWide();
	sequence = session->currentSequence;
	recording = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
	limit = (SceUInt64)-1;
	if (g_lsGlobals.targetDurationPercent != LS_INFINITE)
		limit = (SceUInt64)session->targetDuration * g_lsGlobals.targetDurationPercent * 1000 / 100;
	status = 0;
	query = 0;
	for (;;) {
		SceUInt32 waitMs;
		int openStatus;

		if (session->cacheEntry != 0 || session->handle != 0 || session->abort || stream->closing)
			return 0;
		waitMs = 0;
		if (!session->draining) {
			int updated;

			if (session->retryTimeouts == 0 || status != 0) {
				sceClibMemset(stream->readBuffer, 0, g_lsGlobals.readBufferSize);
				stream->urlLength = 0;
				status = lsSessionGetNextSegment(session, stream->readBuffer, g_lsGlobals.readBufferSize, reload,
					&waitMs);
				if (session->abort)
					return LS_ERROR_ABORTED;
				if (status == LS_M3U8_ERROR_END) {
					if (recording && session->speed != 0) {
						session->speed = 0;
						session->currentSequence = session->segmentNumber;
						lsReportEvent(LS_EVENT_TRICK_PLAY_END, stream->player, stream, session);
						stream->paused = 1;
						stream->stopped = 1;
					}
					if (session->speed == 0) {
						lsSessionClearCatchUp(session);
						*done = 1;
						session->paused = 1;
						lsReportEvent(LS_EVENT_PLAYLIST_END, stream->player, stream, session);
					}
					return LS_ERROR_END_OF_STREAM;
				}
				if (*done || status == 0) {
					session->reset = 0;
					started = sceKernelGetProcessTimeWide();
					reload = 0;
				} else {
					SceUInt64 now;
					char keyStalled = 0;
					char stalled = 0;
					char atEnd = 0;
					char timedOut = 0;
					SceUInt32 count = 1;

					session->retryErrors++;
					now = sceKernelGetProcessTimeWide();
					if (status == -7)
						keyStalled = lsSessionIsStalled(stream, session, now, g_lsGlobals.keyLifetimeUs,
							g_lsGlobals.keyLifetimeUs, 0);
					if (!session->live || status != LS_M3U8_ERROR_NOT_LOADED)
						stalled = lsSessionIsStalled(stream, session, now, g_lsGlobals.stallTimeoutUs,
							g_lsGlobals.stallTimeoutUs, 0);
					if (session->live && session->currentSequence >= session->variantNumbers[session->variantIndex])
						atEnd = 1;
					if (!recording) {
						char over = 0;

						if (g_lsGlobals.minimumSegments != 0 && (SceUInt32)session->retryErrors > g_lsGlobals.minimumSegments)
							over = 1;
						if (over && limit != (SceUInt64)-1 && now - started > limit + waitMs)
							timedOut = 1;
						count = lsSessionEnabledVariantCount(session, 0);
					}
					do {
						int error;
						char adapts;
						int failed;

						if (status == LS_M3U8_ERROR_NOT_LOADED && !stalled && !timedOut)
							break;
						session->recordFailed = 1;
						error = LS_ERROR_SESSION_RESET;
						if (status != LS_M3U8_ERROR_NOT_LOADED && status != LS_M3U8_ERROR_FAILED) {
							switch (status) {
							case LS_M3U8_ERROR_CANCELLED:
								error = LS_ERROR_PLAYLIST_CANCELLED;
								break;
							case -14:
								error = LS_ERROR_KEY_TIMEOUT;
								break;
							case LS_M3U8_ERROR_REFUSED:
								error = LS_ERROR_PLAYLIST_REFUSED;
								break;
							case -12:
								error = LS_ERROR_NO_MEMORY;
								break;
							case -11:
								error = LS_ERROR_TRANSFER_ABORTED;
								break;
							case -10:
								error = LS_ERROR_KEY_FAILED;
								break;
							case -7:
								error = LS_ERROR_HOOK_NOT_FOUND_URL;
								break;
							case LS_M3U8_ERROR_NOT_FOUND:
								error = LS_ERROR_PLAYLIST_NOT_FOUND;
								break;
							}
							if (session->fatalError == 0 && error == LS_ERROR_NO_MEMORY)
								session->fatalError = error;
							error = lsReportError(error, stream->player, stream, session);
							if (session->abort)
								return LS_ERROR_ABORTED;
							if (status != LS_M3U8_ERROR_MEMORY && !stalled && !keyStalled &&
								(stream->requestedBandwidth != 0 || stream->requestedVariant != -1)) {
								status = LS_M3U8_ERROR_NOT_LOADED;
								break;
							}
							if (error == 0 && status != LS_M3U8_ERROR_MEMORY) {
								session->retries = 0;
								session->retryErrors = 0;
								session->retryTimeouts = 0;
								started = sceKernelGetProcessTimeWide();
								status = 0;
								break;
							}
						}
						if (status == LS_M3U8_ERROR_MEMORY || keyStalled || stalled) {
							int fatal = session->fatalError;

							if (fatal == 0) {
								if (status == LS_M3U8_ERROR_MEMORY)
									fatal = LS_ERROR_NO_MEMORY;
								else
									fatal = LS_ERROR_NO_PLAYABLE_VARIANT;
								session->fatalError = fatal;
							}
							return fatal;
						}
						if (!timedOut && status != LS_M3U8_ERROR_FAILED && status != LS_M3U8_ERROR_NOT_FOUND &&
							status != -10 && status != -11 && status != LS_M3U8_ERROR_REFUSED && status != -14 &&
							status != LS_M3U8_ERROR_CANCELLED)
							break;
						if (status == -14)
							stream->stats.timeouts++;
						if (timedOut)
							stream->stats.retries++;
						adapts = lsSessionAdaptsBandwidth(session);
						if (count <= 1 || !adapts) {
							session->retries++;
							if (!adapts || (SceUInt32)session->retries <= g_lsGlobals.switchDownLimit) {
								if (atEnd ? status != LS_M3U8_ERROR_NOT_LOADED : !timedOut) {
									stream->stats.deliveryErrors++;
									lsReportError(LS_ERROR_SEGMENT_SKIPPED, stream->player, stream, session);
									if (session->abort)
										return LS_ERROR_ABORTED;
									session->currentSequence++;
									session->currentSequence = lsSessionFirstNumberFrom(session,
										session->currentSequence);
									session->deliveredPosition = 0;
									session->draining = 0;
									session->retryTimeouts = 0;
									started = sceKernelGetProcessTimeWide();
									reload = 0;
								}
								break;
							}
						}
						session->deliveredPosition = 0;
						session->draining = 0;
						if (!timedOut)
							lsSessionDisableFailingVariant(session, -1);
						failed = 0;
						if (count != 0) {
							failed = lsSessionFailOver(session, error);
							if (session->abort)
								return LS_ERROR_ABORTED;
							sequence = lsSessionFirstNumberFrom(session, sequence);
							session->currentSequence = sequence;
							session->retryErrors = 0;
							session->retryTimeouts = 0;
							started = sceKernelGetProcessTimeWide();
							session->retries = 0;
							status = 0;
							reload = 0;
						}
						if (count == 0 || failed != 0) {
							if (lsSessionIsStalled(stream, session, sceKernelGetProcessTimeWide(),
								g_lsGlobals.stallTimeoutUs, g_lsGlobals.stallTimeoutUs, 0)) {
								if (session->fatalError == 0)
									session->fatalError = LS_ERROR_NO_PLAYABLE_VARIANT;
								return LS_ERROR_NO_PLAYABLE_VARIANT;
							}
							sequence = lsSessionFirstNumberFrom(session, sequence);
							session->currentSequence = sequence;
							session->retryTimeouts = 0;
							started = sceKernelGetProcessTimeWide();
							status = 0;
						}
					} while (0);
					if (status != 0) {
						SceUInt32 delay;

						session->reset = 1;
						if (stream->bufferedBytes == 0 && stream->notEmptyWaiting)
							lsSemaSignal(stream->notEmptySema);
						delay = g_lsGlobals.reloadDelayUs;
						if (recording)
							delay = 400000;
						else if (status == LS_M3U8_ERROR_NOT_LOADED && session->live && waitMs > delay)
							delay = 2000000;
						if (lsSleepUnlessAborted((const SceUInt8 *)&session->abort, delay, 100000) != 0)
							return LS_ERROR_ABORTED;
					}
					continue;
				}
			}
			if (*done)
				return 0;
			query = sceClibStrchr(stream->readBuffer, '?');
			if (query == 0) {
				query = sceClibStrchr(stream->readBuffer, '&');
				if (query == 0)
					stream->urlLength = lsUtilStrlen(stream->readBuffer);
			}
			updated = lsSessionUpdateDuration(session, 1);
			if (session->abort)
				return LS_ERROR_ABORTED;
			if (updated != 0) {
				sequence = lsSessionFirstNumberFrom(session, sequence);
				session->currentSequence = sequence;
				session->retryErrors = 0;
				session->retryTimeouts = 0;
				started = sceKernelGetProcessTimeWide();
				session->retries = 0;
				status = 0;
				continue;
			}
			if (limit != (SceUInt64)-1 && session->segmentDuration != 0)
				limit = (SceUInt64)session->segmentDuration * g_lsGlobals.targetDurationPercent * 1000 / 100;
		} else {
			session->info.retryWaits++;
		}
		if (query == 0) {
			const char *append = session->queries[LS_SESSION_QUERY_SEGMENT];
			SceSize length = session->queryLengths[LS_SESSION_QUERY_SEGMENT];

			if (append == 0 && (session->flags & LS_SESSION_FLAG_LOCAL)) {
				append = session->queries[LS_SESSION_QUERY_PLAYLIST];
				length = session->queryLengths[LS_SESSION_QUERY_PLAYLIST];
				if (append == 0 && (session->flags & LS_SESSION_FLAG_QUERY_PLAYLIST)) {
					append = session->queries[LS_SESSION_QUERY_SHARED];
					length = session->queryLengths[LS_SESSION_QUERY_SHARED];
				}
			}
			if (append != 0) {
				if (stream->urlLength + length + 1 > g_lsGlobals.readBufferSize) {
					session->fatalError = LS_ERROR_REFUSED;
					return LS_ERROR_REFUSED;
				}
				sceClibMemcpy_safe(stream->readBuffer + stream->urlLength, append, length);
			}
		}
		openStatus = lsSessionOpenSegment(session, stream->readBuffer);
		if (session->abort)
			return LS_ERROR_ABORTED;
		if (openStatus == LS_ERROR_HOOK_NOT_ACCEPTABLE && session->segmentPosition - session->recordWritten > 0) {
			if (session->segmentPosition >= session->recordWritten)
				session->segmentPosition -= session->recordWritten;
			else
				session->segmentPosition = 0;
			session->recordWritten = 0;
		} else if (openStatus != 0) {
			char hard;
			char over;
			char late;
			char timedOut;
			SceUInt64 now;
			SceUInt32 count;
			char adapts;
			int failed;

			if (session->fatalError != 0)
				return session->fatalError;
			do {
				if (openStatus == LS_ERROR_NO_PLAYLIST) {
					session->retryTimeouts = 1;
					break;
				}
				session->retryTimeouts++;
				hard = 0;
				if (openStatus == LS_ERROR_EMPTY_SEGMENT || openStatus == LS_ERROR_HOOK_NOT_FOUND_URL ||
					openStatus == LS_ERROR_NO_MEMORY || openStatus == LS_ERROR_HOOK_NOT_ACCEPTABLE ||
					openStatus == LS_ERROR_NOT_RECORDED || openStatus == LS_ERROR_REFUSED ||
					openStatus == LS_ERROR_HOOK_FALLBACK)
					hard = 1;
				if (openStatus != LS_ERROR_NOT_RECORDED || session->speed == 0) {
					session->recordFailed = 1;
					if (hard) {
						int reported = lsReportError(openStatus, stream->player, stream, session);

						if (session->abort)
							return LS_ERROR_ABORTED;
						if (openStatus != LS_ERROR_NO_MEMORY && openStatus != LS_ERROR_HOOK_FALLBACK && reported == 0)
							openStatus = 0;
					}
				}
				now = sceKernelGetProcessTimeWide();
				over = 1;
				late = 0;
				timedOut = 0;
				if (!hard) {
					over = 0;
					if (g_lsGlobals.minimumSegments != 0 &&
						(SceUInt32)session->retryTimeouts > g_lsGlobals.minimumSegments)
						over = 1;
					late = 0;
					if (g_lsGlobals.bufferPercent != 0 &&
						(SceUInt32)session->retryTimeouts >= g_lsGlobals.bufferPercent)
						late = 1;
					if (over && !late && limit != (SceUInt64)-1 && now - started > limit)
						late = 1;
					timedOut = late;
				}
				if (openStatus == 0)
					break;
				{
					char keyStalled = 0;
					char stalled;

					if (openStatus == LS_ERROR_HOOK_NOT_FOUND_URL)
						keyStalled = lsSessionIsStalled(stream, session, now, g_lsGlobals.keyLifetimeUs,
							g_lsGlobals.keyLifetimeUs, 0);
					stalled = lsSessionIsStalled(stream, session, now, g_lsGlobals.stallTimeoutUs,
						g_lsGlobals.stallTimeoutUs, 0);
					if (openStatus == LS_ERROR_NO_MEMORY || stalled || keyStalled) {
						int fatal = session->fatalError;

						if (fatal == 0) {
							if (openStatus == LS_ERROR_NO_MEMORY)
								fatal = LS_ERROR_NO_MEMORY;
							else
								fatal = LS_ERROR_NO_PLAYABLE_VARIANT;
							session->fatalError = fatal;
						}
						return fatal;
					}
				}
				if (!hard && (stream->requestedBandwidth != 0 || stream->requestedVariant != -1)) {
					if (!over) {
						openStatus = LS_ERROR_HOOK_FORBIDDEN;
						timedOut = 0;
					} else if (!session->live &&
						session->segmentNumber >= session->variantLastNumbers[session->variantIndex] && late) {
						session->fatalError = LS_ERROR_NO_PLAYABLE_VARIANT;
						return LS_ERROR_NO_PLAYABLE_VARIANT;
					}
				}
				if ((timedOut | hard) == 0)
					break;
				if (openStatus == LS_ERROR_REFUSED)
					stream->stats.timeouts++;
				if (timedOut)
					stream->stats.retries++;
				count = lsSessionEnabledVariantCount(session, 0);
				adapts = lsSessionAdaptsBandwidth(session);
				if (openStatus == LS_ERROR_HOOK_NOT_ACCEPTABLE || count <= 1 || !adapts) {
					if (!recording && over && openStatus != LS_ERROR_HOOK_NOT_ACCEPTABLE && !session->live &&
						session->segmentNumber >= session->variantLastNumbers[session->variantIndex] && late) {
						session->fatalError = LS_ERROR_NO_PLAYABLE_VARIANT;
						return LS_ERROR_NO_PLAYABLE_VARIANT;
					}
					session->deliveredPosition = 0;
					session->draining = 0;
					session->retryErrors = 0;
					session->retryTimeouts = 0;
					started = sceKernelGetProcessTimeWide();
					session->retries++;
					if (!adapts || (SceUInt32)session->retries <= g_lsGlobals.switchDownLimit) {
						if (session->speed != 0) {
							if (lsSessionNextTrickSegment(stream, session))
								return LS_ERROR_NOT_FOUND;
						} else {
							stream->stats.deliveryErrors++;
							lsReportError(LS_ERROR_SEGMENT_SKIPPED, stream->player, stream, session);
							if (session->abort)
								return LS_ERROR_ABORTED;
							if (session->seekState)
								lsSessionCancelSeek(session, 0);
							session->currentSequence = session->segmentNumber + 1;
						}
						break;
					}
				}
				if (!timedOut)
					lsSessionDisableFailingVariant(session, -1);
				failed = 0;
				if (count != 0) {
					failed = lsSessionFailOver(session, openStatus);
					if (session->abort)
						return LS_ERROR_ABORTED;
					sequence = lsSessionFirstNumberFrom(session, sequence);
					session->currentSequence = sequence;
					session->retries = 0;
					session->retryErrors = 0;
					session->retryTimeouts = 0;
					started = sceKernelGetProcessTimeWide();
					reload = 0;
				}
				if (count == 0 || failed != 0) {
					SceUInt32 first;
					int unchanged;

					if (lsSessionIsStalled(stream, session, sceKernelGetProcessTimeWide(), g_lsGlobals.stallTimeoutUs,
						g_lsGlobals.stallTimeoutUs, 0)) {
						if (session->fatalError == 0)
							session->fatalError = LS_ERROR_NO_PLAYABLE_VARIANT;
						return session->fatalError;
					}
					first = lsSessionFirstNumberFrom(session, sequence);
					unchanged = 1;
					if (first != sequence) {
						unchanged = 0;
						session->currentSequence = first;
						sequence = first;
					}
					session->retryTimeouts = unchanged;
					session->retries = 0;
					started = sceKernelGetProcessTimeWide();
					status = 0;
				}
			} while (0);
			if (session->retryTimeouts != 0) {
				if (session->switchedUp && (SceUInt32)session->retryTimeouts >= g_lsGlobals.minimumSegments) {
					session->retryTimeouts = 0;
					sequence = lsSessionFirstNumberFrom(session, sequence);
					session->currentSequence = sequence;
					session->seekOriginSequence = sequence;
					lsSessionCancelSeek(session, 1);
				} else {
					session->info.retryWaits++;
					if (lsSleepUnlessAborted((const SceUInt8 *)&session->abort, g_lsGlobals.reloadDelayUs, 100000) != 0)
						return LS_ERROR_ABORTED;
				}
			}
			continue;
		}
		{
			SceUInt8 local = stream->local;
			SceUInt64 position;

			session->retries = 0;
			position = session->segmentPosition;
			if (local == 1) {
				session->packedAudio = 1;
				session->metadataSent = 0;
				if (session->audioStatus.error != 0) {
					session->audioConverter.state = LS_PACKED_AUDIO_STATE_TIMESTAMP;
				} else {
					session->audioConverter.state = LS_PACKED_AUDIO_STATE_START;
					session->audioStatus.error = 0;
					session->audioStatus.privLeft = LS_PRIV_COMPARE_SIZE;
					session->audioStatus.skip = 0;
				}
			} else {
				session->packedAudio = 0;
				session->metadataSent = 0;
				if (position % LS_TS_PACKET_SIZE != 0)
					session->indexSkipped = LS_TS_PACKET_SIZE - position % LS_TS_PACKET_SIZE;
			}
			stream->waitTime += position;
		}
	}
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

/*
 * Maps a failed segment read to the error lsReportError reports: what the read failed with when
 * the application knows it, else a generic transport error.
 */
static inline int lsSessionReadErrorReported(int error)
{
	switch (error) {
	case LS_ERROR_HOOK_FORBIDDEN:
	case LS_ERROR_HOOK_UNAUTHORIZED:
	case LS_ERROR_EMPTY_SEGMENT:
	case LS_ERROR_SEGMENT_FAILED:
	case LS_ERROR_SEGMENT_RETRY:
	case LS_ERROR_SEGMENT_SHORT:
		return error;
	case LS_ERROR_HOOK_BAD_STATUS:
		return LS_ERROR_SEGMENT_RETRY;
	default:
		return LS_ERROR_SEGMENT_FAILED;
	}
}

/*
 * The session thread's segment loop: opens each segment, reads it in blocks, hands the blocks to
 * lsSessionProcessData (or lsSessionProcessEncrypted), retries, skips or fails over on errors,
 * switches down when the read falls behind and keeps the session's statistics, until the end of
 * the stream, an abort or a fatal error.
 */
int lsSessionPlay(LsStream *stream, LsSession *session)
{
	char done = 0;
	char whole;
	char *buffer = 0;
	SceUInt32 readSize = 0;
	SceUInt32 got;
	SceUInt32 variant;
	int error;
	char switchDown;
	SceUInt64 now;
	SceUInt32 remaining;
	SceUInt32 filled;
	SceUInt64 timeout;
	SceUInt32 variants;
	char skipSegment;
	char failover;
	char retry;
	char slow;
	char *writePointer;
	char failedOnce;
	char timeshift;
	char recording;
	char first;
	SceUInt32 blockSize = LS_TS_PACKET_SIZE;
	SceUInt32 alignSize = LS_TS_PACKET_SIZE;
	SceUInt64 elapsed;
	int result;

	session->retries = 0;
	stream->startPosition = 0;
	stream->waitTime = 0;
	session->switchSegment = -2;
	lsSessionResetDemux(session, 1);
	now = sceKernelGetProcessTimeWide();
	session->loopTime = now;
	session->switchTime = now;
	timeout = (SceUInt64)-1;
	if (g_lsGlobals.targetDurationPercent != (SceUInt32)-1)
		timeout = (SceUInt64)session->targetDuration * g_lsGlobals.targetDurationPercent * 1000 / 100;
	timeshift = (session->flags & LS_SESSION_FLAG_TIMESHIFT) != 0;
	recording = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
	filled = 0;
	first = 1;
	remaining = 0;
	writePointer = 0;
	failedOnce = 0;
	for (;;) {
		char draining;

		if (session->abort || session->fatalError != 0)
			break;
		if (done) {
			if ((session->flags & LS_SESSION_FLAG_TIMESHIFT) || stream->session->streamNext != 0 ||
				stream->bufferedBytes == 0)
				break;
			lsStreamBufferWaitSpace(stream, session, 5000);
			continue;
		}
		if (stream->paused) {
			SceUInt64 started = sceKernelGetProcessTimeWide();

			while (stream->paused && !session->abort) {
				lsMutexUnlock(g_lsGlobals.mutex);
				lsSemaWait(stream->queueSema, 500);
				lsMutexLock(g_lsGlobals.mutex, 0);
			}
			session->deliverTime += sceKernelGetProcessTimeWide() - started;
			continue;
		}
		if (session->recordWritten == 0 || (session->handle == 0 && session->cacheEntry == 0)) {
			SceUInt64 recordTime = session->recordTime;
			SceUInt64 callbackTime = session->callbackTime;
			SceUInt64 started = sceKernelGetProcessTimeWide();
			int number;
			char resync;
			SceUInt64 size;
			SceInt64 pts;
			char packed;
			SceUInt32 bandwidth;
			char read;
			SceUInt32 keySize;
			char switching;
			SceUInt32 flags;
			SceUInt32 bitrate;
			SceUInt64 position;

			if (!session->draining) {
				if (!(session->flags & LS_SESSION_FLAG_TIMESHIFT) && session->seekState == 0)
					lsStreamBufferRewindSpan(stream);
				session->receiveTime = 0;
				session->segmentBytes = 0;
				session->lastReadRate = 0;
				session->retryErrors = 0;
				session->retryTimeouts = 0;
				lsSessionInfoInit(&session->info);
				session->recordFailed = 0;
			}
			result = lsSessionOpenNextSegment(stream, session, first, &done);
			session->stallTime += sceKernelGetProcessTimeWide() - started - (session->recordTime - recordTime) -
				(session->callbackTime - callbackTime);
			if (done || session->abort || result != 0)
				continue;
			lsSessionResetDemux(session, 0);
			lsReportEvent(LS_EVENT_SESSION_START, stream->player, stream, session);
			number = session->segmentNumber;
			session->segmentInfo.sequence = session->segmentSequence;
			session->segmentInfo.number = number;
			resync = session->resyncPending;
			size = session->segmentSize;
			pts = session->previousLastVideoPts;
			packed = session->packedAudio;
			bandwidth = session->variantBandwidth;
			read = session->segmentRead;
			keySize = session->keySize;
			switching = session->switching;
			if (number == 0 || session->repositioned || resync) {
				switching = 1;
				session->switching = 1;
			}
			flags = switching && size == 0 ? LS_SEGMENT_INFO_NEW : 0;
			session->segmentInfo.flags = flags;
			if (keySize != 0) {
				flags |= LS_SEGMENT_INFO_KEYED;
				session->segmentInfo.flags = flags;
			}
			session->segmentInfo.pts = pts;
			if (resync) {
				flags |= LS_SEGMENT_INFO_LOCAL;
				session->segmentInfo.flags = flags;
			}
			if (packed) {
				flags |= LS_SEGMENT_INFO_SEEK;
				session->segmentInfo.flags = flags;
			}
			if (size == 0) {
				flags |= LS_SEGMENT_INFO_NO_PTS;
				session->segmentInfo.flags = flags;
			}
			bitrate = bandwidth;
			if (!read && (position = session->segmentPosition) != 0) {
				bitrate = position * 8 / session->segmentDuration;
				session->segmentInfo.flags = flags | LS_SEGMENT_INFO_BITRATE;
			}
			session->segmentInfo.bandwidth = bandwidth;
			session->segmentInfo.bitrate = bitrate;
			first = 0;
			if (stream->paused)
				continue;
			draining = session->draining;
			blockSize = LS_TS_PACKET_SIZE;
			alignSize = LS_TS_PACKET_SIZE;
			if (keySize != 0) {
				blockSize = keySize;
				alignSize = keySize * LS_TS_PACKET_SIZE;
			}
		} else if (recording && session->speed != 0) {
			if (session->draining) {
				lsSessionSeekSegment(session, session->deliveredPosition);
				if (session->abort || session->fatalError != 0)
					break;
				session->deliveredPosition = 0;
				session->draining = 0;
			}
			draining = 0;
		} else
			draining = session->draining;
		if (draining && remaining != 0) {
			if (session->recordWritten == 0)
				remaining = 0;
		} else {
			whole = 0;
			readSize = lsSessionReadSize(stream, session, &whole);
			if (session->abort || session->fatalError != 0)
				continue;
			lsSessionAlignReadSize(stream, session, &readSize, &buffer);
			remaining = readSize;
			writePointer = buffer;
			filled = 0;
		}
		error = 0;
		if (remaining != 0) {
			switchDown = 0;
			do {
				SceUInt32 size;
				int fatal;
				SceUInt32 written;

				got = 0;
				if (error == LS_ERROR_HOOK_UNAUTHORIZED)
					session->info.stalls++;
				size = remaining;
				if (!recording && size > LS_SESSION_READ_MAX)
					size = LS_SESSION_READ_MAX;
				error = lsSessionReadSegment(session, writePointer, size, &got);
				if (session->abort)
					break;
				if (got != 0)
					session->switchTime = sceKernelGetProcessTimeWide();
				if (error != LS_ERROR_SEGMENT_SHORT) {
					fatal = session->fatalError;
					if (error != 0)
						session->recordFailed = 1;
					if (error == LS_ERROR_HOOK_NOT_FOUND_URL || error == LS_ERROR_NOT_RECORDED ||
						error == LS_ERROR_NO_MEMORY) {
						int reported;

						if (fatal == 0 && error == LS_ERROR_NO_MEMORY)
							session->fatalError = LS_ERROR_NO_MEMORY;
						reported = lsReportError(error, session->stream->player, stream, session);
						if (session->abort)
							break;
						fatal = session->fatalError;
						if (error != LS_ERROR_NO_MEMORY && reported == 0) {
							error = LS_ERROR_HOOK_FORBIDDEN;
							failedOnce = 1;
						}
					}
					if (fatal != 0)
						break;
					if (stream->paused) {
						SceUInt64 started = sceKernelGetProcessTimeWide();
						int index;
						int number;
						int next;

						while (stream->paused && !session->abort) {
							lsMutexUnlock(g_lsGlobals.mutex);
							lsSemaWait(stream->queueSema, 500);
							lsMutexLock(g_lsGlobals.mutex, 0);
						}
						session->deliverTime += sceKernelGetProcessTimeWide() - started;
						if (session->abort)
							break;
						index = session->variantIndex;
						number = session->segmentNumber;
						next = number;
						if (session->variantFirstNumbers[index] > 0 && number < session->variantFirstNumbers[index])
							next = session->variantFirstNumbers[index];
						if (next != number) {
							session->currentSequence = next;
							got = 0;
							failedOnce = 0;
							error = LS_ERROR_HOOK_FORBIDDEN;
							remaining = 0;
							filled = 0;
						}
						now = sceKernelGetProcessTimeWide();
						session->loopTime = now;
						if (!stream->stalled)
							session->switchTime = now;
					}
					if (session->cacheEntry == 0) {
						stream->measuredBandwidth = lsSessionTransferRate(session);
						now = sceKernelGetProcessTimeWide();
						written = session->recordWritten;
						if (error == 0 || error == LS_ERROR_HOOK_UNAUTHORIZED || error == LS_ERROR_HOOK_FORBIDDEN ||
							error == LS_ERROR_HOOK_BAD_STATUS || error == LS_ERROR_SEGMENT_RETRY) {
							if (session->segmentSize != 0 || stream->requestedBandwidth != 0 ||
								stream->requestedVariant != -1 || session->catchingUp || written <= LS_TS_PACKET_SIZE) {
								if (error != LS_ERROR_HOOK_FORBIDDEN)
									error = 0;
							} else {
								elapsed = lsSessionReadTime(session);
								if (100 * session->recordWritten / session->segmentPosition > 50 && timeout != (SceUInt64)-1 &&
									timeout != 0 && timeout < elapsed && error == 0)
									error = LS_ERROR_HOOK_BAD_STATUS;
								if (error == LS_ERROR_SEGMENT_RETRY || error == LS_ERROR_HOOK_BAD_STATUS) {
									SceUInt32 count = lsSessionEnabledVariantCount(session, 0);
									char adapts = lsSessionAdaptsBandwidth(session);

									if (count <= 1 || (switchDown = 1, !adapts)) {
										error = 0;
										switchDown = 0;
									}
								} else if (!stream->stalled && session->seekState <= 2 &&
									(float)stream->measuredBandwidth < (float)session->variantBandwidth * 0.6f &&
									stream->deliverDeadline != 0 && elapsed > 1000 * session->segmentDuration)
									switchDown = lsStreamReadMissesDeadline(stream, session, session->variantBandwidth,
										session->segmentDuration, session->recordWritten, now, 1.0f);
							}
						}
					}
				}
				if (got != 0) {
					filled += got;
					remaining -= got;
					writePointer += got;
				}
				if (session->cacheEntry != 0) {
					if (error == LS_ERROR_HOOK_UNAUTHORIZED &&
						lsSleepUnlessAborted((const SceUInt8 *)&session->abort, 100000, 100000) != 0)
						break;
					if (remaining == 0)
						error = 0;
					else if ((got | error) == 0) {
						if (lsSleepUnlessAborted((const SceUInt8 *)&session->abort, 100000, 100000) != 0)
							break;
						elapsed = lsSessionReadTime(session);
						if (timeout != (SceUInt64)-1 && elapsed > timeout)
							error = LS_ERROR_HOOK_FORBIDDEN;
					}
				} else {
					if (switchDown) {
						SceUInt32 index = session->variantIndex;

						if (index != 0 && session->switchVariant != 0 && !session->catchingUp) {
							SceUInt32 bandwidth;
							SceUInt32 below;

							if (stream->measuredBandwidth >= session->variantBandwidth)
								lsSessionVariantBandwidth(session, index - 1);
							bandwidth = lsStreamClampBandwidth(stream, stream->measuredBandwidth);
							variant = 0;
							below = lsSessionFindVariantBelow(session, bandwidth, &variant);
							if (below < session->variantBandwidth && variant < (SceUInt32)session->switchVariant) {
								int sequence = session->currentSequence;
								char seek;

								session->currentSequence = session->segmentNumber;
								if ((g_lsGlobals.flags & LS_FLAG_SPLIT_FAILOVER) ||
									(session->flags & LS_SESSION_FLAG_SPLIT_CATCH_UP))
									seek = 0;
								else
									seek = session->variantDone;
								lsSessionCloseSegment(session, 1, 0);
								error = lsSessionAdaptVariant(session, below, 0, 0, seek);
								if (error != 0)
									session->currentSequence = sequence;
								else {
									got = 0;
									session->catchingUp = 1;
									remaining = 0;
									failedOnce = 0;
									filled = 0;
								}
							}
						}
					}
					if (error == LS_ERROR_HOOK_UNAUTHORIZED || error == LS_ERROR_HOOK_BAD_STATUS ||
						error == LS_ERROR_SEGMENT_RETRY) {
						if (filled != 0) {
							if (remaining == 0)
								error = 0;
						} else {
							elapsed = lsSessionReadTime(session);
							if (timeout != (SceUInt64)-1 && elapsed > timeout)
								error = LS_ERROR_HOOK_FORBIDDEN;
						}
					}
					switchDown = 0;
				}
				if (error == LS_ERROR_SEGMENT_SHORT || session->recordWritten == 0) {
					error = 0;
					remaining = 0;
				}
			} while (!session->abort && (error == LS_ERROR_HOOK_UNAUTHORIZED || (error == 0 && remaining != 0)));
			if (session->abort || session->fatalError != 0)
				break;
		}
		variants = 0;
		skipSegment = 0;
		failover = 0;
		retry = 0;
		slow = 0;
		if (error != 0 && session->recordWritten < blockSize)
			error = 0;
		if (error != 0) {
			session->recordFailed = 1;
			if (session->cacheEntry != 0) {
				if (!recording) {
					lsCacheCloseUnlocked(g_lsGlobals.cache, &session->cacheEntry);
					session->cacheEntry = 0;
					session->segmentOpen = 0;
					lsSessionRemoveRecorded(session, stream->readBuffer, session->segmentNumber);
				}
				retry = 1;
			} else {
				int reported = lsReportError(lsSessionReadErrorReported(error), stream->player, stream, session);
				char stalledNotFound;
				char stalled;

				if (session->abort)
					break;
				if (error == LS_ERROR_HOOK_BAD_STATUS || error == LS_ERROR_SEGMENT_RETRY)
					error = LS_ERROR_HOOK_FORBIDDEN;
				if (error != LS_ERROR_NO_MEMORY && reported == 0) {
					error = LS_ERROR_HOOK_FORBIDDEN;
					failedOnce = 1;
				} else if (error == LS_ERROR_HOOK_NOT_FOUND_URL && failedOnce)
					error = LS_ERROR_HOOK_FORBIDDEN;
				now = sceKernelGetProcessTimeWide();
				stalledNotFound = 0;
				if (error == LS_ERROR_HOOK_NOT_FOUND_URL)
					stalledNotFound = lsSessionIsStalled(stream, session, now, g_lsGlobals.keyLifetimeUs,
						g_lsGlobals.keyLifetimeUs, 1);
				stalled = lsSessionIsStalled(stream, session, now, g_lsGlobals.stallTimeoutUs, g_lsGlobals.stallTimeoutUs, 1);
				if (error == LS_ERROR_NO_MEMORY || stalledNotFound || stalled) {
					if (session->fatalError == 0) {
						session->fatalError = error == LS_ERROR_NO_MEMORY ? LS_ERROR_NO_MEMORY : LS_ERROR_NO_PLAYABLE_VARIANT;
						lsReportError(error, session->stream->player, stream, session);
					}
					break;
				}
				if (lsSessionIsLowestVariant(session)) {
					elapsed = lsSessionReadTime(session);
					slow = timeout != (SceUInt64)-1 && elapsed > timeout;
				}
				if (error == LS_ERROR_NOT_RECORDED || error == LS_ERROR_EMPTY_SEGMENT || error == LS_ERROR_SEGMENT_SHORT ||
					(slow && !failedOnce)) {
					char adapts;

					if (slow)
						stream->stats.retries++;
					variants = lsSessionEnabledVariantCount(session, 0);
					adapts = lsSessionAdaptsBandwidth(session);
					if (stream->requestedBandwidth == 0 && stream->requestedVariant == -1) {
						if (variants != 0 && adapts)
							failover = 1;
						else {
							session->retries++;
							skipSegment = 1;
							if (adapts && session->retries > g_lsGlobals.switchDownLimit) {
								skipSegment = 0;
								failover = 1;
							}
						}
						retry = 0;
						if (!failover) {
							int index = session->variantIndex;

							lsSessionCancelSeek(session, 0);
							if (index != session->variantIndex) {
								error = 0;
								skipSegment = 0;
								filled = 0;
								remaining = 0;
							}
						}
					} else {
						error = LS_ERROR_HOOK_FORBIDDEN;
						retry = 1;
						slow = 0;
					}
				} else {
					error = LS_ERROR_HOOK_FORBIDDEN;
					retry = 1;
					variants = 0;
				}
			}
		}
		{
			SceUInt32 written = session->recordWritten;
			SceUInt64 sizeBefore = session->segmentSize;
			SceUInt32 keySize = session->keySize;
			SceUInt32 minimum;

			if (retry && !failover && !skipSegment) {
				SceUInt32 partial = filled % alignSize;

				filled -= partial;
				writePointer -= partial;
				written += partial;
				session->recordWritten = written;
				remaining += partial;
			}
			minimum = LS_TS_PACKET_SIZE;
			if (keySize != 0)
				minimum = (keySize + LS_TS_PACKET_SIZE - 1) / keySize * keySize;
			if (filled == readSize || failover || skipSegment || (filled != 0 && retry && timeshift) || written < minimum) {
				char reset = 0;

				if (written < minimum) {
					written = 0;
					session->recordWritten = 0;
					retry = 0;
					reset = 1;
				}
				if (blockSize < filled) {
					SceUInt32 partial = filled % blockSize;

					filled -= partial;
					if (!reset)
						session->recordWritten = written + partial;
				}
				session->deliveredPosition = 0;
				result = 0;
				session->draining = 0;
				if (minimum <= filled) {
					if (keySize != 0)
						result = lsSessionProcessEncrypted(session, buffer, filled);
					else
						result = lsSessionProcessData(session, buffer, filled);
				}
				if (session->abort || session->fatalError != 0)
					break;
				if (result != 0) {
					if (result != LS_ERROR_SWITCH_PENDING)
						session->recordFailed = 1;
				} else {
					if (!stream->stalled)
						session->switchTime = sceKernelGetProcessTimeWide();
					session->resyncPending = 0;
				}
				remaining = 0;
				if (!failover && !skipSegment) {
					if (result == LS_ERROR_NO_AUDIO_FRAME || result == LS_ERROR_DECRYPT || result == LS_ERROR_NO_MEMORY) {
						char adapts;
						int retries;

						lsReportError(result, stream->player, stream, session);
						if (session->abort)
							break;
						now = sceKernelGetProcessTimeWide();
						if (result == LS_ERROR_NO_MEMORY) {
							if (session->fatalError == 0) {
								session->fatalError = result;
								lsReportError(error, session->stream->player, stream, session);
							}
							break;
						}
						variants = lsSessionEnabledVariantCount(session, 0);
						adapts = lsSessionAdaptsBandwidth(session);
						retries = session->retries;
						error = result;
						if (variants > 1 && adapts)
							failover = 1;
						else {
							retries++;
							skipSegment = 1;
							session->retries = retries;
							if (adapts && retries > (int)g_lsGlobals.switchDownLimit)
								failover = 1;
						}
						retry = 0;
					}
					if (session->abort || session->fatalError != 0)
						break;
					if (result == LS_ERROR_SWITCH_PENDING)
						error = LS_ERROR_SWITCH_PENDING;
					if (error == 0 && recording && session->speed != 0) {
						int speed = session->speed;
						SceUInt32 left = session->trickSize;

						session->trickSize = left - filled;
						if (left == filled) {
							SceUInt64 position;

							session->trickSize = 0;
							if (speed > 0)
								position = lsRecordIndexFindAfter(session->recordIndex, session->trickPts,
									&session->trickPts, &session->trickSize);
							else
								position = lsRecordIndexFindBefore(session->recordIndex, session->trickPts,
									&session->trickPts, &session->trickSize);
							session->trickPosition = position;
							if (position > session->segmentPosition - LS_TS_PACKET_SIZE) {
								position = 0;
								session->trickPosition = 0;
							}
							session->deliveredPosition = position;
							session->draining = 1;
							if (session->trickSize == 0)
								lsSessionNextTrickSegment(stream, session);
						}
					}
				}
			}
			if (session->catchingUp && (sizeBefore != session->segmentSize || filled != 0))
				session->catchingUp = 0;
		}
		{
			float peak = stream->stats.bufferPeakPercent;
			float average = stream->stats.bufferAveragePercent;
			float percent = (float)stream->bufferedBytes / (float)stream->bufferSize * 100.0f;

			if (percent >= peak)
				peak = percent;
			stream->stats.bufferPeakPercent = peak;
			if (average != 0.0f)
				percent = (average + percent) * 0.5f;
			stream->stats.bufferAveragePercent = percent;
		}
		if (error == 0 || error == LS_ERROR_SWITCH_PENDING) {
			session->retries = 0;
			if ((!session->segmentOpen || session->cacheEntry != 0) && (!recording || session->speed == 0)) {
				session->deliveredPosition = 0;
				session->draining = 0;
			}
		} else if (retry) {
			SceUInt64 pending = session->segmentPosition - session->recordWritten;

			session->draining = 1;
			session->deliveredPosition = pending;
			if (session->keySize != 0) {
				SceUInt32 partial = pending % session->keySize;

				session->decryptSkip = partial;
				session->deliveredPosition = pending - partial;
				if (partial != 0) {
					filled -= partial;
					writePointer -= partial;
					session->recordWritten += partial;
					remaining += partial;
				}
			} else
				session->decryptSkip = 0;
			lsSessionCloseSegment(session, 1, 0);
			continue;
		} else {
			int failed = 0;

			session->deliveredPosition = 0;
			session->draining = 0;
			if (failover) {
				if (!slow)
					lsSessionDisableFailingVariant(session, -1);
				if (variants != 0) {
					int index;
					int sequence;

					failed = lsSessionFailOver(session, error);
					if (session->abort)
						break;
					index = session->variantIndex;
					sequence = session->currentSequence;
					if (session->variantFirstNumbers[index] > 0 && sequence < session->variantFirstNumbers[index])
						sequence = session->variantFirstNumbers[index];
					session->currentSequence = sequence;
					session->retries = 0;
					skipSegment = 0;
				}
			}
			if (failover && (variants == 0 || failed != 0)) {
				if (lsSessionIsStalled(stream, session, sceKernelGetProcessTimeWide(), g_lsGlobals.stallTimeoutUs,
					g_lsGlobals.stallTimeoutUs, 1)) {
					if (session->fatalError == 0)
						session->fatalError = LS_ERROR_NO_PLAYABLE_VARIANT;
					break;
				}
			} else if (skipSegment) {
				stream->stats.deliveryErrors++;
				lsReportError(LS_ERROR_SEGMENT_SKIPPED, stream->player, stream, session);
				if (session->abort)
					break;
				lsSessionCloseSegment(session, 0, 1);
				lsSessionRecordSegment(session, 0);
				session->seekState = 0;
				session->draining = 0;
				session->deliveredPosition = 0;
				failedOnce = 1;
				error = 0;
				remaining = 0;
				filled = 0;
			}
		}
		if (session->abort || session->fatalError != 0)
			break;
		if (!session->segmentOpen)
			lsSessionThrottle(stream, session);
		if (session->abort || session->fatalError != 0)
			break;
		elapsed = lsStreamMeasureBandwidth(stream, session);
		if (filled == 0 || session->recordWritten == 0 || error == LS_ERROR_SWITCH_PENDING || session->catchingUp) {
			SceUInt64 written;
			SceUInt64 position;

			lsSessionCloseSegment(session, 1, 0);
			if (timeshift && (g_lsGlobals.flags & LS_FLAG_PTS))
				lsSessionSetRecordedDuration(session);
			written = session->recordWritten;
			position = session->segmentPosition;
			if (written < position) {
				session->deliveredTime = session->segmentStart +
					(SceUInt32)((float)session->segmentDuration * (1.0f - (float)written / (float)position));
				if (g_lsGlobals.bandwidthHistory > 1) {
					SceUInt32 count = stream->bandwidthSamples;

					stream->bandwidthHistory[count % g_lsGlobals.bandwidthHistory] = stream->bandwidth;
					stream->bandwidthSamples = count + 1;
				}
			}
			if (!session->catchingUp) {
				session->switchSegment = session->segmentNumber;
				lsSessionClearCatchUp(session);
				now = sceKernelGetProcessTimeWide();
				session->variantSegments++;
				session->segmentCountTotal++;
				lsStreamSyncPlayTime(stream, session, now);
			}
			if (error != LS_ERROR_SWITCH_PENDING && session->heldData == 0) {
				LsBufferSpan *span = stream->spanCurrent;

				if (span != 0 && span->writtenBytes < span->limit && !timeshift)
					lsStreamBufferRewindSpan(stream);
			}
			if (session->abort || session->fatalError != 0)
				break;
			if (!session->catchingUp) {
				char state = session->seekState;

				written = session->recordWritten;
				position = session->segmentPosition;
				if (written < position) {
					float bytes;
					SceUInt64 readTime = elapsed;
					SceUInt32 delivered;

					session->readTime = elapsed;
					bytes = (float)(SceUInt32)(position - written);
					delivered = position - written;
					if (bytes > 0.0f && error != LS_ERROR_SWITCH_PENDING) {
						float seconds = (float)session->segmentDuration / 1000.0f;

						if (!recording && (g_lsGlobals.flags & LS_FLAG_PTS)) {
							if (session->segmentLastVideoPts != LS_PTS_INVALID &&
								session->segmentFirstVideoPts != LS_PTS_INVALID) {
								float duration = (float)(lsPtsDifference(session->segmentLastVideoPts,
									session->segmentFirstVideoPts) + session->videoPtsBase) / 90.0f;

								session->info.firstVideoPts = session->segmentFirstVideoPts;
								session->info.videoDuration = duration;
								session->info.lastVideoPts = session->segmentLastVideoPts;
								seconds = duration / 1000.0f;
								readTime = session->readTime;
							}
							if (session->segmentLastPts != LS_PTS_INVALID && session->segmentFirstPts != LS_PTS_INVALID) {
								session->info.firstPts = session->segmentFirstPts;
								session->info.lastPts = session->segmentLastPts;
							}
						}
						session->info.bufferedSeconds = (float)readTime / 1000000.0f;
						session->info.segmentCount = delivered;
						session->info.lastRate = bytes / seconds * 8.0f / 1000.0f;
						session->info.sessionRate = bytes / ((float)session->receiveTime / 1000000.0f) * 8.0f / 1000.0f;
						session->info.segmentRate = bytes / ((float)readTime / 1000000.0f) * 8.0f / 1000.0f;
						if (session->segmentRead)
							session->info.segmentSize = delivered;
					}
					if (session->recordFailed)
						stream->stats.deliveredLocalSegments++;
					stream->stats.deliveredSegments++;
					if (state == 0) {
						session->switchedUp = 0;
						session->switchedDown = 0;
						lsReportEvent(LS_EVENT_SEGMENT_INDEXED, stream->player, stream, session);
						state = session->seekState;
					}
					if (error != LS_ERROR_SWITCH_PENDING) {
						SceInt64 audioPts = session->audioPts;
						SceInt64 videoPts;

						session->deliveredPts = audioPts;
						videoPts = session->videoPts;
						if (session->lastAudioPts != LS_PTS_INVALID && state != 0) {
							session->pcrFound = 1;
							if (session->syncDone) {
								session->seekState = 0;
								session->syncDone = 0;
							} else
								session->syncDone = 1;
						}
						session->outputVideoPts = videoPts;
						session->outputAudioPts = audioPts;
						if (session->pcrFound)
							session->pcrFound = 0;
						else if (!recording &&
							((stream->requestedVariant >= 0 && stream->requestedVariant != session->variantIndex) ||
							(stream->requestedBandwidth != 0 && stream->bandwidthChanged) ||
							(stream->requestedBandwidth == 0 && stream->player->adaptive != 0)) &&
							(session->live || session->segmentNumber < session->variantNumbers[session->variantIndex])) {
							SceUInt32 bandwidth = stream->bandwidth;
							char jump = 0;
							char hold = 0;

							if (stream->requestedBandwidth != 0) {
								bandwidth = stream->requestedBandwidth;
								jump = 1;
							} else if (stream->requestedVariant >= 0) {
								hold = 1;
								session->switchVariant = stream->requestedVariant;
							}
							stream->bandwidthChanged = 0;
							stream->variantChanged = 0;
							lsSessionAdaptVariant(session, bandwidth, jump, hold, session->segmentDone);
						}
					}
				}
			}
			if (session->abort || session->fatalError != 0)
				break;
			session->loopTime = sceKernelGetProcessTimeWide();
			session->deliverTime = 0;
			session->receiveTime = 0;
			session->stallTime = 0;
			session->callbackTime = 0;
			session->recordTime = 0;
			session->idleTime = 0;
			session->parseTime = 0;
			session->decryptTime = 0;
			session->copyTime = 0;
			session->recordWritten = 0;
			session->repositioned = 0;
			if (session->heldData != 0) {
				lsSessionDeliverBlock(stream, session, session->heldData, session->heldSize, recording, timeshift);
				session->heldData = 0;
				session->heldSize = 0;
			}
			if (session->abort || session->fatalError != 0)
				break;
			if (timeshift && session->seekState == 0 && session->recording) {
				lsSessionCloseSegment(session, 0, 1);
				lsSessionRecordSegment(session, 0);
			} else
				lsSessionCloseSegment(session, 1, 0);
		}
	}
	if (stream->spanCurrent != 0 && !timeshift)
		lsStreamBufferRewindSpan(stream);
	lsCacheWaitStream(session->stream);
	if (session->abort)
		return LS_ERROR_ABORTED;
	result = session->fatalError;
	if (result == 0)
		return 0;
	while (!session->abort && !(session->flags & LS_SESSION_FLAG_TIMESHIFT) &&
		(session->fatalError != 0 || (stream->session->streamNext == 0 && stream->bufferedBytes != 0))) {
		if (session->fatalError != 0 &&
			lsSessionIsStalled(stream, session, sceKernelGetProcessTimeWide(), 0, 0, 0))
			break;
		lsStreamBufferWaitSpace(stream, session, 5000);
	}
	return session->fatalError;
}
