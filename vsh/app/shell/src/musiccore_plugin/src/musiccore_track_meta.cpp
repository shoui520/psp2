/*
 * musiccore_track_meta.cpp: MusicCore track metadata & playlist slot helpers
 * (3.650.011-CEX: 0x811F294C, 0x811F2DFA..0x811F3468).
 */
#include "musiccore_track_meta.h"
#include "musiccore_codec_helper.h"
#include "musiccore_msgqueue.h"
#include <std/string.h>

static int g_musicCoreMetaToken = 0;

/* 0x811F294C */
void MusicCorePlaylistBase::ReleaseMetaSlot(MusicCoreTrackMeta *meta)
{
	MusicCoreTrackMeta *slot = &m_slots[0];
	for (uint32_t i = 0; i < 4u; i++, slot++) {
		if (slot == NULL)
			return;
		if (slot->m_slotToken == meta->m_slotToken) {
			slot->m_codecType = 0;
			slot->m_status = 2;
			slot->m_trackId = -1;
			slot->m_contentId = -1;
			slot->m_albumId = -1;
			sce_paf_memset(slot->m_path, 0, sizeof(slot->m_path));
			slot->m_sourceType = -1;
			slot->m_sampleRate = 0;
			slot->m_bitRate = 0;
			slot->m_channels = 0;
			slot->m_bitsPerSample = 0;
			slot->m_durationMs = 0;
			slot->m_fileSizeLo = 0;
			slot->m_fileSizeHi = 0;
			slot->m_trackNumber = 0;
			slot->m_playCount = 0;
			slot->m_extraParam = 0;
			slot->m_slotToken = -1;
			slot->m_ownerPlaylist = NULL;
			slot->m_parser = NULL;
			slot->m_parserBound = 0;
			return;
		}
	}
}

inline void MusicCoreTrackMeta::Reset()
{
	m_codecType = 0;
	m_status = 2;
	m_trackId = -1;
	m_contentId = -1;
	m_albumId = -1;
	sce_paf_memset(m_path, 0, sizeof(m_path));
	m_sourceType = -1;
	m_sampleRate = 0;
	m_bitRate = 0;
	m_channels = 0;
	m_bitsPerSample = 0;
	m_durationMs = 0;
	m_fileSizeLo = 0;
	m_fileSizeHi = 0;
	m_trackNumber = 0;
	m_playCount = 0;
	m_extraParam = 0;
	m_slotToken = -1;
	m_ownerPlaylist = NULL;
	m_parser = NULL;
	m_parserBound = 0;
}

inline void MusicCoreTrackMeta::CopyFieldsFrom(const MusicCoreTrackMeta &src)
{
	m_codecType = src.m_codecType;
	m_status = src.m_status;
	m_trackId = src.m_trackId;
	m_contentId = src.m_contentId;
	m_albumId = src.m_albumId;
	for (int i = 0; i < (int)sizeof(m_path); i++)
		m_path[i] = src.m_path[i];
	m_sourceType = src.m_sourceType;
	m_sampleRate = src.m_sampleRate;
	m_bitRate = src.m_bitRate;
	m_channels = src.m_channels;
	m_bitsPerSample = src.m_bitsPerSample;
	m_durationMs = src.m_durationMs;
	m_fileSizeLo = src.m_fileSizeLo;
	m_fileSizeHi = src.m_fileSizeHi;
	m_trackNumber = src.m_trackNumber;
	m_playCount = src.m_playCount;
	m_extraParam = src.m_extraParam;
	m_slotToken = src.m_slotToken;
	m_ownerPlaylist = src.m_ownerPlaylist;
	m_parser = src.m_parser;
	m_parserBound = src.m_parserBound;
}

/* 0x811F2DFA */
int MusicCoreTrackMeta::OpenParser(MusicCoreCodecBase *codec, uint8_t parseHeader)
{
	if (m_parser != NULL) {
		if (parseHeader != 1)
			return 0;
		if (m_parser->m_bound != 0)
			return 0;
		musicCoreCloseParser(&m_parser, 1);
		if (m_parser == NULL) {
			m_parserBound = 0;
			m_parser = NULL;
		}
	}

	MusicCoreParserBase *parser = NULL;
	int codecHint = 7;
	switch (m_codecType) {
	case 4:  codecHint = 4; break;
	case 7:  codecHint = 1; break;
	case 10: codecHint = 0; break;
	case 13: codecHint = 6; break;
	default: codecHint = 7; break;
	}

	MusicCoreParserTrackInfo info;
	info.hasBitRate = 0;
	info.hasChannels = 0;
	info.hasDurationMs = 0;
	info.hasBitsPerSample = 0;
	info.hasSampleRate = 0;
	info.hasCodecType = 0;

	int ret = musicCoreOpenParser(m_path, codecHint, parseHeader, codec,
				      &parser, &info, m_extraParam);
	if (parseHeader == 1) {
		if (info.hasBitRate == 1 && m_bitRate != info.bitRate)
			m_bitRate = info.bitRate;
		if (info.hasChannels == 1 && m_channels != info.channels)
			m_channels = info.channels;
		if (info.hasDurationMs == 1 && m_durationMs != info.durationMs)
			m_durationMs = info.durationMs;
		if (info.hasBitsPerSample == 1 && m_bitsPerSample != info.bitsPerSample)
			m_bitsPerSample = info.bitsPerSample;
		if (info.hasSampleRate == 1 && m_sampleRate != info.sampleRate)
			m_sampleRate = info.sampleRate;
		if (info.hasCodecType == 1 && m_codecType != info.codecType)
			m_codecType = info.codecType;
	}

	if (ret == 0) {
		switch (m_codecType) {
		case 4:
		case 7:
		case 10:
		case 13:
			break;
		default:
			ret = (int)0x8FFF0009u;
			break;
		}
		if (parser == NULL) {
			ret = MUSICCORE_MQ_NOT_INIT;
		} else if (ret == 0) {
			if (m_parser == NULL) {
				m_parser = parser;
				m_parserBound = parser->m_bound;
			}
			if (parseHeader == 1)
				m_status = 2;
			return 0;
		}
	}

	if (parser != NULL && parser->m_bound == 0)
		musicCoreCloseParser(&parser, 1);

	if (ret == (int)0x8FFF000Au || ret == (int)0x8FFF0008u || ret == (int)0x8FFF000Bu) {
		m_status = 1;
	} else if (ret == (int)0x8FFF0009u && m_status == 2) {
		m_status = 7;
	}
	return ret;
}

/* 0x811F3018 */
int MusicCoreTrackMeta::LoadFromPlaylist(int index, MusicCorePlaylistBase *playlist)
{
	if (playlist == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	MusicCoreTrackMeta *slot = &playlist->m_slots[0];
	uint32_t i = 0;
	for (; slot != NULL; i++, slot++) {
		if (slot->m_slotToken == -1) {
			int token = g_musicCoreMetaToken;
			slot->m_slotToken = token;
			g_musicCoreMetaToken = (token != 0x7FFFFFFF) ? (token + 1) : 0;
			break;
		}
		if (i + 1u >= 4u)
			return MUSICCORE_MQ_NO_MEM;
	}
	if (slot == NULL)
		return MUSICCORE_MQ_NO_MEM;

	int ret = playlist->FetchTrack(index, slot, -1);
	if (ret != 0) {
		playlist->ReleaseMetaSlot(slot);
		return ret;
	}

	CopyFieldsFrom(*slot);
	return 0;
}

/* 0x811F3170 */
int MusicCoreTrackMeta::Release(uint8_t commitPlayCount)
{
	if (m_ownerPlaylist == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	MusicCoreTrackMeta *slot = &m_ownerPlaylist->m_slots[0];
	uint32_t i = 0;
	for (; slot != NULL && slot->m_slotToken != m_slotToken; i++, slot++) {
		if (i + 1u >= 4u)
			return MUSICCORE_MQ_NOT_INIT;
	}
	if (slot == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	int ret = 0;
	if (commitPlayCount == 1) {
		ret = m_ownerPlaylist->CommitTrack(slot, this);
		if (ret != 0)
			ret = 0;
	}
	if (m_parser != NULL && m_parserBound == 0)
		musicCoreCloseParser(&m_parser, 1);

	m_ownerPlaylist->ReleaseMetaSlot(this);
	Reset();
	return ret;
}

/* 0x811F3258 */
int MusicCoreTrackMeta::MoveTo(MusicCoreTrackMeta *dst, uint8_t commitPlayCount)
{
	if (m_ownerPlaylist == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	MusicCoreTrackMeta *slot = &m_ownerPlaylist->m_slots[0];
	uint32_t i = 0;
	for (; slot != NULL && slot->m_slotToken != m_slotToken; i++, slot++) {
		if (i + 1u >= 4u)
			return MUSICCORE_MQ_BAD_PARAM;
	}
	if (slot == NULL)
		return MUSICCORE_MQ_BAD_PARAM;

	if (dst->m_ownerPlaylist != NULL)
		dst->Release(commitPlayCount);

	dst->CopyFieldsFrom(*this);
	Reset();
	return 0;
}

/* 0x811F33EC */
int MusicCoreTrackMeta::CommitPlayCount()
{
	if (m_ownerPlaylist == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	MusicCoreTrackMeta *slot = &m_ownerPlaylist->m_slots[0];
	uint32_t i = 0;
	for (; slot != NULL && slot->m_slotToken != m_slotToken; i++, slot++) {
		if (i + 1u >= 4u)
			return MUSICCORE_MQ_NOT_INIT;
	}
	if (slot == NULL)
		return MUSICCORE_MQ_NOT_INIT;

	int ret = m_ownerPlaylist->CommitTrack(slot, this);
	if (ret != 0)
		return MUSICCORE_MQ_NOT_INIT;
	return ret;
}

/* 0x811F343A */
int MusicCoreTrackMeta::QueryTags(void *outTags)
{
	if (m_ownerPlaylist == NULL)
		return (int)0x8FFF0006u;
	return m_ownerPlaylist->QueryTags(m_contentId, m_path, outTags);
}
