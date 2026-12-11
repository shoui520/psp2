/*
 * The stream library's MPEG-2 transport stream timestamps: 33-bit 90 kHz PTS values that wrap
 * (names ours).
 */
#ifndef LS_PTS_H
#define LS_PTS_H

#include <scetypes.h>

#define LS_PTS_INVALID		(-1LL)
#define LS_PTS_MASK		0x1FFFFFFFFLL	/* the largest 33-bit timestamp */
#define LS_PTS_WRAP_WINDOW	7776000000LL	/* a day at 90 kHz: larger steps are wraps */

#define LS_TS_PACKET_SIZE	188
#define LS_TS_SYNC_BYTE		0x47

int lsPtsIsNewer(SceInt64 pts, SceInt64 reference);
int lsPtsIsNewerOrSame(SceInt64 pts, SceInt64 reference);
SceInt64 lsPtsDifference(SceInt64 pts, SceInt64 reference);
SceInt64 lsPtsAdd(SceInt64 pts, SceInt64 duration);
SceInt64 lsPesGetPts(const SceUInt8 *buffer, int offset);
void lsTsMakeNullPacket(SceUInt8 *packet);
void lsTsFindPmtPids(SceUInt8 *data, SceSize size, char *pmtSaved, void *pmtCopy, SceUInt16 pmtPid,
	SceUInt16 *audioPid, SceUInt16 *videoPid, SceUInt16 *videoType);
void lsTsFindPids(SceUInt8 *data, SceSize size, SceUInt16 *pmtPid, SceUInt16 *videoPid, SceUInt16 *videoType,
	SceUInt16 *audioPid, char *patSaved, void *patCopy, char *pmtSaved, void *pmtCopy);
void lsTsFindKeyFrame(SceUInt8 *data, SceSize size, SceInt64 target, SceUInt32 *position, SceUInt64 *distance,
	SceInt64 *pts);

#endif
