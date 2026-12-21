/*
 * musiccore_player_base.cpp: MusicCorePlayerBase state copy, notification,
 * and rejection-node formatting helpers
 * (3.650.011-CEX: 0x811DCC74..0x811DD1B7).
 */
#include <stddef.h>
#include <std/string.h>
#include "musiccore_player_base.h"

#define MUSICCORE_ERR_INTERNAL	((int)0x8FFF0002u)
#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005u)

struct MusicCoreMediaSourceVtbl {
	int GetSourceMode() const;
};

static inline int queryMediaSourceMode(const void *mediaSource)
{
	if (mediaSource == NULL)
		return -1;
	typedef int (*GetModeFn)(const void *);
	const void *const *vtbl = *reinterpret_cast<const void *const *const *>(mediaSource);
	GetModeFn fn = reinterpret_cast<GetModeFn>(vtbl[14]); /* +0x38 */
	return fn(mediaSource);
}

/* 0x811DCC74 */
void musicCoreCopyQueryState(MusicCorePlayerBase *player,
			     MusicCoreSlotQueryHeader *outInfo,
			     const MusicCorePlayerStateData *state)
{
	(void)player;
	uint32_t *outWords = reinterpret_cast<uint32_t *>(outInfo);
	int64_t posUs = state->positionUs;
	outWords[7] = static_cast<uint32_t>(state->stateCode);
	if (posUs == -2)
		posUs = -1;
	*reinterpret_cast<int64_t *>(&outWords[10]) = posUs;

	int srcMode = queryMediaSourceMode(state->mediaSource);
	if (srcMode == 0 || srcMode == 1) {
		outWords[8] = static_cast<uint32_t>(srcMode);
		*reinterpret_cast<int64_t *>(&outWords[12]) = -1;
		*reinterpret_cast<int64_t *>(&outWords[14]) = -1;
	} else if (srcMode == 2) {
		outWords[8] = 2u;
		*reinterpret_cast<int64_t *>(&outWords[12]) = state->seekTargetUs;
		*reinterpret_cast<int64_t *>(&outWords[14]) = state->durationUs;
	} else {
		outWords[8] = static_cast<uint32_t>(-1);
		*reinterpret_cast<int64_t *>(&outWords[12]) = -1;
		*reinterpret_cast<int64_t *>(&outWords[14]) = -1;
	}

	outWords[16] = static_cast<uint32_t>(state->codecFlags);
	outWords[17] = static_cast<uint32_t>(state->paramC);
	outWords[18] = static_cast<uint32_t>(state->paramB);
	outWords[19] = static_cast<uint32_t>(state->mediaFlags);
	outWords[20] = static_cast<uint32_t>(state->codecExtra[0]);
	outWords[21] = static_cast<uint32_t>(state->codecExtra[1]);
	outWords[22] = static_cast<uint32_t>(state->codecExtra[2]);
	outWords[23] = static_cast<uint32_t>(state->codecExtra[3]);
	outWords[24] = static_cast<uint32_t>(state->mediaFormat);
	outWords[25] = static_cast<uint32_t>(state->playParamA);
	outWords[26] = (state->playParamB != 0) ? 1u : 0u;
	outWords[27] = static_cast<uint32_t>(state->shuffleMode);
	outWords[28] = static_cast<uint32_t>(state->volume);
	outWords[29] = static_cast<uint32_t>(state->panLevel);
	outWords[30] = static_cast<uint32_t>(state->fadeLevel);
	outWords[31] = static_cast<uint32_t>(state->sampleRate);
	outWords[32] = static_cast<uint32_t>(state->channels);
	outWords[33] = static_cast<uint32_t>(state->bitrate);
	outWords[34] = static_cast<uint32_t>(state->errorDetail);
}

/* 0x811DCDBC */
void musicCoreNotifyStateEvent(MusicCorePlayerBase *player,
			       uint16_t cmdCode, uint32_t tagLo, uint32_t tagHi,
			       uint8_t *ioFlags)
{
	MusicCoreSlotQueryHeader hdr;
	uint32_t *words = reinterpret_cast<uint32_t *>(&hdr);
	hdr.slotId = player->m_slotId;
	hdr.playerType = player->m_type;
	hdr.slotCookie = player->m_slotCookie;
	words[4] = static_cast<uint32_t>(cmdCode);
	words[5] = tagLo;
	words[6] = tagHi;
	musicCoreCopyQueryState(player, &hdr, &player->m_curState);

	typedef void (*StateCb)(const void *, void *, int);
	StateCb cb = reinterpret_cast<StateCb>(player->m_ownerIds[0]);
	if (cb != NULL) {
		int dirty = ((*ioFlags & 0x10u) != 0) ? 1 : 0;
		cb(&hdr, reinterpret_cast<void *>(player->m_ownerIds[4]), dirty);
	}
}

/* 0x811DCFC6 */
int musicCoreNotifyVolumePos(MusicCorePlayerBase *player)
{
	typedef int (*VolumeCb)(const void *, void *);
	if (player->m_ownerIds[1] == 0)
		return 0;

	MusicCoreVolumeEventPacket pkt;
	pkt.slotId = player->m_slotId;
	pkt.playerType = player->m_type;

	int volume = (player->m_session != NULL)
		? player->m_session->m_sm.GetVolume()
		: player->m_curState.paramA;
	int valid = 1;
	if (volume == -1 || volume == -2 || volume == -3 || volume == -4) {
		volume = 0;
		valid = 0;
	}
	pkt.volume = volume;

	int64_t posUs = (player->m_session != NULL)
		? player->m_session->m_sm.GetPositionUs()
		: player->m_curState.positionUs;
	if (posUs == -2)
		posUs = -1;
	pkt.positionUs = posUs;

	if (valid == 1) {
		VolumeCb cb = reinterpret_cast<VolumeCb>(player->m_ownerIds[1]);
		return cb(&pkt, reinterpret_cast<void *>(player->m_ownerIds[4]));
	}
	return 0;
}

/* 0x811DD11A */
int musicCoreFormatRejNode(MusicCorePlayerBase *player,
			   char *dst, int *outKind,
			   const MusicCoreRejNodeData *node,
			   const MusicCorePlayerStateData *state)
{
	(void)player;
	if (node == NULL)
		return MUSICCORE_ERR_INTERNAL;

	int kind = node->kind;
	*outKind = kind;
	if (kind <= 1) {
		if (kind > 0) {
			const char *uri = *reinterpret_cast<const char *const *>(
				reinterpret_cast<const uint8_t *>(node) + 0x18);
			sce_paf_strncpy(dst, uri, 0x400u);
			dst[0x400] = '\0';
			return 0;
		}
		return MUSICCORE_ERR_PARAM;
	}
	if (kind <= 2) {
		sce_paf_strncpy(dst, node->text, 0x800u);
		dst[0x800] = '\0';
		uint32_t *outWords = reinterpret_cast<uint32_t *>(dst);
		outWords[513] = node->valA;
		outWords[514] = node->valB;
		outWords[516] = node->valC;
		outWords[517] = node->valD;
		outWords[518] = (state->playParamB != 0) ? 1u : 0u;
		outWords[519] = node->valE;
		outWords[520] = node->valF;
		return 0;
	}
	if (kind > 3)
		return MUSICCORE_ERR_PARAM;
	return 0;
}
