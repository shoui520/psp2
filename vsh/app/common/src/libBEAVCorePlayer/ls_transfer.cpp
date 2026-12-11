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
int lsSessionSelectRequestedVariant(const LsStream *stream, LsSession *session)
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
					stream->playlistsMissing++;
					error = LS_ERROR_PLAYLIST_NOT_FOUND;
					break;
				case LS_M3U8_ERROR_INVALID:
					stream->playlistsInvalid++;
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
			stream->playlistLoads++;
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
