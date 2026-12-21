/*
 * musiccore_player_base.h: helper declarations for MusicCorePlayerBase
 * state/query/notification routines
 * (3.650.011-CEX: 0x811DC4B6..0x811DD23E).
 */
#ifndef MUSICCORE_PLAYER_BASE_H
#define MUSICCORE_PLAYER_BASE_H

#include <stdint.h>
#include "musiccore_engine.h"

struct MusicCoreSlotEventPacket {
	uint8_t slotId;		/* +0x00 */
	int8_t playerType;	/* +0x01 */
	uint8_t slotAlign[2];	/* +0x02 */
	int slotCookie;		/* +0x04 */
	uint16_t cmdCode;	/* +0x08 */
	uint16_t cmdAlign;	/* +0x0A */
	uint32_t tagLo;		/* +0x0C */
	uint32_t tagHi;		/* +0x10 */
	uint32_t statePad;	/* +0x14 */
	uint32_t words[29];	/* +0x18..+0x8B */
};

struct MusicCoreVolumeEventPacket {
	uint8_t slotId;		/* +0x00 */
	int8_t playerType;	/* +0x01 */
	uint8_t volAlign[2];	/* +0x02 */
	int volume;		/* +0x04 */
	int64_t positionUs;	/* +0x08 */
};

struct MusicCorePauseNotifyPacket {
	uint8_t slotId;
	int8_t playerType;
	uint8_t pad[2];
	int arg;
};

struct MusicCoreRejNodeData {
	uint32_t nodeHeader;	/* +0x00 */
	int kind;		/* +0x04 */
	uint32_t reserved[2];	/* +0x08..+0x0F */
	char text[0x804];	/* +0x10..+0x813 */
	uint32_t valA;		/* +0x814 */
	uint32_t valB;		/* +0x818 */
	uint32_t nodeAlign;	/* +0x81C */
	uint32_t valC;		/* +0x820 */
	uint32_t valD;		/* +0x824 */
	uint32_t valE;		/* +0x828 */
	uint32_t valF;		/* +0x82C */
};

void musicCoreCopyQueryState(MusicCorePlayerBase *player,
			     MusicCoreSlotQueryHeader *outInfo,
			     const MusicCorePlayerStateData *state);
void musicCoreNotifyStateEvent(MusicCorePlayerBase *player,
			       uint16_t cmdCode, uint32_t tagLo, uint32_t tagHi,
			       uint8_t *ioFlags);
int musicCoreNotifyVolumePos(MusicCorePlayerBase *player);
int musicCoreFormatRejNode(MusicCorePlayerBase *player,
			   char *dst, int *outKind,
			   const MusicCoreRejNodeData *node,
			   const MusicCorePlayerStateData *state);
const char *musicCoreGetGlobalTrackTag();
void musicCoreNotifyStatusNow(MusicCorePlayerBase *player);
int musicCorePlayerSetAudioPaused(MusicCorePlayerBase *player, uint8_t paused, uint8_t *ioFlags);
int musicCorePlayerCheckSuspended(MusicCorePlayerBase *player);
int musicCorePlayerStartSession(MusicCorePlayerBase *player, MusicCoreAudioOutput *audioOut,
				uint8_t *ioFlags);
int musicCorePlayerStopSession(MusicCorePlayerBase *player, uint8_t *ioFlags);

#endif /* MUSICCORE_PLAYER_BASE_H */
