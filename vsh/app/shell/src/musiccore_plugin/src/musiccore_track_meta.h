/*
 * musiccore_track_meta.h: MusicCore track metadata & playlist base helpers
 * (3.650.011-CEX: 0x811F294C, 0x811F2DFA..0x811F3468, vtable 0x81532E78).
 */
#ifndef MUSICCORE_TRACK_META_H
#define MUSICCORE_TRACK_META_H

#include <stdint.h>
#include <std/string.h>
#include <thread/thread.h>

class MusicCoreParserBase;
class MusicCorePlaylistBase;
class MusicCoreCodecBase;
class MusicCoreSessionStatus;
class MusicCoreRejList;
class MusicCoreOrderListFactory;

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

	inline void Reset()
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
	inline void CopyFieldsFrom(const MusicCoreTrackMeta &src)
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

class MusicCorePlaylistStatus {
public:
	MusicCorePlaylistStatus()
		: m_trackCount(0),
		  m_curIndex(-2),
		  m_pad(0),
		  m_listId(-1),
		  m_startIndex(-2),
		  m_shuffleMode(0),
		  m_repeatMode(-1),
		  m_idType(-1)
	{}
	virtual ~MusicCorePlaylistStatus() {}

	int m_trackCount;		/* +0x04 (+0x0C) */
	int m_curIndex;			/* +0x08 (+0x10) */
	int m_pad;			/* +0x0C (+0x14) */
	int64_t m_listId;		/* +0x10 (+0x18) */
	int m_startIndex;		/* +0x18 (+0x20) */
	int m_shuffleMode;		/* +0x1C (+0x24) */
	int m_repeatMode;		/* +0x20 (+0x28) */
	int m_idType;			/* +0x24 (+0x2C) */
};

class MusicCorePlaylistBase {
public:
	MusicCorePlaylistBase(MusicCoreRejList *rejList, MusicCoreOrderListFactory *orderList);
	static void operator delete(void *p) {
		if (p != 0)
			static_cast<MusicCorePlaylistBase *>(p)->~MusicCorePlaylistBase();
	}
	virtual ~MusicCorePlaylistBase() {}						/* slots 0..1 (+0x00, +0x04) */
	virtual int AcquireOrderList(uint32_t *outId, uint8_t *outAcquired);		/* slot 2 (+0x08) */
	virtual int ReleaseOrderList(uint8_t flag);					/* slot 3 (+0x0C) */
	virtual int GetPlaylistId();							/* slot 4 (+0x10) */
	virtual void *GetOrderHandle();							/* slot 5 (+0x14) */
	virtual int ResolveTrackIndex(uint32_t mappedReq, uint8_t *outWrapped);		/* slot 6 (+0x18) */
	virtual uint32_t AdvanceOnError(uint32_t mappedReq, int dirMode, int dirStep,
					uint32_t *ioAttempts, int *ioErr,
					uint8_t *outWrapped, uint8_t *outEndOfList);	/* slot 7 (+0x1C) */
	virtual int CheckTrackValid(int64_t primaryId, int64_t fallbackId, int64_t *outId) = 0;	/* slot 8 (+0x20) */
	virtual void NotifyCurTrack(int curIdx, const int64_t *contentId) {}		/* slot 9 (+0x24) */
	virtual int GetDirtyFlag(uint8_t *outDirty, uint8_t refresh);			/* slot 10 (+0x28) */
	virtual int CheckReady();							/* slot 11 (+0x2C) */
	virtual int RefreshOrder() = 0;							/* slot 12 (+0x30) */
	virtual int GetStatus(MusicCoreSessionStatus *outStatus);			/* slot 13 (+0x34) */
	virtual uint32_t GetIdType();							/* slot 14 (+0x38) */
	virtual int HasShuffle();							/* slot 15 (+0x3C) */
	virtual int GetRepeatMode();							/* slot 16 (+0x40) */
	virtual int64_t GetListId();							/* slot 17 (+0x44) */
	virtual int OpenShuffle(int seed, int64_t trackId, uint8_t *outOpened, int flag) = 0; /* slot 18 (+0x48) */
	virtual int CloseShuffle(int mode) = 0;						/* slot 19 (+0x4C) */
	virtual int ReseedShuffle(int seed, int64_t trackId) = 0;			/* slot 20 (+0x50) */
	virtual int QueryTags(int64_t contentId, const char *path, void *outTags);	/* slot 21 (+0x54) */
	virtual int GetTrackIndex(int index) = 0;					/* slot 22 (+0x58) */
	virtual int FetchTrack(int index, MusicCoreTrackMeta *outSlot, int64_t reserved) = 0; /* slot 23 (+0x5C) */
	virtual int CommitTrack(MusicCoreTrackMeta *slot, MusicCoreTrackMeta *meta) = 0; /* slot 24 (+0x60) */

	int MapRequestIndex(int req, int curIdx, uint8_t *outWrapped);
	void ReleaseMetaSlot(MusicCoreTrackMeta *meta);

	MusicCoreRejList *m_rejList;		/* +0x04 */
	MusicCorePlaylistStatus m_info;		/* +0x08..+0x2F */
	MusicCoreTrackMeta m_slots[4];		/* +0x30..+0x21CF */
	uint8_t m_valid;			/* +0x21D0 */
	uint8_t m_validPad[7];			/* +0x21D1..+0x21D7 */
	paf::thread::Mutex m_mutex;		/* +0x21D8..+0x21F7 */
	void *m_orderHandle;			/* +0x21F8 */
	int m_orderExtra;			/* +0x21FC */
	MusicCoreOrderListFactory *m_orderList;	/* +0x2200 */
	int m_playlistId;			/* +0x2204 */
};

#endif /* MUSICCORE_TRACK_META_H */
