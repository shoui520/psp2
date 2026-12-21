/*
 * musiccore_track_meta.h: MusicCore track metadata & playlist base helpers
 * (3.650.011-CEX: 0x811F294C, 0x811F2DFA..0x811F3468, vtable 0x81532E78).
 */
#ifndef MUSICCORE_TRACK_META_H
#define MUSICCORE_TRACK_META_H

#include <stdint.h>

class MusicCoreParserBase;
class MusicCorePlaylistBase;
class MusicCoreCodecBase;
class MusicCoreSessionStatus;

struct MusicCoreParserTrackInfo {
	int bitRate;			/* +0x00 */
	uint8_t hasBitRate;		/* +0x04 */
	uint8_t bitRateAlign[3];
	int channels;			/* +0x08 */
	uint8_t hasChannels;		/* +0x0C */
	uint8_t channelsAlign[3];
	int durationMs;			/* +0x10 */
	uint8_t hasDurationMs;		/* +0x14 */
	uint8_t durationAlign[3];
	int bitsPerSample;		/* +0x18 */
	uint8_t hasBitsPerSample;	/* +0x1C */
	uint8_t bpsAlign[3];
	int sampleRate;			/* +0x20 */
	uint8_t hasSampleRate;		/* +0x24 */
	uint8_t sampleRateAlign[3];
	int codecType;			/* +0x28 */
	uint8_t hasCodecType;		/* +0x2C */
	uint8_t codecTypeAlign[3];
};

class MusicCoreTrackMeta {
public:
	MusicCoreTrackMeta() { Reset(); }
	virtual ~MusicCoreTrackMeta() {}

	inline void Reset();
	inline void CopyFieldsFrom(const MusicCoreTrackMeta &src);

	int OpenParser(MusicCoreCodecBase *codec, uint8_t parseHeader);
	int LoadFromPlaylist(int index, MusicCorePlaylistBase *playlist);
	int Release(uint8_t commitPlayCount);
	int MoveTo(MusicCoreTrackMeta *dst, uint8_t commitPlayCount);
	int CommitPlayCount();
	int QueryTags(void *outTags);

	int m_codecType;			/* +0x04 */
	int m_status;				/* +0x08 */
	int m_alignPad;				/* +0x0C */
	int64_t m_trackId;			/* +0x10 */
	int64_t m_contentId;			/* +0x18 */
	int64_t m_albumId;			/* +0x20 */
	char m_path[0x800];			/* +0x28..+0x827 */
	int m_sourceType;			/* +0x828 */
	int m_sampleRate;			/* +0x82C */
	int m_bitRate;				/* +0x830 */
	int m_channels;				/* +0x834 */
	int m_bitsPerSample;			/* +0x838 */
	int m_durationMs;			/* +0x83C */
	uint32_t m_fileSizeLo;			/* +0x840 */
	uint32_t m_fileSizeHi;			/* +0x844 */
	int m_trackNumber;			/* +0x848 */
	int m_playCount;			/* +0x84C */
	int m_extraParam;			/* +0x850 */
	int m_slotToken;			/* +0x854 */
	MusicCorePlaylistBase *m_ownerPlaylist;	/* +0x858 */
	MusicCoreParserBase *m_parser;		/* +0x85C */
	uint8_t m_parserBound;			/* +0x860 */
	uint8_t m_tailPad[7];			/* +0x861..+0x867 */
};

class MusicCorePlaylistBase {
public:
	virtual ~MusicCorePlaylistBase() {}
	virtual void SetListParam() {}
	virtual void GetListParam() {}
	virtual int GetListMode() { return 0; }
	virtual int GetListType() { return 0; }
	virtual int ResolveTrackIndex(uint32_t mappedReq, uint8_t *outWrapped) { return 0; } /* slot 6 (+0x18) */
	virtual uint32_t AdvanceOnError(uint32_t mappedReq, int dirMode, int dirStep,
					uint32_t *ioAttempts, int *ioErr,
					uint8_t *outWrapped, uint8_t *outEndOfList) { return 0xFFFFFFFEu; } /* slot 7 (+0x1C) */
	virtual int CheckTrackValid(int64_t *ioTrackId) = 0;				/* slot 8 (+0x20) */
	virtual void NotifyCurTrack(int curIdx, const int64_t *contentId) {}		/* slot 9 (+0x24) */
	virtual int GetTrackCount() { return 0; }					/* slot 10 (+0x28) */
	virtual void SetTrackCount() {}							/* slot 11 (+0x2C) */
	virtual int RefreshOrder() = 0;							/* slot 12 (+0x30) */
	virtual void GetStatus(MusicCoreSessionStatus *outStatus) {}			/* slot 13 (+0x34) */
	virtual uint32_t GetIdType() { return 0; }					/* slot 14 (+0x38) */
	virtual int HasShuffle() { return 0; }						/* slot 15 (+0x3C) */
	virtual int GetRepeatMode() { return 0; }					/* slot 16 (+0x40) */
	virtual int64_t GetListId() { return 0; }					/* slot 17 (+0x44) */
	virtual int OpenShuffle(int seed, int64_t trackId, uint8_t *outOpened, int flag) = 0; /* slot 18 (+0x48) */
	virtual void CloseShuffle(int mode) = 0;					/* slot 19 (+0x4C) */
	virtual void ReseedShuffle(int seed, int64_t trackId) = 0;			/* slot 20 (+0x50) */
	virtual int QueryTags(int64_t contentId, const char *path, void *outTags) = 0;	/* slot 21 (+0x54) */
	virtual int GetTrackIndex(int index) = 0;					/* slot 22 (+0x58) */
	virtual int FetchTrack(int index, MusicCoreTrackMeta *outSlot, int64_t reserved) = 0; /* slot 23 (+0x5C) */
	virtual int CommitTrack(MusicCoreTrackMeta *slot, MusicCoreTrackMeta *meta) = 0; /* slot 24 (+0x60) */

	void ReleaseMetaSlot(MusicCoreTrackMeta *meta);

	uint8_t m_headerPad[0x2C];		/* +0x04..+0x2F */
	MusicCoreTrackMeta m_slots[4];		/* +0x30.. */
};

#endif /* MUSICCORE_TRACK_META_H */
