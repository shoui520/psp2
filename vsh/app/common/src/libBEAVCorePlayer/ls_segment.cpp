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
