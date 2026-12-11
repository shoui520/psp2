/*
 * The stream library's session transfers: a session reads one stream's playlist and segments
 * into its buffers for the player (names ours).
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_mem.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_cache.h"
#include "ls_m3u8.h"
#include "ls_pts.h"

/* Room for the session with its PTS tables; the read buffer follows. */
#define LS_SESSION_ALLOC_SIZE	(sizeof(LsSession) + LS_SESSION_PTS_TABLES * LS_SESSION_PTS_ENTRIES * sizeof(LsPtsEntry))
#define LS_SESSION_PTS_TABLE_SIZE	(LS_SESSION_PTS_ENTRIES * sizeof(LsPtsEntry))

/*
 * Reads the playlist's duration into the session and its stream: the segments' total, what a
 * live stream can still start in, and with withSegment the current segment's neighbours.
 */
int lsSessionUpdateDuration(LsSession *session, char withSegment)
{
	SceUInt32 duration = 0;
	SceUInt32 safeDuration = 0;
	char endList = 0;
	char numberJumped = 0;
	int number = 0;
	SceUInt32 segmentDuration = 0;
	int segmentStart = 0;
	SceUInt32 nextDuration = 0;
	int result = LS_ERROR_NOT_FOUND;
	LsPlaylist *playlist = session->playlist;
	char recording;
	int status;

	if (session->currentSequence > 0)
		number = session->currentSequence - 1;
	recording = (session->flags & LS_SESSION_FLAG_RECORDING) != 0;
	lsMutexUnlock(g_lsGlobals.mutex);
	if (withSegment)
		status = lsPlaylistGetDuration(playlist, &duration, &safeDuration, &endList, &numberJumped,
			&number, &segmentDuration, &segmentStart, &nextDuration, 0, recording);
	else
		status = lsPlaylistGetDuration(playlist, &duration, &safeDuration, &endList, &numberJumped,
			0, 0, 0, 0, 0, recording);
	lsMutexLock(g_lsGlobals.mutex, 0);
	if (status == 0) {
		session->live = endList == 0;
		session->numberJumped = numberJumped;
		session->duration = duration;
		session->safeDuration = safeDuration;
		if (withSegment) {
			session->segmentStart = segmentStart;
			session->segmentDuration = segmentDuration;
			session->nextDuration = nextDuration;
		}
		result = 0;
	}
	session->stream->duration = session->duration;
	return result;
}

/* A bandwidth in kbit/s held to the stream's minimum, maximum and limit (0: none). */
SceUInt32 lsStreamClampBandwidth(const LsStream *stream, SceUInt32 bandwidth)
{
	SceUInt32 minimum = stream->minimumBandwidth;
	SceUInt32 maximum = stream->maximumBandwidth;
	SceUInt32 limit = stream->bandwidthLimit;

	if (minimum != 0 && bandwidth < minimum)
		bandwidth = minimum;
	if (maximum != 0 && bandwidth > maximum)
		bandwidth = maximum;
	if (limit != 0 && bandwidth > limit)
		bandwidth = limit;
	return bandwidth;
}

/* When the variant chosen is set aside, the program's first variant that is not, else the first. */
static inline void lsSessionSkipDisabledVariant(LsSession *session, const int *bandwidths, SceUInt32 count)
{
	SceUInt32 index;

	for (index = 0; bandwidths[index] <= 0 && count > index; index++)
		;
	if (count > index)
		session->variantIndex = index;
	else
		session->variantIndex = 0;
}

/*
 * Chooses the program's best variant within a bandwidth (kbit/s): the highest one at or below it,
 * moved down to the lowest of the variants of the same bandwidth that is not set aside.
 */
int lsSessionSelectVariantBelow(LsSession *session, SceUInt32 bandwidth)
{
	SceUInt32 *counts;

	session->previousVariant = session->variantIndex;
	bandwidth = lsStreamClampBandwidth(session->stream, bandwidth);
	counts = session->variantCounts;
	if (counts != 0 && counts[session->programIndex] != 0) {
		SceUInt32 program = session->programIndex;
		SceUInt32 index = counts[program] - 1;
		SceUInt32 chosen;

		for (;;) {
			int variantBandwidth;

			session->variantIndex = index;
			if (index == 0)
				break;
			variantBandwidth = session->variantBandwidths[program][index];
			if (variantBandwidth > 0 && (SceUInt32)variantBandwidth / 1000 <= bandwidth)
				break;
			index--;
		}
		chosen = index;
		while (index != 0) {
			int here = session->variantBandwidths[program][index];
			int below = session->variantBandwidths[program][index - 1];

			if (here < 0)
				here = -here;
			if (below < 0)
				below = -below;
			if (here != below)
				break;
			index--;
			if (session->variantBandwidths[program][index] >= 0) {
				chosen = index;
				session->variantIndex = index;
			}
		}
		if (session->variantBandwidths[program][chosen] <= 0)
			lsSessionSkipDisabledVariant(session, session->variantBandwidths[program], counts[program]);
	} else {
		session->variantIndex = 0;
	}
	return 0;
}

/* Chooses the program's lowest variant of at least a bandwidth, or its highest one. */
int lsSessionSelectVariantAbove(LsSession *session, SceUInt32 bandwidth)
{
	SceUInt32 *counts;

	session->previousVariant = session->variantIndex;
	bandwidth = lsStreamClampBandwidth(session->stream, bandwidth);
	counts = session->variantCounts;
	if (counts != 0 && counts[session->programIndex] != 0) {
		SceUInt32 program = session->programIndex;
		SceUInt32 index = 0;
		int variantBandwidth;

		session->variantIndex = 0;
		variantBandwidth = session->variantBandwidths[program][0];
		while (index < counts[program] - 1 &&
			(variantBandwidth <= 0 || (SceUInt32)variantBandwidth < bandwidth)) {
			index++;
			session->variantIndex = index;
			variantBandwidth = session->variantBandwidths[program][index];
		}
		if (variantBandwidth <= 0)
			lsSessionSkipDisabledVariant(session, session->variantBandwidths[program], counts[program]);
	} else {
		session->variantIndex = 0;
	}
	return 0;
}

/* Switches to the variant the player asked for; one set aside gives the best one below it. */
__attribute__((noinline)) int lsSessionSelectRequestedVariant(const LsStream *stream, LsSession *session)
{
	SceUInt32 *counts = session->variantCounts;

	if (counts != 0) {
		SceUInt32 program = session->programIndex;
		SceUInt32 count = counts[program];

		if (count != 0) {
			SceUInt32 index = stream->requestedVariant;
			int previous = session->variantIndex;
			int variantBandwidth;

			if (index >= count)
				index = count - 1;
			session->variantIndex = index;
			session->previousVariant = previous;
			variantBandwidth = session->variantBandwidths[program][index];
			if (variantBandwidth <= 0)
				lsSessionSelectVariantBelow(session, -variantBandwidth);
		}
	}
	return 0;
}

/* Finds the program the player asked for among the playlist's programs. */
int lsSessionFindRequestedProgram(const LsStream *stream, const LsSession *session, SceUInt32 *index)
{
	int id = stream->requestedProgram;
	int result = 0;
	const int *ids;
	SceUInt32 count;

	*index = 0;
	ids = session->programIds;
	if (ids != 0 && (count = session->listedPrograms) != 0) {
		SceUInt32 found = 0;

		do {
			if (*ids == id) {
				*index = found;
				return result;
			}
			found++;
			ids++;
		} while (found < count);
	}
	return LS_ERROR_NOT_FOUND;
}

/* Plays the program the player asked for, or the first one. */
int lsSessionSelectRequestedProgram(const LsStream *stream, LsSession *session)
{
	int id = stream->requestedProgram;
	SceUInt32 index = 0;
	const int *ids = session->programIds;

	if (ids != 0) {
		SceUInt32 count = session->listedPrograms;
		SceUInt32 found;

		for (found = 0; found < count; found++) {
			if (ids[found] == id) {
				index = found;
				break;
			}
		}
	}
	session->programIndex = index;
	return 0;
}

/*
 * Loads a variant's playlist, retrying failed loads every retry delay: an error the player is told
 * of and lets pass ends it with 0, a missing or bad playlist sets the variant aside, and repeated
 * failures give up after the reload share of the target duration or the stall timeout.
 */
int lsSessionLoadVariant(int variant, LsPlayer *player, LsStream *stream, LsSession *session, SceUInt64 since,
	char noReport)
{
	LsPlaylist *playlist = session->playlist;
	int programId = session->programIds[session->programIndex];
	int *bandwidths = session->variantBandwidths[session->programIndex];
	SceUInt32 failures = 0;
	int ignored = 0;
	int result;

	for (;;) {
		const char *query = session->queries[LS_SESSION_QUERY_PLAYLIST];
		SceUInt64 offset;
		int status;

		if (query == 0 && (session->flags & LS_SESSION_FLAG_QUERY_PLAYLIST))
			query = session->queries[LS_SESSION_QUERY_SHARED];
		offset = 0;
		lsMutexUnlock(g_lsGlobals.mutex);
		status = lsPlaylistSelectVariant(playlist, programId, variant, 1, (char *)query);
		if (status == 0)
			lsPlaylistGetDateTimeOffset(playlist, programId, &offset);
		lsMutexLock(g_lsGlobals.mutex, 0);
		result = LS_M3U8_ERROR_NO_SESSION;
		if (offset != 0)
			session->startTime = offset;
		if (session->abort || status == LS_M3U8_ERROR_NO_SESSION)
			break;
		if (status != 0) {
			failures++;
			if (!noReport && (status == LS_M3U8_ERROR_NOT_FOUND || status == LS_M3U8_ERROR_INVALID ||
				status == LS_M3U8_ERROR_TIMEOUT || status == LS_M3U8_ERROR_MEMORY ||
				status == LS_M3U8_ERROR_REFUSED || status == LS_M3U8_ERROR_CANCELLED)) {
				int error = LS_ERROR_PLAYLIST_NOT_FOUND;
				int report;

				switch (status) {
				case LS_M3U8_ERROR_NOT_FOUND:
					stream->stats.playlistsMissing++;
					error = LS_ERROR_PLAYLIST_NOT_FOUND;
					break;
				case LS_M3U8_ERROR_INVALID:
					stream->stats.playlistsInvalid++;
					error = LS_ERROR_INVALID_PLAYLIST;
					break;
				case LS_M3U8_ERROR_TIMEOUT:
					error = LS_ERROR_HOOK_NOT_FOUND_URL;
					break;
				case LS_M3U8_ERROR_MEMORY:
					error = LS_ERROR_NO_MEMORY;
					break;
				case LS_M3U8_ERROR_REFUSED:
					error = LS_ERROR_PLAYLIST_REFUSED;
					break;
				case LS_M3U8_ERROR_CANCELLED:
					error = LS_ERROR_PLAYLIST_CANCELLED;
					break;
				}
				if (session->fatalError == 0 && error == LS_ERROR_NO_MEMORY)
					session->fatalError = error;
				report = lsReportError(error, player, stream, session);
				if (session->abort) {
					result = LS_M3U8_ERROR_NO_SESSION;
					break;
				}
				if (status != LS_M3U8_ERROR_MEMORY && report == 0) {
					status = ignored;
					since = sceKernelGetProcessTimeWide();
				}
			}
			if (status == LS_M3U8_ERROR_NOT_FOUND || status == LS_M3U8_ERROR_INVALID) {
				if (status == LS_M3U8_ERROR_INVALID || !session->live) {
					if (bandwidths[variant] > 0)
						bandwidths[variant] = -bandwidths[variant];
				}
				result = status;
				break;
			}
			if (status == LS_M3U8_ERROR_MEMORY) {
				result = status;
				break;
			}
			if (stream->deliverDeadline == 0) {
				SceUInt64 stalled = sceKernelGetProcessTimeWide() - session->switchTime;

				if (g_lsGlobals.stallTimeoutUs != LS_INFINITE && stalled > g_lsGlobals.stallTimeoutUs) {
					result = LS_SESSION_ERROR_STALLED;
					break;
				}
			}
			if (g_lsGlobals.reloadPercent != LS_INFINITE) {
				SceUInt32 limit = 1000 * session->targetDuration * g_lsGlobals.reloadPercent / 100;

				if (failures >= 3 && sceKernelGetProcessTimeWide() - since >= limit) {
					result = status;
					break;
				}
			}
			if (lsSleepUnlessAborted((const SceUInt8 *)&session->abort, g_lsGlobals.retryDelayUs, 100000) != 0) {
				result = LS_M3U8_ERROR_NO_SESSION;
				break;
			}
		} else {
			stream->stats.playlistLoads++;
		}
		if (status == 0) {
			result = 0;
			break;
		}
	}
	return result;
}

/* Whether the variant the player asked for is one of the program's; none asked for passes. */
int lsSessionCheckRequestedVariant(const LsStream *stream, const LsSession *session)
{
	int variant = stream->requestedVariant;

	if (variant < 0)
		return 0;
	if ((SceUInt32)variant >= session->variantCounts[session->programIndex])
		return LS_ERROR_NOT_FOUND;
	return 0;
}

/* A variant bandwidth's magnitude: one set aside is kept negated. */
static inline SceUInt32 lsBandwidthMagnitude(int bandwidth)
{
	return bandwidth < 0 ? -bandwidth : bandwidth;
}

/*
 * Finds the program's highest variant within a bandwidth (kbit/s) that is above the next lower
 * one, or the lowest variant; returns its bandwidth in kbit/s.
 */
SceUInt32 lsSessionFindVariantBelow(const LsSession *session, SceUInt32 bandwidth, SceUInt32 *index)
{
	SceUInt32 *counts;
	SceUInt32 count;
	SceUInt32 found;
	const int *bandwidths;
	int here;

	*index = 0;
	counts = session->variantCounts;
	if (counts == 0 || (count = counts[session->programIndex]) == 0)
		return 0;
	found = count - 1;
	bandwidths = session->variantBandwidths[session->programIndex];
	here = bandwidths[found];
	while (found != 0) {
		int below = bandwidths[found - 1];
		SceUInt32 magnitude = lsBandwidthMagnitude(here);
		SceUInt32 lower = lsBandwidthMagnitude(below);

		if (bandwidth >= magnitude / 1000 && magnitude > lower)
			break;
		found--;
		here = below;
	}
	*index = found;
	return lsBandwidthMagnitude(here) / 1000;
}

/*
 * The session's playlist listener: records where a variant's playlist starts and ends, refreshes
 * the session's durations and tells the player a live playlist was updated.
 */
void lsSessionPlaylistListener(SceUInt32 programId, SceUInt32 variant, int bandwidth, int sequence, int number,
	int firstSequence, int firstNumber, int lastNumber, LsSession *session)
{
	if (session == 0)
		return;
	lsMutexLock(g_lsGlobals.mutex, 0);
	{
		SceUInt32 count = session->listedPrograms;
		LsStream *stream = session->stream;
		LsPlayer *player = stream->player;

		if (count != 0 && session->programIds != 0) {
			const int *ids = session->programIds;
			SceUInt32 program;

			for (program = 0; program < count; program++) {
				if (*ids == (int)programId)
					break;
				ids++;
			}
			if (program < count && session->variantCounts != 0 && session->variantBandwidths != 0) {
				SceUInt32 variants = session->variantCounts[program];

				if (variants != 0 && session->variantBandwidths[program] != 0 && variant < variants) {
					SceUInt32 first = variant;
					SceUInt32 end = variant + 1;

					if (session->flags & LS_SESSION_FLAG_RECORDING) {
						first = 0;
						end = variants;
					}
					for (; first < end; first++) {
						session->variantFirstSequences[first] = firstSequence;
						session->variantFirstNumbers[first] = firstNumber;
						session->variantSequences[first] = sequence;
						session->variantNumbers[first] = number;
						session->variantLastNumbers[first] = lastNumber;
					}
					lsSessionUpdateDuration(session, 0);
					if (session->programCount != 0 && session->live)
						lsReportEvent(LS_EVENT_PLAYLIST_UPDATED, player, stream, session);
				}
			}
		}
	}
	lsMutexUnlock(g_lsGlobals.mutex);
}

/* Drops a seek still waiting for its place. */
void lsSessionClearSeek(LsSession *session)
{
	session->seekOffset = 0;
	session->seekTarget = 0;
	session->seekState = 0;
}

/* Starts a seek to a time (90 kHz) in the segment at a byte offset, placed by the PCR index. */
void lsSessionStartSeek(LsSession *session, SceUInt64 offset, SceUInt64 target)
{
	session->seekOffset = offset;
	session->seekTarget = target;
	session->seekState = LS_SESSION_SEEK_PCR;
	session->flushPending = 0;
	session->firstPcr = -1;
	session->videoPosition = 0;
	session->videoLimitPts = -1;
	session->videoKeyPts = -1;
	session->videoKeyPosition = 0;
	session->seekWindow = 0;
	session->indexCount = 0;
	session->audioLimitPts = -1;
}

/* The distance between two PTS values. */
static inline SceUInt64 lsPtsDistance(SceUInt64 pts, SceUInt64 other)
{
	return pts < other ? other - pts : pts - other;
}

/*
 * Places a seek waiting for the PCR index: the current PCR when it starts the index near enough
 * the target, else the index entry nearest it, looking at most three entries past it.
 */
int lsSessionPlaceSeek(LsSession *session)
{
	LsPtsEntry *entry;
	LsPtsEntry *nearest;
	SceUInt64 target;
	SceInt64 pcr;
	SceInt64 offset;
	SceUInt64 distance;
	SceUInt32 left;

	if (session->pcrIndexCount == 0)
		return LS_ERROR_NO_PLAYLIST;
	entry = session->pcrIndex;
	offset = lsPtsDifference(entry->pts, session->segmentFirstVideoPts);
	target = session->seekTarget;
	pcr = session->pcr;
	distance = offset - target;
	if ((SceInt64)(offset - target) < 0)
		distance = target - offset;
	if (entry->pts == pcr && ((session->seekWindow != 0 && distance <= session->seekWindow >> 1) ||
		(session->seekWindow == 0 && distance < 90000))) {
		session->videoKeyPts = pcr;
		session->seekState = 0;
		return 0;
	}
	left = session->pcrIndexCount;
	distance = (SceUInt64)-1;
	nearest = 0;
	if (left != 0) {
		do {
			SceUInt64 at = lsPtsDifference(entry->pts, session->segmentFirstVideoPts);
			SceUInt64 apart = lsPtsDistance(at, target);

			if (apart < distance) {
				distance = apart;
				nearest = entry;
				if (apart == 0)
					break;
			}
			if (at > target && left > 3)
				left = 4;
			entry++;
		} while (--left != 0);
	}
	if (nearest == 0)
		nearest = session->pcrIndex;
	session->videoKeyPts = nearest->pts;
	session->seekState = 0;
	return 0;
}

/*
 * Starts the next run at a time (milliseconds) in the playlist: the segment holding it, kept within
 * the numbers the current variant reported; a negative time starts a live playlist at its default
 * and a finished one at its first segment. With exact starts the PCR index places the time.
 */
void lsSessionSetStartPosition(LsSession *session, int position)
{
	int variant = session->variantIndex;
	int start = 0;
	int firstNumber;
	int number;
	int lastNumber;
	int current;

	session->draining = 0;
	session->request = 0;
	session->repositioned = 1;
	session->deliveredPosition = 0;
	session->availableBytes = 0;
	firstNumber = session->variantFirstNumbers[variant];
	number = session->variantNumbers[variant];
	lastNumber = session->variantLastNumbers[variant];
	if (position < 0) {
		SceUInt32 flags;

		if (session->live) {
			flags = g_lsGlobals.flags;
			if ((flags & LS_FLAG_LIVE_EDGE) || (session->flags & LS_SESSION_FLAG_LIVE_EDGE)) {
				if (number + 2 == lastNumber) {
					current = lastNumber - 1;
					session->currentSequence = current;
				} else {
					session->currentSequence = number;
					current = number;
				}
			} else {
				session->currentSequence = number;
				current = number;
			}
		} else {
			current = 0;
			session->currentSequence = 0;
			flags = g_lsGlobals.flags;
		}
		if ((flags & LS_FLAG_PTS) && session->mode == LS_SESSION_MODE_EXACT)
			lsSessionStartSeek(session, 0, 0);
	} else {
		LsPlaylist *playlist = session->playlist;
		int status;

		if (playlist != 0) {
			int found = 0;
			int segmentStart = 0;
			float fraction = 0;

			lsMutexUnlock(g_lsGlobals.mutex);
			status = lsPlaylistFindTime(playlist, position, &found, 0, &start, (SceUInt32 *)&segmentStart,
				&fraction, 0, (session->flags & LS_SESSION_FLAG_RECORDING) != 0);
			lsMutexLock(g_lsGlobals.mutex, 0);
			if (status == 0) {
				session->currentSequence = found;
				if ((g_lsGlobals.flags & LS_FLAG_PTS) && session->mode == LS_SESSION_MODE_EXACT) {
					SceUInt64 offset = 0;

					if (position > segmentStart)
						offset = 90 * (SceUInt64)(SceUInt32)(position - segmentStart);
					lsSessionStartSeek(session, offset, 90 * (SceUInt64)(SceUInt32)segmentStart);
				}
			}
		}
		if ((playlist == 0 || status != 0) && session->duration != 0) {
			SceUInt32 targetDuration = session->targetDuration;
			SceUInt32 time = position;
			int segment;

			if (time > session->safeDuration - targetDuration)
				time = session->safeDuration - targetDuration;
			segment = time / targetDuration;
			if (segment < 0)
				segment = 0;
			session->currentSequence = segment;
			if ((g_lsGlobals.flags & LS_FLAG_PTS) && session->mode == LS_SESSION_MODE_EXACT)
				lsSessionStartSeek(session, 90 * (SceUInt64)(segment * targetDuration),
					90000 * (SceUInt64)(time - segment * targetDuration));
		}
		current = session->currentSequence;
		if (firstNumber >= 0 && current < firstNumber) {
			session->currentSequence = firstNumber;
			session->seekTarget = 0;
			current = firstNumber;
		}
		if (number >= 0 && current > number) {
			session->currentSequence = number;
			session->seekTarget = 0;
			current = number;
		}
	}
	if (current < 0)
		session->currentSequence = 0;
	session->firstNumber = 0;
}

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
	session->startPosition = variant;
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
	session->startPosition = variant;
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
		session->previousIndex = (LsPtsEntry *)&session->data[2 * LS_SESSION_PTS_TABLE_SIZE];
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
		session->live = 1;
		session->startTime = 0;
		session->firstPts = -1;
		session->lastPts = -1;
		session->startPosition = variant;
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
	session->seekState = 0;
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
			!(session->flags & LS_SESSION_FLAG_TIMESHIFT)) {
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

/*
 * Puts the session's query (index LS_SESSION_QUERY_*) on a URL in place of the URL's own; without
 * a query the URL's own is cut off.
 */
int lsSessionApplyQuery(LsSession *session, int index, char **url)
{
	int result = 0;
	char *mark = sceClibStrchr(*url, '?');
	SceSize length;

	if (mark == 0)
		mark = sceClibStrchr(*url, '&');
	length = mark - *url;
	if (mark == 0)
		length = lsUtilStrlen(*url);
	if (session->queries[index] != 0) {
		char *joined = (char *)lsAlloc(1, length + session->queryLengths[index]);

		if (joined == 0)
			return LS_ERROR_NO_MEMORY;
		sceClibMemcpy_safe(joined, *url, length);
		sceClibMemcpy_safe(joined + length, session->queries[index], session->queryLengths[index]);
		lsFree(*url);
		*url = joined;
	} else if (mark != 0) {
		*mark = 0;
	}
	return result;
}

/*
 * Settles the PTS range of the segment just read: where the previous one ended and this one
 * starts, from what the demuxer saw, and its end from the segment duration.
 */
int lsSessionSettleSegmentPts(LsSession *session)
{
	SceInt64 videoPts = session->videoPts;
	SceInt64 first;
	SceInt64 pcr;
	SceUInt32 duration;

	if (session->demuxStarted) {
		if (videoPts == LS_PTS_INVALID)
			return LS_ERROR_NO_PLAYLIST;
		duration = 90 * session->segmentDuration;
		first = session->syncAudioPts;
		session->pcr = first;
		session->previousLastVideoPts = session->previousFirstVideoPts;
		session->deliveredAudioPts = session->segmentFirstPts;
		session->outputPts = session->segmentLastPts;
		pcr = first;
	} else {
		SceInt64 segmentFirst = session->segmentFirstPts;
		SceInt64 previous;
		SceInt64 delivered;

		pcr = session->pcr;
		first = session->syncAudioPts;
		if (pcr == LS_PTS_INVALID) {
			session->previousLastVideoPts = videoPts;
			previous = videoPts;
		} else {
			session->previousLastVideoPts = pcr;
			previous = pcr;
		}
		if (first == LS_PTS_INVALID)
			session->previousFirstVideoPts = previous;
		else
			session->previousFirstVideoPts = first;
		delivered = session->deliveredAudioPts;
		if (delivered == LS_PTS_INVALID) {
			if (segmentFirst == LS_PTS_INVALID) {
				if (videoPts == LS_PTS_INVALID)
					return LS_ERROR_NO_PLAYLIST;
				session->deliveredAudioPts = videoPts;
				delivered = videoPts;
				session->outputPts = session->audioPts;
			} else {
				session->deliveredAudioPts = segmentFirst;
				delivered = segmentFirst;
				session->outputPts = session->segmentLastPts;
			}
		}
		duration = 90 * session->segmentDuration;
		if (segmentFirst == LS_PTS_INVALID) {
			session->segmentFirstPts = delivered;
			session->segmentLastPts = session->outputPts;
		}
	}
	session->firstVideoPts = first;
	session->firstAudioPts = pcr;
	session->lastVideoPts = videoPts;
	session->lastAudioPts = lsPtsAdd(videoPts, duration);
	if (lsPtsIsNewer(session->audioPts, session->lastAudioPts))
		session->lastAudioPts = session->audioPts;
	return 0;
}

/* Reloads the variant switched to from the segment the switch settled on, and starts its PTS afresh. */
int lsSessionRestartSwitch(LsSession *session)
{
	int result = lsSessionSettleSegmentPts(session);

	if (result == 0) {
		session->currentSequence = session->segmentNumber;
		session->segmentInfo.pts = session->previousLastVideoPts;
		result = lsSessionLoadSwitchVariant(session, session->variantBandwidths[session->programIndex]);
		if (result == 0) {
			session->draining = 0;
			session->syncDone = 0;
			session->ptsValid = 0;
			session->flushPending = 0;
			session->firstPcr = LS_PTS_INVALID;
			session->videoPosition = 0;
			session->audioPosition = 0;
			session->videoLimitPts = LS_PTS_INVALID;
			session->videoKeyPts = LS_PTS_INVALID;
			session->videoKeyPosition = 0;
			session->audioKeyPosition = 0;
			session->indexCount = 0;
			session->audioLimitPts = LS_PTS_INVALID;
			session->seekWindow = 0;
			session->ptsOffset = 0;
			session->videoPtsBase = 0;
			session->videoIndexCount = 0;
			session->videoIndexRead = 0;
			session->resyncPending = 1;
			session->segmentCountTotal = 0;
			session->deliveredPosition = 0;
			return 0;
		}
	}
	return result;
}

/*
 * After a variant switch, finds in the new variant's PCR and video indexes the entries that match
 * the key frames the old variant indexed last, within the global sync tolerance, and places the
 * key positions there. Fails while no match was found yet.
 */
int lsSessionMatchSwitchPts(LsSession *session)
{
	SceUInt64 videoDistance = (SceUInt64)-1;
	SceUInt64 pcrDistance = (SceUInt64)-1;
	int videoSize = 0;
	SceUInt32 pcrPacket = 0;
	int pcrSize = 0;
	SceInt64 pcrTarget = session->previousLastVideoPts;
	SceUInt32 pcrNext = 0;
	SceInt64 videoTarget;
	SceUInt32 videoNext = 0;
	SceUInt32 videoPacket = 0;
	SceInt64 pcrMatched;
	SceInt64 videoMatched;
	SceInt64 keyPts;
	SceInt64 firstPcr;

	if (session->previousIndexCount != 0)
		pcrTarget = session->previousIndex->pts;
	videoTarget = session->previousFirstVideoPts;
	if (session->audioIndexCount != 0)
		videoTarget = session->audioIndex->pts;
	pcrMatched = pcrTarget;
	videoMatched = videoTarget;
	if (!session->demuxStarted) {
		if (session->audioLimitPts != 0) {
			SceUInt32 read = session->videoIndexRead;
			SceUInt32 left = session->pcrIndexCount - read;

			if (left != 0) {
				LsPtsEntry *entry = &session->pcrIndex[read];
				LsPtsEntry *found = 0;

				if (entry->pts == pcrTarget) {
					found = entry;
				} else {
					SceUInt64 best = (SceUInt64)-1;

					do {
						SceInt64 delta = lsPtsDifference(entry->pts, pcrTarget);
						SceUInt64 distance = delta < 0 ? -delta : delta;

						if (best > distance &&
							(best == (SceUInt64)-1 || delta <= (SceInt64)g_lsGlobals.syncTolerance)) {
							LsPtsEntry *target = &session->previousIndex[pcrNext];

							found = entry;
							pcrMatched = pcrTarget;
							best = distance;
							pcrSize = target->size;
							pcrPacket = target->packet;
							if (distance == 0) {
								left--;
								break;
							}
						}
						if (lsPtsIsNewer(pcrTarget, entry->pts)) {
							left--;
							entry++;
						} else if (lsPtsIsNewer(entry->pts, pcrTarget) &&
							pcrNext < session->previousIndexCount) {
							pcrNext++;
							if (pcrNext < session->previousIndexCount)
								pcrTarget = session->previousIndex[pcrNext].pts;
						} else {
							entry++;
							left = left <= 3 ? left - 1 : 3;
						}
					} while (left != 0);
					session->videoIndexRead = session->pcrIndexCount - left;
				}
				if (found != 0) {
					SceInt64 delta = lsPtsDifference(found->pts, pcrMatched);
					SceUInt64 distance = delta < 0 ? -delta : delta;

					pcrDistance = distance;
					if (session->videoKeyPts == LS_PTS_INVALID || distance < (SceUInt64)session->audioLimitPts) {
						SceInt64 pts = found->pts;

						session->videoKeyPts = pts;
						session->indexCount = found->packet;
						session->videoKeyPosition = (SceUInt64)LS_TS_PACKET_SIZE * found->packet;
						session->previousLastVideoPts = pcrMatched;
						session->audioLimitPts = distance;
						session->audioKeyPosition = (SceUInt64)LS_TS_PACKET_SIZE * pcrPacket;
						session->audioPacketBytes = LS_TS_PACKET_SIZE * pcrSize;
						if (session->firstPcr != LS_PTS_INVALID &&
							lsPtsDifference(pts, session->firstPcr) >= 45000) {
							session->firstPcr = LS_PTS_INVALID;
							session->videoPosition = 0;
							session->audioPosition = 0;
							session->videoLimitPts = LS_PTS_INVALID;
						}
						if (left <= 1 && session->recordWritten < LS_TS_PACKET_SIZE)
							session->pcrFound = 1;
					}
				}
			}
		} else {
			pcrDistance = 0;
		}
	}
	if (session->videoLimitPts != 0) {
		SceUInt32 read = session->videoIndexCount;
		SceUInt32 left = session->videoIndexWrite - read;

		if (left != 0) {
			LsPtsEntry *entry = &session->videoIndex[read];
			LsPtsEntry *found = 0;

			if (entry->pts == videoTarget) {
				found = entry;
			} else {
				SceUInt64 best = (SceUInt64)-1;

				do {
					SceInt64 delta = lsPtsDifference(entry->pts, videoTarget);
					SceUInt64 distance = delta < 0 ? -delta : delta;

					if (best > distance &&
						(best == (SceUInt64)-1 || delta <= (SceInt64)g_lsGlobals.syncTolerance)) {
						LsPtsEntry *target = &session->audioIndex[videoNext];

						found = entry;
						videoMatched = videoTarget;
						best = distance;
						videoPacket = target->packet;
						videoSize = target->size;
						if (distance == 0) {
							left--;
							break;
						}
					}
					if (lsPtsIsNewer(videoTarget, entry->pts)) {
						left--;
						entry++;
					} else if (lsPtsIsNewer(entry->pts, videoTarget) && videoNext < session->audioIndexCount) {
						videoNext++;
						if (videoNext < session->audioIndexCount)
							videoTarget = session->audioIndex[videoNext].pts;
					} else {
						entry++;
						left = left <= 3 ? left - 1 : 3;
					}
				} while (left != 0);
				session->videoIndexCount = session->videoIndexWrite - left;
			}
			if (found != 0) {
				SceInt64 delta = lsPtsDifference(found->pts, videoMatched);
				SceUInt64 distance = delta < 0 ? -delta : delta;

				videoDistance = distance;
				if (session->firstPcr == LS_PTS_INVALID || distance < (SceUInt64)session->videoLimitPts) {
					session->firstPcr = found->pts;
					session->videoPosition = (SceUInt64)LS_TS_PACKET_SIZE * found->packet;
					session->videoLimitPts = distance;
					session->previousFirstVideoPts = videoMatched;
					session->audioPosition = (SceUInt64)LS_TS_PACKET_SIZE * videoPacket;
					session->videoPacketBytes = LS_TS_PACKET_SIZE * videoSize;
				}
			}
		}
	} else {
		videoDistance = 0;
	}
	if (session->demuxStarted) {
		session->videoKeyPts = session->firstPcr;
		session->videoKeyPosition = session->videoPosition;
		session->audioKeyPosition = session->audioPosition;
		pcrDistance = videoDistance;
		session->audioLimitPts = session->videoLimitPts;
		session->previousLastVideoPts = session->previousFirstVideoPts;
	}
	if (videoDistance == 0 && pcrDistance == 0)
		return 0;
	keyPts = session->videoKeyPts;
	firstPcr = session->firstPcr;
	if (session->recordWritten >= LS_TS_PACKET_SIZE) {
		if (keyPts == LS_PTS_INVALID) {
			if (firstPcr != LS_PTS_INVALID) {
				session->firstPcr = LS_PTS_INVALID;
				session->videoPosition = 0;
				session->audioPosition = 0;
				session->videoLimitPts = LS_PTS_INVALID;
			}
			return LS_ERROR_NO_PLAYLIST;
		}
		if (videoDistance < 45000 && firstPcr != LS_PTS_INVALID && pcrDistance < 45000)
			return 0;
		session->videoLimitPts = LS_PTS_INVALID;
		session->audioLimitPts = LS_PTS_INVALID;
		return LS_ERROR_NO_PLAYLIST;
	}
	if (keyPts != LS_PTS_INVALID) {
		if (firstPcr == LS_PTS_INVALID) {
			session->firstPcr = keyPts;
			session->videoPosition = session->videoKeyPosition;
			session->previousFirstVideoPts = session->previousLastVideoPts;
			session->audioPosition = session->audioKeyPosition;
		}
		return 0;
	}
	if (firstPcr != LS_PTS_INVALID) {
		session->firstPcr = LS_PTS_INVALID;
		session->videoPosition = 0;
		session->audioPosition = 0;
		session->videoLimitPts = LS_PTS_INVALID;
	}
	return LS_ERROR_SWITCH_PENDING;
}

/* Copies data into the stream's buffer, waiting for room as needed; the mutex is dropped for the copies. */
int lsSessionWriteBuffer(LsStream *stream, LsSession *session, const char *data, SceSize size)
{
	for (;;) {
		char *start = 0;
		SceSize available = 0;
		int result;

		for (;;) {
			result = lsStreamBufferBeginWrite(stream, session, size, &start, &available);
			if (result == LS_BUFFER_ERROR_NO_SPACE &&
				lsStreamBufferWaitSpace(stream, session, 0) == LS_BUFFER_ERROR_ABORTED)
				return LS_BUFFER_ERROR_ABORTED;
			if (result != LS_BUFFER_ERROR_NO_SPACE)
				break;
		}
		if (result != 0)
			return result;
		if (start != 0 && available != 0) {
			lsMutexUnlock(g_lsGlobals.mutex);
			sceClibMemcpy_safe(start, data, available);
			lsMutexLock(g_lsGlobals.mutex, 0);
		}
		result = lsStreamBufferEndWrite(stream, session, available, 0);
		if (result == LS_BUFFER_ERROR_ABORTED)
			return result;
		data += available;
		size -= available;
		if (size == 0)
			return 0;
	}
}

/* Writes the saved PAT and PMT packets again ahead of a new run of segments. */
int lsSessionWriteProgramTables(LsStream *stream, LsSession *session)
{
	SceSize size = 0;
	const char *data = (const char *)session->pat;
	int result = 0;

	if (session->patSaved)
		size = LS_TS_PACKET_SIZE;
	else
		data = (const char *)session->pmt;
	if (session->pmtSaved)
		size += LS_TS_PACKET_SIZE;
	if (size != 0) {
		session->segmentInfo.flags |= LS_SEGMENT_INFO_NEW;
		result = lsSessionWriteBuffer(stream, session, data, size);
		if (result == 0)
			lsStreamBufferRewindSpan(stream);
	}
	return result;
}

/*
 * Ends a seek: a failed one is reported and the session goes back to where it started, a
 * timeshift session recording the segment it left; reload loads the variant it started from again.
 */
int lsSessionEndSeek(LsSession *session, char success, char reload)
{
	char demuxReset = 0;
	char timeshift;
	int result;

	session->liveEdge = 0;
	session->demuxReset = 0;
	if (success) {
		session->info.restarts++;
	} else {
		lsReportError(LS_ERROR_SEEK_FAILED, session->stream->player, session->stream, session);
		session->info.resyncs++;
		demuxReset = session->demuxReset;
	}
	timeshift = (session->flags & LS_SESSION_FLAG_TIMESHIFT) != 0;
	if (!success && timeshift && demuxReset)
		reload = 1;
	result = 0;
	session->currentSequence = session->seekOriginSequence;
	session->seekState = 0;
	session->loadPending = 1;
	session->pcrFound = 0;
	session->segmentDone = 0;
	if (session->catchingUp)
		session->variantDone = 0;
	if (timeshift) {
		session->recordPacketStart = 0;
		session->recordPacketEnd = 0;
		session->recordPacketBase = 0;
		lsSessionCloseSegment(session, 0, 1);
		result = lsSessionRecordSegment(session, 1);
	}
	if (reload && session->variantIndex != session->seekOriginVariant) {
		session->switchVariant = session->seekOriginVariant;
		return lsSessionLoadSwitchVariant(session, session->variantBandwidths[session->programIndex]);
	}
	return result;
}

/* Gives a seek up: ends it when the demuxer keeps its state, else returns to the variant before it. */
__attribute__((noinline)) void lsSessionCancelSeek(LsSession *session, char reload)
{
	session->liveEdge = 0;
	session->demuxReset = 0;
	if ((g_lsGlobals.flags & LS_FLAG_CONTINUOUS) && session->seekState) {
		lsSessionEndSeek(session, 1, reload);
		return;
	}
	if (reload && session->variantIndex != session->seekOriginVariant) {
		session->switchVariant = session->previousVariant;
		lsSessionLoadSwitchVariant(session, session->variantBandwidths[session->programIndex]);
	}
}

/*
 * Switches a timeshift session's variant by seeking: the new variant's playlist starts again at
 * the PTS range the old one played; the first call only notes where the seek starts.
 */
int lsSessionSeekSwitchVariant(LsSession *session, const int *bandwidths)
{
	char state = session->seekState;
	int result;

	session->seeking = 0;
	session->switchReason = 0;
	session->switchDirection = 0;
	session->writePosition = session->recordPosition;
	if (state == 1 || state == 2) {
		SceInt64 videoPts;
		SceInt64 audioPts;

		if ((state == 1 && (result = lsSessionSettleSegmentPts(session), state = session->seekState, result != 0)) ||
			(videoPts = session->lastVideoPts) == LS_PTS_INVALID ||
			(audioPts = session->lastAudioPts) == LS_PTS_INVALID ||
			((session->demuxStarted || session->previousIndexCount == 0) &&
				(!session->demuxStarted || session->audioIndexCount == 0))) {
			session->demuxReset = 0;
			session->liveEdge = 0;
			if ((g_lsGlobals.flags & LS_FLAG_CONTINUOUS) && state)
				lsSessionEndSeek(session, 1, 0);
			session->seekOriginVariant = session->variantIndex;
			session->seekOriginPrevious = session->previousVariant;
			session->seekOriginSequence = session->currentSequence;
			session->seekState = 1;
			session->loadPending = 0;
			return 0;
		}
		session->seekState = 2;
		session->loadPending = 0;
		session->videoPts = videoPts;
		session->audioPts = audioPts;
		session->segmentInfo.pts = session->previousLastVideoPts;
		session->currentSequence = session->seekOriginSequence;
		result = lsSessionLoadSwitchVariant(session, bandwidths);
	} else if (state == 3) {
		session->loadPending = 0;
		session->seekState = 2;
		session->videoPts = session->lastVideoPts;
		session->audioPts = session->lastAudioPts;
		session->segmentInfo.pts = session->previousLastVideoPts;
		session->currentSequence = session->seekOriginSequence;
		result = lsSessionLoadSwitchVariant(session, bandwidths);
	} else {
		SceUInt32 used = session->audioIndexCount;
		SceInt64 lastAudioPts;
		SceInt64 videoPts;

		if (session->stream->sessionBytes != 0 && !session->demuxStarted && session->previousIndexCount != 0) {
			LsPtsEntry *previous = session->previousIndex;
			SceInt64 first;

			if (used != 0) {
				session->previousFirstVideoPts = session->audioIndex->pts;
				first = previous->pts;
			} else {
				first = previous->pts;
				session->previousFirstVideoPts = first;
			}
			session->previousLastVideoPts = first;
			if (lsPtsIsNewer(session->previousSegmentFirstPts, session->previousFirstPts))
				session->lastVideoPts = session->previousFirstPts;
			else
				session->lastVideoPts = session->previousSegmentFirstPts;
			if (lsPtsIsNewer(session->previousSegmentLastPts, session->previousLastPts))
				lastAudioPts = session->previousSegmentLastPts;
			else
				lastAudioPts = session->previousLastPts;
			session->lastAudioPts = lastAudioPts;
		} else {
			SceInt64 videoStart = session->seekPts;
			SceInt64 audioStart;
			SceInt64 start;

			if (videoStart == LS_PTS_INVALID) {
				videoStart = session->previousFirstPts;
				session->seekPts = videoStart;
			}
			audioStart = session->seekVideoPts;
			if (audioStart == LS_PTS_INVALID) {
				audioStart = session->previousSegmentFirstPts;
				session->seekVideoPts = audioStart;
			}
			session->previousFirstVideoPts = videoStart;
			if (used == 0) {
				session->audioIndex->pts = videoStart;
				session->audioIndexCount = 1;
			}
			session->previousLastVideoPts = audioStart;
			if (session->previousIndexCount == 0) {
				session->previousIndex->pts = audioStart;
				session->previousIndexCount = 1;
			}
			if (lsPtsIsNewer(audioStart, videoStart))
				start = session->previousFirstVideoPts;
			else
				start = session->previousLastVideoPts;
			session->lastVideoPts = start;
			lastAudioPts = lsPtsAdd(start, 90 * session->segmentDuration);
			session->lastAudioPts = lastAudioPts;
			session->stream->sessionBytes = 0;
		}
		session->firstVideoPts = session->previousFirstVideoPts;
		videoPts = session->lastVideoPts;
		session->firstAudioPts = session->previousLastVideoPts;
		session->seekState = 2;
		session->seekOriginVariant = session->variantIndex;
		session->seekOriginPrevious = session->previousVariant;
		session->seekOriginSequence = session->currentSequence;
		session->loadPending = 0;
		session->segmentInfo.pts = session->previousLastVideoPts;
		session->videoPts = videoPts;
		session->audioPts = lastAudioPts;
		session->currentSequence = session->segmentNumber;
		session->currentNumber = session->segmentSequence;
		result = lsSessionLoadSwitchVariant(session, bandwidths);
	}
	if (result == 0) {
		session->flushPending = 0;
		session->ptsValid = 0;
		session->firstPcr = LS_PTS_INVALID;
		session->videoPosition = 0;
		session->audioPosition = 0;
		session->videoLimitPts = LS_PTS_INVALID;
		session->videoKeyPts = LS_PTS_INVALID;
		session->videoKeyPosition = 0;
		session->audioKeyPosition = 0;
		session->indexCount = 0;
		session->audioLimitPts = LS_PTS_INVALID;
		session->seekWindow = 0;
		session->ptsOffset = 0;
		session->videoPtsBase = 0;
		session->videoIndexCount = 0;
		session->videoIndexRead = 0;
		session->resyncPending = 1;
		session->segmentCountTotal = 0;
		session->syncDone = 0;
		session->deliveredPosition = 0;
		session->draining = 0;
	}
	return result;
}

/*
 * Turns the packets of two elementary streams into null packets until a PES header gives a PTS
 * at the stream's limit (-1: up to the next PES header); the first packet kept goes to firstKept.
 * With the global flag, packets out of sync become null packets too.
 */
void lsSessionDropBeforePts(LsSession *session, SceUInt8 *packets, SceUInt32 size, SceInt64 videoLimit,
	SceInt64 audioLimit, SceUInt16 videoPid, SceUInt16 audioPid, SceUInt8 **firstKept)
{
	char dropVideo = 1;
	char dropAudio = 1;

	for (; size >= LS_TS_PACKET_SIZE; size -= LS_TS_PACKET_SIZE, packets += LS_TS_PACKET_SIZE) {
		int offset = 4;
		SceUInt16 pid;

		if (packets[0] != LS_TS_SYNC_BYTE) {
			if (g_lsGlobals.flags & LS_FLAG_NULL_UNSYNCED)
				lsTsMakeNullPacket(packets);
			continue;
		}
		pid = packets[2] | (packets[1] & 0x1F) << 8;
		if (pid != videoPid && pid != audioPid)
			continue;
		if (packets[3] & 0x20)
			offset = packets[4] + 5;
		if ((packets[3] & 0x10) && (packets[1] & 0x40) && (packets[offset + 7] & 0x80) &&
			packets[offset] == 0 && packets[offset + 1] == 0 && packets[offset + 2] == 1) {
			SceInt64 pts = lsPesGetPts(packets, offset);

			if (pid == videoPid)
				dropVideo = videoLimit == LS_PTS_INVALID || lsPtsIsNewer(videoLimit, pts);
			else if (pid == audioPid)
				dropAudio = audioLimit == LS_PTS_INVALID || lsPtsIsNewer(audioLimit, pts);
		}
		if ((pid == videoPid && dropVideo) || (pid == audioPid && dropAudio))
			lsTsMakeNullPacket(packets);
		else if (firstKept != 0 && *firstKept == 0)
			*firstKept = packets;
	}
}

/*
 * Turns the packets of two elementary streams into null packets from the PES header that gives a
 * PTS at or past the stream's limit (-1: from the next PES header) on.
 */
void lsSessionDropFromPts(LsSession *session, SceUInt8 *packets, SceUInt32 size, SceInt64 videoLimit,
	SceInt64 audioLimit, SceUInt16 videoPid, SceUInt16 audioPid)
{
	char dropVideo = 0;
	char dropAudio = 0;

	for (; size >= LS_TS_PACKET_SIZE; size -= LS_TS_PACKET_SIZE, packets += LS_TS_PACKET_SIZE) {
		int offset = 4;
		SceUInt16 pid;

		if (packets[0] != LS_TS_SYNC_BYTE)
			continue;
		pid = packets[2] | (packets[1] & 0x1F) << 8;
		if (pid != videoPid && pid != audioPid)
			continue;
		if (packets[3] & 0x20)
			offset = packets[4] + 5;
		if ((packets[3] & 0x10) && (packets[1] & 0x40) && (packets[offset + 7] & 0x80) &&
			packets[offset] == 0 && packets[offset + 1] == 0 && packets[offset + 2] == 1) {
			SceInt64 pts = lsPesGetPts(packets, offset);

			if (pid == videoPid)
				dropVideo = videoLimit == LS_PTS_INVALID || lsPtsIsNewerOrSame(pts, videoLimit);
			else if (pid == audioPid)
				dropAudio = audioLimit == LS_PTS_INVALID || lsPtsIsNewerOrSame(pts, audioLimit);
		}
		if ((pid == videoPid && dropVideo) || (pid == audioPid && dropAudio))
			lsTsMakeNullPacket(packets);
	}
}

/*
 * Drops what the demuxer kept for the next segment; full also forgets the PTS seen and starts
 * the demuxer over. Draining sessions keep their state.
 */
void lsSessionResetDemux(LsSession *session, char full)
{
	if (session->draining && !full) {
		session->pcrPts = session->pcrBase;
		session->deliveredVideoPts = session->pcrPosition;
		return;
	}
	if (!session->draining && !full && session->recordOpen != 0) {
		lsSessionClearResume(session, 1);
	} else {
		session->videoPts = LS_PTS_INVALID;
		session->audioPts = LS_PTS_INVALID;
		session->syncAudioPts = LS_PTS_INVALID;
		session->pcr = LS_PTS_INVALID;
		session->segmentFirstPts = LS_PTS_INVALID;
		session->segmentLastPts = LS_PTS_INVALID;
		session->segmentFirstVideoPts = LS_PTS_INVALID;
		session->segmentLastVideoPts = LS_PTS_INVALID;
		session->deliveredAudioPts = LS_PTS_INVALID;
		session->outputPts = LS_PTS_INVALID;
		session->pcrIndexCount = 0;
		session->videoIndexWrite = 0;
		lsSessionClearResume(session, 0);
	}
	session->indexDropped = 0;
	session->videoIndexCount = 0;
	session->videoIndexRead = 0;
	if (full) {
		session->firstPcr = LS_PTS_INVALID;
		session->previousFirstVideoPts = LS_PTS_INVALID;
		session->videoPosition = 0;
		session->audioPosition = 0;
		session->videoKeyPts = LS_PTS_INVALID;
		session->videoKeyPosition = 0;
		session->previousLastVideoPts = LS_PTS_INVALID;
		session->audioKeyPosition = 0;
		session->pcrPts = LS_PTS_INVALID;
		session->deliveredVideoPts = LS_PTS_INVALID;
		session->pcrPosition = LS_PTS_INVALID;
		session->pcrBase = LS_PTS_INVALID;
		session->pmtSaved = 0;
		session->patSaved = 0;
		session->syncDone = 0;
		session->flushPending = 0;
		session->ptsValid = 0;
		session->videoLimitPts = LS_PTS_INVALID;
		session->indexCount = 0;
		session->audioLimitPts = LS_PTS_INVALID;
		session->seekWindow = 0;
		session->ptsOffset = 0;
		session->videoPtsBase = 0;
		session->videoIndexCount = 0;
		session->videoIndexRead = 0;
		session->resyncPending = 1;
		session->segmentCountTotal = 0;
		return;
	}
	session->pcrPts = session->pcrBase;
	session->deliveredVideoPts = session->pcrPosition;
}

/*
 * Whether the next segment continues the current one, so the demuxer may keep its state: with the
 * global flag, the session not demuxing yet and the segment neither past a live playlist's end
 * nor after a discontinuity.
 */
char lsSessionNextSegmentContinues(LsSession *session)
{
	char continues = 0;

	if ((g_lsGlobals.flags & LS_FLAG_CONTINUOUS) && !session->demuxStarted) {
		int number = session->currentSequence;

		if (session->live && number >= session->variantLastNumbers[session->variantIndex]) {
			continues = 1;
		} else {
			LsPlaylist *playlist = session->playlist;
			LsM3u8SegmentDesc desc;
			char url[1024];
			SceSize urlSize = sizeof(url);
			int result;

			lsMutexUnlock(g_lsGlobals.mutex);
			result = lsPlaylistDescribeSegment(playlist, number, 0, &desc, url, &urlSize, 0, 0, 0);
			lsMutexLock(g_lsGlobals.mutex, 0);
			if (result == 0 && !session->stream->local && !desc.discontinuity)
				continues = 1;
		}
	}
	return continues;
}

/* Microseconds the session spent reading, less its waits. */
SceUInt64 lsSessionReadTime(const LsSession *session)
{
	return sceKernelGetProcessTimeWide() - session->loopTime - session->stallTime - session->deliverTime -
		session->recordTime - session->callbackTime;
}

/*
 * Measures the bandwidth of the segment just read (kbit/s) into the stream, held to at least 80%
 * of the player's measurement and to its limit, and keeps the range of each figure.
 */
SceUInt64 lsStreamMeasureBandwidth(LsStream *stream, LsSession *session)
{
	SceUInt64 elapsed = lsSessionReadTime(session);
	SceUInt64 start = session->recordWritten;
	SceUInt64 end = session->segmentPosition;

	session->readTime = elapsed;
	if (start < end) {
		SceUInt32 rate = (end - start) * 1000000 / elapsed * 8 / 1000;
		SceUInt32 measured = stream->measuredBandwidth;
		SceUInt32 limit = stream->bandwidthLimit;
		float measuredMin = stream->stats.measuredMin;
		float measuredMax = stream->stats.measuredMax;
		float rateMin = stream->stats.rateMin;
		float rateMax = stream->stats.rateMax;
		float shareMin = stream->stats.sharePercentMin;
		float shareMax = stream->stats.sharePercentMax;
		float measuredRate = (float)measured;
		float target;
		float current;
		float share;
		float percent;

		if (rate < measured && 100 * rate / measured < 80)
			rate = 80 * measured / 100;
		if (limit != 0 && rate > limit)
			rate = limit;
		if (rate != 0) {
			stream->bandwidth = rate;
			stream->reportedBandwidth = rate;
		}
		target = (float)measured;
		current = (float)stream->bandwidth;
		if (limit != 0 && measured > limit)
			target = (float)limit;
		share = 0;
		if (target > 0)
			share = current / target;
		if (share > 1)
			share = 1;
		stream->stats.measuredLast = measuredRate;
		if (measuredMin == 0 || measuredRate <= measuredMin)
			measuredMin = (float)measured;
		stream->stats.measuredMin = measuredMin;
		if (measuredRate >= measuredMax)
			measuredMax = (float)measured;
		stream->stats.measuredMax = measuredMax;
		stream->stats.rate = current;
		if (rateMin == 0 || current <= rateMin)
			rateMin = current;
		stream->stats.rateMin = rateMin;
		if (current >= rateMax)
			rateMax = current;
		stream->stats.rateMax = rateMax;
		percent = share * 100;
		stream->stats.sharePercent = percent;
		if (shareMin == 0 || percent <= shareMin)
			shareMin = percent;
		stream->stats.sharePercentMin = shareMin;
		if (percent >= shareMax)
			shareMax = percent;
		stream->stats.sharePercentMax = shareMax;
	}
	return elapsed;
}

/* The bandwidth (kbit/s) the current transfer is reading at, 0 without one. */
SceUInt32 lsSessionTransferRate(const LsSession *session)
{
	if (session->io != 0)
		return (SceUInt64)(8 * session->segmentBytes) * 1000000 / session->receiveTime / 1000;
	return 0;
}

/*
 * Sets a variant (negative: the playing one) of a finished playlist aside once it failed more
 * often than the global limit.
 */
int lsSessionDisableFailingVariant(LsSession *session, int variant)
{
	int *bandwidths;
	SceUInt32 *counts;
	SceUInt32 program;
	SceUInt32 count;

	if (variant < 0)
		variant = session->variantIndex;
	if (session->live)
		return 0;
	if (g_lsGlobals.switchDownSegments == 0)
		return 0;
	if (session->variantCounters[variant] <= g_lsGlobals.switchDownSegments)
		return 0;
	if (session->variantBandwidths == 0 || (counts = session->variantCounts) == 0)
		return LS_ERROR_NOT_FOUND;
	program = session->programIndex;
	if (program >= session->listedPrograms)
		return LS_ERROR_NOT_FOUND;
	bandwidths = session->variantBandwidths[program];
	if (bandwidths == 0)
		return LS_ERROR_NOT_FOUND;
	count = counts[program];
	if (count == 0 || count <= (SceUInt32)variant)
		return LS_ERROR_NOT_FOUND;
	if (bandwidths[variant] <= 0)
		return LS_ERROR_NOT_FOUND;
	bandwidths[variant] = -bandwidths[variant];
	return 0;
}

/* Makes the variant switched to the playing one and tells the player. */
void lsStreamFinishVariantSwitch(LsStream *stream, LsSession *session, SceUInt32 bandwidth)
{
	SceUInt64 now = sceKernelGetProcessTimeWide();
	int previous = session->variantIndex;

	session->resyncPending = 1;
	session->variantIndex = session->switchVariant;
	session->previousVariant = previous;
	session->variantBandwidth = bandwidth;
	session->switchBandwidth = bandwidth;
	session->segmentCountTotal = 0;
	session->seekTime = now;
	stream->stats.segmentCount++;
	lsReportEvent(LS_EVENT_VARIANT_SWITCHED, stream->player, stream, session);
}

/*
 * Loads the playlist of the variant the session switches to and finds its segment that continues
 * the current one, with the mutex dropped meanwhile.
 */
int lsSessionLoadSwitchVariant(LsSession *session, const int *bandwidths)
{
	LsStream *stream = session->stream;
	LsPlaylist *playlist = session->playlist;
	int programId = session->programIds[session->programIndex];
	int variant = session->switchVariant;
	int bandwidth = bandwidths[variant];
	int sequence = session->currentSequence;
	SceUInt32 number = session->currentNumber;
	int foundSequence = sequence;
	SceUInt32 foundNumber = number;
	char *query = session->queries[LS_SESSION_QUERY_PLAYLIST];
	int start = 0;
	SceUInt32 offset = 0;
	float fraction = 0;
	int foundStart = 0;
	int found = -1;
	SceUInt32 switchBandwidth;
	SceUInt64 begin;
	SceUInt64 waitStart;
	int result;

	if (bandwidth < 0)
		bandwidth = -bandwidth;
	switchBandwidth = (SceUInt32)bandwidth / 1000;
	session->switchBandwidth = switchBandwidth;
	session->lastVideoPts = session->videoPts;
	session->lastAudioPts = session->audioPts;
	session->switchSequence = sequence;
	if (query == 0 && (session->flags & LS_SESSION_FLAG_QUERY_PLAYLIST))
		query = session->queries[LS_SESSION_QUERY_SHARED];
	begin = sceKernelGetProcessTimeWide();
	lsMutexUnlock(g_lsGlobals.mutex);
	lsPlaylistAbort(playlist);
	if (!(g_lsGlobals.flags & LS_FLAG_SWITCH_BY_SEQUENCE)) {
		found = lsPlaylistGetSegmentStart(playlist, sequence, &start);
		if (found != 0) {
			start = session->segmentStart + session->segmentDuration * (sequence - session->segmentNumber);
			found = 0;
		}
	}
	waitStart = sceKernelGetProcessTimeWide();
	for (;;) {
		result = lsPlaylistSelectVariant(playlist, programId, variant, 1, query);
		if (result != LS_M3U8_ERROR_RETRY ||
			sceKernelGetProcessTimeWide() - waitStart >= 1000 * session->targetDuration)
			break;
		if (session->abort) {
			lsMutexLock(g_lsGlobals.mutex, 0);
			return LS_ERROR_ABORTED;
		}
		if (session->fatalError != 0) {
			lsMutexLock(g_lsGlobals.mutex, 0);
			return session->fatalError;
		}
		lsThreadSleep(100000);
		if (session->abort) {
			lsMutexLock(g_lsGlobals.mutex, 0);
			return LS_ERROR_ABORTED;
		}
		if (session->fatalError != 0) {
			lsMutexLock(g_lsGlobals.mutex, 0);
			return session->fatalError;
		}
	}
	if (result == 0) {
		stream->stats.playlistLoads++;
		if (found != 0) {
			if (g_lsGlobals.flags & LS_FLAG_NUMBER_BY_TIME) {
				foundSequence = sequence;
				if (sequence > session->variantLastNumbers[session->switchVariant])
					foundSequence = session->variantLastNumbers[session->switchVariant];
			} else {
				found = lsPlaylistFindSequence(playlist, number, &foundNumber, &foundSequence, &foundStart);
				if (found != 0 && found != LS_M3U8_ERROR_NOT_LOADED)
					result = found;
			}
		} else {
			int segmentStart = 0;

			found = lsPlaylistFindTime(playlist, start, &foundSequence, 0, &segmentStart, &offset, &fraction, 1, 0);
			if (found != 0 && found != LS_M3U8_ERROR_NOT_LOADED)
				result = found;
		}
		if (found == LS_M3U8_ERROR_NOT_LOADED)
			foundSequence = sequence;
	}
	lsMutexLock(g_lsGlobals.mutex, 0);
	variant = session->switchVariant;
	if (session->abort)
		return LS_ERROR_ABORTED;
	if (session->fatalError != 0)
		return session->fatalError;
	if (result != 0) {
		switch (result) {
		case LS_M3U8_ERROR_NO_SESSION:
			return LS_ERROR_HOOK_CANCELLED;
		case LS_M3U8_ERROR_TIMEOUT:
			return LS_ERROR_HOOK_NOT_FOUND_URL;
		case LS_M3U8_ERROR_MEMORY:
			return LS_ERROR_NO_MEMORY;
		}
		if (result == LS_M3U8_ERROR_NOT_FOUND)
			stream->stats.playlistsMissing++;
		if (result == LS_M3U8_ERROR_NOT_LOADED)
			stream->stats.playlistsNotLoaded++;
		session->variantCounters[variant]++;
		lsSessionDisableFailingVariant(session, variant);
		session->switchVariant = session->variantIndex;
		return LS_ERROR_PLAYLIST_NOT_FOUND;
	}
	session->currentSequence = foundSequence;
	session->switchDuration = sceKernelGetProcessTimeWide() - begin;
	session->resyncPending = 0;
	if (session->switchVariant != session->variantIndex) {
		SceUInt64 now = sceKernelGetProcessTimeWide();
		int previous = session->variantIndex;

		session->resyncPending = 1;
		session->variantIndex = session->switchVariant;
		session->previousVariant = previous;
		session->variantBandwidth = switchBandwidth;
		session->switchBandwidth = switchBandwidth;
		session->segmentCountTotal = 0;
		session->seekTime = now;
		stream->stats.segmentCount++;
		lsReportEvent(LS_EVENT_VARIANT_SWITCHED, stream->player, stream, session);
	}
	return 0;
}

/*
 * Moves to the variant chosen for the session, after the player's requested bandwidth or variant
 * had their say; timeshift sessions switch by seeking unless the segment was not recorded.
 */
int lsSessionSwitchVariant(LsSession *session, char seek)
{
	int **lists = session->variantBandwidths;
	LsStream *stream = session->stream;
	SceUInt32 program;
	int *bandwidths;
	int variant;

	if (lists == 0)
		return LS_ERROR_NOT_FOUND;
	program = session->programIndex;
	if (program >= session->listedPrograms)
		return LS_ERROR_NOT_FOUND;
	bandwidths = lists[program];
	if (bandwidths == 0)
		return LS_ERROR_NOT_FOUND;
	variant = session->variantIndex;
	if (variant == session->switchVariant)
		return 0;
	lsReportEvent(LS_EVENT_VARIANT_SWITCHING, stream->player, stream, session);
	if (session->abort)
		return LS_ERROR_ABORTED;
	if (stream->requestedBandwidth != 0 && stream->bandwidthChanged) {
		int previous = session->previousVariant;

		lsSessionSelectVariantBelow(session, stream->requestedBandwidth);
		session->previousVariant = previous;
		session->switchVariant = session->variantIndex;
		session->variantIndex = variant;
	}
	stream->bandwidthChanged = 0;
	if (stream->requestedVariant >= 0 && stream->variantChanged) {
		int previous = session->previousVariant;

		lsSessionSelectRequestedVariant(stream, session);
		session->previousVariant = previous;
		session->switchVariant = session->variantIndex;
		session->variantIndex = variant;
	}
	stream->variantChanged = 0;
	if (session->variantIndex == session->switchVariant)
		return 0;
	if (seek) {
		SceUInt32 timeshift = session->flags & LS_SESSION_FLAG_TIMESHIFT;
		const char *recorded = 0;

		if (timeshift) {
			LsPlaylist *playlist = session->playlist;
			int index = session->segmentIndex;

			lsMutexUnlock(g_lsGlobals.mutex);
			recorded = lsPlaylistGetRecordedUrl(playlist, index);
			lsMutexLock(g_lsGlobals.mutex, 0);
		}
		if (!timeshift || recorded != 0)
			return lsSessionSeekSwitchVariant(session, bandwidths);
	}
	if (session->seekState)
		lsSessionCancelSeek(session, 0);
	return lsSessionLoadSwitchVariant(session, bandwidths);
}

/* How many variants the playing program has. */
SceUInt32 lsSessionVariantCount(const LsSession *session)
{
	SceUInt32 *counts = session->variantCounts;
	SceUInt32 program;

	if (counts == 0)
		return 0;
	program = session->programIndex;
	if (program < session->listedPrograms)
		return counts[program];
	return 0;
}

/* How many of the playing program's first variants (0: all) are not set aside; recording: 1. */
SceUInt32 lsSessionEnabledVariantCount(const LsSession *session, SceUInt32 limit)
{
	SceUInt32 *counts;
	SceUInt32 program;
	const int *bandwidths;
	SceUInt32 count;
	SceUInt32 index;
	SceUInt32 enabled;

	if (session->flags & LS_SESSION_FLAG_RECORDING)
		return 1;
	counts = session->variantCounts;
	if (counts == 0)
		return 0;
	program = session->programIndex;
	if (program >= session->listedPrograms)
		return 0;
	bandwidths = session->variantBandwidths[program];
	if (bandwidths == 0)
		return 0;
	count = counts[program];
	if (limit != 0)
		count = limit;
	for (index = 0, enabled = 0; index < count; bandwidths++) {
		if (*bandwidths > 0)
			enabled++;
		index++;
	}
	return enabled;
}

/* The playing program's first variant of at least a bandwidth (kbit/s), else its last. */
SceUInt32 lsSessionVariantForBandwidth(const LsSession *session, SceUInt32 bandwidth)
{
	SceUInt32 *counts = session->variantCounts;
	SceUInt32 program;
	const int *bandwidths;
	SceUInt32 count;
	SceUInt32 index;

	if (counts == 0)
		return 0;
	program = session->programIndex;
	if (program >= session->listedPrograms)
		return 0;
	bandwidths = session->variantBandwidths[program];
	if (bandwidths == 0)
		return 0;
	count = counts[program];
	index = 0;
	if (count != 0) {
		SceUInt32 current;

		do {
			int magnitude = *bandwidths;

			current = index;
			if (magnitude < 0)
				magnitude = -magnitude;
			if (bandwidth <= (SceUInt32)(magnitude / 1000))
				break;
			index++;
			bandwidths++;
		} while (count > current + 1);
	}
	return index;
}

/* A variant's bandwidth in kbit/s, of the playing program's last variant past its end. */
SceUInt32 lsSessionVariantBandwidth(const LsSession *session, SceUInt32 variant)
{
	SceUInt32 *counts = session->variantCounts;
	SceUInt32 program;
	const int *bandwidths;
	SceUInt32 count;
	int magnitude;

	if (counts == 0)
		return 0;
	program = session->programIndex;
	if (program >= session->listedPrograms)
		return 0;
	bandwidths = session->variantBandwidths[program];
	if (bandwidths == 0)
		return 0;
	count = counts[program];
	if (count <= variant)
		variant = count - 1;
	magnitude = bandwidths[variant];
	if (magnitude < 0)
		magnitude = -magnitude;
	return magnitude / 1000;
}

/* Whether every variant below the playing one is set aside (or none is listed). */
char lsSessionIsLowestVariant(const LsSession *session)
{
	SceUInt32 variant = session->variantIndex;
	SceUInt32 program;
	const int *bandwidths;
	SceUInt32 index;

	if (variant == 0 || session->variantCounts == 0)
		return 1;
	program = session->programIndex;
	if (program >= session->listedPrograms)
		return 0;
	bandwidths = session->variantBandwidths[program];
	if (bandwidths == 0)
		return 1;
	index = 0;
	do {
		if (*bandwidths >= 0)
			break;
		index++;
		bandwidths++;
	} while (index < variant);
	if (index >= variant)
		return 1;
	return 0;
}

/* Ends catching up with a live playlist. */
void lsSessionClearCatchUp(LsSession *session)
{
	session->clipped = 0;
	session->catchingUp = 0;
	session->behind = 0;
	session->seekNumber = 0;
	session->seekPending = 0;
	session->seekResult = 0;
}

/* Whether the session may switch variants by bandwidth: no fixed variant or bandwidth asked for. */
char lsSessionAdaptsBandwidth(const LsSession *session)
{
	const LsStream *stream;

	if (session->flags & LS_SESSION_FLAG_RECORDING)
		return 0;
	stream = session->stream;
	if (stream->requestedBandwidth != 0 || stream->requestedVariant != -1)
		return 0;
	return !session->behind && (session->seekResult == 0 || session->seekPending != 0);
}
