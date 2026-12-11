/*
 * The session's variant choice: switching by the measured bandwidth and the playing program's
 * variant list queries.
 */
#include <kernel/processmgr.h>
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_session.h"
#include "ls_stream.h"
#include "ls_m3u8.h"

/*
 * Picks the variant for the next segment from the measured bandwidth (kbit/s): down when the
 * segment will not arrive in time, the buffer runs low or the reader stalled, up when the
 * bandwidth's average leaves room for a higher one. jump selects by the bandwidth alone; hold
 * keeps the variant the session is switching to.
 */
int lsSessionAdaptVariant(LsSession *session, SceUInt32 bandwidth, char jump, char hold, char seek)
{
	int **lists = session->variantBandwidths;
	SceUInt32 *counts;
	SceUInt32 program;
	int *bandwidths;
	SceUInt32 count;
	LsStream *stream;
	SceUInt64 now;
	char timeshift;
	char keep;
	int previous;

	if (session->live && session->numberJumped &&
		session->segmentNumber == session->variantFirstNumbers[session->variantIndex])
		seek = 0;
	session->switchedDown = 0;
	session->switchedUp = 0;
	if (lists == 0)
		return LS_ERROR_NOT_FOUND;
	counts = session->variantCounts;
	if (counts == 0)
		return LS_ERROR_NOT_FOUND;
	program = session->programIndex;
	if (program >= session->listedPrograms)
		return LS_ERROR_NOT_FOUND;
	bandwidths = lists[program];
	if (bandwidths == 0)
		return LS_ERROR_NOT_FOUND;
	count = counts[program];
	if (count <= 1)
		return 0;
	if (!hold)
		session->switchVariant = session->variantIndex;
	stream = session->stream;
	now = sceKernelGetProcessTimeWide();
	timeshift = (session->flags & LS_SESSION_FLAG_TIMESHIFT) != 0;
	keep = 0;
	if (!(jump | hold)) {
		char live = session->live;
		float segmentTime = (float)session->segmentDuration * 1000.0f;
		float usPerSecond = 1000000.0f;
		SceUInt32 variantBandwidth = session->variantBandwidth;
		SceUInt64 deadline = stream->deliverDeadline;
		float received = (float)session->segmentPosition;
		SceUInt32 duration;
		float factor;
		float scale;
		float expected;
		float planned;
		float ratio;
		char atEnd;
		SceUInt32 bufferPercent;
		float bytesPerSecond;
		float transferTime;
		float slack;
		float remaining;
		float margin;
		char nearEdge;
		SceUInt32 start;
		SceUInt32 share;
		char atStart;
		SceUInt32 behind;
		SceUInt32 stalls;
		SceUInt32 slow;

		switch (stream->player->switchMode) {
		case 1:
			factor = 1.6f;
			break;
		case 2:
			factor = 1.1f;
			break;
		default:
			factor = 1.3f;
			break;
		}
		scale = 1.0f;
		duration = session->segmentDuration;
		if (session->nextDuration != 0) {
			duration = session->nextDuration;
			scale = (float)duration / (float)session->segmentDuration;
		}
		expected = received * scale;
		planned = (float)(variantBandwidth * duration) * 0.125f;
		ratio = 1.0f;
		if (planned < received)
			ratio = received / planned;
		if (expected < planned)
			expected = planned;
		atEnd = 0;
		if (live && session->segmentNumber >= session->variantLastNumbers[session->variantIndex])
			atEnd = 1;
		bufferPercent = 100;
		if (!(atEnd | timeshift))
			bufferPercent = (SceUInt32)((float)stream->bufferedBytes / (float)stream->bufferSize * 100.0f);
		bytesPerSecond = (float)((bandwidth * 1000) >> 3);
		transferTime = expected / bytesPerSecond * usPerSecond;
		slack = 0.0f;
		if (deadline > 600000) {
			slack = 0.0f;
			if (deadline - 600000 > now)
				slack = (float)(deadline - 600000 - now);
		}
		remaining = segmentTime - (float)session->readTime;
		if (remaining < 0.0f)
			remaining = 0.0f;
		margin = (float)stream->deliverInterval + slack * 0.9f;
		if (remaining > margin)
			margin = remaining;
		nearEdge = 0;
		start = session->segmentStart;
		if (stream->playTimeSet) {
			SceUInt32 played = stream->playTime;

			if (played >= start) {
				margin = 0.0f;
				nearEdge = 0;
			} else if (played == 0) {
				nearEdge = 0;
				margin = segmentTime;
			} else {
				SceUInt32 ahead = start - played;

				nearEdge = 0;
				if (live && start > session->targetDuration && played >= start - session->targetDuration)
					nearEdge = 1;
				if (ahead < session->deliveredTime + 2000)
					margin = (float)ahead * 1000.0f;
			}
		}
		share = 100;
		if (bandwidth < variantBandwidth)
			share = bandwidth * 100 / variantBandwidth;
		atStart = 0;
		if (live && session->numberJumped &&
			session->segmentNumber <= session->variantFirstNumbers[session->variantIndex])
			atStart = 1;
		behind = 0;
		if (timeshift) {
			LsPlaylist *playlist = session->playlist;
			int served;

			lsMutexUnlock(g_lsGlobals.mutex);
			served = lsPlaylistGetRecordedServedNumber(playlist);
			lsMutexLock(g_lsGlobals.mutex, 0);
			behind = session->segmentIndex - served;
			variantBandwidth = session->variantBandwidth;
			if (behind > 1)
				behind--;
		}
		stalls = session->stallCount;
		slow = 0;
		session->stallCount = 0;
		if (bandwidth < variantBandwidth)
			slow = session->slowCount + 1;
		session->slowCount = slow;
		keep = 1;
		if ((remaining == 0.0f && (transferTime > margin || nearEdge || atStart || stalls != 0 || slow >= 2)) ||
			share < 60 || (remaining < usPerSecond && stalls != 0)) {
			/* down: the highest lower variant whose segment arrives in time */
			int variant = session->variantIndex;

			if (variant != 0) {
				int index;
				int rate;

				if (stream->player->switchMode == 1 && session->lastReadRate != 0 &&
					session->lastReadRate < bandwidth)
					bandwidth = session->lastReadRate;
				index = variant - 1;
				if (index > 0) {
					float seconds = (float)duration / 1000.0f;
					float segmentLimit = (float)(duration * 1000);
					int *entry = &bandwidths[index];

					do {
						rate = *entry;
						if (rate >= 0) {
							int current = bandwidths[variant];

							if (current < 0)
								current = -current;
							if (rate < current) {
								SceUInt32 kbps = (SceUInt32)rate / 1000;

								if (bandwidth >= kbps) {
									float time;

									if (lsStreamClampBandwidth(stream, kbps) != kbps) {
										variant = session->variantIndex;
										index = -1;
										break;
									}
									variant = session->variantIndex;
									time = (float)((kbps * 1000) >> 3) * seconds;
									if (seek)
										time += 72192.0f;
									time = time / bytesPerSecond * usPerSecond;
									if (atEnd && now < session->nextSegmentTime)
										time += (float)(session->nextSegmentTime - now);
									if (ratio > 1.0f)
										time *= ratio;
									if (timeshift)
										time += 50000.0f;
									if (time < segmentLimit || time < margin)
										break;
								}
							}
						}
						index--;
						entry--;
					} while (index > 0);
				}
				if (index < 0 || (rate = bandwidths[index]) < 0) {
					/* none fits: the lowest variant that can play */
					index = 0;
					rate = bandwidths[0];
					while (rate < 0 && index != variant) {
						index++;
						rate = bandwidths[index];
					}
				}
				if (index >= 0 && rate > 0 && index != variant) {
					session->switchedDown = 1;
					keep = 0;
					bandwidth = rate / 1000;
					if (seek && index == 0 && g_lsGlobals.switchIntervalUs != 0) {
						SceUInt32 kbps = (SceUInt32)bandwidths[index] / 1000;
						float bytes = (float)((kbps * 1000) >> 3) * ((float)duration / 1000.0f);
						float chunk = (float)stream->chunkBytes;
						float time;

						if (bytes <= chunk)
							chunk = bytes;
						time = (bytes + chunk) / bytesPerSecond * usPerSecond;
						if (atEnd && now < session->nextSegmentTime)
							time += (float)(session->nextSegmentTime - now);
						if (time - margin > (float)g_lsGlobals.switchIntervalUs)
							seek = 0;
					}
				}
			}
			session->slowCount = 0;
		} else {
			/* up: the next higher variant when the averaged bandwidth carries it early enough */
			SceUInt32 history = g_lsGlobals.bandwidthHistory;

			if (history > 1) {
				SceUInt32 samples = stream->bandwidthSamples;

				if (samples < history) {
					bandwidth = variantBandwidth;
				} else {
					SceUInt32 used = history;
					SceUInt32 sum = 0;
					SceUInt32 average;
					SceUInt32 i;

					if (samples <= history)
						used = samples;
					for (i = 0; i < used; i++)
						sum += stream->bandwidthHistory[i];
					average = sum / used;
					if (bandwidth > average)
						bandwidth = average;
				}
			}
			if (remaining > 0.0f && bandwidth > variantBandwidth) {
				SceUInt32 last = count - 1;
				SceUInt32 next = session->variantIndex;

				if (next < last && session->variantSegments >= 3 &&
					(atEnd || !timeshift || behind >= g_lsGlobals.switchUpWait) &&
					(g_lsGlobals.switchUpBuffer == 0 || bufferPercent >= g_lsGlobals.switchUpBuffer || nearEdge)) {
					SceUInt32 flags = g_lsGlobals.flags;
					SceUInt32 current = bandwidths[next];
					int rate;

					if ((int)current < 0)
						current = -current;
					for (next++; next < last; next++) {
						rate = bandwidths[next];
						if (rate > 0 && (SceUInt32)(rate < 0 ? -rate : rate) != current)
							break;
					}
					if (flags & LS_FLAG_DIRECT_SWITCH) {
						SceUInt32 top;

						for (top = last; top > next; top--) {
							rate = bandwidths[top];
							if (rate > 0) {
								int kbps = rate / 1000;

								if ((SceUInt32)(kbps < 0 ? -kbps : kbps) < bandwidth)
									break;
							}
						}
						if (top != next)
							next = top;
					}
					rate = bandwidths[next];
					if (rate > 0 && (SceUInt32)rate > current) {
						SceUInt32 kbps = rate / 1000;

						if (bandwidth >= kbps && lsStreamClampBandwidth(stream, kbps) == kbps && !atStart &&
							session->segmentCountTotal >= g_lsGlobals.switchUpSegments) {
							float time = (float)((kbps * 1000) >> 3) * ((float)duration / 1000.0f);

							if (seek)
								time += 72192.0f;
							time = time / bytesPerSecond * usPerSecond;
							if (atEnd && now < session->nextSegmentTime)
								time += (float)(session->nextSegmentTime - now);
							if (factor < ratio)
								time = time * ratio;
							else
								time = factor * time;
							if (timeshift)
								time += 250000.0f;
							if (time < (float)(duration * 1000) || (!session->live && time < margin) ||
								time * 2.0f < margin) {
								session->switchedUp = 1;
								keep = 0;
								bandwidth = kbps;
							}
						}
					}
				}
			}
		}
	}

	previous = session->previousVariant;
	if (!(keep | hold)) {
		SceUInt32 variant;
		SceUInt32 chosen;

		lsSessionSelectVariantBelow(session, bandwidth);
		variant = session->variantIndex;
		chosen = session->previousVariant;
		session->switchVariant = variant;
		session->variantIndex = chosen;
		if (!jump && chosen < variant && !(g_lsGlobals.flags & LS_FLAG_DIRECT_SWITCH) && variant - chosen > 1) {
			/* down by bandwidth: one distinct step at a time */
			while (variant - chosen > 1) {
				int rate = bandwidths[variant - 1];

				if (rate == bandwidths[chosen] || rate < 0)
					break;
				variant--;
			}
			if (variant != chosen && bandwidths[variant] != bandwidths[chosen] && bandwidths[variant] >= 0)
				session->switchVariant = variant;
		}
	}
	if (session->variantIndex != session->switchVariant)
		return lsSessionSwitchVariant(session, seek);
	session->previousVariant = previous;
	return 0;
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
	session->failingOver = 0;
	session->catchingUp = 0;
	session->failoverExhausted = 0;
	session->failoverDirection = 0;
	session->failoverTries = 0;
	session->failoverCount = 0;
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
	return !session->failoverExhausted && (session->failoverCount == 0 || session->failoverTries != 0);
}
