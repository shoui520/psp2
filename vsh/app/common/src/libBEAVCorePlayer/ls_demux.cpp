/*
 * The stream library's transport stream handling: MPEG-2 timestamps (a timestamp more than a day
 * behind another is taken to have wrapped past it), PAT and PMT parsing, the key frame search and
 * the state a session keeps across segments (names ours).
 */
#include <libkernel/libkernel.h>
#include "ls_globals.h"
#include "ls_pts.h"
#include "ls_session.h"

/* Whether the timestamp is later than the reference; an invalid one always is. */
int lsPtsIsNewer(SceInt64 pts, SceInt64 reference)
{
	SceInt64 difference = pts - reference;
	int newer = 0;

	if (difference != 0) {
		if (pts == LS_PTS_INVALID || reference == LS_PTS_INVALID || difference <= -LS_PTS_WRAP_WINDOW ||
			(difference > 0 && difference < LS_PTS_WRAP_WINDOW))
			newer = 1;
	}
	return newer;
}

/* Whether the timestamp is the reference or later; an invalid one always is. */
int lsPtsIsNewerOrSame(SceInt64 pts, SceInt64 reference)
{
	SceInt64 difference = pts - reference;
	int newer = 0;

	if (difference == 0 || pts == LS_PTS_INVALID || reference == LS_PTS_INVALID ||
		difference <= -LS_PTS_WRAP_WINDOW || (difference > 0 && difference < LS_PTS_WRAP_WINDOW))
		newer = 1;
	return newer;
}

/* The timestamp less the reference, across a wrap. */
SceInt64 lsPtsDifference(SceInt64 pts, SceInt64 reference)
{
	SceInt64 difference = pts - reference;

	if (difference <= -LS_PTS_WRAP_WINDOW)
		return pts + LS_PTS_MASK - reference + 1;
	if (difference >= LS_PTS_WRAP_WINDOW)
		return pts - (reference + LS_PTS_MASK + 1);
	return difference;
}

SceInt64 lsPtsAdd(SceInt64 pts, SceInt64 duration)
{
	SceInt64 sum = pts + duration;

	if (sum > LS_PTS_MASK)
		sum -= LS_PTS_MASK;
	return sum;
}

/* The PTS of the PES header at the offset. */
__attribute__((noinline)) SceInt64 lsPesGetPts(const SceUInt8 *buffer, int offset)
{
	const SceUInt8 *header = &buffer[offset];

	return ((SceInt64)(header[9] & 0x0E) << 29) | ((SceUInt64)(SceUInt8)header[10] << 22) |
		((SceInt64)(header[11] & 0xFE) << 14) | ((SceUInt64)(SceUInt8)header[12] << 7) | (header[13] >> 1);
}

/* Fills a transport stream packet as a null packet (PID 0x1FFF, payload only). */
void lsTsMakeNullPacket(SceUInt8 *packet)
{
	sceClibMemset(&packet[2], 0xFF, LS_TS_PACKET_SIZE - 2);
	packet[0] = LS_TS_SYNC_BYTE;
	packet[1] = 0x1F;
	packet[3] = 0x10;
}

/* A packet's PID. */
static inline SceUInt32 lsTsPid(const SceUInt8 *packet)
{
	return packet[2] | ((packet[1] & 0x1F) << 8);
}

/*
 * Reads the PMT on pmtPid in the data for the first video and audio elementary streams (with the
 * video's stream type). The first PMT naming either is saved into pmtCopy; a later one naming no
 * audio is replaced in the data by the saved one.
 */
void lsTsFindPmtPids(SceUInt8 *data, SceSize size, char *pmtSaved, void *pmtCopy, SceUInt16 pmtPid,
	SceUInt16 *audioPid, SceUInt16 *videoPid, SceUInt16 *videoType)
{
	while (size >= LS_TS_PACKET_SIZE) {
		SceUInt32 start = 4;

		if (data[0] == LS_TS_SYNC_BYTE && pmtPid == lsTsPid(data)) {
			if (data[3] & 0x20)
				start = data[4] + 5;
			if (data[3] & 0x10) {
				SceUInt32 table = start + 1;

				if (table <= LS_TS_PACKET_SIZE - 2 && data[table] == 2 && table <= LS_TS_PACKET_SIZE - 12) {
					SceUInt32 infoLength = ((data[table + 10] << 8) | data[table + 11]) & 0xFFF;
					SceUInt32 entry = table + infoLength + 12;
					SceUInt16 left = (((data[table + 1] << 8) | data[table + 2]) & 0xFFF) - infoLength - 13;

					if (entry <= LS_TS_PACKET_SIZE - 2) {
						while (left > 0) {
							const SceUInt8 *stream = &data[entry];
							SceUInt32 type = data[entry];
							SceUInt16 pid = ((stream[1] << 8) | stream[2]) & 0x1FFF;
							SceUInt32 esInfoLength;

							switch (type) {
							case 0x01:
							case 0x02:
							case 0x1B:
							case 0x80:
								*videoPid = pid;
								*videoType = type;
								break;
							case 0x03:
							case 0x04:
							case 0x0F:
							case 0x11:
							case 0x81:
								*audioPid = pid;
								break;
							default:
								break;
							}
							if (*audioPid != 0xFFFF && *videoPid != 0xFFFF)
								break;
							esInfoLength = ((stream[3] << 8) | stream[4]) & 0xFFF;
							left = left - esInfoLength - 5;
							entry += esInfoLength + 5;
						}
						if (*audioPid != 0xFFFF || *videoPid != 0xFFFF) {
							if (pmtCopy != 0 && pmtSaved != 0) {
								if (!*pmtSaved) {
									if (*audioPid != 0xFFFF) {
										sceClibMemcpy_safe(pmtCopy, data, LS_TS_PACKET_SIZE);
										*pmtSaved = 1;
									}
								} else if (*audioPid == 0xFFFF) {
									sceClibMemcpy_safe(data, pmtCopy, LS_TS_PACKET_SIZE);
								}
							}
							return;
						}
					}
				}
			}
		}
		if (*audioPid != 0xFFFF && *videoPid != 0xFFFF)
			return;
		size -= LS_TS_PACKET_SIZE;
		data += LS_TS_PACKET_SIZE;
	}
}

/*
 * Finds the PMT PID from the PAT in the data and the video and audio PIDs from the PMT. Without
 * them the most frequent PIDs of the first packets stand in; failing those, 0x100 and 0x101.
 */
void lsTsFindPids(SceUInt8 *data, SceSize size, SceUInt16 *pmtPid, SceUInt16 *videoPid, SceUInt16 *videoType,
	SceUInt16 *audioPid, char *patSaved, void *patCopy, char *pmtSaved, void *pmtCopy)
{
	SceUInt16 pids[16];
	SceUInt32 counts[16];
	SceUInt8 *packet = data;
	SceSize left = size;
	SceUInt16 first = 0xFFFF;
	SceUInt16 second = 0xFFFF;
	SceUInt16 third = 0xFFFF;
	SceUInt32 video;
	SceUInt32 audio;
	SceUInt32 pmt;

	*pmtPid = 0xFFFF;
	*videoPid = 0xFFFF;
	*audioPid = 0xFFFF;
	while (left >= LS_TS_PACKET_SIZE) {
		SceUInt32 start = 4;

		if (packet[0] == LS_TS_SYNC_BYTE) {
			if (packet[3] & 0x20)
				start = packet[4] + 5;
			if (lsTsPid(packet) == 0 && (packet[3] & 0x10)) {
				if (patCopy != 0 && patSaved != 0 && !*patSaved) {
					sceClibMemcpy_safe(patCopy, packet, LS_TS_PACKET_SIZE);
					*patSaved = 1;
				}
				if (start + 1 <= LS_TS_PACKET_SIZE - 3 && packet[start + 1] == 0) {
					SceUInt32 index = 0;
					SceUInt32 programs = ((((packet[start + 2] << 8) | packet[start + 3]) & 0xFFF) - 9) / 4;
					SceUInt32 offset = start + 9;

					if (programs != 0) {
						const SceUInt8 *program = &packet[offset];

						while (offset <= LS_TS_PACKET_SIZE - 4) {
							if (((program[0] << 8) | program[1]) != 0) {
								*pmtPid = ((program[2] << 8) | program[3]) & 0x1FFF;
								break;
							}
							index++;
							program += 4;
							offset += 4;
							if (index >= programs)
								break;
						}
					}
				}
			}
			if (*pmtPid != 0xFFFF)
				break;
		}
		left -= LS_TS_PACKET_SIZE;
		packet += LS_TS_PACKET_SIZE;
	}
	if (*pmtPid != 0xFFFF) {
		lsTsFindPmtPids(data, size, pmtSaved, pmtCopy, *pmtPid, audioPid, videoPid, videoType);
		if (*audioPid == 0xFFFF && *videoPid == 0xFFFF) {
			*pmtPid = 0xFFFF;
			if (pmtSaved != 0)
				*pmtSaved = 0;
		}
	}
	pmt = *pmtPid;
	video = *videoPid;
	if (pmt == 0xFFFF) {
		SceUInt32 found = 0;
		SceUInt32 best;
		SceUInt32 i;

		left = size;
		packet = data;
		if (left >= LS_TS_PACKET_SIZE) {
			while (found < 16) {
				if (packet[0] == LS_TS_SYNC_BYTE) {
					int pid = lsTsPid(packet);

					if (pid >= 0x10 && pid <= 0x1FFE) {
						SceUInt32 known = 0;

						for (; known < found; known++) {
							if (pids[known] == pid) {
								counts[known]++;
								break;
							}
						}
						if (found != known)
							break;
						pids[known] = pid;
						counts[known] = 1;
						found++;
					}
				}
				left -= LS_TS_PACKET_SIZE;
				packet += LS_TS_PACKET_SIZE;
				if (left < LS_TS_PACKET_SIZE)
					break;
			}
		}
		best = 0;
		for (i = 1; i < found; i++) {
			if (counts[i] > counts[best])
				best = i;
		}
		counts[best] = 0;
		first = pids[best];
		if (found > 1) {
			best = 0;
			for (i = 1; i < found; i++) {
				if (counts[i] > counts[best])
					best = i;
			}
			counts[best] = 0;
			second = pids[best];
		}
		if (found > 2) {
			best = 0;
			for (i = 1; i < found; i++) {
				if (counts[i] > counts[best])
					best = i;
			}
			third = pids[best];
		}
	}
	if (video == 0xFFFF) {
		if (first != 0xFFFF && first != *audioPid && first != pmt)
			video = first;
		else if (second != 0xFFFF && second != *audioPid && second != pmt)
			video = second;
		else
			video = third;
		*videoPid = video;
		pmt = *pmtPid;
	}
	audio = *audioPid;
	if (audio == 0xFFFF && pmt == 0xFFFF) {
		if (first != 0xFFFF && first != video)
			audio = first;
		else if (second != 0xFFFF && second != video)
			audio = second;
		else
			audio = third;
		*audioPid = audio;
		pmt = *pmtPid;
	}
	if (pmt == 0xFFFF) {
		if (first != 0xFFFF && first != *videoPid && first != audio)
			*pmtPid = first;
		else if (second != 0xFFFF && second != *videoPid && second != audio)
			*pmtPid = second;
		else
			*pmtPid = third;
	}
	if (*videoPid == 0xFFFF)
		*videoPid = 0x100;
	if (*audioPid == 0xFFFF)
		*audioPid = 0x101;
}

/* Forgets where a resumed segment read stopped; without keepPids also the PIDs and key index. */
void lsSessionClearResume(LsSession *session, char keepPids)
{
	session->resumePosition = -1;
	if (!keepPids) {
		session->recordPacketEnd = 0;
		session->programNumber = 0xFFFF;
		session->pmtPid = 0xFFFF;
		session->videoPid = 0xFFFF;
		session->recordPacketBase = 0;
		session->recordPacketStart = 0;
	}
	session->resumeDiscontinuity = 0;
	session->resumeKeyed = 0;
	session->resumeRecorded = 0;
	session->resumeLocal = 0;
	session->resumeSeek = 0;
	session->resumePending = 0;
	session->resumeSegment = 0;
}

/*
 * Finds the H.264 key frame (an IDR slice after an SPS and a PPS) in the data whose PTS, counted
 * from the first PTS in the data, is nearest to target from below, or the first one past it when
 * that is nearer. position is its packet's offset in the data.
 */
void lsTsFindKeyFrame(SceUInt8 *data, SceSize size, SceInt64 target, SceUInt32 *position, SceUInt64 *distance,
	SceInt64 *pts)
{
	SceInt64 previous = LS_PTS_INVALID;
	SceInt64 current = LS_PTS_INVALID;
	SceInt64 first = LS_PTS_INVALID;
	SceUInt64 interval = 0;
	SceUInt16 pmtPid = 0xFFFF;
	SceUInt16 videoPid = 0xFFFF;
	SceUInt16 audioPid = 0xFFFF;
	SceUInt16 videoType = 0;
	SceUInt32 offset;

	*distance = (SceUInt64)-1;
	*position = 0;
	*pts = 0;
	lsTsFindPids(data, size, &pmtPid, &videoPid, &videoType, &audioPid, 0, 0, 0, 0);
	if (size < LS_TS_PACKET_SIZE)
		return;
	offset = 0;
	do {
		SceUInt32 start = 4;
		SceUInt8 flags = data[1];
		SceUInt32 pid = data[2] | ((flags & 0x1F) << 8);

		if (data[0] == LS_TS_SYNC_BYTE && pid == videoPid) {
			if (data[3] & 0x20)
				start = data[4] + 5;
			if ((data[3] & 0x10) &&
				((data[start] == 0 && data[start + 1] == 0 && data[start + 2] == 1) || pid == videoPid)) {
				SceUInt32 payload = start;

				if ((flags & 0x40) && data[start] == 0 && data[start + 1] == 0 && data[start + 2] == 1 &&
					pid == videoPid && (data[start + 7] & 0x80)) {
					current = lsPesGetPts(data, start);
					if (first == LS_PTS_INVALID)
						first = current;
					payload = start + 14;
				}
				if (pid == videoPid) {
					const SceUInt8 *nal = &data[payload];
					SceUInt32 left = LS_TS_PACKET_SIZE - payload;
					char sps = 0;
					char pps = 0;
					char key = 0;

					while (left >= 4) {
						if (nal[0] == 0 && nal[1] == 0 && nal[2] == 1) {
							if (!(nal[3] & 0x80)) {
								switch (nal[3] & 0x1F) {
								case 7:
									sps = 1;
									break;
								case 8:
									pps = 1;
									break;
								case 5:
									if (sps && pps)
										key = 1;
									break;
								default:
									break;
								}
							}
							nal += 3;
							left -= 3;
						}
						nal++;
						left--;
						if (key) {
							SceInt64 relative;

							if (previous == LS_PTS_INVALID) {
								relative = lsPtsDifference(current, first);
								*pts = relative;
								if (lsPtsIsNewerOrSame(target, relative))
									*distance = lsPtsDifference(target, relative);
								else
									*distance = lsPtsDifference(relative, target);
								*position = offset;
							} else {
								SceUInt64 step = lsPtsDifference(current, previous);

								if (interval != 0)
									interval = (interval + step) >> 1;
								else
									interval = step;
								relative = lsPtsDifference(current, first);
								if (lsPtsIsNewerOrSame(target, relative)) {
									*pts = relative;
									*distance = lsPtsDifference(target, relative);
									*position = offset;
								} else {
									SceUInt64 best = *distance;

									if ((SceUInt64)lsPtsDifference(relative, target) < best) {
										*pts = relative;
										*distance = lsPtsDifference(target, relative);
										*position = offset;
									}
									size = LS_TS_PACKET_SIZE;
								}
							}
							previous = current;
							break;
						}
					}
				}
			}
		}
		offset += LS_TS_PACKET_SIZE;
		size -= LS_TS_PACKET_SIZE;
		data += LS_TS_PACKET_SIZE;
	} while (size >= LS_TS_PACKET_SIZE);
}

/* Copies up to capacity PTS index entries, with recordedOnly just the recorded ones. */
void lsPtsCopyIndex(LsPtsEntry *entries, SceUInt32 capacity, const LsPtsEntry *index, SceUInt32 count,
	char recordedOnly, SceUInt32 *copied)
{
	if (recordedOnly) {
		SceUInt32 found = 0;
		SceUInt32 i;

		for (i = 0; i < count; i++, index++) {
			if (index->flags & LS_PTS_ENTRY_RECORDED) {
				found++;
				*entries++ = *index;
				if (found == capacity)
					break;
			}
		}
		if (copied != 0)
			*copied = found;
	} else {
		SceUInt32 length = count;

		if (capacity <= count)
			length = capacity;
		sceClibMemcpy_safe(entries, index, length * sizeof(LsPtsEntry));
		if (copied != 0)
			*copied = length;
	}
}
