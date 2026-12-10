/*
 * The stream library's MPEG-2 transport stream timestamps (names ours). A timestamp more than a
 * day behind another is taken to have wrapped past it.
 */
#include <libkernel/libkernel.h>
#include "ls_pts.h"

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
SceInt64 lsPesGetPts(const SceUInt8 *buffer, int offset)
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
